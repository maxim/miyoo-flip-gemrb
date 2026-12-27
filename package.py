"""The part of ./package that runs inside Docker, where every computer has the same tools.

It finds the build in /engine and the player's game in /game, and fills /out.
"""
import json
import os
import re
import runpy
import shutil
import struct
import subprocess
import sys
import zlib
from pathlib import Path

GAME = Path('/game')
ENGINE = Path('/engine')
OUT = Path('/out')
GAMES = Path('/repo/games')

# What the engine reads. Everything else is for Windows, or for installing mods.
FOLDERS = {'override', 'music', 'sounds', 'scripts', 'characters', 'portraits', 'python'}
FILES = {'chitin.key', 'dialog.tlk', 'dialogf.tlk', 'keymap.ini',
         'autonote.ini', 'beast.ini', 'layout.ini', 'quests.ini', 'var.var'}
JUNK = {'.bak', '.dll', '.exe', '.txt'}

# The English Baldur's Gate 2 lists these, but no edition has them.
NEVER_THERE = {'data/progtest.bif', 'data/progtes2.bif', 'data/desound.bif'}


def fail(message):
    sys.exit(f'\n{message}')


# --- What the player has ---

def find_game():
    """The folder with chitin.key. innoextract puts the game one level down, in "app"."""
    for folder in (GAME, GAME / 'app'):
        if folder.is_dir() and any(path.name.lower() == 'chitin.key' for path in folder.iterdir()):
            return folder
    fail("There's no chitin.key in that folder, so no game that GemRB can play.\n"
         'Give the folder where the game is installed.')


def list_files(folder):
    """Every file by its name in lower case, because installers differ in that."""
    files = {}
    for parent, folders, names in os.walk(folder, followlinks=True):
        folders[:] = [name for name in folders if not name.startswith('.')]
        for name in names:
            path = Path(parent, name)
            key = path.relative_to(folder).as_posix().lower()
            if name.startswith('.'):
                continue
            if key in files:
                fail(f'Two files differ only in capitals, and one of them would be lost:\n  {files[key]}\n  {path}\n'
                     'Did a mod installer run on Linux? Start again from a copy with all names in lower case.')
            files[key] = path

    # GOG's installer for Torment puts these in place at the end. innoextract doesn't.
    support = '__support/app/'
    for key in [key for key in files if key.startswith(support)]:
        files.setdefault(key[len(support):], files[key])
    return files


def list_archives(files):
    """The names of all archives, from the game's own index."""
    index = files['chitin.key'].read_bytes()
    if index[:8] != b'KEY V1  ':
        fail("The game's chitin.key is damaged.")

    count, _, table = struct.unpack_from('<3I', index, 8)
    names = []
    for i in range(count):
        _, start, length = struct.unpack_from('<IIH', index, table + 12 * i)
        name = index[start:start + length].rstrip(b'\0').decode('latin1')
        names.append(name.lower().replace('\\', '/').replace(':', '/').lstrip('/'))
    return names


def check_edition(port, files, archives):
    if 'dialog.tlk' not in files:
        if any(name.startswith('lang/') for name in files):
            fail("This is an Enhanced Edition. You need the classic game: README.md says where to get it.")
        fail("There's no dialog.tlk in the game's folder, so it isn't complete.")

    is_torment = 'cs_0202.bif' in archives
    is_throne = 'data/25dialog.bif' in archives
    if port == 'planescape':
        if not is_torment:
            fail("This isn't Planescape: Torment.")
        for name in ('var.var', 'quests.ini', 'beast.ini'):
            if name not in files:
                fail(f"There's no {name} in the game's folder, so it isn't complete.")
    elif is_torment:
        fail('This is Planescape: Torment. Run: ./package planescape GAME')
    elif not is_throne:
        fail("This isn't Baldur's Gate 2 with Throne of Bhaal.\n"
             "Baldur's Gate 1 only works joined to it, with the mod BGT. games/baldur/README.md says how.")


def find_archives(names, files):
    """Where each archive is, and where GemRB expects it."""
    anywhere = {}
    for name, path in files.items():
        anywhere.setdefault(name.rsplit('/', 1)[-1], path)

    found, missing = {}, []
    for name in names:
        # The second is GOG's folder in a folder, and Torment's data folder.
        for place in (name, 'data/' + name):
            if place in files:
                bare = '/' not in name
                found[place if bare else name] = files[place]
                break
        else:
            # Old installations keep some of them in folders named after the CDs.
            path = anywhere.get(name.rsplit('/', 1)[-1])
            if path:
                found[name if '/' in name else 'data/' + name] = path
            elif name not in NEVER_THERE:
                missing.append(name)

    if missing:
        fail(f"The game isn't complete. {len(missing)} of its {len(names)} archives are missing:\n  "
             + '\n  '.join(missing[:10]) + '\nInstall it again, with the full installation if it asks.')
    return found


