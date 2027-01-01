"""Installs mod/equipment_consumption_example into the Hearts of Iron IV mod folder.

Usage: python -I tools/make_consumption_example.py <game folder> <mod folder>

Battalions say what they carry in common/units, in the game's own files, so those are not kept here:
this copies the example and writes the game's files with the ammunition added into the installed
copy. Battalions with anti-air guns carry one crate per gun and list it as essential (without it the
battalion counts as unequipped). Battalions with towed artillery carry one crate of HE per gun and a
quarter of that in AT and smoke shells; which of them the guns use depends on their design, so the towed gun
gets three shell slots in the game's equipment file, and the first artillery technology unlocks the
shells (the gun's starting design is made right then, so it must know them). Run it again after a game update.
"""
import pathlib
import re
import shutil
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
NAME = 'equipment_consumption_example'
# gun: (the shells and how many guns share a crate of them, essential or not)
SHELLS = {
    'artillery_equipment': ((('hoi4_ec_he_shells', 1), ('hoi4_ec_at_shells', 4), ('hoi4_ec_smoke_shells', 4)), False),
    'anti_air_equipment': ((('hoi4_ec_anti_air_shells', 1),), True),
}
SLOTS = '''
		module_slots = {
			hoi4_ec_shell_slot_1 = {
				required = no
				allowed_module_categories = { hoi4_ec_shells }
			}
			hoi4_ec_shell_slot_2 = hoi4_ec_shell_slot_1
			hoi4_ec_shell_slot_3 = hoi4_ec_shell_slot_1
		}
		module_count_limit = { module = hoi4_ec_he count < 2 }
		module_count_limit = { module = hoi4_ec_at count < 2 }
		module_count_limit = { module = hoi4_ec_smoke count < 2 }
'''
DEFAULTS = '''
		default_modules = {
			hoi4_ec_shell_slot_1 = hoi4_ec_he
			hoi4_ec_shell_slot_2 = empty
			hoi4_ec_shell_slot_3 = empty
		}
'''  # every model needs its own: the game doesn't hand these down


def add_shells(text):
    """(the units file with the shells, how many battalions got some)"""
    count = 0

    def block(m):
        nonlocal count
        for gun, (shells, essential) in SHELLS.items():
            n = re.search(r'^\s*%s\s*=\s*(\d+)' % gun, m.group(2), re.M)
            if n:
                count += 1
                need = ''.join('\t%s = %d\n\t\t' % (s, max(1, int(n.group(1)) // per)) for s, per in shells)
                end = '\n\t\tessential = { %s }' % ' '.join(s for s, _ in shells) if essential else ''
                return m.group(1) + m.group(2) + need + '}' + end
        return m.group(0)

    return re.sub(r'(\bneed\s*=\s*\{)([^{}]*)\}', block, text), count


def add_slots(text):
    """The game's artillery.txt with the shell slots on towed artillery and its models."""
    text, a = re.subn(r'(\n\tartillery_equipment = \{)', lambda m: m.group(1) + SLOTS + DEFAULTS.lstrip('\n'), text)
    # after archetype and parent: inherit takes the slots of what is named before it
    text, b = re.subn(r'(\n\tartillery_equipment_\d+ = \{[^{}]*?\n\t\tarchetype = artillery_equipment(?:\n\t\tparent = \w+)?)',
                      lambda m: m.group(1) + '\n\t\tmodule_slots = inherit' + DEFAULTS.rstrip('\n'), text)
    if a != 1 or not b:
        sys.exit('common/units/equipment/artillery.txt looks different')
    return text


def unlock_shells(text):
    """The game's artillery technologies with the shell modules in the one that gives the first gun."""
    text, n = re.subn(r'(\n\tgw_artillery = \{)', r'\1\n\t\tenable_equipment_modules = { hoi4_ec_he hoi4_ec_at hoi4_ec_smoke }', text)
    if n != 1:
        sys.exit('common/technologies/artillery.txt looks different')
    return text


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    game, mods = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
    changed = {}
    for f in sorted((game / 'common' / 'units').glob('*.txt')):
        text, n = add_shells(f.read_bytes().decode('utf-8-sig').replace('\r\n', '\n'))
        if n:
            changed['units/' + f.name] = text
            print('%s: %d battalion(s)' % (f.name, n))
    if not changed:
        sys.exit('no battalion with artillery or anti-air guns found: common/units looks different')
    for name, change in (('units/equipment/artillery.txt', add_slots), ('technologies/artillery.txt', unlock_shells)):
        changed[name] = change((game / 'common' / name).read_bytes().decode('utf-8-sig').replace('\r\n', '\n'))
    target = mods / NAME
    shutil.copytree(ROOT / 'mod' / NAME, target, dirs_exist_ok=True)
    for name, text in changed.items():
        f = target / 'common' / name
        f.parent.mkdir(parents=True, exist_ok=True)
        f.write_bytes(text.encode('utf-8'))
    (mods / (NAME + '.mod')).write_text(
        'version="1.0"\n'
        'tags={\n\t"Utilities"\n}\n'
        'name="HoI4Mod Loader: Equipment Consumption Example"\n'
        'supported_version="1.20.*"\n'
        f'path="{target.as_posix()}"\n', encoding='utf-8')
    print('installed', target)


if __name__ == '__main__':
    main()
