"""Checks a map: a generated mod (files it does not have come from the game) or the game's own map.

Errors are what crashed the game or stops it loading (NOTES.md Part W, T8); warnings are inconsistencies
vanilla has too, or that only cost looks. `python tools/make_random_map.py --validate <folder>`."""
import glob
import os
import re
import struct

from PIL import Image

from . import config, graph

MAP_SCRATCH = 50 * 1024 * 1024


class Report:
    def __init__(self):
        self.errors, self.warnings, self.info = [], [], []

    def error(self, text, *items):
        self.errors.append(text + (": %s" % _few(items[0]) if items else ""))

    def warn(self, text, *items):
        self.warnings.append(text + (": %s" % _few(items[0]) if items else ""))

    def note(self, text):
        self.info.append(text)

    def text(self):
        out = []
        for name, lst in (("ERROR", self.errors), ("WARNING", self.warnings), ("info", self.info)):
            out.extend("%s  %s" % (name, t) for t in lst)
        out.append("%d errors, %d warnings" % (len(self.errors), len(self.warnings)))
        return "\n".join(out)


def _few(items, k=8):
    items = list(items)
    more = " ... (%d)" % len(items) if len(items) > k else ""
    return ", ".join(str(i) for i in items[:k]) + more


def _read(path):
    with open(path, encoding="utf-8-sig", errors="replace") as f:
        return f.read()


def _blocks(text, key):
    """Top-level-ish `key = { ... }` blocks (balanced braces) of a script text."""
    out = []
    for m in re.finditer(r"\b%s\s*=\s*\{" % re.escape(key), text):
        depth, i = 0, m.end() - 1
        while i < len(text):
            if text[i] == "{":
                depth += 1
            elif text[i] == "}":
                depth -= 1
                if depth == 0:
                    break
            i += 1
        out.append(text[m.end():i])
    return out


def _ints(text):
    return [int(v) for v in re.findall(r"-?\d+", re.sub(r"#[^\n]*", "", text))]


