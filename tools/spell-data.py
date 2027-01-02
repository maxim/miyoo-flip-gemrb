# SPDX-FileCopyrightText: 2026 Max Chernyak <hello@max.engineer>
#
# SPDX-License-Identifier: GPL-2.0-or-later

"""Make the helper spells and projectiles for Planescape: Torment.

    python3 spell-data.py GEMRB OUT

GEMRB is an unchanged copy of GemRB's source, which is only read. OUT is the
folder for the 38 files. No game is needed.

The original game does parts of these spells in its program. GemRB does them
with small SPL and PRO files in gemrb/unhardcoded/pst. Some of those are built
here from nothing, and some are GemRB's own with a few bytes changed. The names
in them, such as S019ACID, are of files in the player's own game.

Durations are in seconds, and delayed hits in ticks, 15 to a second.
"""
from pathlib import Path
from struct import pack_into
import sys

if len(sys.argv) != 3:
    sys.exit('Usage: python3 spell-data.py GEMRB OUT')
shared = Path(sys.argv[1], 'gemrb/unhardcoded/shared')
pst = Path(sys.argv[1], 'gemrb/unhardcoded/pst')
out = Path(sys.argv[2])
if not (pst / 'acidblob.pro').exists():
    sys.exit(f"{sys.argv[1]} isn't GemRB's source")
if (pst / 'teardrop.pro').exists():
    sys.exit(f'{sys.argv[1]} has these files already. Use an unchanged GemRB.')
out.mkdir(parents=True, exist_ok=True)

MAGIC, ACID, ELECTRICITY = 0x400000, 0x10000, 0x40000
SPELL_SAVE = 1


def effect(opcode, amount=0, kind=0, *, power=0, dice=(0, 0), save=0,
           delay=0, duration=0, resource=b'', resist=1, target=2):
    data = bytearray(48)
    timing = 4 if delay else 0 if duration else 1
    pack_into('<HBBIIBBIBB8sIII', data, 0, opcode, target, power, amount, kind,
              timing, resist, delay or duration, 100, 0, resource, *dice, save)
    return data


def spell(name, headers, projectile=1, reach=0, *, hostile=True):
    data = bytearray(114 + 40 * len(headers))
    data[:8] = b'SPL V1  '
    pack_into('<II', data, 8, 0xffffffff, 0xffffffff)
    pack_into('<I', data, 24, 0x400 if hostile else 0)
    pack_into('<IHI', data, 100, 114, len(headers), len(data))
    index = 0
    for i, (level, effects) in enumerate(headers):
        offset = 114 + i * 40
        pack_into('<HH', data, offset, 2, 2)
        pack_into('<BBHH', data, offset + 12, 1, 1, reach, level)
        pack_into('<HH', data, offset + 30, len(effects), index)
        pack_into('<H', data, offset + 38, projectile)
        data.extend(b''.join(effects))
        index += len(effects)
    (out / (name + '.spl')).write_bytes(data)


