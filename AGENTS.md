# For agents

You're probably here because somebody wants to play the classic Baldur's Gate or Planescape: Torment on their Miyoo Flip. This repo has no game and no ready-made build. It has patches for GemRB, an open-source engine, and three scripts: `prepare` downloads GemRB and patches it, `build` compiles it in Docker, and `package` puts it together with the player's own game files. The result is a folder to copy to the card. README.md has the explanations and the controls.

## Rules

- **Never download the games, or mods from anywhere but their authors' pages.** Those are linked in the README of each game, [Baldur's Gate](games/baldur/README.md) and [Torment](games/planescape/README.md). If the player doesn't have the classic game, tell them which one they need, and stop.
- **Never share or upload** `card`, or any copy with a `game` folder: it's copyrighted. For sharing the engine alone, follow the end of [THIRD-PARTY.md](THIRD-PARTY.md).
- **Never format, erase, partition or repair a card.** Ask the player before the first thing you write, move or delete on it, and name the volume and folder.
- **Never change the player's game folder.** `package` only reads it.
- **Never delete or overwrite `user`** in a game's folder on the card. Those are the saves.
- **Never replace, sync or delete a whole folder on the card.** Only add to it, with the commands below. They work on one game at a time.

## 1. Check what's there

```sh
docker info
df -h .
```

- `docker info` ends without an error. Its `Total Memory` should be about 8 GB. With less, build with `JOBS=2 ./build`.
- Free space: 1.5 GB for the build, plus 4 GB for Baldur's Gate 2, 7 GB for both Baldur's Gates, or 2.5 GB for Torment. Larger mods need more. The card needs as much as the game, and the computer needs room for a backup of what's on the card.
- `uname -m` says `arm64` or `aarch64`. On an Intel or AMD computer it's slow and untested: see "Other computers" in README.md.

Ask the player for the folder of their game. It has to be:

- **The classic edition, complete and in English.** `package` checks the edition and the archives, but not every file or the language. `chitin.key` and `dialog.tlk` are right in the folder. In an Enhanced Edition `dialog.tlk` is in `lang/en_us` instead, and it won't work.
- **Baldur's Gate 2 with Throne of Bhaal**, with or without mods. Baldur's Gate 1 only works joined to it by the mod BGT.
- **Or Planescape: Torment**, with or without mods.

If they only have GOG's installer, and no Windows, unpack it with `innoextract -d FOLDER setup_*.exe`. Keep the installer's `.bin` files next to it.

Mods have to go in before step 3. Ask whether the player wants any, and read the README of that game first, in `games/baldur` or `games/planescape`. With BGT they need the small mod `handover` from this repo too.

## 2. Build

```sh
./build
```

It downloads about 250 MB the first time, and compiles for a few minutes. Give it no time limit. **Success:** the last line is `Built …/out/gemrb`, and the exit status is 0.

## 3. Package

```sh
./package baldur "/path/to/Baldur's Gate 2"
./package planescape "/path/to/Planescape Torment"
```

Run the one you need. **Success:** the last line starts with `Done:`, and these exist:

```sh
ls card/Roms/ports/*.sh card/Roms/ports/*/gemrb card/Roms/ports/*/game/chitin.key
```

It never overwrites an earlier result. Look for a `user` folder in the old one before you delete it: those would be saves.

## 4. Copy to the card

The Flip has to be off, and its card in the computer. These commands are for macOS. On Linux the card is mounted somewhere else, often under `/media` or `/run/media`, and is ejected differently.

**Find the card.** It's the volume with a `spruce` folder. If there isn't exactly one, ask.

```sh
ls -d /Volumes/*/spruce
card=/Volumes/NAME
cat "$card/spruce/spruce"
ls "$card/Persistent/portmaster/PortMaster/control.txt"
ls "$card/Roms/ports"
df -h "$card"
```

- `cat` prints `4.7` and something. With another version, tell the player it's untested and let them decide.
- `control.txt` exists. If not, spruceOS hasn't finished setting itself up: the player has to start the Flip once with this card.
- There's enough space.

**Name the game.** All commands from here on are for this one, and leave the other one alone:

```sh
name=baldur launcher="Baldur's Gate.sh"
name=planescape launcher="Planescape Torment.sh"
```

Run only one of these lines. If every command runs in a new shell, set `card`, `name`, `launcher` and `backup` again each time.

**Back up what's there**, if `$card/Roms/ports/$name` exists:

```sh
backup=$HOME/flip-backup-$(date +%Y-%m-%d-%H%M%S)
mkdir "$backup"
rsync -rt "$card/Roms/ports/$name" "$backup/"
diff -r "$card/Roms/ports/$name" "$backup/$name"
```

`diff` prints nothing if the backup is good. Don't go on without a good one. Then find out which of these it is:

