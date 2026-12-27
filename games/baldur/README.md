# Baldur's Gate

The settings for `./package baldur`, and a small mod of mine. The rest of this page is about mods by others.

## Mods

The game runs without mods. They're worth it though, they fix hundreds of bugs in the original games and restore content that was cut. This is the set I tested with. Get the mods from their authors, none of them are in this repo.

- Install mods first, then run `./package`. It's easiest on Windows. Get the `.exe` or `.zip` from the mod's Releases page, not GitHub's "Source code", which often comes without an installer.
- Keep to one set of mods for a whole playthrough. Adding, removing or updating a mod can break saved games.
- Skip mods that change the Windows program, such as TobEx or Widescreen. GemRB doesn't use that program. Sword Coast Stratagems needs TobEx on the classic game, so it's out too.

### Baldur's Gate 2 alone

Of the list below, install BG2 Fixpack, Ascension, BG2 Unfinished Business and Banter Pack, in this order and with the same parts. I only tested the list as a whole, not these four alone. Nothing from this repo is needed.

### Baldur's Gate 1 and 2 as one game

BGT copies Baldur's Gate 1 with Tales of the Sword Coast into Baldur's Gate 2 with Throne of Bhaal. You start in Candlekeep and play on to the end of the second game. Install in this order. The numbers are those of the parts that each installer offers.

| Mod | Version | Parts |
|---|---|---|
| [BG2 Fixpack](https://github.com/Gibberlings3/BG2-Fixpack) | 15 | 0, 3, 1000, 100, 101, 110 |
| [Baldur's Gate Trilogy (BGT)](https://github.com/Spellhold-Studios/BGT-WeiDU) | 1.23.1 | 0 |
| [Ascension](https://github.com/Gibberlings3/Ascension) | 2.1.0 | 10, 20, 30, 60 (its story, without the harder fights) |
| [BG1 Unfinished Business](https://github.com/Pocket-Plane-Group/bg1ub) | 17.1 | 0 to 34, without 2, 25 and 26 |
| [BG1 NPC Project](https://github.com/Gibberlings3/BG1NPC) | 32 | 0, 10 |
| [BG2 Unfinished Business](https://github.com/Pocket-Plane-Group/UnfinishedBusiness) | 28 | 0 to 10, 12, 17, 18, 20, 21, 24, 25 |
| [Banter Pack](https://github.com/Pocket-Plane-Group/Banter_Pack) | 18 | 0, 2 |
| [Lure of the Sirine's Call](https://github.com/Pocket-Plane-Group/Lure_Of_Sirines_Call) | 16.5.2 | 0 |
| [BG1 Mini Quests and Encounters](https://github.com/Gibberlings3/BG_Quests_And_Encounters) | 31 | 0 to 16 |
| [Tower of Deception](https://github.com/Black-Wyrm-Lair/TowerOfDeception) | 4.1.0 | 0, 2 |
| [Quest Pack](https://github.com/Pocket-Plane-Group/QuestPack/tree/b7f40c54ece9ac0b7e981869d364773bcb39b4ed), this revision. It has no installer: [see below](#mods-without-an-installer) | 3.5 | 5 to 9, 12 (only the dialogue), 13, 14, 16 to 19 |
| [Alternatives](https://github.com/Gibberlings3/Alternatives) | 15 | 0 |
| [Reunion](https://github.com/Pocket-Plane-Group/Reunion) | 7 | 0 |
| [Tweaks Anthology](https://github.com/Gibberlings3/Tweaks-Anthology) | 18 | 3040, 3083, 3093, 3103, 3113 (bigger bags and stacks) |
| [`handover`](handover), from this repo | 2 | 0 |
| [Generalized Biffing](https://github.com/Spellhold-Studios/Generalized-Biffing) | 2.9 | 1 (packs loose files, for a quicker start) |

Only the first two and `handover` are needed to join the games. The six from Lure of the Sirine's Call to Reunion add quests, so they're a matter of taste.

### Mods without an installer

Quest Pack and `handover` come without one. Both use [WeiDU](https://github.com/WeiDUorg/weidu/releases/latest), which looks at its own name to see what to install:

1. Copy the mod's folder into your game's folder, next to `chitin.key`. For Quest Pack that's `d0questpack`, from the zip that GitHub makes of [this revision](https://github.com/Pocket-Plane-Group/QuestPack/archive/b7f40c54ece9ac0b7e981869d364773bcb39b4ed.zip).
2. Get `weidu.exe` from WeiDU's download for Windows. Copy it next to `chitin.key` too, and call it `setup-d0questpack.exe` or `setup-handover.exe`.
3. Run it, and pick the parts.

Add `handover` after all the others, and before Generalized Biffing. Without it, GemRB can get stuck in the scenes between the two games, and show the wrong names for races.

