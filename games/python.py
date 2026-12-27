"""Run with the build image's Python, so bytecode and libpython match."""
import sys

# Take the pure Python dependency closure of the GUIScripts imports. bz2 and
# lzma are optional in shutil. CPython here has zlib and math built in.
import collections, configparser, datetime, encodings.ascii, encodings.latin_1, encodings.cp1252
import encodings.utf_16, encodings.utf_16_le, encodings.utf_16_be
import importlib, inspect, random, re, shutil, site, traceback, __future__

modules = list(sys.modules.values())

from pathlib import Path
import py_compile
import zipfile

lib = Path('/out/lib')
lib.mkdir()
shutil.copy('/usr/lib/aarch64-linux-gnu/libpython3.11.so.1.0', lib)
# English game text also needs iconv's loadable conversion tables.
gconv = Path('/usr/lib/aarch64-linux-gnu/gconv')
for module in ('ISO8859-1', 'UTF-16', 'CP1252'):
    shutil.copy(gconv / (module + '.so'), lib)
shutil.copy(gconv / 'gconv-modules', lib)
stdlib = Path('/usr/lib/python3.11')
sources = {}
for module in modules:
    path = Path(getattr(module, '__file__', '') or '')
    if path.suffix == '.py' and path.is_relative_to(stdlib):
        sources[path.relative_to(stdlib).as_posix()] = path

# GemRB opens Main.py directly, then imports the rest with game-specific
# scripts taking precedence. Mod scripts in game/python still come first.
gui = Path('/engine/GUIScripts')
Path('/out/GUIScripts').mkdir()
shutil.copy(gui / 'Main.py', '/out/GUIScripts')
for folder in (gui, gui / sys.argv[1]):
    for source in folder.glob('*.py'):
        if source.name not in ('Main.py', 'Autodetect.py'):
            sources[source.name] = source

with zipfile.ZipFile(lib / 'python311.zip', 'w') as archive:
    for name, path in sorted(sources.items()):
        py_compile.compile(str(path), '/tmp/module.pyc', name, doraise=True,
                           invalidation_mode=py_compile.PycInvalidationMode.UNCHECKED_HASH)
        archive.writestr(zipfile.ZipInfo(name + 'c'), Path('/tmp/module.pyc').read_bytes())
    print(len(sources), 'modules in python311.zip')
