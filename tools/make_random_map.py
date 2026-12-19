#!/usr/bin/env python3
"""Generate a new HoI4 world as a map mod (command line). The browser interface: tools/mapgen_ui.py.

    python -E tools/make_random_map.py --settings my_world.json
    python -E tools/make_random_map.py --set provinces=30000 --set seed=7 --set mod_name="My world" \\
        --set out="<Documents>/Paradox Interactive/Hearts of Iron IV/mod/my_world"
    python -E tools/make_random_map.py --estimate --set provinces=90000
    python -E tools/make_random_map.py --validate "<a mod folder or the game folder>"

Settings and their defaults: tools/mapgen/config.py (DEFAULTS); MODDING.md, "Map generator". A run writes
the mod folder, its .mod file next to it, and mapgen_settings.json in the folder (load it to regenerate).
The generated files are game-derived data: never commit them.
"""
import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mapgen import config, pipeline, validate  # noqa: E402


def parse_set(items):
    out = {}
    for item in items:
        if "=" not in item:
            sys.exit("--set: key=value, got %r" % item)
        k, v = item.split("=", 1)
        try:
            out[k] = json.loads(v)
        except ValueError:
            out[k] = v
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--settings", help="a settings JSON file (e.g. a mod's mapgen_settings.json)")
    ap.add_argument("--set", action="append", default=[], help="key=value (JSON value), after --settings")
    ap.add_argument("--estimate", action="store_true", help="only print what the settings will roughly give")
    ap.add_argument("--dry-run", action="store_true", help="generate in memory, print the counts, write nothing")
    ap.add_argument("--validate", metavar="FOLDER", help="only check the map in a mod folder or the game folder")
    args = ap.parse_args()
    if args.validate:
        game = parse_set(args.set).get("game", config.DEFAULTS["game"])
        rep = validate.run(args.validate, game, progress=lambda t: None)
        print(rep.text())
        sys.exit(1 if rep.errors else 0)
    user = {}
    if args.settings:
        with open(args.settings, encoding="utf-8") as f:
            user = json.load(f)
    user.update(parse_set(args.set))
    try:
        s = config.merge(user)
        config.check(s)
        if args.estimate:
            print(json.dumps(config.estimate(s), indent=2))
            return
        summary = pipeline.run(s, write=not args.dry_run)
    except config.SettingsError as e:
        sys.exit("make_random_map: %s" % e)
    summary.pop("preview", None)
    print(json.dumps(summary, indent=2))
    if summary.get("validation", {}).get("errors"):
        sys.exit(1)


if __name__ == "__main__":
    main()
