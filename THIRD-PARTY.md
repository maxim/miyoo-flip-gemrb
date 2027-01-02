# Licenses and credits

This repo has changes to GemRB, and what it takes to build and package it. All of that is under the same license as GemRB: the [GNU General Public License](LICENSE), version 2 or, at your option, any later version. My own parts are copyright 2026 Max Chernyak. That includes `handover`, the small mod in `games/baldur`.

The parts below are by others. There are no playable games and no mods by others in this repo.

## In this repo

| What | By | License | What I changed |
|---|---|---|---|
| [GemRB](https://github.com/gemrb/gemrb), at the commit in `upstream.env`. The patches have the lines around the changes, and some of the spells, projectiles and tables here are made from GemRB's own. `./prepare` downloads the rest. | Contributors to the GemRB project | GPL-2.0-or-later, in [LICENSE](LICENSE) | Everything in `fixes`, `borrowed` and `flip`, since December 2026. After `./prepare`, `engine/CHANGED-FILES.txt` lists the changed files, with who changed them and when |
| The patches in `borrowed`, from [gemrb-pst-forever](https://github.com/b5635/gemrb-pst-forever/commit/aa249f83a) | b5635 | GPL-2.0-or-later | Adapted to this version. Each patch says how |
| `flipread.ttf` and `flipbold.ttf` in `flip/files/gemrb/unhardcoded/shared`: the font [Alegreya](https://github.com/huertatipografica/Alegreya) 2.009 | Copyright 2011 The Alegreya Project Authors. Designed by Juan Pablo del Peral, Huerta Tipográfica | SIL Open Font License 1.1, in `flipfont-OFL.txt` next to them. It reserves no font names | Two fixed weights, 500 and 600, made from the [variable font](https://github.com/google/fonts/tree/main/ofl/alegreya). The letters are unchanged. The files have names of their own |
| The first lines of `games/launcher.sh`, which set up PortMaster and find the game's folder. They follow the launcher of [PortMaster's GemRB port](https://github.com/PortsMaster/PortMaster-New/blob/c2c8666fccf6e0e77b201d4e7df3127bd0af1cab/ports/gemrb/GemRB.sh) | The port is by kloptops. PortMaster is copyright 2021 christianhaitian | MIT, in [licenses/PortMaster.txt](licenses/PortMaster.txt) | Shortened for spruceOS. The rest of the file is mine |

Many of the fixes for Torment name findings from [b5635's audit](https://github.com/b5635/gemrb-pst-forever/blob/f5cc3d52057ba15642b4a821cb110ff09d370371/dev/parity/findings_fix.md), which compares GemRB with the original game and the Enhanced Edition. That's research, and the code in `fixes` is mine. Only the patches in `borrowed` have code from b5635.

`tools/spell-data.py` is mine too. It makes the 38 spells and projectiles in the fixes for Torment, some of them from GemRB's own.

## From the games

- The pictures in `screenshots` show Baldur's Gate and Planescape: Torment running in this engine, to show what my changes do.
- `Tutorial.cpp` in `flip/files` has phrases of a few words from the games' tutorials. It looks for those to put buttons in place of the mouse.

That art and text belong to the games' owners. They aren't under the GPL, and I can't give you any rights to them. If you reuse the repo for something else, leave the pictures out.

As the games' store pages name them:

- Baldur's Gate, Planescape: Torment, Dungeons & Dragons, the Forgotten Realms, Planescape and Wizards of the Coast are trademarks of Wizards of the Coast LLC. © Hasbro, Inc.
- © Beamdog, who publish the games today.
- © 1998 BioWare Corp. BioWare and the BioWare Infinity Engine are its trademarks.
- Black Isle Studios is a trademark of Interplay Entertainment Corp.

None of them has anything to do with this project.

## Added by the build

These aren't in this repo. They come from GemRB's source or from Debian 12. Their licenses are in the `licenses` folder of `out`, and of what `./package` makes.

`./build` puts these into the program itself:

| What | By | License |
|---|---|---|
| [{fmt}](https://github.com/fmtlib/fmt) 12.1.0, which GemRB includes | Copyright 2012 - present, Victor Zverovich and {fmt} contributors | MIT, `fmt.txt` |
| Video and sound decoders, which GemRB includes | FFmpeg project, Fabrice Bellard, Michael Niedermayer, Mike Melanson, Peter Ross, Jens Granseuer and others, named in each file | GPL-2.0-or-later, as GemRB passes them on |
| `libstdc++` and `libgcc` of [GCC](https://gcc.gnu.org) 12.2.0 | Free Software Foundation and others | GPL-3.0-or-later, `GPL-3.txt`, with the GCC Runtime Library Exception in `gcc.txt`. The exception lets a program built with GCC, like this one, have its own license |

`./package` adds these in `lib`:

| What | By | License |
|---|---|---|
| `libpython3.11.so.1.0`, Debian's library of [Python](https://www.python.org) 3.11.2 with all its built-in modules | Copyright 2001-2023 Python Software Foundation, and others | PSF License and others, in `python-3.11.2.txt`, `python.txt` and `python-parts.txt` |
| `python311.zip`, the other modules of Python that GemRB uses, compiled, together with GemRB's own scripts | The same, and contributors to the GemRB project | The same, and GPL-2.0-or-later |
| The other `.so` files and `gconv-modules`, which convert text, from the [GNU C Library](https://www.gnu.org/software/libc/) 2.36 | Copyright 1997-2022 Free Software Foundation, Inc. | LGPL-2.1-or-later, in `glibc-conversions.txt` and `LGPL-2.1.txt`. `glibc.txt` covers the whole library |

None of these are changed. The versions are those of Debian's packages, and `licenses/debian-sources.txt` has the exact ones.

SDL, OpenAL, FreeType, libpng, libvorbis, zlib and expat aren't added. The game uses the copies that spruceOS and the Flip already have.

All of these licenses allow this combination. GPL version 2 or later goes with each of them, and the font only travels along.

## If you want to share it

Sharing this repo is easy, with your own changes or without. Keep the license and the credits, and say what you changed and when. Whoever gets it builds their own.

Sharing a finished build, so `out` or what `./package` makes, takes more:

1. Leave out the `game` and `user` folders. The games and the mods aren't yours to share.
2. Keep `licenses`, `MODIFIED.txt`, `THIRD-PARTY.md` and the font's `flipfont-OFL.txt` with it.
3. Give the source along with it. Put it next to the download, or on the same card if you hand one over. It's the `engine` folder as you compiled it, this repo without `screenshots`, and Debian's source packages.
4. Don't forbid anybody to change it, or to take it apart for that. The files in `lib` have to stay separate, so that people can replace them.

For Debian's source packages, look up the names and versions from `licenses/debian-sources.txt` on <https://snapshot.debian.org>, and take all files of each: the `.dsc`, the original and Debian's changes. Not every one of their licenses asks for that, but this way you're on the safe side. A list of names or a link to somebody else's site isn't enough.