# Adder's Kiss: a first hit plus another every five seconds per three levels.
adder = []
for level in [1, *range(3, 31, 3)]:
    hits = [effect(12, kind=ACID, power=2, dice=(2, 4), delay=i * 75)
            for i in range(1 + level // 3)]
    adder.append((level, [effect(187, power=2, resource=b'S019ACID'), *hits]))
spell('adder', adder, projectile=220, reach=150)

bolt = bytearray((pst / 'acidblob.pro').read_bytes())
pack_into('<8s8s', bolt, 16, b'ADDER03', b'ADDER05')
pack_into('<8s', bolt, 260, b'S019HEAD')
(out / 'adder.pro').write_bytes(bolt)

# Ball Lightning: the casting effect picks the count and fires that many
# copies, using the count as the header selector for the per-ball damage.
balls = []
for count, dice in enumerate([(4, 12), (5, 4), (2, 6), (2, 4)], start=1):
    hit = effect(12, kind=ELECTRICITY, power=3, dice=dice, save=SPELL_SAVE)
    balls.append((count, [effect(187, power=3, resource=b'S031DELC'), hit]))
spell('ball', balls, projectile=225, reach=120)


def single(name, payload):
    # An invisible travelling projectile, with one spell applied on impact.
    data = bytearray((shared / 'invtrav.pro').read_bytes())
    pack_into('<8s', data, 76, payload)
    (out / (name + '.pro')).write_bytes(data)


single('fury', b'FURY')
spell('fury', [(18, [
    effect(187, resource=b'S077CRVS'),
    effect(174, resource=b'ABYSS02'),
    effect(187, resource=b'S077BARM', delay=8),
    effect(174, resource=b'ABYSS04', delay=8),
    effect(213, power=9, delay=16),
])])

single('pwblind', b'PWB')
spell('pwb', [(16, [
    effect(174, resource=b'PWBLI05', resist=0),
    effect(187, resource=b'S085PWBD', resist=0),
    effect(214, power=8, resist=0),
])])

# Power Word, Kill follows one actor. Keep the blade, sound and PWK payload
# but remove the area extension that lost moving targets.
blade = bytearray((pst / 'pwkill.pro').read_bytes()[:512])
pack_into('<H', blade, 8, 2)
(out / 'pwkill.pro').write_bytes(blade)

# A replacement for the missing BSPHERE projectile. The original four
# effects still supply the trap and its save. Only damage needs a helper.
sphere = bytearray((pst / 'confus.pro').read_bytes())
pack_into('<8s8s', sphere, 16, b'BLACK03', b'BLACK05')
pack_into('<8s', sphere, 76, b'BSPHERE')
pack_into('<IHH', sphere, 512, 0, 120, 120)
pack_into('<I', sphere, 576, 0)
(out / 'bsphere.pro').write_bytes(sphere)
spell('bsphere', [(level, [effect(12, level, MAGIC, power=4, dice=(1, 4), delay=15)])
                  for level in range(1, 31)])

# LIGHTNIN already adds one d8 per caster level. Give it the spell save.
bolt = bytearray((pst / 'callih.pro').read_bytes())
pack_into('<HH', bolt, 516, 120, 120)
(out / 'callih.pro').write_bytes(bolt)
lightning = bytearray((pst / 'lightnin.spl').read_bytes())
pack_into('<I', lightning, 114 + 40 + 36, SPELL_SAVE)
(out / 'lightnin.spl').write_bytes(lightning)

# The dragon movie belongs to the explosion, not each creature hit by it.
host = bytearray((pst / 'chost.pro').read_bytes())
pack_into('<I', host, 44, 8 | 2048)  # no travel; play CHOST once
pack_into('<8s', host, 76, b'')
(out / 'chost.pro').write_bytes(host)

# Use the original three-second protections at each pulse, not an aura
# that travels with the recipient for the entire life of the globe.
globe = bytearray((pst / 'goinvul.pro').read_bytes())
# Speed zero keeps tracking the caster. A nonzero speed lets NO_TRAVEL
# clear the target and pin the pulses to the launch point.
pack_into('<H', globe, 10, 1)
pack_into('<I', globe, 44, 8 | 2048)
pack_into('<8s', globe, 76, b'')
pack_into('<HH', globe, 516, 120, 120)
pack_into('<H', globe, 528, 29)  # refresh after 2 s, before the 3 s wards lapse
pack_into('<B', globe, 535, 255)
pack_into('<H', globe, 538, 79)  # INVTRAV
(out / 'goinvul.pro').write_bytes(globe)

# Tint the screen once on the parent projectile's impact. Putting a
# map-wide tint in each hostile payload marks every bystander attacked.
wind = bytearray((pst / 'hopand.pro').read_bytes())
pack_into('<I', wind, 44, 2048)  # PEF_DEFSPELL
(out / 'hopand.pro').write_bytes(wind)
tint = effect(195, 11812928, 5, duration=10, dice=(16, 0), resist=0)
spell('hopand', [(1, [tint])], hostile=False)

# Howl's secondary projectile calls HOWL for each enemy. For non-damage
# effects the two dice fields are maximum and minimum hit dice respectively.
howl = []
for level in range(1, 31):
    stun = effect(45, power=6, dice=(2, 0), save=SPELL_SAVE, duration=150)
    confuse = effect(128, power=6, dice=(max(1, level - 1), 3), save=SPELL_SAVE, duration=150)
    howl.append((level, [stun, confuse]))
spell('howl', howl)

# Stygian Ice Storm already supplies the hold and falling ice. The
# missing link was the helper that checks for confusion on impact.
storm = bytearray((pst / 'istorm.pro').read_bytes())
pack_into('<8s', storm, 76, b'ISTORM')
(out / 'istorm.pro').write_bytes(storm)

# DBOLT has no matching composite animation table in the classic game.
spell('dbolt', [(1, [effect(187, resource=b'S083BOLT')])])

# One creature, not a one-pixel explosion (which rounds down to zero).
# Like VTOUCH, invert the empty IDS test so Payload uses the attack roll.
def missile(name, payload, flags=0):
    data = bytearray((pst / (name + '.pro')).read_bytes()[:512])
    pack_into('<H', data, 8, 2)
    pack_into('<I', data, 44, flags | 0x3000000)
    pack_into('<8s', data, 76, payload)
    (out / (name + '.pro')).write_bytes(data)


missile('chromorb', b'ORB')
missile('ignusorb', b'ORB', 0x220)  # curved, tinted
missile('iknife', b'', 16)  # the game's own header already carries 2d4 cold

# Swarm Curse: use the game's miscast and animation effects once,
# adding the three bites five seconds apart over its 15-second life.
swarm = bytearray((pst / 'iswarm.pro').read_bytes())
pack_into('<H', swarm, 532, 0)  # don't request the absent ISWARM2 fragment
pack_into('<H', swarm, 538, 79)
(out / 'iswarm.pro').write_bytes(swarm)
spell('iswarm', [(level, [
    effect(12, level // 3, MAGIC, power=2, dice=(1, 4), save=SPELL_SAVE,
           resource=b'NEG', delay=tick) for tick in (0, 75, 150)
]) for level in range(1, 31)])

# Elysium's Fires: both the meteors and their blasts select enemies.
bomb = bytearray((pst / 'ebomb.pro').read_bytes())
pack_into('<I', bomb, 512, 0x401 | 64)
(out / 'ebomb.pro').write_bytes(bomb)
fires = bytearray((pst / 'elyfire.pro').read_bytes())
pack_into('<H', fires, 0x200, 0x8048)
(out / 'elyfire.pro').write_bytes(fires)

# Morte's Skull Mob (classic description 50968): one target, no save
# or magic resistance, one piercing bite per level. SKMOB2 is the skull.
skulls = bytearray((pst / 'skmob2.pro').read_bytes())
pack_into('<8s8s', skulls, 16, b'SKULL02', b'SKULL04')
pack_into('<8s', skulls, 76, b'SKMOB')
(out / 'skmob.pro').write_bytes(skulls)
spell('skmob', [(level, [
    effect(12, kind=0x100000, dice=(1, 4), resist=0, delay=2 * i)
    for i in range(level)
]) for level in range(1, 31)])

# Tasha's Laughter tests living males on both sides, not just enemies.
laugh = bytearray((pst / 'tlaugh.pro').read_bytes())
pack_into('<I', laugh, 512, 0)
(out / 'tlaugh.pro').write_bytes(laugh)

# Speak with Dead and Stories-Bones-Tell use a single shared dialogue.
# The opcode scopes the global; the old EFF never opened a conversation.
# Not hostile, or the Mortuary's skeletons would raise the alarm.
stories = bytearray((pst / 'stories.pro').read_bytes())
pack_into('<HH', stories, 64, 4, 3)  # GENERAL undead as well as dead
(out / 'stories.pro').write_bytes(stories)
spell('stories', [(1, [effect(212, duration=300, resist=0)])], hostile=False)

# Hold Undead: low-level undead have no save. Keep the duration near
# the middle of the classic five seconds per level plus 5–20 s.
spell('holdund', [(level, [
    effect(109, 4, 3, power=3, dice=(2, 0), duration=5 * level + 12),
    effect(109, 4, 3, power=3, dice=(0, 3), save=SPELL_SAVE, duration=5 * level + 12),
]) for level in range(1, 31)])

# The iteration chain stops before any projectile without the flag.
# Let it reach the first Magic Missile, not stop one missile early.
first = bytearray((pst / 'mmiss.pro').read_bytes())
pack_into('<I', first, 44, 1024)
(out / 'mmiss.pro').write_bytes(first)

# Impact bursts. NEG tells Torment to negate, rather than halve, damage.
# Ice Knife uses the classic description's save vs paralysis.
spell('iceburst', [(level, [
    effect(12, kind=0x4000000, dice=(1, 4), power=2, save=4, resource=b'NEG'),
    effect(54, 0xfffffffe, power=2, save=4, duration=3 * max(3, level)),
]) for level in range(1, 31)])
spell('concuss', [(level, [
    effect(12, max(7, level), MAGIC, power=4, save=SPELL_SAVE, resource=b'NEG'),
]) for level in range(1, 31)])

# Elysium's Tears: one falling missile per second at the original target.
rain = bytearray((pst / 'elytear.pro').read_bytes())
pack_into('<H', rain, 528, 14)
pack_into('<H', rain, 538, 296)  # TEARDROP
(out / 'elytear.pro').write_bytes(rain)
tear = bytearray((pst / 'ebomb.pro').read_bytes()[:512])
pack_into('<H', tear, 8, 2)
pack_into('<I', tear, 44, 0x3001200)  # falling, tinted, attack roll
pack_into('<8s', tear, 76, b'')
(out / 'teardrop.pro').write_bytes(tear)
spell('tearspla', [(1, [effect(12, 1, 0x80000, power=3)])])
