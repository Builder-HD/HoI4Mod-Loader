"""Installs mod/equipment_consumption_example into the Hearts of Iron IV mod folder.

Usage: python -I tools/make_consumption_example.py <game folder> <mod folder>

Battalions say what they carry in common/units, in the game's own files, so those are not kept here:
this copies the example and writes the game's files with the ammunition added into the installed
copy. Every battalion with towed artillery or anti-air guns carries one crate per gun, and lists it as
essential (without it the battalion counts as unequipped). Run it again after a game update.
"""
import pathlib
import re
import shutil
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
NAME = 'equipment_consumption_example'
SHELLS = {'artillery_equipment': 'hoi4_ec_artillery_shells', 'anti_air_equipment': 'hoi4_ec_anti_air_shells'}


def add_shells(text):
    """(the units file with the shells, how many battalions got some)"""
    count = 0

    def block(m):
        nonlocal count
        for gun, shells in SHELLS.items():
            n = re.search(r'^\s*%s\s*=\s*(\d+)' % gun, m.group(2), re.M)
            if n:
                count += 1
                return '%s%s\t%s = %s\n\t\t}\n\t\tessential = { %s }' % (m.group(1), m.group(2), shells, n.group(1), shells)
        return m.group(0)

    return re.sub(r'(\bneed\s*=\s*\{)([^{}]*)\}', block, text), count


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    game, mods = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
    changed = {}
    for f in sorted((game / 'common' / 'units').glob('*.txt')):
        text, n = add_shells(f.read_bytes().decode('utf-8-sig').replace('\r\n', '\n'))
        if n:
            changed[f.name] = text
            print('%s: %d battalion(s)' % (f.name, n))
    if not changed:
        sys.exit('no battalion with artillery or anti-air guns found: common/units looks different')
    target = mods / NAME
    shutil.copytree(ROOT / 'mod' / NAME, target, dirs_exist_ok=True)
    for name, text in changed.items():
        (target / 'common' / 'units' / name).write_bytes(text.encode('utf-8'))
    (mods / (NAME + '.mod')).write_text(
        'version="1.0"\n'
        'tags={\n\t"Utilities"\n}\n'
        'name="HoI4Mod Loader: Equipment Consumption Example"\n'
        'supported_version="1.20.*"\n'
        f'path="{target.as_posix()}"\n', encoding='utf-8')
    print('installed', target)


if __name__ == '__main__':
    main()
