# Planescape: Torment

The settings for `./package planescape`, and a script that repairs a few quests. The rest of this page is about mods by others.

## Mods

The game runs without mods. They're worth it though, they fix hundreds of bugs in the original games and restore content that was cut. This is the set I tested with. Get the mods from their authors, none of them are in this repo.

- Install mods first, then run `./package`. It's easiest on Windows. Get them from their Releases pages, not GitHub's "Source code".
- Keep to one set of mods for a whole playthrough. Adding, removing or updating a mod can break saved games.
- Skip mods that change the Windows program, such as Widescreen or Ghostdog's interface. GemRB doesn't use that program.

Install in this order. The numbers are those of the parts that each installer offers.

| Mod | Version | Parts |
|---|---|---|
| [Ultimate Fixpack](https://github.com/Spellhold-Studios/PST-Ultimate-Fixpack) | 4.13 | 0, 1, 4 |
| [Unfinished Business Reloaded](https://github.com/Argent77/PST-UB-reloaded) | 2.5 | 0 |
| [Tweak Pack](https://github.com/Spellhold-Studios/PST-Tweak-Pack) | 4.12 | 7 (bigger stacks) |

Leave out the Banter Accelerator in the Tweak Pack, parts 0 to 4. Its script can run alongside GemRB's own banter, and then companions may talk too often.

Qwinn's Fixpack [adds an action](https://github.com/Spellhold-Studios/PST-Ultimate-Fixpack/blob/9e432e21ea883e1eed331427281e84eac460e8c2/pst-fix/tph/enginefixes.tph#L1980), `EscapeAreaRunning`, that makes people run away. It needs the engine from this repo, or another GemRB that knows this action. Otherwise they can stay where they are.

These mods get a few quest variables wrong. `./package` repairs that with `fix_variables.py` in the copy it makes, and leaves your game as it is.
