# Baldur's Gate and Planescape: Torment on the Miyoo Flip

Play the classic Baldur's Gate 1 and 2 and Planescape: Torment on the Miyoo Flip, a small handheld, with its buttons and on its small screen. You bring your own copy of the game. This repo has my changes to [GemRB](https://gemrb.org), an open-source engine for these games, and the scripts that build it and put it together with your game.

This is my personal project, not a part of GemRB. If something breaks, please open an issue here and don't bother GemRB's authors with it.

The story behind it is in my blog post, [Old cRPGs on a Cheap Plastic Handheld](https://max.engineer/miyoo-flip-crpgs).

## Screenshots

Straight from the engine, at the Flip's own 640×480.

| | |
|---|---|
| ![A talk with the scribe Dhall in Torment. A large panel has a painting of him, his words in white, the narration in grey-blue, and the reply that A says](screenshots/planescape-conversation.png) | ![The same talk in GemRB without my changes, in the original's small text](screenshots/planescape-conversation-original.png) |
| Conversations are in large type. Up and down pick a reply, and A says it. Speech and narration have different colors | The same talk in GemRB without my changes, at the same size |
| ![Candlekeep in Baldur's Gate. Phlydia is marked, and the bottom of the screen says: A, Talk: Phlydia. She and the tutors have their names over their heads](screenshots/baldur-target.png) | ![A fight at a forest cottage in Baldur's Gate, paused. A large red circle shows how far a fireball will reach, with three hobgoblins, two skeletons and one friend in it. The friend is marked in red](screenshots/baldur-aim.png) |
| A does what the screen says, to whoever is marked. Tap L1 for the next one, or hold it to see all the names | Aiming a spell shows how far it reaches, and marks friends who'd be hit in red. L1 goes through the targets, A casts, and B cancels |
| ![The spells of a mage in Baldur's Gate, as rows of large pictures by level, with the description of Fireball below](screenshots/baldur-spells.png) | ![A fight in the Hive in Torment. A thug is marked, damage floats over the fighters, and the portrait of Morte is red because he's badly hurt](screenshots/planescape-fight.png) |
| R1 opens the actions: weapons, spells, items and skills. A uses one, X explains it, and Y makes it a favorite | In a fight, A attacks whoever is marked, and Y pauses. The portraits show who's hurt |
| ![A talk with Lestor at the carnival in Baldur's Gate, with two replies to pick from](screenshots/baldur-conversation.png) | ![The description of an item in Torment, filling the whole screen in large type](screenshots/planescape-explain.png) |
| The same conversation panel in Baldur's Gate. It only gets as tall as the text needs | X explains items and spells in large type, and any small text too |

The art and text of the games in these pictures belong to the games' owners, and this repo's license doesn't cover them. They're only here to show what the changes do.

## What it adds

- You walk with the stick, and A does what the screen says: talk, attack, open, take, go in. Nothing needs a mouse. The right stick still moves a pointer for the odd thing nothing else reaches.
- Conversations, loot, actions and spells have panels of their own in large type, and X shows any other small text in large type.
- The world gets the whole screen. The original's stone frame is gone while you play.
- You can use the game's main windows with buttons: inventory, shops, spellbooks, journal, maps, level-ups, and character creation.
- When you turn the Flip off, even in the middle of a fight or a conversation, the next start tries to go on from there, paused. That doesn't always work, so save as usual too, especially before an update.
- There are lots of fixes for GemRB itself, most of them for Torment. Anybody can use those, on any device: see [Only the fixes](#only-the-fixes).

## What you need

- A Miyoo Flip (not the Mini Flip) with [spruceOS](https://github.com/spruceUI/spruceOS/releases) 4.7. I only tried 4.7.0.
- The classic game, in English. The Enhanced Editions don't work. GOG only sells those now, but each of the three includes the classic game.
    - *Baldur's Gate 2 Complete*, with Throne of Bhaal. Tested with GOG's 2.0.0.12.
    - *Baldur's Gate: The Original Saga* as well, if you want both in one. They're joined with a mod, BGT. The first game doesn't work by itself here. Tested with GOG's 2.0.0.20.
    - *Planescape: Torment*, from 1999. Tested with GOG's 1.01.
- Mods, if you want them. The pages for [Baldur's Gate](games/baldur/README.md) and [Torment](games/planescape/README.md) say which ones work, and which of them need something from this repo.
- A Mac or Linux computer with [Docker](https://docs.docker.com/get-docker/), Git and Bash.
- Disk space: 1.5 GB to build, and then 4 GB for Baldur's Gate 2, 7 GB for both Baldur's Gates, or 2.5 GB for Torment. The same again on the card. Larger mods need more, and so do copies of your saves.

## Steps

If you use an AI agent, point it at this repo and tell it where your game is. [AGENTS.md](AGENTS.md) walks it through all of this.

### 1. Get the game's files

On Windows, install the game and any mods, and copy the folder with `chitin.key` in it.

On a Mac or Linux, [innoextract](https://constexpr.org/innoextract/) unpacks GOG's installers without Windows:

```sh
innoextract -d torment setup_planescape_torment*.exe
```

### 2. Build the engine

```sh
./build
```

It downloads GemRB and about 250 MB of tools, and compiles. The result is in `out`.

### 3. Put the game with it

```sh
./package planescape torment
./package baldur "Baldur's Gate 2"
```

The last word is your folder from the first step. It's only read. The result is in `card`, and has everything for the Flip's card. It stops if it's the wrong edition, or if one of the game's archives is missing. It doesn't check every file or the language, so use a complete English installation.

### 4. Copy it to the card

Turn the Flip off, and put its card into the computer. If `Roms/ports` on the card already has a folder called `baldur` or `planescape`, the game is there already, with your saves in it. Then go to [Saves, updates and going back](#saves-updates-and-going-back) instead.

A game is a folder and the file that starts it. Copy both, with the line for your game:

```sh
rsync -rt --ignore-existing card/Roms/ports/planescape "card/Roms/ports/Planescape Torment.sh" /Volumes/YOUR_CARD/Roms/ports/
rsync -rt --ignore-existing card/Roms/ports/baldur "card/Roms/ports/Baldur's Gate.sh" /Volumes/YOUR_CARD/Roms/ports/
```

In the Finder, drag those two from `card/Roms/ports` into `Roms/ports` on the card. Don't drag the whole `Roms` or `ports` folder. If the Finder asks whether to replace anything, choose Stop. Replacing a folder deletes everything that was in it.

Eject the card, put it back, and start the game from **Ports**.

## Controls

The game teaches these as you go. Hold Select to see all of them.

### Walking and fighting

| Button | Tap | Hold |
|---|---|---|
| Left stick, D-pad | Walk. Keep walking into a door to open it and go through | |
| Right stick | Move the pointer | |
| A | What the screen says | |
| B | Stop, or cancel | |
| X | Inventory | |
| Y | Pause | Make time go faster. In Torment: run |
| L1 | Next target | Show the names of everything nearby |
| R1 | Actions: weapons, spells, items, skills | Slow pointer |
| L2, R2 | Previous, next character | Everyone |
| L3, R3 | Zoom out, in | |
| Select | Quick panels: inventory, character, spells, journal, map, messages, rest, party AI, formation | All buttons |
| Start | Save, load, options, quit | |

Select with another button: L1 opens the map, R2 saves, L2 loads.

While the game is paused, the D-pad gives orders: up and down pick a character, left and right a target. The left stick looks around.

When you aim a spell, L1, left and right go through the targets, the sticks aim anywhere, A casts and B cancels. You see how far it reaches, and friends who'd be hit are marked in red.

### Windows

| Button | Does |
|---|---|
| D-pad, left stick | Move the highlight, scroll |
| A | Press, pick up, put down |
| B | Back |
| X | Explain, in large type. Hold: split a stack |
| Y | The obvious thing: equip, use, buy, sell |
| L1, R1 | Previous, next window |
| L2, R2 | Previous, next character |
| Start | Done |

Where you spend points, A adds one and Y takes one back.

To quit, press Start and pick Quit. PortMaster's Select + Start does nothing here.

## Saves, updates and going back

Everything is in `Roms/ports/baldur` or `Roms/ports/planescape` on the card, and next to it is the file that starts it. Nothing else on the card changes. Each game has its own copy of the engine.

- Your saves are in the `user` folder there. Copy it to your computer now and then, and before every update.
- To change mods, you have to start a new game. Move the old folder off the card first, with its saves.
- To remove it, delete the game's folder and its `.sh` file.

The game's settings are in `GemRB.cfg`, which every update replaces. To keep a change, put a copy into `user` and change that one.

### Update the engine

```sh
git pull
./build
./package planescape
```

Without a game's folder, `package` puts only the engine into `update`. The game and your saves aren't in there, so this leaves them as they are:

```sh
rsync -rt update/planescape-engine/ /Volumes/YOUR_CARD/Roms/ports/planescape/
rsync -t "update/Planescape Torment.sh" /Volumes/YOUR_CARD/Roms/ports/
```

For Baldur's Gate it's `./package baldur`, `baldur-engine`, `baldur` and `Baldur's Gate.sh`.

In the Finder, open `planescape-engine`, select everything in it, and drag that into the game's folder on the card. Here you can replace what it asks about, since that's only the old engine. Then drag the `.sh` file into `Roms/ports`.

## If something goes wrong

- If it returns to the menu at once, or looks odd, `log.txt` in the game's folder says why.
- If `./build` says "exec format error", see below.
- If `./build` stops while compiling, Docker may be short of memory. Try `JOBS=2 ./build`.
- For anything else, delete `out-work`. The next build then starts over.

### Other computers

The Flip has an ARM processor, and so do Macs since 2020. On an Intel or AMD computer Docker has to imitate one. Docker Desktop does that by itself. On Linux, set it up once with `docker run --privileged --rm tonistiigi/binfmt --install arm64`. It's much slower, and I haven't tried it.

## Only the fixes

`fixes` has one patch for each bug, made for GemRB as it is, without anything for the Flip. `borrowed` has fixes that others made. To add them all to a fresh copy of GemRB in the `engine` folder:

```sh
./prepare fixes
```

Or put a single one on your own copy of GemRB:

```sh
git am /path/to/fixes/NAME.patch
```

`fixes/series` has the order, and says which ones need another one first. `upstream.env` has the version of GemRB that they were made for.

## What's in this repo

Both games run on one engine, so everything inside GemRB is together, and what belongs to one game has a folder of its own:

| | |
|---|---|
| `fixes`, `borrowed` | The engine: fixes that any player of GemRB could use. Those with PST in the name are only for Torment |
| `flip` | The engine: everything for the Flip. New files, and a patch for each of GemRB's files that changes |
| `games/baldur`, `games/planescape` | Outside the engine: the settings for each game, which mods work with it, and my small fixes for those |
| `games` | What both games share: the launcher, and a script that packs Python |
| `tools` | The script that makes the spell files in some of the fixes for Torment |
| `prepare`, `build`, `package` | The steps above |

There are no games here, no mods by others, and no builds. From the games there are only the pictures above, in `screenshots`, and a few phrases from their tutorials, which the engine looks for to put buttons in place of the mouse.

## License

[GPL 2](LICENSE) or later, as GemRB. [THIRD-PARTY.md](THIRD-PARTY.md) has the credits. You can share this repo or your changes to it as they are. Sharing a finished build takes more, and it says what.

Thanks to the [authors of GemRB](https://github.com/gemrb/gemrb/graphs/contributors), who have worked on it since 2003. Baldur's Gate and Planescape: Torment belong to their owners, who have nothing to do with this.
