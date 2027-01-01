"""Installs mod/naval_reinforcements_example into the Hearts of Iron IV mod folder.

Usage: python -I tools/make_naval_example.py <mod folder>
"""
import pathlib
import shutil
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
NAME = 'naval_reinforcements_example'


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    mods = pathlib.Path(sys.argv[1])
    target = mods / NAME
    shutil.copytree(ROOT / 'mod' / NAME, target, dirs_exist_ok=True)
    (mods / (NAME + '.mod')).write_text(
        'version="1.0"\n'
        'tags={\n\t"Utilities"\n}\n'
        'name="HoI4Mod Loader: Naval Reinforcements Example"\n'
        'supported_version="1.20.*"\n'
        f'path="{target.as_posix()}"\n', encoding='utf-8')
    print('installed', target)


if __name__ == '__main__':
    main()
