"""The scenario parts "files" and "cosmetic_tags": script written by hand that a new generation keeps.

"files": {"events/my_events.txt": ["line", ...]} (or one text). The path is inside the mod and must be new: a file the
generator writes can't be replaced. Names of the map become ids in the text, so the script survives a map whose ids
moved: [[state:Borgen]] is the state's id, [[tag:Lentia]] the country's tag. A .yml file gets the BOM the game wants.

"cosmetic_tags": [{"tag": "LEN_MY_NAME", "name": "My Republic", "long": "The Long Name", "adjective": "My",
"color": [r, g, b], "flag": [[r, g, b], [r, g, b], [r, g, b]], "flag_style": "h3"}]: a name, colour and flag that
set_cosmetic_tag gives a country."""
import os
import random
import re

from . import history

TOKEN = re.compile(r"\[\[(\w+):([^\]]+)\]\]")


def write_files(out, items, R, write_text, error):
    def value(m):
        kind, name = m.groups()
        if kind == "state":
            return str(R.states([name])[0])
        if kind == "tag":
            return R.countries([name])[0]
        raise error("scenario: files: [[%s:...]] is unknown (state, tag)" % kind)

    root = os.path.abspath(out)
    for path, text in items.items():
        full = os.path.abspath(os.path.join(root, *path.split("/")))
        if os.path.isabs(path) or os.path.commonpath([root, full]) != root or full == root:
            raise error("scenario: files: %r is not inside the mod" % path)
        if os.path.exists(full):
            raise error("scenario: files: %r is written by the generator" % path)
        text = text if isinstance(text, str) else "\n".join(text) + "\n"
        write_text(full, TOKEN.sub(value, text), bom=path.endswith(".yml"))


def write_cosmetics(out, items, game, ideologies, write_text, write_bytes):
    """Returns the localisation pairs."""
    path = os.path.join(out, "common", "countries", "cosmetic.txt")     # the game reads only this one file
    source = path if os.path.exists(path) else os.path.join(game, "common", "countries", "cosmetic.txt")
    with open(source, encoding="utf-8-sig") as f:
        text = f.read().rstrip() + "\n"
    loc = []
    for it in items:
        tag, colour, full = it["tag"], tuple(it["color"]), it.get("long") or it["name"]
        text += "%s = {\n\tcolor = rgb { %d %d %d }\n\tcolor_ui = rgb { %d %d %d }\n}\n" % ((tag,) + colour * 2)
        for s in [""] + ["_" + i for i in ideologies]:
            loc += [(tag + s, full), (tag + s + "_DEF", "the " + full), (tag + s + "_ADJ", it.get("adjective") or it["name"])]
        flag = it.get("flag")
        paint = history.flag_painter(random.Random(tag), colour, [tuple(c) for c in flag] if flag else None, it.get("flag_style"))
        for size, (w, h) in (("", (82, 52)), ("medium", (41, 26)), ("small", (10, 7))):
            write_bytes(os.path.join(out, "gfx", "flags", size, tag + ".tga"), history.tga(w, h, lambda x, y: paint(x, y, w, h)))
    write_text(path, text)
    return loc
