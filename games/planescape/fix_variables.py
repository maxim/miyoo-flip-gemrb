"""Repair a few quest variables that the mods for Torment get wrong.

    python3 fix_variables.py GAME_FOLDER

GemRB only knows the variables listed in var.var, and drops the others without
a word. Only for a game that isn't in use yet: a saved game keeps its own list.
Harmless without the mods, and when run twice.
"""
from pathlib import Path
import struct
import sys


def fix(game):
    # Vrischika sets Sell_* when she sells a companion, but the Fixpack's area
    # scripts ask for Sold_*. The names are equally long, so nothing moves.
    for script in sorted((game / 'override').glob('ar*.bcs')):
        old = script.read_bytes()
        new = old
        for actor in (b'Dakkon', b'Morte', b'Nordom'):
            new = new.replace(b'"GLOBALSold_' + actor + b'"', b'"GLOBALSell_' + actor + b'"')
        if new != old:
            script.write_bytes(new)
            print('Fixed', script.name)

    # Without her death on record, Unfinished Business brings Kii'na back eight
    # days after she died. The other two remember first visits to an area.
    needed = [('KAPUTZ', 'Kiina_Dead'), ('GLOBAL', 'AR0511_Visited'), ('GLOBAL', 'AR0513_Visited')]
    table = game / 'var.var'
    records = struct.iter_unpack('<8s32s4x', table.read_bytes())
    known = {(scope.decode('latin1').strip('\0 ').upper(), name.decode('latin1').strip('\0 ').upper())
             for scope, name in records}

    with table.open('ab') as file:
        for scope, name in needed:
            if (scope, name.upper()) not in known:
                file.write(struct.pack('<8s32sI', scope.ljust(8).encode(), name.ljust(32).encode(), 0))
                print('Added', name)


if __name__ == '__main__':
    fix(Path(sys.argv[1]))
