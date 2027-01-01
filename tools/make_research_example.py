"""Installs mod/continuous_research_example into the Hearts of Iron IV mod folder.

Usage: python -I tools/make_research_example.py <game folder> <mod folder>

Each new technology needs a gridbox named <technology>_tree in interface/countrytechtreeview.gui. That
file is the game's, so it is not kept here: this copies the example and writes the game's file, with
the gridbox added, into the installed copy. Run it again after a game update.
"""
import pathlib
import shutil
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
NAME = 'continuous_research_example'
GRIDBOX = '''gridboxtype = {
				name = "%s_tree"
				position = { x = %d y = %d }
				size = { width = 72 height = 100 }
				slotsize = { width = 70 height = 70 }
				format = "UPPER_LEFT"
			}

			'''
# (the gridbox it goes before, technology, x, y): the Armor folder with and without No Step Back, and
# the Industry folder.
BOXES = (('name = "gwtank_chassis_tree"', 'hoi4_cr_armor_speed', 315, 110),
         ('name = "gwtank_tree"', 'hoi4_cr_armor_speed', 315, 110),
         ('name = "basic_machine_tools_tree"', 'hoi4_cr_industry', 600, 130))


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    game, mods = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
    gui = (game / 'interface' / 'countrytechtreeview.gui').read_bytes().decode('utf-8-sig')
    for anchor, *box in BOXES:
        if gui.count(anchor) != 1:
            sys.exit(f'countrytechtreeview.gui looks different: {anchor} was not found')
        at = gui.rindex('gridboxtype', 0, gui.index(anchor))
        gui = gui[:at] + GRIDBOX % tuple(box) + gui[at:]
    target = mods / NAME
    shutil.copytree(ROOT / 'mod' / NAME, target, dirs_exist_ok=True)
    (target / 'interface' / 'countrytechtreeview.gui').write_bytes(
        gui.encode('utf-8'))
    (mods / (NAME + '.mod')).write_text(
        'version="1.0"\n'
        'tags={\n\t"Utilities"\n}\n'
        'name="HoI4Mod Loader: Continuous Research Example"\n'
        'supported_version="1.20.*"\n'
        f'path="{target.as_posix()}"\n', encoding='utf-8')
    print('installed', target)


if __name__ == '__main__':
    main()