def run(root, game, progress=print):
    """Validate the map in root (a mod folder or the game folder). Returns a Report."""
    rep = Report()
    root_is_game = os.path.normcase(os.path.abspath(root)) == os.path.normcase(os.path.abspath(game))

    def path(rel):
        p = os.path.join(root, rel)
        return p if os.path.exists(p) else os.path.join(game, rel)

    def folder(rel):
        """A folder's files: the mod's if it has the folder (generated mods replace these), else the game's."""
        p = os.path.join(root, rel)
        return sorted(glob.glob(os.path.join(p if os.path.isdir(p) else os.path.join(game, rel), "*.txt")))

    # definition.csv
    defs, colours = {}, {}
    for n, line in enumerate(_read(path("map/definition.csv")).splitlines()):
        f = line.split(";")
        if len(f) < 8 or not f[0].strip().lstrip("-").isdigit():
            continue
        pid = int(f[0])
        if pid == 0:
            continue
        rgb = (int(f[1]), int(f[2]), int(f[3]))
        if pid in defs:
            rep.error("definition.csv: province %d twice" % pid)
        if rgb in colours:
            rep.error("definition.csv: provinces %d and %d share a colour" % (colours[rgb], pid))
        defs[pid] = {"rgb": rgb, "kind": f[4], "coastal": f[5] == "true", "terrain": f[6], "continent": int(f[7] or 0)}
        colours[rgb] = pid
    n = max(defs) if defs else 0
    missing = [p for p in range(1, n + 1) if p not in defs]
    if missing:
        rep.error("definition.csv: ids not contiguous, missing", missing)
    kind = {p: v["kind"] for p, v in defs.items()}
    land = [p for p in defs if kind[p] == "land"]
    sea = [p for p in defs if kind[p] == "sea"]
    lakes = [p for p in defs if kind[p] == "lake"]
    rep.note("%d provinces: %d land, %d sea, %d lakes" % (n, len(land), len(sea), len(lakes)))
    if n > config.PROVINCE_LIMIT_VANILLA:
        rep.note("more than %d provinces: needs the loader's province_limit" % config.PROVINCE_LIMIT_VANILLA)
    progress("validate: definition.csv")

    # provinces.bmp
    img = Image.open(path("map/provinces.bmp")).convert("RGB")
    w, h = img.size
    rep.note("map %d x %d" % (w, h))
    if w % 256 or h % 256:
        rep.warn("map size %d x %d is not a multiple of 256" % (w, h))
    if w * h * 4 >= MAP_SCRATCH:
        rep.note("the map does not fit below vanilla's 50 MiB map buffer (exactly 50 MiB crashes): needs the loader's large_map")
    counts = {}
    for c, rgb in img.getcolors(1 << 24):
        counts[rgb] = c
    unknown = [rgb for rgb in counts if rgb not in colours]
    if unknown:
        rep.error("provinces.bmp: colours not in definition.csv", unknown)
    empty = [p for p in defs if defs[p]["rgb"] not in counts]
    if empty:
        rep.error("provinces without pixels", empty)
    ids = {bytes(v["rgb"]): p for p, v in defs.items()}
    for rgb in unknown:
        ids[bytes(rgb)] = 0
    pairs, seam = graph.scan(img, ids, None)
    near = {p: set() for p in defs}
    for a, b in pairs:
        if a and b:
            near[a].add(b)
            near[b].add(a)
    progress("validate: neighbours")

    # Coastal flags, and corner-only contacts (a land province touching the sea only at a corner crashes
    # the game: it is coastal to the game, which then finds no port; Part W).
    wrong = [p for p in land if defs[p]["coastal"] != any(kind[q] == "sea" for q in near[p])]
    if wrong:
        rep.warn("land provinces whose coastal flag differs from touching the sea", wrong)
    corner_sea = {}
    corner_pairs = set()
    for x, y, a, b, c, e in graph.corner_blocks(img):
        for u, v in ((a, e), (b, c)):
            pu, pv = ids.get(u, 0), ids.get(v, 0)
            if pu == pv or not pu or not pv or pv in near[pu]:
                continue
            corner_pairs.add((min(pu, pv), max(pu, pv)))
            for lp, sp in ((pu, pv), (pv, pu)):
                if kind[lp] == "land" and kind[sp] == "sea":
                    corner_sea.setdefault(lp, set()).add(sp)
    if corner_pairs:
        rep.warn("%d province pairs touch only at a pixel corner" % len(corner_pairs), sorted(corner_pairs))
    fatal = [p for p in corner_sea if not any(kind[q] == "sea" for q in near[p])]
    if fatal:
        rep.error("land provinces that touch the sea only at a pixel corner (crash at the start)", fatal)
    game_coastal = {p for p in land if any(kind[q] == "sea" for q in near[p])} | set(corner_sea)
    progress("validate: coasts")

    # The other bitmaps.
    def size_of(rel):
        p = path(rel)
        if not os.path.exists(p):
            rep.error("%s missing" % rel)
            return None, None
        im = Image.open(p)
        return im.size, im.mode

    for rel, want, modes in (("map/heightmap.bmp", (w, h), ("L", "P")), ("map/terrain.bmp", (w, h), ("P",)),
                             ("map/rivers.bmp", (w, h), ("P",)), ("map/cities.bmp", (w, h), ("P",)),
                             ("map/world_normal.bmp", (w // 2, h // 2), ("RGB",))):
        size, mode = size_of(rel)
        if size and size != want:
            rep.error("%s is %d x %d, wants %d x %d" % (rel, size[0], size[1], want[0], want[1]))
        if mode and mode not in modes:
            rep.error("%s: mode %s, wants %s" % (rel, mode, "/".join(modes)))
    size, mode = size_of("map/trees.bmp")
    if size and abs(size[0] / w - 1650.0 / 5632) > 0.01:
        rep.warn("map/trees.bmp is %d x %d (vanilla's ratio: 1650 x 600 for 5632 x 2048)" % size)
    for rel, fmt in (("map/terrain/colormap_rgb_cityemissivemask_a.dds", "BGRA"),
                     ("map/terrain/colormap_water_0.dds", "DXT5"), ("map/terrain/fow_rgb_waterspec_a.dds", "DXT5")):
        p = path(rel)
        if not os.path.exists(p):
            rep.error("%s missing" % rel)
            continue
        head = open(p, "rb").read(128)
        dh, dw, pitch = struct.unpack_from("<III", head, 12)
        four = head[84:88]
        if (dw, dh) != (w // 2, h // 2):
            rep.error("%s is %d x %d, wants %d x %d" % (rel, dw, dh, w // 2, h // 2))
        if fmt == "DXT5" and (four != b"DXT5" or pitch != max(1, (dw + 3) // 4) * max(1, (dh + 3) // 4) * 16):
            rep.warn("%s: not a DXT5 header like vanilla's (linear size)" % rel)
        if fmt == "BGRA" and (four != b"\0\0\0\0" or pitch != dw * 4):
            rep.warn("%s: not an uncompressed BGRA header like vanilla's" % rel)
    progress("validate: bitmaps")

    # Rivers: vanilla's pixel rules.
    rv = Image.open(path("map/rivers.bmp"))
    if rv.size == (w, h):
        data = rv.tobytes()
        bad, srcs = [], 0
        for m in re.finditer(rb"[\x00-\x0b]", data):
            i = m.start()
            x, y = i % w, i // w
            v = data[i]
            nb = [data[y * w + (x + 1) % w], data[y * w + (x - 1) % w]]
            if y > 0:
                nb.append(data[i - w])
            if y < h - 1:
                nb.append(data[i + w])
            k = sum(1 for q in nb if q <= 11)
            srcs += v == 0
            if (v == 0 and k != 1) or (v == 1 and k != 2) or k == 0 or k > 3:
                bad.append((x, y))
        if bad:
            rep.warn("rivers.bmp: pixels against vanilla's rules (source with one neighbour, join with two, "
                     "none alone, at most three)", bad)
        rep.note("%d rivers" % srcs)

    # Continents.
    conts = re.findall(r"^\s*(\w+)\s*$", _blocks(_read(path("map/continent.txt")), "continents")[0], re.M)
    over = [p for p in land if defs[p]["continent"] > len(conts) or defs[p]["continent"] < 1]
    if over:
        rep.error("land provinces with a continent not in continent.txt (%d continents)" % len(conts), over)

    # States.
    state_of, states, naval_bad, owner = {}, {}, [], {}
    for f in folder("history/states"):
        text = _read(f)
        m = re.search(r"\bid\s*=\s*(\d+)", text)
        if not m:
            rep.error("%s: no id" % os.path.basename(f))
            continue
        sid = int(m.group(1))
        if sid in states:
            rep.error("state %d twice" % sid)
        pr = _ints(_blocks(text, "provinces")[0]) if _blocks(text, "provinces") else []
        states[sid] = pr
        om = re.search(r"\bowner\s*=\s*(\w+)", text)
        owner[sid] = om.group(1) if om else None
        for p in pr:
            if p in state_of:
                rep.error("province %d in states %d and %d" % (p, state_of[p], sid))
            state_of[p] = sid
        for hb in _blocks(text, "history"):
            for m2 in re.finditer(r"\b(\d+)\s*=\s*\{[^{}]*naval_base\s*=", hb):
                p = int(m2.group(1))
                if p not in game_coastal:
                    naval_bad.append(p)
    ns = max(states) if states else 0
    gaps = [k for k in range(1, ns + 1) if k not in states]
    if gaps:
        rep.error("state ids not contiguous, missing", gaps)
    stray = [p for p in state_of if p not in defs]
    if stray:
        rep.error("states name provinces that do not exist", stray)
    sea_in = [p for p in state_of if p in defs and kind[p] == "sea"]
    if sea_in:
        rep.error("sea provinces in states", sea_in)
    lakes_in = sum(1 for p in state_of if p in defs and kind[p] == "lake")
    if lakes_in:
        rep.note("%d lakes in states (vanilla has 118)" % lakes_in)
    nostate = [p for p in land if p not in state_of]
    if nostate:
        rep.error("land provinces in no state", nostate)
    if naval_bad:
        rep.warn("naval bases on provinces that are not coastal", naval_bad)
    rep.note("%d states" % len(states))
    progress("validate: states")

    # Strategic regions.
    region_of, regions = {}, {}
    for f in folder("map/strategicregions"):
        text = _read(f)
        m = re.search(r"\bid\s*=\s*(\d+)", text)
        if not m:
            continue
        rid = int(m.group(1))
        pr = _ints(_blocks(text, "provinces")[0]) if _blocks(text, "provinces") else []
        regions[rid] = (pr, "naval_terrain" in text)
        for p in pr:
            if p in region_of:
                rep.error("province %d in regions %d and %d" % (p, region_of[p], rid))
            region_of[p] = rid
    nr = max(regions) if regions else 0
    gaps = [k for k in range(1, nr + 1) if k not in regions]
    if gaps:
        rep.error("strategic region ids not contiguous, missing", gaps)
    noreg = [p for p in defs if p not in region_of]
    if noreg:
        rep.error("provinces in no strategic region", noreg)
    nonaval = [r for r, (pr, nav) in regions.items() if pr and all(kind.get(p) == "sea" for p in pr) and not nav]
    if nonaval:
        rep.warn("sea regions without naval_terrain", nonaval)
    rep.note("%d strategic regions" % len(regions))

    # buildings.txt: state kinds name states; every province the game counts coastal needs its port.
    spawn = {}
    for line in _read(path("map/buildings.txt")).splitlines():
        f = line.split(";")
        if len(f) < 7 or not f[0].strip().isdigit():
            continue
        sid = int(f[0])
        if sid not in states:
            rep.error("buildings.txt: state %d does not exist" % sid)
            break
        if f[1] == "naval_base_spawn":
            spawn.setdefault(sid, []).append(int(float(f[6])))
    ports = {q for v in spawn.values() for q in v}
    badport = [q for q in ports if kind.get(q) != "sea"]
    if badport:
        rep.error("buildings.txt: naval_base_spawn towards provinces that are not sea", badport)
    noport = [sid for sid in states if any(p in game_coastal for p in states[sid]) and sid not in spawn]
    if noport:
        rep.warn("coastal states without naval_base_spawn in buildings.txt", noport)

    # unitstacks.txt
    have0 = set()
    for line in _read(path("map/unitstacks.txt")).splitlines():
        f = line.split(";")
        if len(f) >= 7 and f[0].isdigit() and f[1] == "0":
            have0.add(int(f[0]))
    nostack = [p for p in defs if kind[p] != "lake" and p not in have0]
    if nostack:
        rep.warn("provinces without unit stack positions (kind 0)", nostack)

    # adjacencies.csv
    for line in _read(path("map/adjacencies.csv")).splitlines()[1:]:
        f = line.split(";")
        if len(f) < 4 or not f[0].strip().lstrip("-").isdigit() or int(f[0]) < 0:
            continue
        a, b, t, through = int(f[0]), int(f[1]), f[2], int(f[3] or -1)
        rule = f[8].strip() if len(f) > 8 else ""
        if a not in defs or b not in defs:
            rep.error("adjacencies.csv: %s" % line)
        elif t == "sea" and not rule and (through not in defs or kind[through] != "sea"):
            rep.error("adjacencies.csv: a strait (no adjacency rule) through a province that is not sea: %s" % line)

    # supply nodes and railways: land provinces.
    for rel, skip in (("map/supply_nodes.txt", 1), ("map/railways.txt", 2)):
        bad = []
        for line in _read(path(rel)).splitlines():
            v = _ints(line)
            bad += [p for p in v[skip:] if kind.get(p) != "land"]
        if bad:
            rep.error("%s: provinces that are not land" % rel, bad)

    # The tutorial's states (vanilla's state 550 crashes the start on a smaller map; Part W).
    tut = path("tutorial/tutorial.txt")
    if os.path.exists(tut):
        ref = {int(v) for v in re.findall(r"\bstate\s*=\s*(\d+)", _read(tut))}
        bad = sorted(k for k in ref if k not in states)
        if bad:
            rep.error("tutorial/tutorial.txt names states that do not exist (crash at the start)", bad)

    # Sea nodes (V14.1): sea provinces and coastal land provinces.
    nodes = len(sea) + sum(1 for p in land if p in game_coastal)
    rep.note("%d sea nodes (naval table %.1f MB)" % (nodes, nodes * (nodes + 1) / 1e6))
    if nodes > config.SEA_NODE_LIMIT:
        rep.error("%d sea nodes: more than %d" % (nodes, config.SEA_NODE_LIMIT))
    if not root_is_game and not os.path.isfile(os.path.join(root, "descriptor.mod")):
        rep.warn("no descriptor.mod in %s" % root)
    return rep