def check_mods(files):
    """Warn about the one mod that BGT needs in GemRB."""
    log = files['weidu.log'].read_text(errors='replace') if 'weidu.log' in files else ''
    installed = re.findall(r'(?im)^~(?:[^~]*[\\/])?(?:setup-)?([^~\\/]+)\.tp2~', log)
    installed = {name.lower() for name in installed}

    if 'bgt' in installed and 'handover' not in installed:
        print("\nWARNING: BGT is installed, but not the small mod 'handover' from this repo. Then the game\n"
              "can get stuck between Baldur's Gate 1 and 2. games/baldur/README.md says how to add it.\n")


# --- Copying the game ---

def copy(source, target):
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(source, target)


def copy_archive(source, target):
    """Copy an archive, and unpack it if it's a compressed one.

    Otherwise GemRB unpacks the areas you visit into the Flip's memory, and
    keeps them there until you quit. That was over 100 MB within a few areas.
    """
    target.parent.mkdir(parents=True, exist_ok=True)
    with source.open('rb') as packed:
        if packed.read(8) != b'BIFCV1.0':
            shutil.copyfile(source, target)
            return

        size, = struct.unpack('<I', packed.read(4))
        with target.open('wb') as unpacked:
            while unpacked.tell() < size:
                block_size, length = struct.unpack('<II', packed.read(8))
                block = zlib.decompress(packed.read(length))
                if len(block) != block_size or not block:
                    fail(f'Damaged archive: {source.name}')
                unpacked.write(block)


def unpacked_size(path):
    with path.open('rb') as file:
        start = file.read(12)
    return struct.unpack('<I', start[8:])[0] if start.startswith(b'BIFCV1.0') else path.stat().st_size


def copy_game(files, archives):
    """All names become lower case. The Flip tells capitals apart, and this finds files faster."""
    loose = {name: path for name, path in files.items()
             if name in FILES or name.split('/')[0] in FOLDERS and '/' in name and path.suffix.lower() not in JUNK}

    needed = sum(map(unpacked_size, archives.values())) + sum(path.stat().st_size for path in loose.values())
    free = shutil.disk_usage(OUT).free
    print(f'Copying {len(archives) + len(loose)} files, {needed / 1e9:.1f} GB. This takes a few minutes.', flush=True)
    if free < needed * 1.05:
        fail(f'Only {free / 1e9:.1f} GB is free here.')

    for name, path in loose.items():
        copy(path, OUT / 'game' / name)
    for name, path in archives.items():
        copy_archive(path, OUT / 'game' / name)


# --- The engine ---

def add_engine(port, settings):
    kind = settings['type']
    shutil.copy(ENGINE / 'gemrb', OUT)
    for folder in ('override', 'unhardcoded'):
        for part in ('shared', kind):
            shutil.copytree(ENGINE / folder / part, OUT / folder / part)

    # The Flip has no Python of the right version, so ours goes along.
    subprocess.run([sys.executable, '-S', GAMES / 'python.py', kind], check=True,
                   env={'PYTHONHASHSEED': '0', 'PYTHONDONTWRITEBYTECODE': '1'})

    for name in ('defaults.ini', 'alsoft.conf'):
        shutil.copyfile(GAMES / port / name, OUT / name)
    config = (GAMES / port / 'GemRB.cfg').read_text()
    (OUT / 'GemRB.cfg').write_text(f'GameType={kind}\n{config}')

    launcher = (GAMES / 'launcher.sh').read_text()
    launcher = launcher.replace('@FOLDER@', settings['folder']).replace('@SETTINGS@', settings['settings'])
    path = OUT / f"{settings['name']}.sh"
    path.write_text(launcher)
    path.chmod(0o755)

    # Whoever gets a copy of the engine has to get these with it.
    for name in ('MODIFIED.txt', 'THIRD-PARTY.md'):
        shutil.copyfile(ENGINE / name, OUT / name)
    shutil.copytree(ENGINE / 'licenses', OUT / 'licenses')


def check_for_card():
    """The card has a file system that can't hold everything."""
    for path in OUT.rglob('*'):
        name = path.relative_to(OUT).as_posix()
        if re.search(r'[\\:*?"<>|\r\n]', name) or path.name.endswith((' ', '.')):
            fail(f"The card can't have a file with this name: {name}")
        if path.stat().st_size >= 2**32:
            fail(f'Too large for the card, which takes files of up to 4 GB: {name}')


port = sys.argv[1]
settings = json.loads((GAMES / port / 'port.json').read_text())

if GAME.is_dir():
    print('Checking the game', flush=True)
    files = list_files(find_game())
    names = list_archives(files)
    check_edition(port, files, names)
    archives = find_archives(names, files)
    check_mods(files)

    copy_game(files, archives)
    if port == 'planescape':
        runpy.run_path(str(GAMES / 'planescape/fix_variables.py'))['fix'](OUT / 'game')

add_engine(port, settings)
check_for_card()