- **Only a newer engine, with the same game and mods:** go to [step 6](#6-update-the-engine-only).
- **The same game with other mods, or another port of the game in that folder:** the old saves won't work reliably. Tell the player. If they agree, move the old folder aside with `mv -n "$card/Roms/ports/$name" "$card/Roms/ports/$name-old"`.

**Ask the player, then copy.** The first line stops you if the game is still there:

```sh
[ ! -e "$card/Roms/ports/$name" ] &&
  rsync -rt "card/Roms/ports/$name" "card/Roms/ports/$launcher" "$card/Roms/ports/"
diff -r "card/Roms/ports/$name" "$card/Roms/ports/$name"
cmp "card/Roms/ports/$launcher" "$card/Roms/ports/$launcher"
```

**Success:** `diff` and `cmp` print nothing. If the copy was interrupted, there's half a game on the card, without saves. Run only the `rsync` line again, and compare again. Then eject the card, and wait for the answer before anybody takes it out:

```sh
diskutil eject "$card"
```

## 5. Try it

The player puts the card back, and starts the game from **Ports**. It should reach the main menu within a few seconds. Holding Select shows what the buttons do.

If it goes back to the menu instead, put the card into the computer and read `log.txt` in the game's folder on the card.

## 6. Update the engine only

After a `git pull`, build again. If you come from [Change something](#change-something), don't: you've built already, and this would start `engine` over.

```sh
./build
```

Then, with `name` and `launcher` from step 4:

```sh
./package $name
```

Without a game folder, `package` puts only the engine and settings into `update/$name-engine`. **Success:** `update/$name-engine/gemrb` exists, and there's no `game` and no `user` next to it.

Find the card as in step 4. The update replaces `GemRB.cfg`. If the player changed that file, ask, and copy it into `user` on the card, where updates leave it alone. Then back up the game as in step 4. The backup isn't optional here, because it has the saves. Ask, and copy. The first line stops you if there's no game to update:

```sh
[ -d "$card/Roms/ports/$name/game" ] &&
  rsync -rt "update/$name-engine/" "$card/Roms/ports/$name/" &&
  rsync -t "update/$launcher" "$card/Roms/ports/"
diff -r "update/$name-engine" "$card/Roms/ports/$name"
cmp "update/$launcher" "$card/Roms/ports/$launcher"
diff -r "$backup/$name/user" "$card/Roms/ports/$name/user"
```

**Success:** the first `diff` only prints `Only in $card…` lines, for the game, the saves and the log. `cmp` and the second `diff` print nothing, so the saves are the same as before. Eject the card.

## Change something

`./prepare`, and `./build` without `SOURCE`, start `engine` over every time. Any edits there are gone then, so save them as a patch before you run either. If there's a `my-change-….patch` from before, go to [Put your edits back](#put-your-edits-back) first. Otherwise start like this:

```sh
./prepare
git -C engine add -A
```

The second line is there so that the patch has only your edits. Now edit files in `engine`, and compile that folder as it is:

```sh
SOURCE=engine ./build
```

Save your edits each time you've changed something. The first line is for new files, and its `--ignore-removal` is there so that deleted ones aren't forgotten:

```sh
git -C engine add -N --ignore-removal .
git -C engine diff --binary > my-change-$(date +%Y-%m-%d-%H%M%S).patch
```

Each save is a new file with all of your edits, so it can't replace an older one. Look into it to be sure. Then go on with `./package` in step 6, and leave out its `./build`.

Settings are easier: they're in `games/baldur` and `games/planescape`, and only need `./package`.

### Put your edits back

To go on another time, or on a new version after a `git pull`, use your newest patch:

```sh
./prepare
git -C engine add -A
git -C engine apply ../my-change-DATE.patch
SOURCE=engine ./build
```

If `apply` prints an error, it has changed nothing. Your edits are still in the patch, so put them in by hand.

### The spells for Torment

Some of the fixes for Torment add small spells and projectiles, which are binary files. `tools/spell-data.py` makes all 38 of them. To change one, change it there, not in the patch. It needs GemRB as it was before the patches, and Python 3 but no game:

```sh
./prepare
source upstream.env
mkdir unchanged
git -C engine archive "$commit" gemrb/unhardcoded | tar -xC unchanged
python3 tools/spell-data.py unchanged spells
diff -r spells engine/gemrb/unhardcoded/pst | grep -v '^Only in engine'
```

The last line compares them with those in the patches, and prints nothing if they're the same. To try a change, copy the files from `spells` to `engine/gemrb/unhardcoded/pst`, and go on as above.

## Use only the fixes

`fixes` has bug fixes for any GemRB, on any device, and nothing for the Flip.

```sh
./prepare fixes
```

That leaves GemRB with all of the fixes, and no more, in `engine`. For somebody's own copy of GemRB, take single ones. Run this in that copy:

```sh
git am /path/to/this/repo/fixes/NAME.patch
```

Look the name up in `fixes/series` first. If its line says `after=OTHER.patch`, once or more, put those on before it, and look them up in the same way. They were made for the commit in `upstream.env`. With another version `git am` may stop: `git am --abort` puts everything back.

The parts for the Flip, in `flip`, are one patch per file and only work together. You can't pick single features from there without editing.

## When a step fails

| What you see | What to do |
|---|---|
| `Docker isn't running` | Start Docker, and wait until `docker info` works |
| `exec format error` | The computer isn't ARM: "Other computers" in README.md |
| `Killed`, or the compiler stops without an error in the code | Not enough memory: `JOBS=2 ./build` |
| Another error while compiling | Read `out-work/build.log`. Delete `out-work` and try once more |
| `git fetch` or `apt-get` fails | The network. Run it again |
| `package` says what's missing | Believe it, and tell the player. Don't look for the files on the internet |
| `WARNING: BGT is installed, but not the small mod 'handover'` | Add it as [games/baldur/README.md](games/baldur/README.md) says, delete the new folder in `card`, and package again |
| `rsync` says there's no space | The card is full. Ask the player what may go |

Don't work around a failed check by editing the scripts. Tell the player what failed, with the exact message.
