#!/usr/bin/env python3
"""Build a test map mod with several copies of the vanilla map ("planets"), stacked in z.

    python -I tools/make_planets_map.py --game "<HoI4 folder>" --out "<Documents>/mod/hoi4_loader_planets_test"
        [--tags PLA,PLB] [--gap 256] [--background <image>] [--space-height 2048] [--planet-sizes 5,3]
        [--lite PLB|all] [--space-map <band folder> --space-planets endor,jakku]

Reads the owner's own vanilla install and writes a total-conversion map mod (NOTES Part T): copy k of
the map lies at z = k * (map height + gap), its provinces, states and strategic regions numbered after
the copies before it; the gaps between the copies are lake provinces (neither land nor sea for
movement, so nothing walks or sails from one copy to another). Above the copies a space band (NOTES.md
Part U): sea provinces in space zones, a hole per planet (its size in space: --planet-sizes) holding
hidden port provinces round its border (each its own state, given to a country's spaceport by
script) around a lake; spaceship hulls and units. --space-map takes a space map of the mod's own instead
of the grid (plan_space_map: its provinces, zones, terrains and planets' pockets). Every copy is owned entirely by one new
country (one tag per copy). The generated files are copies of game data: never commit them.
"""
import argparse
import glob
import os
import re
import shutil
import struct
import sys

CRLF = "\r\n"


def fail(msg):
    sys.exit("make_planets_map: " + msg)


def write_text(path, text, bom=False):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8-sig" if bom else "utf-8", newline="") as f:
        f.write(text.replace("\r\n", "\n").replace("\n", CRLF))


def write_bytes(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data)


def read_text(path):
    with open(path, "rb") as f:
        raw = f.read()
    for enc in ("utf-8-sig", "cp1252"):
        try:
            return raw.decode(enc)
        except UnicodeDecodeError:
            pass
    return raw.decode("latin-1")


# --- Paradox script (enough for state files) ------------------------------------------------------

TOKEN = re.compile(r'\s+|#[^\n]*|"(?:[^"\\]|\\.)*"|[{}]|[<>!]?=|[<>]|[^\s{}=<>#"]+')


def tokens(text):
    for m in TOKEN.finditer(text):
        t = m.group(0)
        if t[0].isspace() or t[0] == "#":
            continue
        yield t


def parse(text):
    """A list of (key, op, value) / bare values; a value is a string or a list (a block)."""
    toks = list(tokens(text))
    pos = 0

    def block():
        nonlocal pos
        out = []
        while pos < len(toks):
            t = toks[pos]
            if t == "}":
                pos += 1
                return out
            pos += 1
            if pos < len(toks) and toks[pos] in ("=", "<", ">", "<=", ">=", "!="):
                op = toks[pos]
                pos += 1
                if toks[pos] == "{":
                    pos += 1
                    out.append((t, op, block()))
                else:
                    out.append((t, op, toks[pos]))
                    pos += 1
            elif t == "{":
                out.append((None, None, block()))
            else:
                out.append((None, None, t))
        return out

    return block()


def dump(items, indent=0):
    pad = "\t" * indent
    lines = []
    for key, op, value in items:
        if isinstance(value, list):
            head = pad + (key + " " + op + " " if key is not None else "")
            if all(k is None and not isinstance(v, list) for k, _, v in value):
                lines.append(head + "{ " + " ".join(v for _, _, v in value) + " }")
            else:
                lines.append(head + "{")
                lines.extend(dump(value, indent + 1))
                lines.append(pad + "}")
        elif key is None:
            lines.append(pad + value)
        else:
            lines.append(pad + key + " " + op + " " + value)
    return lines


def get(items, key):
    for k, _, v in items:
        if k == key:
            return v
    return None


# --- Bitmaps and textures --------------------------------------------------------------------------

def read_bmp(path):
    with open(path, "rb") as f:
        data = f.read()
    off = struct.unpack_from("<I", data, 10)[0]
    w, h = struct.unpack_from("<ii", data, 18)
    bpp = struct.unpack_from("<H", data, 28)[0]
    if h <= 0 or bpp not in (8, 24):
        fail("%s: unexpected BMP (height %d, %d bits)" % (path, h, bpp))
    stride = (w * bpp // 8 + 3) & ~3
    rows = [data[off + r * stride: off + (r + 1) * stride] for r in range(h)]  # bottom-up: rows[0] is z = 0
    return {"head": bytearray(data[:off]), "w": w, "h": h, "bpp": bpp, "stride": stride, "rows": rows}


def province_neighbours(bmp, ids):
    """Each province's neighbours (sharing a pixel edge) in a 24-bit BMP; ids: BGR bytes -> province."""
    import itertools
    w = bmp["w"]
    near = {}

    def link(a, b):
        if a != b:
            near.setdefault(a, set()).add(b)
            near.setdefault(b, set()).add(a)
    prev = None
    for row in bmp["rows"]:
        runs, x = [], 0
        for bgr, g in itertools.groupby(row[i:i + 3] for i in range(0, w * 3, 3)):
            n = sum(1 for _ in g)
            runs.append((x + n, ids[bgr]))
            x += n
        for (_, a), (_, b) in zip(runs, runs[1:]):
            link(a, b)
        if prev:
            i = j = 0
            while i < len(prev) and j < len(runs):
                link(prev[i][1], runs[j][1])
                if prev[i][0] < runs[j][0]:
                    i += 1
                elif prev[i][0] > runs[j][0]:
                    j += 1
                else:
                    i += 1
                    j += 1
        prev = runs
    return near


def write_bmp(path, bmp, rows):
    head = bmp["head"]
    size = len(head) + len(rows) * bmp["stride"]
    struct.pack_into("<I", head, 2, size)
    struct.pack_into("<i", head, 22, len(rows))
    struct.pack_into("<I", head, 34, len(rows) * bmp["stride"])
    write_bytes(path, bytes(head) + b"".join(rows))


def most_common(rows):
    counts = {}
    for row in rows:
        for b in row:
            counts[b] = counts.get(b, 0) + 1
    return max(counts, key=counts.get)


def stack_rows(rows, copies, gap_rows, gap_row, transforms=None, extra_rows=0):
    out = []
    for k in range(copies):
        if k:
            out.extend([gap_row] * gap_rows)
        t = transforms[k] if transforms else None
        out.extend(rows if t is None else [r.translate(t) for r in rows])
    out.extend([gap_row] * extra_rows)  # the space band (drawn by the loader, not from these)
    return out


def stack_plain_bmp(src, dst, copies, gap_map_rows, map_h, extra_map_rows=0, paint=None):
    """A map-sized 8- or 24-bit bitmap (any resolution): the copies with a gap of the edges' most
    common value (8-bit) or pixel (24-bit)."""
    bmp = read_bmp(src)
    scale = bmp["h"] / map_h
    gap = round(gap_map_rows * scale)
    if abs(gap - gap_map_rows * scale) > 1e-6:
        fail("%s: the gap (%d map rows) is not a whole number of rows at %d high" % (src, gap_map_rows, bmp["h"]))
    edges = [bmp["rows"][0], bmp["rows"][-1]]
    if bmp["bpp"] == 8:
        gap_row = bytes([most_common(edges)]) * bmp["stride"]
    else:
        px = {}
        for row in edges:
            for i in range(0, bmp["w"] * 3, 3):
                p = row[i:i + 3]
                px[p] = px.get(p, 0) + 1
        best = max(px, key=px.get)
        gap_row = (best * bmp["w"]).ljust(bmp["stride"], b"\0")
    extra = round(extra_map_rows * scale)
    if abs(extra - extra_map_rows * scale) > 1e-6:
        fail("%s: the space band is not a whole number of rows at %d high" % (src, bmp["h"]))
    out_rows = stack_rows(bmp["rows"], copies, gap, gap_row, extra_rows=extra)
    if paint:
        paint(out_rows, bmp["w"], scale, gap_row)
    write_bmp(dst, bmp, out_rows)
    return bmp["w"], bmp["h"]


def stack_dds(src, dst, copies, gap_map_rows, map_h, extra_map_rows=0, paint=None):
    """A map-sized DDS: uncompressed 32-bit or DXT1/DXT5, its mip levels stacked as long as every part
    is a whole number of block rows (the rest of the chain is dropped). Rows are top-down (north
    first): the space band's rows go first; the copies are identical, so their order does not matter."""
    with open(src, "rb") as f:
        data = f.read()
    if data[:4] != b"DDS ":
        fail(src + ": not a DDS file")
    h, w = struct.unpack_from("<II", data, 12)
    mips = max(1, struct.unpack_from("<I", data, 28)[0])
    pf_flags = struct.unpack_from("<I", data, 80)[0]
    fourcc = data[84:88]
    bits = struct.unpack_from("<I", data, 88)[0]
    if pf_flags & 0x4 and fourcc in (b"DXT1", b"DXT5"):
        block, bsize = 4, (8 if fourcc == b"DXT1" else 16)
    elif pf_flags & 0x40 and bits == 32:
        block, bsize = 1, 4
    else:
        fail("%s: unsupported DDS format" % src)
    head = bytearray(data[:128])
    pos = 128
    levels = []
    for lvl in range(mips):
        lw, lh = max(1, w >> lvl), max(1, h >> lvl)
        bw, bh = (lw + block - 1) // block, (lh + block - 1) // block
        size = bw * bh * bsize
        levels.append((lw, lh, bw, bh, data[pos:pos + size]))
        pos += size
    gap0 = gap_map_rows * h / map_h
    extra0 = extra_map_rows * h / map_h
    out_levels = []
    for lvl, (lw, lh, bw, bh, pix) in enumerate(levels):
        gap = gap0 / (1 << lvl)
        extra = extra0 / (1 << lvl)
        if gap != int(gap) or int(gap) % block or lh % block or extra != int(extra) or int(extra) % block:
            break
        gap_blocks = int(gap) // block
        row_bytes = bw * bsize
        rows = [pix[r * row_bytes:(r + 1) * row_bytes] for r in range(bh)]
        # Top-down rows: the space band (the north, above the copies) first, then the copies; a BMP is
        # bottom-up, so there it comes last.
        out_levels.append(b"".join([rows[0]] * (int(extra) // block) + stack_rows(rows, copies, gap_blocks, rows[0])))
    if not out_levels:
        fail("%s: the gap does not fit its blocks" % src)
    if paint and block == 1:
        top = bytearray(out_levels[0])
        paint(top, levels[0][2] * bsize, h / map_h)
        out_levels[0] = bytes(top)
    new_h = h * copies + int(gap0) * (copies - 1) + int(extra0)
    struct.pack_into("<I", head, 12, new_h)
    if block == 4:
        struct.pack_into("<I", head, 20, len(out_levels[0]))  # linear size of the top level
    if mips > 1:
        struct.pack_into("<I", head, 28, len(out_levels))
    write_bytes(dst, bytes(head) + b"".join(out_levels))
    return w, h


# --- Space (NOTES.md Part U) ---------------------------------------------------------------------------

def plan_space(map_w, z0, hs, sizes, next_id, free_colour, cell=96):
    """The space band at z0..z0+hs: a grid of sea cells (about cell x cell), and per planet a hole of
    n x n cells (n = its size, odd, 3 or more): its 4n - 4 border cells hidden ports (land, each its own
    state), its inner cells a lake. A column of lake tiles at the map's east edge keeps the band from
    wrapping."""
    copies = len(sizes)
    ws = map_w - 256
    nx, ny = max(7, round(ws / cell)), max(7, round(hs / cell))
    if max(sizes) + 2 > ny or sum(sizes) + 2 * copies > nx:
        fail("--planet-sizes: the holes (%s cells) do not fit the space band's %d x %d cells" % (sizes, nx, ny))
    xb = [round(i * ws / nx) for i in range(nx + 1)]
    yb = [round(j * hs / ny) for j in range(ny + 1)]
    info, colour = {}, {}
    ports, inner, sea, edge = [], [], [], []
    holes = []
    for k in range(copies):
        n5 = sizes[k]
        ix0 = min(max(round(nx * (k + 1) / (copies + 1)) - n5 // 2, 1), nx - n5 - 1)
        iy0 = ny // 2 - n5 // 2
        holes.append((ix0, iy0, n5))
        lake = next_id
        next_id += 1
        colour[lake] = free_colour(lake * 7919)
        inner.append((lake, k))
        n = 0
        for dy in range(n5):
            for dx in range(n5):
                c = (ix0 + dx, iy0 + dy)
                if 1 <= dx <= n5 - 2 and 1 <= dy <= n5 - 2:
                    info[c] = lake
                    continue
                out = (ix0 - 1, c[1]) if dx == 0 else (ix0 + n5, c[1]) if dx == n5 - 1 else                     (c[0], iy0 - 1) if dy == 0 else (c[0], iy0 + n5)
                ports.append({"id": next_id, "k": k, "n": n, "cell": c, "out": out})
                info[c] = next_id
                colour[next_id] = free_colour(next_id * 7919)
                next_id += 1
                n += 1
    for iy in range(ny):
        for ix in range(nx):
            if (ix, iy) in info:
                continue
            sea.append({"id": next_id, "cell": (ix, iy)})
            info[(ix, iy)] = next_id
            colour[next_id] = free_colour(next_id * 7919)
            next_id += 1
    for t in range(hs // 256):
        edge.append(next_id)
        colour[next_id] = free_colour(next_id * 7919)
        next_id += 1
    for pt in ports:
        pt["sea"] = info[pt["out"]]
    # Asteroid belts: between two neighbouring planets the column of space zones (6 cells wide) halfway
    # between their holes, unless a hole reaches into it.
    belt_cols = set()
    for k in range(copies - 1):
        (ax, _, an), (bx, _, bn) = holes[k], holes[k + 1]
        col = int((ax + an / 2.0 + bx + bn / 2.0) / 2.0) // 6
        if all(x // 6 != col for hx, _, hn in holes for x in range(hx, hx + hn)):
            belt_cols.add(col)
    # Hyperlanes: between two neighbouring planets the row of cells through their holes' middles,
    # from the cell beside one hole to the cell beside the next (through the belt).
    lane_cells = {}
    for k in range(copies - 1):
        (ax, ay, an), (bx, by, bn) = holes[k], holes[k + 1]
        row = ay + an // 2
        for ix in range(ax + an, bx):
            lane_cells[(ix, row)] = k

    def centre(c):
        return (xb[c[0]] + xb[c[0] + 1]) / 2.0, z0 + (yb[c[1]] + yb[c[1] + 1]) / 2.0

    sp = {"next_id": next_id, "nx": nx, "ny": ny, "xb": xb, "yb": yb, "ws": ws, "hs": hs, "z0": z0, "info": info,
          "colour": colour, "ports": ports, "inner": inner, "sea": sea, "edge": edge, "holes": holes, "centre": centre,
          "belt_cols": belt_cols, "lane_cells": lane_cells}
    # What the rest reads of either kind of space map: positions, terrains, each planet's disc.
    for pt in ports:
        pt["xy"], pt["out_xy"] = centre(pt["cell"]), centre(pt["out"])
        (x, z), (ox, oz) = pt["xy"], pt["out_xy"]
        pt["bxy"] = (x + (ox - x) * 0.3, z + (oz - z) * 0.3)  # buildings: towards the sea it opens on
    for c in sea:
        c["xy"], c["terrain"] = centre(c["cell"]), space_terrain(sp, c["cell"])
    sp["discs"] = []
    for ix0, iy0, n5 in holes:
        cx, cz = centre((ix0 + n5 // 2, iy0 + n5 // 2))
        half = max(ws / nx, hs / ny) * n5 / 2.0  # half the hole's side: the disc reaches its corners
        sp["discs"].append((cx, cz, int(half * 1.4142136) + 4))
    lane = sorted(c for c, kk in lane_cells.items() if kk == 0)
    sp["lane_start"] = info[lane[0]] if lane else None
    return sp


def space_terrain(sp, cell):
    """A space cell's naval terrain: a hyperlane, an asteroid belt in a belt column, else deep space."""
    if tuple(cell) in sp["lane_cells"]:
        return "space_hyperlane"
    return "space_asteroids" if cell[0] // 6 in sp["belt_cols"] else "space_deep"


def plan_space_map(band, map_w, z0, keys, next_id, free_colour):
    """A space map of the mod's own (--space-map, MODDING.md): band/map/provinces.bmp (24-bit, its width a
    multiple of 256 and at most the map's less 256, its height a multiple of 256), band/map/definition.csv
    (ids 1..n; sea provinces, lakes, and a land province in the middle of each planet's pocket),
    band/map/strategicregions/ (ids 1..m), band/planets.csv (key;name;...;centre_province;...;x;...;
    y_map;radius;centre_radius, y from the band's bottom). The planets of `keys` (one per copy, in its
    order) get their pocket's centre split into up to 8 hidden ports, wedges meeting in the middle (land,
    each its own state; its naval base on the sea it touches most; no lake in the middle: the game
    looks for a region's province at the average of its provinces' positions, NOTES.md V4); every
    other planet's centre is a lake. The band's provinces get new ids from next_id and colours of
    their own; lake tiles fill the map's east of it."""
    import itertools
    import math
    bmp = read_bmp(os.path.join(band, "map", "provinces.bmp"))
    wb, hs = bmp["w"], bmp["h"]
    if bmp["bpp"] != 24 or wb % 256 or hs % 256 or wb > map_w - 256:
        fail("--space-map: provinces.bmp must be 24-bit, its width a multiple of 256 up to %d, its height a multiple of 256 "
             "(it is %d x %d, %d bits)" % (map_w - 256, wb, hs, bmp["bpp"]))
    defs = [l.split(";") for l in read_text(os.path.join(band, "map", "definition.csv")).splitlines() if l.strip()]
    defs = [f for f in defs if f[0].strip().isdigit() and int(f[0]) > 0]
    kind = {int(f[0]): f[4] for f in defs}
    terrain = {int(f[0]): f[6] for f in defs}
    by_bgr = {bytes((int(f[3]), int(f[2]), int(f[1]))): int(f[0]) for f in defs}
    lines = read_text(os.path.join(band, "planets.csv")).splitlines()
    head = lines[0].split(";")
    planets = {}
    for line in lines[1:]:
        if line.strip():
            f = dict(zip(head, line.split(";")))
            planets[f["key"]] = f
    for key in keys:
        if key not in planets:
            fail("--space-planets: %s is not in %s (it has %s)" % (key, os.path.join(band, "planets.csv"), ", ".join(planets)))
    centres = {int(planets[key]["centre_province"]): k for k, key in enumerate(keys)}
    others = {int(f["centre_province"]) for key, f in planets.items() if key not in keys}

    # One pass over the band: each province's centroid, the centres' pixels.
    rows = [r[:wb * 3] for r in bmp["rows"]]
    acc = {}
    cpix = {c: [] for c in centres}
    runs = []
    for z, row in enumerate(rows):
        x = 0
        for bgr, run in itertools.groupby(row[i:i + 3] for i in range(0, wb * 3, 3)):
            n = sum(1 for _ in run)
            p = by_bgr.get(bgr)
            if p is None:
                fail("--space-map: provinces.bmp has a colour without a definition at (%d, %d)" % (x, z))
            a = acc.setdefault(p, [0.0, 0.0, 0])
            a[0] += n * (x + (n - 1) / 2.0 + 0.5)
            a[1] += n * (z + 0.5)
            a[2] += n
            if p in cpix:
                cpix[p].extend((xx, z) for xx in range(x, x + n))
            runs.append((p, x, n, z))
            x += n
    # Each province's position: its pixel nearest to its centroid (a position outside the province, e.g. a
    # weather position on a lake or in a concave zone's hollow, sends the game into a search that divides
    # by zero; NOTES.md V4).
    cen = {p: (a[0] / a[2], a[1] / a[2]) for p, a in acc.items()}
    best = {}
    for p, x, n, z in runs:
        cx, cz = cen[p]
        px = min(max(cx, x + 0.5), x + n - 0.5)
        px = int(px) + 0.5
        d = (px - cx) ** 2 + (z + 0.5 - cz) ** 2
        if p not in best or d < best[p][0]:
            best[p] = (d, px, z + 0.5)
    xy = {p: (b[1], z0 + b[2]) for p, b in best.items()}
    del runs

    # New ids and colours, in the band's order.
    newid, colour = {}, {}
    for f in defs:
        p = int(f[0])
        if p not in acc or p in centres:
            continue
        newid[p] = next_id
        colour[next_id] = free_colour(next_id * 7919)
        next_id += 1
    inner, ports, override = [], [], {}
    for c, k in sorted(centres.items(), key=lambda t: t[1]):
        pl = planets[keys[k]]
        px, pz = float(pl["x"]), float(pl["y_map"])
        cr = float(pl["centre_radius"])
        sector = {}
        for x, z in cpix[c]:
            dx, dz = x + 0.5 - px, z + 0.5 - pz
            s = int((math.atan2(dz, dx) % (2 * math.pi)) / (math.pi / 4)) % 8
            sector.setdefault(s, []).append((x, z))
        if -1 in sector:
            inner.append((next_id, k))
            colour[next_id] = free_colour(next_id * 7919)
            for x, z in sector[-1]:
                override[(x, z)] = next_id
            next_id += 1
        n = 0
        for s in range(8):
            if s not in sector:
                continue
            pid = next_id
            next_id += 1
            colour[pid] = free_colour(pid * 7919)
            touch = {}
            for x, z in sector[s]:
                override[(x, z)] = pid
                for xx, zz in ((x - 1, z), (x + 1, z), (x, z - 1), (x, z + 1)):
                    if 0 <= xx < wb and 0 <= zz < hs:
                        q = by_bgr[rows[zz][xx * 3:xx * 3 + 3]]
                        if kind.get(q) == "sea":
                            touch[q] = touch.get(q, 0) + 1
            if not touch:
                fail("--space-map: planet %s: a port without a sea next to it" % keys[k])
            out = max(touch, key=touch.get)
            sx = sum(x + 0.5 for x, _ in sector[s]) / len(sector[s])
            sz = sum(z + 0.5 for _, z in sector[s]) / len(sector[s])
            ix, iz = min(sector[s], key=lambda q: (q[0] + 0.5 - sx) ** 2 + (q[1] + 0.5 - sz) ** 2)
            at = (ix + 0.5, z0 + iz + 0.5)  # its pixel nearest its centroid: buildings and units there too
            ports.append({"id": pid, "k": k, "n": n, "sea_band": out, "xy": at, "out_xy": xy[out], "bxy": at})
            n += 1
    for pt in ports:
        pt["sea"] = newid[pt.pop("sea_band")]
    sea = [{"id": newid[p], "xy": xy[p], "terrain": terrain[p]} for p in newid if kind[p] == "sea"]
    lakes = [newid[p] for p in newid if kind[p] != "sea"]  # the band's lakes, and the other planets' centres
    edge = []
    for t in range(hs // 256):
        for col in range(wb // 256, map_w // 256):
            edge.append((next_id, t, col))
            colour[next_id] = free_colour(next_id * 7919)
            next_id += 1
    regions = []
    for path in sorted(glob.glob(os.path.join(band, "map", "strategicregions", "*.txt"))):
        text = read_text(path)
        provs = []
        for x in re.search(r"provinces\s*=\s*\{([^}]*)\}", re.sub(r"#[^\n]*", "", text)).group(1).split():
            p = int(x)
            if p in centres:  # the planet's zone holds its ports
                provs += [pt["id"] for pt in ports if pt["k"] == centres[p]] + [i for i, k in inner if k == centres[p]]
            elif p in newid:
                provs.append(newid[p])
        regions.append((int(re.search(r"\bid\s*=\s*(\d+)", text).group(1)), text, provs))
    # A zone in pieces (its provinces not all connected) is a map error the game stops at (NOTES.md V4).
    near = province_neighbours({"w": wb, "rows": rows}, by_bgr)
    back = {n: p for p, n in newid.items()}
    for bid, _, provs in regions:
        here = {back[n] for n in provs if n in back}
        if any(pt["id"] in provs for pt in ports):
            here |= {c for c, k in centres.items() if any(pt["id"] in provs for pt in ports if pt["k"] == k)}
        if not any(kind.get(p) == "sea" for p in here):
            continue  # lakes only (the game does not mind)
        start = next(iter(here))
        seen, todo = {start}, [start]
        while todo:
            for q in near.get(todo.pop(), ()):
                if q in here and q not in seen:
                    seen.add(q)
                    todo.append(q)
        if seen != here:
            fail("--space-map: zone %d is in pieces (%d of its %d provinces connected); the game stops at such a map"
                 % (bid, len(seen), len(here)))
    discs = []
    for key in keys:
        pl = planets[key]
        discs.append((float(pl["x"]), z0 + float(pl["y_map"]), int(math.ceil(float(pl["centre_radius"]))) + 1))
    lane_start = None
    if sea and discs:
        lanes = [c for c in sea if c["terrain"] == "space_hyperlane"]
        if lanes:
            cx, cz = discs[0][:2]
            lane_start = min(lanes, key=lambda c: (c["xy"][0] - cx) ** 2 + (c["xy"][1] - cz) ** 2)["id"]
    pos = {newid[p]: xy[p] for p in newid}
    pos.update((pt["id"], pt["xy"]) for pt in ports)
    pos.update((i, discs[k][:2]) for i, k in inner)
    return {"band": band, "pos": pos, "next_id": next_id, "ws": wb, "hs": hs, "z0": z0, "rows": rows, "by_bgr": by_bgr, "newid": newid,
            "override": override, "kind": kind, "terrain_of": terrain, "colour": colour, "ports": ports, "inner": inner,
            "sea": sea, "lakes": lakes, "edge": edge, "regions": regions, "discs": discs, "lane_start": lane_start,
            "planets": [planets[k] for k in keys], "others": others}


def space_map_rows(sp, map_w):
    """provinces.bmp rows (bottom-up) of a --space-map band: its provinces recoloured, the pockets split,
    the lake tiles east of it."""
    bgr = {}
    for old, p in sp["by_bgr"].items():
        if p in sp["newid"]:
            r, g, b = sp["colour"][sp["newid"][p]]
            bgr[old] = bytes((b, g, r))
    wb = sp["ws"]
    by_z = {}
    for (x, z), pid in sp["override"].items():
        by_z.setdefault(z, []).append((x, pid))
    rows = []
    for z, row in enumerate(sp["rows"]):
        out = bytearray(b"".join(bgr.get(row[i:i + 3], b"\0\0\0") for i in range(0, wb * 3, 3)))
        for x, pid in by_z.get(z, ()):
            r, g, b = sp["colour"][pid]
            out[x * 3:x * 3 + 3] = bytes((b, g, r))
        for pid, t, col in sp["edge"]:
            if t == z // 256:
                r, g, b = sp["colour"][pid]
                out += bytes((b, g, r)) * 256
        rows.append(bytes(out))
    return rows


def space_map_definitions(sp, continent):
    lines = []
    for p, pid in sp["newid"].items():
        r, g, b = sp["colour"][pid]
        if sp["kind"][p] == "sea":
            lines.append("%d;%d;%d;%d;sea;false;%s;0" % (pid, r, g, b, sp["terrain_of"][p]))
        else:
            lines.append("%d;%d;%d;%d;lake;false;lakes;0" % (pid, r, g, b))
    for pid, _ in sp["inner"]:
        r, g, b = sp["colour"][pid]
        lines.append("%d;%d;%d;%d;lake;false;lakes;0" % (pid, r, g, b))
    for pt in sp["ports"]:
        r, g, b = sp["colour"][pt["id"]]
        lines.append("%d;%d;%d;%d;land;true;plains;%d" % (pt["id"], r, g, b, continent))
    for pid, _, _ in sp["edge"]:
        r, g, b = sp["colour"][pid]
        lines.append("%d;%d;%d;%d;lake;false;lakes;0" % (pid, r, g, b))
    lines.sort(key=lambda l: int(l.split(";")[0]))
    return lines


def space_rows(sp, map_w):
    import bisect
    cache = {}
    rows = []
    for zl in range(sp["hs"]):
        iy = bisect.bisect_right(sp["yb"], zl) - 1
        t = zl // 256
        key = (iy, t)
        if key not in cache:
            row = bytearray()
            for ix in range(sp["nx"]):
                r, g, b = sp["colour"][sp["info"][(ix, iy)]]
                row += bytes((b, g, r)) * (sp["xb"][ix + 1] - sp["xb"][ix])
            r, g, b = sp["colour"][sp["edge"][t]]
            row += bytes((b, g, r)) * (map_w - sp["ws"])
            cache[key] = bytes(row)
        rows.append(cache[key])
    return rows


def space_definitions(sp, continent):
    lines = []
    for pid, k in sp["inner"]:
        r, g, b = sp["colour"][pid]
        lines.append("%d;%d;%d;%d;lake;false;lakes;0" % (pid, r, g, b))
    for pt in sp["ports"]:
        r, g, b = sp["colour"][pt["id"]]
        lines.append("%d;%d;%d;%d;land;true;plains;%d" % (pt["id"], r, g, b, continent))
    for c in sp["sea"]:
        r, g, b = sp["colour"][c["id"]]
        lines.append("%d;%d;%d;%d;sea;false;%s;0" % (c["id"], r, g, b, space_terrain(sp, c["cell"])))
    for pid in sp["edge"]:
        r, g, b = sp["colour"][pid]
        lines.append("%d;%d;%d;%d;lake;false;lakes;0" % (pid, r, g, b))
    lines.sort(key=lambda l: int(l.split(";")[0]))
    return lines


# --- The Death Star (NOTES.md U31): a small planet of its own, above the space band ------------------------

DS_TAG = "DST"           # its placeholder owner until it is handed over (never plays)
DS_W, DS_H = 1024, 512   # its rectangle: x 0..DS_W of a band DS_H high (the rest of the band lakes)
DS_CELL = 128            # its provinces: DS_W / DS_CELL x DS_H / DS_CELL cells
DS_HOLE = 3              # its hole in the space band (its 8 border cells its hangar docks)
# Its states, by rows of cells from the south: name and the rows.
DS_STATES = (("Thermal Exhaust Sector", (0,)), ("Southern Trench", (1,)), ("Northern Trench", (2,)), ("Superlaser Array", (3,)))
DS_HEIGHT, DS_DISH = 104, (640, 380, 48)  # its height (above the sea, 95), its dish (x, z, radius)


def plan_death_star(map_w, next_id, free_colour, gap):
    """The Death Star's band: `gap` rows of lake tiles, then DS_H rows: its provinces (x < DS_W) and lake
    tiles. Provinces bottom-up, ids from next_id."""
    lakes, provs = [], []
    for col in range(map_w // 256):                       # the gap below it
        lakes.append({"id": next_id, "rgb": free_colour(next_id * 7919), "row": -1, "col": col})
        next_id += 1
    for row in range(DS_H // 256):                        # beside it
        for col in range(DS_W // 256, map_w // 256):
            lakes.append({"id": next_id, "rgb": free_colour(next_id * 7919), "row": row, "col": col})
            next_id += 1
    for cy in range(DS_H // DS_CELL):
        for cx in range(DS_W // DS_CELL):
            provs.append({"id": next_id, "rgb": free_colour(next_id * 7919), "cell": (cx, cy)})
            next_id += 1
    return {"next_id": next_id, "lakes": lakes, "provs": provs, "gap": gap}


def death_star_rows(ds, map_w):
    """provinces.bmp rows (bottom-up) of the Death Star's band: its gap, then its rows."""
    def tile(rgb, n):
        r, g, b = rgb
        return bytes((b, g, r)) * n
    gap_row = b"".join(tile(l["rgb"], 256) for l in ds["lakes"] if l["row"] == -1)
    rows = [gap_row] * ds["gap"]
    by_cell = {p["cell"]: p for p in ds["provs"]}
    for z in range(DS_H):
        cy = z // DS_CELL
        row = b"".join(tile(by_cell[(cx, cy)]["rgb"], DS_CELL) for cx in range(DS_W // DS_CELL))
        row += b"".join(tile(l["rgb"], 256) for l in ds["lakes"] if l["row"] == z // 256)
        rows.append(row)
    return rows


def death_star_definitions(ds, continent):
    lines = ["%d;%d;%d;%d;lake;false;lakes;0" % ((l["id"],) + l["rgb"]) for l in ds["lakes"]]
    lines += ["%d;%d;%d;%d;land;false;urban;%d" % ((p["id"],) + p["rgb"] + (continent,)) for p in ds["provs"]]
    return sorted(lines, key=lambda l: int(l.split(";")[0]))


def death_star_texel(kind, x, z):
    """The Death Star's look at its map point (x, z): grey plating in panels, the equatorial trench, the
    superlaser dish. kind: height (0..255), colour (b, g, r, light)."""
    import math
    dx, dz, r = x - DS_DISH[0], z - DS_DISH[1], DS_DISH[2]
    d = math.sqrt(dx * dx + dz * dz)
    trench = abs(z - DS_H / 2.0) < 6
    groove = x % 32 < 2 or z % 32 < 2
    if kind == "height":
        if d < r:
            return int(DS_HEIGHT - 6 * (1 - (d / r) ** 2))
        if d < r + 4:
            return DS_HEIGHT + 2
        return DS_HEIGHT - 5 if trench else DS_HEIGHT - 1 if groove else DS_HEIGHT
    shade = 92 + ((x // 32 * 7 + z // 32 * 13) % 5) * 4         # each panel its own grey
    light = 0
    if d < r:
        shade = 120 + int(20 * (d / r))
    elif d < r + 4:
        shade = 60
    elif trench:
        shade, light = 36, 255 if x % 12 < 2 else 0              # the trench, lit along it
    elif groove:
        shade = 66
    elif (x * 31 + z * 17) % 97 == 0:
        light = 255                                               # windows
    return (shade + 4, shade + 2, shade, light)


def paint_death_star_bmp(name, rows, w, scale, band_rows, gap_value):
    """The Death Star's rows (the last band_rows of a bottom-up BMP) of heightmap, terrain and rivers."""
    value = {"terrain": lambda x, z: 13, "rivers": lambda x, z: 255,
             "heightmap": lambda x, z: death_star_texel("height", x, z)}.get(name)
    if value is None:
        return
    n = len(rows)
    xs = int(DS_W * scale)
    for i in range(band_rows):
        z = i / scale
        row = bytearray(rows[n - band_rows + i])
        row[:xs] = bytes(value(int(x / scale), int(z)) for x in range(xs))
        rows[n - band_rows + i] = bytes(row)


def paint_death_star_colormap(level, row_bytes, scale, band_rows):
    """The colour map's (BGRA, top-down) Death Star rows: the first band_rows."""
    xs = int(DS_W * scale)
    for i in range(band_rows):
        z = DS_H - 1 - i / scale          # top-down: the first row is the band's north
        row = bytearray()
        for x in range(xs):
            row += bytes(death_star_texel("colour", int(x / scale), int(z)))
        level[i * row_bytes:i * row_bytes + xs * 4] = row


SPACE_WEATHER = """	weather={
		period={
			between={ 0.0 30.11 }
			temperature={ -20.0 -20.0 }
			no_phenomenon=1.000
			rain_light=0.000
			rain_heavy=0.000
			snow=0.000
			blizzard=0.000
			arctic_water=0.000
			mud=0.000
			sandstorm=0.000
			min_snow_level=0.000
		}
	}
"""


def region_text(rid, name, provinces, naval_terrain=None):
    return "strategic_region={\n\tid=%d\n\tname=\"%s\"\n\tprovinces={\n\t\t%s\n\t}\n%s%s}\n" % (
        rid, name, " ".join(str(p) for p in provinces),
        "\tnaval_terrain=%s\n" % naval_terrain if naval_terrain else "", SPACE_WEATHER)


def find_blocks(items, key, out):
    """Every block named key anywhere in a parsed tree."""
    for k, _, v in items:
        if isinstance(v, list):
            if k == key:
                out.append(v)
            find_blocks(v, key, out)
    return out


def write_space_content(out, game, sp, tags, loc):
    """Spaceship hulls and units (copies of vanilla's light, cruiser and heavy hulls and their ships under
    space_ names, available from the start), the spaceport (a very expensive state building) and the
    weekly script that gives each spaceport a hidden port of its planet (owner and naval base in step)."""
    hulls = (("light", "Light"), ("cruiser", "Cruiser"), ("heavy", "Heavy"))
    for hull, label in hulls:
        src = os.path.join(game, "common", "units", "equipment", "ship_hull_%s.txt" % hull)
        tree = parse(read_text(src))
        eq = get(tree, "equipments") or []
        keep = []
        base = "ship_hull_" + hull
        for k, o, v in eq:
            if k == base or (k and re.fullmatch(re.escape(base) + r"_\d+", k)):
                v = [x for x in v if x[0] != "alias"]  # vanilla's hull keeps its alias (e.g. destroyer)
                if k != base:
                    v = [x for x in v if x[0] != "active"] + [("active", "=", "yes")]
                keep.append((k, o, v))
        text = "\n".join(dump([("equipments", "=", keep)])) + "\n"
        # Space is huge next to a sea (one cell of about 96 pixels is about 680 km at vanilla's
        # MAP_SCALE_PIXEL_TO_KM 7.114): ten times vanilla's naval range, so a spaceship's missions
        # reach the other planet (vanilla's 2000 km is about three cells).
        text = re.sub(r"(\bnaval_range\s*=\s*)(\d+(?:\.\d+)?)", lambda m: m.group(1) + "%g" % (float(m.group(2)) * 10), text)
        text = re.sub(r"\bship_hull_" + hull + r"\b", "space_hull_" + hull, text)
        text = re.sub(r"\bship_hull_" + hull + r"_(\d+)\b", r"space_hull_" + hull + r"_\1", text)
        write_text(os.path.join(out, "common", "units", "equipment", "space_hull_%s.txt" % hull), text)
        n = len([k for k, _, _ in keep if k != base])
        loc.append(' space_hull_%s:0 "%s Space Hull"' % (hull, label))
        loc.append(' space_hull_%s_desc:0 "A %s hull for ships in space."' % (hull, label.lower()))
        for i in range(1, n + 1):
            for suffix, text_ in (("", "%s Space Hull %d"), ("_short", "%s Space Hull %d")):
                loc.append(' space_hull_%s_%d%s:0 "%s"' % (hull, i, suffix, text_ % (label, i)))
            loc.append(' space_hull_%s_%d_desc:0 "A %s hull for ships in space."' % (hull, i, label.lower()))
    # The hangar: any spaceship with a slot for it (cruiser and heavy hulls' custom slots) becomes a
    # carrier for planes (the game's carrier test reads the design's type: add_equipment_type): the
    # game's own carrier planes fly from it, as from a sea carrier, a land air base or the Death Star's.
    write_text(os.path.join(out, "common", "units", "equipment", "modules", "hoi4_loader_space_hangar.txt"),
               "equipment_modules = {\n\tspace_hangar = {\n\t\tabbreviation = \"hng\"\n\t\tcategory = ship_airplane_launcher\n"
               "\t\tgfx = ship_airplane_launcher_1\n\t\tadd_equipment_type = carrier\n\t\tadd_stats = {\n\t\t\tcarrier_size = 1\n"
               "\t\t\tbuild_cost_ic = 300\n\t\t}\n\t}\n}\n")
    loc.append(' space_hangar:0 "Space Hangar"')
    loc.append(' space_hangar_desc:0 "Room for 10 carrier planes."')
    for unit, label in (("destroyer", "Space Destroyer"), ("light_cruiser", "Space Cruiser"), ("battleship", "Space Battleship")):
        tree = parse(read_text(os.path.join(game, "common", "units", unit + ".txt")))
        subs = get(tree, "sub_units") or []
        keep = [("space_" + k, o, v) for k, o, v in subs if k == unit]
        text = "\n".join(dump([("sub_units", "=", keep)])) + "\n"
        text = re.sub(r"\bship_hull_(light|cruiser|heavy)\b", r"space_hull_\1", text)
        write_text(os.path.join(out, "common", "units", "space_%s.txt" % unit), text)
        loc.append(' space_%s:0 "%s"' % (unit, label))
        loc.append(' space_%s_desc:0 "A warship built for space."' % unit)
        for what in ("training", "mission", "combat"):
            loc.append(' modifier_experience_gain_space_%s_%s_factor:0 "%s experience gain from %s"' % (unit, what, label, what))
    # The hyper engines (one per hull's engine slot) and the technology that unlocks them.
    mods = ["equipment_modules = {"]
    for h, cost in (("light", "0.2"), ("cruiser", "0.2"), ("heavy", "0.15")):
        mods += ["\tspace_hyper_engine_%s = {" % h, "\t\tabbreviation = \"hyp\"", "\t\tcategory = %s_ship_engine" % h,
                 "\t\tsfx = sfx_ui_sd_module_engine", "\t\tadd_stats = {", "\t\t\tfuel_consumption = 7", "\t\t}",
                 "\t\tmultiply_stats = {", "\t\t\tnaval_speed = 0.10", "\t\t\tbuild_cost_ic = %s" % cost, "\t\t}",
                 "\t\tcan_convert_from = {", "\t\t\tmodule_category = %s_ship_engine" % h, "\t\t\tconvert_cost_ic = 300", "\t\t}",
                 "\t}"]
        loc.append(' space_hyper_engine_%s:0 "Hyper Engine"' % h)
        loc.append(' space_hyper_engine_%s_desc:0 "Lets the ship race through hyperlanes."' % h)
    mods.append("}")
    write_text(os.path.join(out, "common", "units", "equipment", "modules", "hoi4_loader_space_modules.txt"), "\n".join(mods) + "\n")
    # The ship designer (Man the Guns): it draws a hull by its archetype's window
    # equipment_designer_<archetype>; the space hulls get vanilla's layouts under their names (the same
    # slots), and the hyper engines an icon (vanilla's best engine's).
    for hull, _ in hulls:
        src = os.path.join(game, "interface", "equipmentdesigner", "ships", "ship_hull_%s.gui" % hull)
        if not os.path.isfile(src):
            fail("%s missing: the ship designer's layout of the %s hull" % (src, hull))
        gui = read_text(src)
        name = 'name = "equipment_designer_ship_hull_%s"' % hull
        if gui.count(name) != 1:
            fail("%s: expected one window %s" % (src, name))
        gui = gui.replace(name, 'name = "equipment_designer_space_hull_%s"' % hull)
        write_text(os.path.join(out, "interface", "equipmentdesigner", "ships", "space_hull_%s.gui" % hull), gui)
    icons = ["spriteTypes = {"]
    for h in ("light", "cruiser", "heavy"):
        icons += ["\tspriteType = {", "\t\tname = \"GFX_SMI_space_hyper_engine_%s\"" % h,
                  "\t\ttextureFile = \"gfx/interface/equipmentdesigner/naval/modules/icons/engine_icn_4.dds\"", "\t}"]
    icons.append("}")
    write_text(os.path.join(out, "interface", "hoi4_loader_space_modules.gfx"), "\n".join(icons) + "\n")
    # The hyper engines' speed in the hyperlanes (hoi4_loader's terrain_speed): a ship with one three
    # times as fast, any other at a quarter; a fleet at its slowest ship's.
    write_text(os.path.join(out, "common", "hoi4_loader_terrain_speed", "hoi4_loader_space_speed.txt"),
               "# Ships' speed in the hyperlanes (hoi4_loader terrain_speed, MODDING.md).\n"
               "space_hyperlane = {\n\tnaval_speed = -0.75\n\tmodules = {\n"
               "\t\tspace_hyper_engine_light = 2.0\n\t\tspace_hyper_engine_cruiser = 2.0\n\t\tspace_hyper_engine_heavy = 2.0\n"
               "\t}\n}\n")
    write_text(os.path.join(out, "common", "technologies", "hoi4_loader_space_technologies.txt"),
               "technologies = {\n\tspace_hyper_drive = {\n\t\tenable_equipment_modules = {\n"
               "\t\t\tspace_hyper_engine_light\n\t\t\tspace_hyper_engine_cruiser\n\t\t\tspace_hyper_engine_heavy\n\t\t}\n"
               "\t\tresearch_cost = 2\n\t\tstart_year = 1936\n\t\tfolder = {\n\t\t\tname = mtgnavalfolder\n"
               "\t\t\tposition = { x = 14 y = 0 }\n\t\t}\n\t\tcategories = {\n\t\t\tnaval_equipment\n\t\t}\n"
               "\t\tai_will_do = {\n\t\t\tfactor = 1\n\t\t}\n\t}\n}\n")
    loc.append(' space_hyper_drive:0 "Hyper Drive"')
    loc.append(' space_hyper_drive_desc:0 "Hyper engines for spaceships: fast travel through hyperlanes."')
    write_text(os.path.join(out, "common", "buildings", "hoi4_loader_space_buildings.txt"),
               "buildings = {\n\tspace_port = {\n\t\tbase_cost = 40000\n\t\ticon_frame = 6\n\t\tvalue = 1\n\t\ttags = { }\n"
               "\t\tinfrastructure_construction_effect = yes\n\t\tlevel_cap = {\n\t\t\tstate_max = 1\n\t\t\tshares_slots = yes\n\t\t}\n\t}\n}\n")
    loc.append(' space_port:0 "Spaceport"')
    loc.append(' space_port_plural:0 "Spaceports"')
    loc.append(' space_port_desc:0 "Launches spaceships from this state: its country can deploy, base and repair spaceships at the planet. Very expensive."')
    # The script: per planet, pair every spaceport with a free hidden port of that planet; free the
    # ports of spaceports that are gone; keep each port's owner and naval base in step.
    base_10, base_0 = [], []
    for pt in sp["ports"]:
        for lst, lvl in ((base_10, 10), (base_0, 0)):
            lst.append("\t%s = {\n\t\tlimit = { state = %d }\n\t\tset_building_level = { type = naval_base level = %d province = %d instant_build = yes }\n\t}\n"
                       % ("if" if not lst else "else_if", pt["state"], lvl, pt["id"]))
    eff = ["hl_space_port_base_on = {\n" + "".join(base_10) + "}\n", "hl_space_port_base_off = {\n" + "".join(base_0) + "}\n"]
    sync = []
    for k in range(len(tags)):
        sync.append("""	# Planet %(k)d: ports whose spaceport is gone go free.
	every_state = {
		limit = { has_state_flag = hl_port_%(k)d has_variable = hl_port_of var:hl_port_of = { space_port < 1 } }
		var:hl_port_of = { clear_variable = hl_port }
		clear_variable = hl_port_of
		hl_space_port_base_off = yes
	}
	# Spaceports without a port get a free one of their planet.
	every_state = {
		limit = { has_state_flag = hl_planet_%(k)d space_port > 0 NOT = { has_variable = hl_port } }
		random_state = {
			limit = { has_state_flag = hl_port_%(k)d NOT = { has_variable = hl_port_of } }
			set_variable = { hl_port_of = PREV }
			PREV = { set_variable = { hl_port = PREV } }
		}
	}
""" % {"k": k})
    sync.append("""	# Every paired port: its spaceport's owner, a naval base.
	every_state = {
		limit = { has_state_flag = hl_port has_variable = hl_port_of }
		owner = { save_event_target_as = hl_port_owner }
		if = {
			limit = { var:hl_port_of = { NOT = { is_owned_by = event_target:hl_port_owner } } }
			var:hl_port_of = { owner = { transfer_state = PREV.PREV } }
		}
		hl_space_port_base_on = yes
	}
""")
    eff.append("hl_space_port_sync = {\n" + "".join(sync) + "}\n")
    write_text(os.path.join(out, "common", "scripted_effects", "hoi4_loader_space_effects.txt"), "\n".join(eff))
    write_text(os.path.join(out, "common", "on_actions", "hoi4_loader_space_on_actions.txt"),
               "on_actions = {\n\ton_weekly = {\n\t\teffect = {\n\t\t\trandom_country = { hl_space_port_sync = yes }\n\t\t}\n\t}\n}\n")
    belts = lanes = 0
    for n, (rid, cells) in enumerate(sp["zones"] if "band" not in sp else ()):  # a band names its own
        if cells[0]["terrain"] == "space_hyperlane":
            lanes += 1
            loc.append(' SPACE_ZONE_%d:0 "Hyperlane %d"' % (n + 1, lanes))
        elif cells[0]["terrain"] == "space_asteroids":
            belts += 1
            loc.append(' SPACE_ZONE_%d:0 "Asteroid Belt %d"' % (n + 1, belts))
        else:
            loc.append(' SPACE_ZONE_%d:0 "Space Zone %d"' % (n + 1, n + 1))
    sp["terrains"] = write_space_terrain(out, game, loc, sp.get("band"))
    for k, tag in enumerate(tags):
        loc.append(' SPACE_ORBIT_%s:0 "Orbit of Earth %s"' % (tag, chr(ord("A") + k)))
    for pt in sp["ports"]:
        if pt["k"] < len(tags):
            loc.append(' STATE_%d:0 "Spaceport Dock %d (Earth %s)"' % (pt["state"], pt["n"] + 1, chr(ord("A") + pt["k"])))
        else:
            loc.append(' STATE_%d:0 "Death Star Hangar %d"' % (pt["state"], pt["n"] + 1))
    loc.append(' space:0 "Space"')


SPACE_UNITS = ("space_destroyer", "space_light_cruiser", "space_battleship")


def write_space_terrain(out, game, loc, band=None):
    """Three naval terrains for the space map (vanilla's terrain file with them added; a strategic
    region picks one with naval_terrain, its provinces' terrain in definition.csv is the same): deep
    space; asteroid belts, where spaceships fight worse and are harder to see; hyperlanes (ships with a
    hyper engine are meant to race through them: the speed is the loader's part, not terrain data).
    With a --space-map (band), its own terrains too. Returns the space terrains' names."""
    text = read_text(os.path.join(game, "common", "terrain", "00_terrain.txt"))
    m = re.search(r"categories\s*=\s*\{", text)
    if not m:
        fail("common/terrain/00_terrain.txt: no categories block")
    def effects(units, movement, attack):
        return "".join("\t\t%s = {\n\t\t\tunits = {\n\t\t\t\tmovement = %s\n%s\t\t\t}\n\t\t}\n"
                       % (u, movement, "\t\t\t\tattack = %s\n\t\t\t\tdefence = %s\n" % (attack, attack) if attack else "")
                       for u in units)
    slow = effects(SPACE_UNITS, "-0.3", "-0.1")
    lane = ""
    added = ("\n\tspace_deep = {\n\t\tnaval_terrain = yes\n\t\tcolor = { 10 10 40 }\n\t\tmovement_cost = 1.0\n"
             "\t\tis_water = yes\n\t\tsound_type = sea\n\t\tminimum_seazone_dominance = 250\n\t}\n"
             "\n\tspace_asteroids = {\n\t\tnaval_terrain = yes\n\t\tcolor = { 90 80 70 }\n\t\tmovement_cost = 1.0\n"
             "\t\tis_water = yes\n\t\tsound_type = sea\n" + slow +
             "\t\tnavy_visibility = -0.3\n\t\tpositioning = -0.15\n\t\tminimum_seazone_dominance = 100\n\t}\n"
             "\n\tspace_hyperlane = {\n\t\tnaval_terrain = yes\n\t\tcolor = { 120 60 200 }\n\t\tmovement_cost = 1.0\n"
             "\t\tis_water = yes\n\t\tsound_type = sea\n" + lane +
             "\t\tminimum_seazone_dominance = 100\n\t}\n")
    ours = re.findall(r"^\t(\w+) = \{", added, re.M)
    terrains = list(ours)
    if band:
        # A --space-map's own terrains (its terrain_categories.txt: blocks for the categories), those the
        # generator does not define; their speeds (common/hoi4_loader_terrain_speed/) and names likewise.
        extra = read_text(os.path.join(band, "terrain_categories.txt"))
        for name, body in re.findall(r"^\t(\w+)\s*=\s*\{(.*?)^\t\}", extra, re.M | re.S):
            if name not in ours:
                added += "\n\t%s = {%s\t}\n" % (name, body)
                terrains.append(name)
        speeds = []
        for path in sorted(glob.glob(os.path.join(band, "common", "hoi4_loader_terrain_speed", "*.txt"))):
            for name, body in re.findall(r"^(\w+)\s*=\s*\{(.*?)^\}", read_text(path), re.M | re.S):
                if name not in ours:
                    speeds.append("%s = {%s}\n" % (name, body))
        if speeds:
            write_text(os.path.join(out, "common", "hoi4_loader_terrain_speed", "hoi4_loader_space_map_speed.txt"),
                       "# The space map's own terrain speeds (from --space-map).\n" + "\n".join(speeds))
        for path in sorted(glob.glob(os.path.join(band, "localisation", "english", "*.yml"))):
            for line in read_text(path).splitlines():
                mm = re.match(r"\s*([\w.]+):\d*\s", line)
                if not mm:
                    continue
                key = mm.group(1)
                z = re.fullmatch(r"STRATEGICREGION_(\d+)", key)
                if z:  # the band's zone names
                    loc.append(" " + line.strip().replace(key, "SPACE_ZONE_%s" % z.group(1), 1))
                elif re.sub(r"_desc$", "", key) not in ours:
                    loc.append(" " + line.strip())
    write_text(os.path.join(out, "common", "terrain", "00_terrain.txt"), text[:m.end()] + added + text[m.end():])
    loc.append(' space_deep:0 "Deep Space"')
    loc.append(' space_deep_desc:0 "The empty space between the worlds."')
    loc.append(' space_asteroids:0 "Asteroid Belt"')
    loc.append(' space_asteroids_desc:0 "A field of rocks: spaceships move and fight slower here, and are harder to spot."')
    loc.append(' space_hyperlane:0 "Hyperlane"')
    loc.append(' space_hyperlane_desc:0 "A corridor of folded space: ships with a hyper engine race through it, others crawl."')
    return terrains


def write_space_tab(out, game, loc):
    """The spaceships' production tab (hoi4_loader's production_tabs): the space hulls in a tab of their
    own, out of the naval tab, and its button in the production view (vanilla's file, the button in the
    free place of the top row at x = 265, with the naval button's picture)."""
    hulls = "space_hull_light space_hull_cruiser space_hull_heavy"
    write_text(os.path.join(out, "common", "hoi4_loader_production_tabs", "hoi4_loader_space_tabs.txt"),
               "# The spaceships' production tab (hoi4_loader production_tabs, MODDING.md).\n"
               "hl_space_ships = {\n\tbutton = hl_space_tab_button\n\tglow = hl_space_tab_button_glow\n\tadd = { %s }\n}\n"
               "naval = {\n\tremove = { %s }\n}\n" % (hulls, hulls))
    src = os.path.join(game, "interface", "countryproductionlineview.gui")
    text = read_text(src)
    anchor = re.search(r'\n([ \t]*)buttonType = \{\s*\n\s*name = "naval_repair_button"', text)
    if not anchor:
        fail("%s: the naval repair button was not found (the spaceships' tab button goes before it)" % src)
    ind = anchor.group(1)
    block = ("\n{i}buttonType = {{\n{i}\tname = \"hl_space_tab_button\"\n{i}\tposition = {{ x=265 y=122 }}\n"
             "{i}\tspriteType =\"GFX_add_prod_naval_line\"\n{i}\tpdx_tooltip = \"HL_SPACE_TAB\"\n{i}\tclicksound = click_checkbox\n{i}}}\n"
             "\n{i}iconType = {{\n{i}\tname = \"hl_space_tab_button_glow\"\n{i}\tposition = {{ x = 268 y = 123 }}\n"
             "{i}\tspriteType = \"GFX_prod_new_equipment_glow\"\n{i}\talwaystransparent = yes\n{i}}}\n").format(i=ind)
    text = text[:anchor.start()] + block + text[anchor.start():]
    write_text(os.path.join(out, "interface", "countryproductionlineview.gui"), text)
    loc.append(' HL_SPACE_TAB:0 "Spaceships\\nAdd a production line for ships built for space."')


def write_equipment_bonus_enum(out, game):
    """Vanilla's common/script_enums.txt with the mod's equipment added to script_enum_equipment_bonus_type
    (the game's list of what equipment_bonus takes: it logs every equipment missing from it, and every
    equipment_bonus naming one). A mod replaces the whole file."""
    names = []
    folder = os.path.join(out, "common", "units", "equipment")
    for f in sorted(os.listdir(folder)):
        if f.endswith(".txt"):
            for k, _, v in parse(read_text(os.path.join(folder, f))):
                if k == "equipments" and isinstance(v, list):
                    names += [k2 for k2, _, _ in v if k2]
    text = read_text(os.path.join(game, "common", "script_enums.txt"))
    m = re.search(r"script_enum_equipment_bonus_type\s*=\s*\{", text)
    if not m:
        fail("no script_enum_equipment_bonus_type in vanilla's script_enums.txt")
    add = "\n\t# hoi4_loader planets test\n" + "".join("\t%s\n" % n for n in names)
    write_text(os.path.join(out, "common", "script_enums.txt"), text[:m.end()] + add + text[m.end():])


def write_space_map_mode(out, game, loc):
    """The space map mode's button (hoi4_loader ship_domains' map_mode): in the map mode bar's window,
    left of the naval map mode's big button, with a glow while it is on (a window around the glow: the
    loader shows and hides windows of the bar; vanilla's file with both added before its bottom
    background)."""
    src = os.path.join(game, "interface", "mapmodes_interface.gui")
    text = read_text(src)
    anchor = re.search(r'\n([ \t]*)iconType = \{\s*\n\s*name = "map_modes_bottom_bg"', text)
    if not anchor:
        fail("%s: the map mode bar's bottom background was not found (the space map mode's button goes before it)" % src)
    ind = anchor.group(1)
    block = ("\n{i}buttonType = {{\n{i}\tname = \"hl_space_map_mode_button\"\n{i}\tposition = {{ x=508 y=86 }}\n"
             "{i}\tspriteType =\"GFX_add_prod_naval_line\"\n"
             "{i}\tclicksound = ui_mapmode_strategic_navy\n{i}\toversound = ui_menu_over\n{i}}}\n"
             "\n{i}containerWindowType = {{\n{i}\tname = \"hl_space_map_mode_glow\"\n{i}\tposition = {{ x = 511 y = 85 }}\n"
             "{i}\tsize = {{ width = 60 height = 40 }}\n{i}\tclipping = no\n{i}\thide = yes\n"
             "{i}\ticonType = {{\n{i}\t\tname = \"hl_space_map_mode_glow_icon\"\n{i}\t\tposition = {{ x = 0 y = 0 }}\n"
             "{i}\t\tspriteType = \"GFX_prod_new_equipment_glow\"\n{i}\t\talwaystransparent = yes\n{i}\t}}\n{i}}}\n").format(i=ind)
    text = text[:anchor.start()] + block + text[anchor.start():]
    # The naval button's unselected look, over it in each layout of the bar (shown while the space mode
    # is on: the game would show the naval button selected): its deselected sprite, the naval frame.
    out_text, pos, count = [], 0, 0
    for m in re.finditer(r'buttonType = \{\s*\n\s*name = "mapmode_button_2_s"', text):
        depth, i = 0, text.index("{", m.start())
        while True:
            depth += {"{": 1, "}": -1}.get(text[i], 0)
            i += 1
            if depth == 0:
                break
        block_s = text[m.start():i]
        where = re.search(r"position = \{[^}]*\}", block_s)
        ind = re.search(r"\n([ \t]*)$", text[:m.start()]).group(1)
        out_text.append(text[pos:i])
        out_text.append(("\n{i}buttonType = {{\n{i}\tname = \"hl_space_naval_button\"\n{i}\t{p}\n"
                         "{i}\tquadTextureSprite = \"GFX_mapmode_buttons_deselected_big\"\n{i}\tframe = 3\n"
                         "{i}\tclicksound = ui_mapmode_strategic_navy\n{i}\toversound = ui_menu_over\n{i}\thide = yes\n{i}}}").format(
            i=ind, p=where.group(0)))
        pos = i
        count += 1
    if not count:
        fail("%s: no mapmode_button_2_s (the naval button's unselected look goes after it)" % src)
    text = "".join(out_text) + text[pos:]
    write_text(os.path.join(out, "interface", "mapmodes_interface.gui"), text)
    # Its tooltip is the naval button's, its keys read as KEY_space (ship_domains).
    loc.extend([
        ' MAPMODE_STRATEGIC_NAVY_space:0 "\u00a7HSpace\u00a7! map mode"',
        ' MAPMODE_STRATEGIC_NAVY_DESCRIPTION_space:0 "Shows the space zones and what your space fleets are doing '
        'there: the space theaters, their fleets and missions. \\nThe planets\' seas are greyed out."',
        ' MAP_MODE_CLICK_INFO_space:0 "\u00a7GClick\u00a7! to change map mode \\n\u00a7GClick\u00a7! again to leave it"',
        ' SHORTCUT_space:0 ""',
    ])


def write_space_domain(out, loc, terrains):
    """The spaceships' domain (hoi4_loader's ship_domains): the space hulls, their bases on the space
    continent (the hidden spaceport docks), its waters (the space terrains). Built spaceships go only to
    the docks and space fleets, regular ships never there, and the two never share a task force or
    fleet; the map tooltip over space reads the keys below (KEY_space) instead of the navy's. Planes are
    of no domain: they fly from any air base and carrier, on a planet or in space (open_air_bases)."""
    write_text(os.path.join(out, "common", "hoi4_loader_ship_domains", "hoi4_loader_space_domain.txt"),
               "# The spaceships' domain (hoi4_loader ship_domains, MODDING.md).\n"
               "space = {\n\tarchetypes = { space_hull_light space_hull_cruiser space_hull_heavy }\n\tcontinents = { space }\n"
               "\tterrains = { " + " ".join(terrains) + " }\n\topen_air_bases = yes\n"
               "\tleader_flag = space_admiral\n"
               "\tmap_mode = { button = hl_space_map_mode_button glow = hl_space_map_mode_glow naval_look = hl_space_naval_button }\n}\n")
    loc.extend([
        ' MINIMUM_SEAZONE_DOMINANCE_NEEDED_space:0 "This space zone needs at least $VALUE|0Y$ \u00a3naval_dominance_texticon\u00a3 '
        '\u00a7HSpace Dominance\u00a7! to count as under friendly control."',
        ' NAVAL_DOMINANCE_CONTESTED_space:0 "\u00a7YContested space\u00a7!"',
        ' NAVAL_DOMINANCE_CURRENT_VALUE_space:0 "Control ratio: $RATIO|%2G$\\nCurrent space dominance: '
        '\u00a3naval_dominance_texticon\u00a3$CURRENT|0Y$"',
        ' NAVAL_DOMINANCE_BASE_space:0 "- Base value from spaceships on \u00a7YPatrol Missions\u00a7!: '
        '\u00a3naval_dominance_texticon\u00a3 $VALUE|0Y$"',
        ' SEAZONE_MINIMUM_DOMINANCE_space:0 "Minimum \u00a3naval_dominance_texticon\u00a3 for space control: $VALUE|H0$"',
        ' CONVOY_DOMINANCE_COST_REDUCTION_EXPLANATION_space:0 "\u00a3naval_dominance_texticon\u00a3 \u00a7YSpace Dominance\u00a7! '
        'keeps the routes between the worlds open. \\n"',
        ' NAVAL_CONTROL_RATIO_MARKER_TOOLTIP_space:0 "\u00a7HSpace Dominance\u00a7!\\nWe need a control ratio of \u00a7Y60%\u00a7! '
        'or more to count a space zone as fully under friendly control."',
    ])


def write_stage_test_image(path):
    """A test picture for a planet's stage: a half-built station (a lattice of girders, half plated),
    transparent around it."""
    import space_mod
    Image = space_mod.Image
    from PIL import ImageDraw
    n = 512
    img = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    c, r = n / 2, n / 2 - 8
    d.pieslice([c - r, c - r, c + r, c + r], 200, 340, fill=(120, 124, 130, 255))          # the plated part
    d.ellipse([c - r, c - r, c + r, c + r], outline=(150, 154, 160, 255), width=6)         # the frame
    for k in range(1, 8):                                                                  # latitude rings
        y = c - r + 2 * r * k / 8
        half = (r * r - (y - c) ** 2) ** 0.5
        d.line([c - half, y, c + half, y], fill=(110, 114, 120, 255), width=3)
    for k in range(1, 8):                                                                  # meridians
        w = r * abs(k - 4) / 4
        d.ellipse([c - w, c - r, c + w, c + r], outline=(110, 114, 120, 255), width=3)
    d.ellipse([c + r * 0.25, c - r * 0.55, c + r * 0.65, c - r * 0.15], outline=(170, 174, 180, 255), width=5)  # the dish
    os.makedirs(os.path.dirname(path), exist_ok=True)
    img.save(path)


def write_space_tests(out, loc, tags, extra=()):
    """Test decisions (any country, always): create a spaceship and a regular destroyer, as a dockyard
    would deliver them (ship_domains puts the spaceship at a spaceport dock, the destroyer at a naval
    base at sea, even though the docks are the country's best bases)."""
    write_text(os.path.join(out, "common", "decisions", "categories", "hl_space_test_categories.txt"),
               "hl_space_tests = {\n\ticon = generic_naval\n\tallowed = { always = yes }\n}\n")
    tests = (("hl_test_create_spaceship", "create_ship = { type = space_hull_light_1 equipment_variant = \"Orbital Frigate\" creator = ROOT }",
              "Test: build a spaceship", "Creates an Orbital Frigate as a dockyard would deliver it: at a spaceport dock."),
             ("hl_test_create_destroyer", "create_ship = { type = ship_hull_light_1 equipment_variant = \"Test Destroyer\" creator = ROOT }",
              "Test: build a destroyer", "Creates a regular destroyer as a dockyard would deliver it: at a naval base at sea, never at a dock."),
             ("hl_test_create_hyper", "create_ship = { type = space_hull_light_1 equipment_variant = \"Hyper Frigate\" creator = ROOT }",
              "Test: build a hyper frigate", "Creates a Hyper Frigate: an Orbital Frigate (a Space Destroyer) with the hyper engine."),
             ("hl_test_lane_race", "if = { limit = { tag = %s } load_oob = \"%s_lane_test\" }" % (tags[0], tags[0]),
              "Test: hyperlane race", "Places two fleets at the first hyperlane's west end: one Hyper Frigate, one Orbital "
              "Frigate. Give both a patrol in the lane's last zone and see which arrives first."),
             ("hl_test_create_hangar", "create_ship = { type = space_hull_cruiser_1 equipment_variant = \"Hangar Cruiser\" creator = ROOT }",
              "Test: build a hangar cruiser", "Creates a Hangar Cruiser (an Orbital Cruiser with three Space Hangars): room for 30 carrier planes."),
             ("hl_test_space_admiral", "create_navy_leader = { name = \"Space Admiral Vega\" skill = 3 attack_skill = 3 "
              "defense_skill = 3 maneuvering_skill = 3 coordination_skill = 3 } random_navy_leader = { limit = { NOT = { "
              "has_character_flag = space_admiral } } set_character_flag = space_admiral }",
              "Test: a space admiral", "Hires an admiral and makes one of your admirals without the mark a space admiral "
              "(the hidden character flag space_admiral): only space fleets take it, and space fleets take only space admirals."),
             ("hl_test_planet_hide", "if = { limit = { has_global_flag = hl_test_planet_hidden } clr_global_flag = hl_test_planet_hidden } "
              "else = { set_global_flag = hl_test_planet_hidden }",
              "Test: hide or show the last planet", "Sets or clears the global flag hl_test_planet_hidden: the last planet "
              "(hidden_by) disappears from the space map, or comes back."),
             ("hl_test_death_star", "if = { limit = { NOT = { has_global_flag = hl_death_star_project } } "
              "set_global_flag = hl_death_star_project set_global_flag = { flag = hl_death_star_stage value = 1 } } "
              "else_if = { limit = { has_global_flag = { flag = hl_death_star_stage value = 1 } } "
              "set_global_flag = { flag = hl_death_star_stage value = 2 } } "
              "else = { clr_global_flag = hl_death_star_project clr_global_flag = hl_death_star_stage }",
              "Test: the Death Star's next stage", "Hidden, then its frame (stage 1: shown, can't be entered), then finished "
              "(stage 2: its own map, open), then hidden again (the global flags hl_death_star_project and hl_death_star_stage)."),
             ("hl_test_air_wings", "if = { limit = { tag = %s } load_oob = \"%s_air_test\" } "
              "add_equipment_to_stockpile = { type = cv_small_plane_airframe_1 amount = 40 variant_name = \"Carrier Fighter\" }"
              % (tags[0], tags[0]),
              "Test: air wings in the capital", "A wing of carrier fighters in the capital and 40 in the stockpile: "
              "like any plane they may use any air base and any carrier, on a planet or in space (the Hangar Cruiser, the "
              "Death Star's air base)."))
    body = ["hl_space_tests = {"]
    for key, effect, name, desc in tuple(tests) + tuple(extra):
        body += ["\t%s = {" % key, "\t\tcost = 0", "\t\tfire_only_once = no", "\t\tcomplete_effect = {", "\t\t\t" + effect, "\t\t}", "\t}"]
        loc.append(' %s:0 "%s"' % (key, name))
        loc.append(' %s_desc:0 "%s"' % (key, desc))
    body.append("}")
    write_text(os.path.join(out, "common", "decisions", "hl_space_tests.txt"), "\n".join(body) + "\n")
    loc.append(' hl_space_tests:0 "Space tests"')


def write_supply_inactive(out, planets):
    """The planets' supply marks for the loader's supply_inactive (NOTES.md V20): once a day (the first
    country's on_daily of the day), a planet is active if a human country, or a country in a faction with
    one, a subject or overlord of one, or at war with one owns a state there or has a division there
    (divisions_count, the loader's military_counts). Every country that owns no state and has no division on
    an active planet gets the country flag hoi4_loader_supply_inactive: the loader updates its supply weekly
    instead of hourly (and its units' hourly supply step, which enters them into the supply areas they stand
    in, so a marked country's division on an active planet would miss it). With no human (observe) every
    planet is inactive. A planet's spaceport docks (hl_port_<k>) are on the planet; other states without a
    planet flag (the Death Star's) count as active."""
    n = planets

    def on_planet(k):  # a state of planet k: the copy's states and its spaceport docks
        return "OR = { has_state_flag = hl_planet_%d has_state_flag = hl_port_%d }" % (k, k)

    lines = ["# Written by tools/make_planets_map.py: the planets' supply marks (NOTES.md V20).",
             "hl_supply_planets_update = {",
             "\tset_variable = { global.hl_supply_day = global.num_days }"]
    lines += ["\tclr_global_flag = hl_planet_active_%d" % k for k in range(n)]
    lines += ["\t# The countries that count: the humans, their faction members, subjects, overlords and enemies.",
              "\tevery_country = { limit = { has_country_flag = hl_supply_relevant } clr_country_flag = hl_supply_relevant }",
              "\tevery_country = {",
              "\t\tlimit = { is_ai = no }",
              "\t\tset_country_flag = hl_supply_relevant",
              "\t\tif = { limit = { is_subject = yes } overlord = { set_country_flag = hl_supply_relevant } }",
              "\t\tevery_other_country = {",
              "\t\t\tlimit = { OR = { is_in_faction_with = PREV has_war_with = PREV is_subject_of = PREV } }",
              "\t\t\tset_country_flag = hl_supply_relevant",
              "\t\t}",
              "\t}",
              "\t# Their states make a planet active.",
              "\tevery_country = {",
              "\t\tlimit = { has_country_flag = hl_supply_relevant }",
              "\t\tevery_owned_state = {"]
    for k in range(n):
        lines.append("\t\t\tif = { limit = { %s } set_global_flag = hl_planet_active_%d }" % (on_planet(k), k))
    lines += ["\t\t}",
              "\t}",
              "\t# So do their divisions (a human's own, its allies' and its enemies'), on a planet not active yet.",
              "\tevery_country = {",
              "\t\tlimit = { is_ai = no }"]
    for k in range(n):
        lines += ["\t\tif = {",
                  "\t\t\tlimit = {",
                  "\t\t\t\tNOT = { has_global_flag = hl_planet_active_%d }" % k,
                  "\t\t\t\tany_state = {",
                  "\t\t\t\t\t%s" % on_planet(k),
                  "\t\t\t\t\tOR = {",
                  "\t\t\t\t\t\tdivisions_count = { owner = PREV count > 0 }",
                  "\t\t\t\t\t\tdivisions_count = { allied_with = PREV count > 0 }",
                  "\t\t\t\t\t\tdivisions_count = { enemy_of = PREV count > 0 }",
                  "\t\t\t\t\t}",
                  "\t\t\t\t}",
                  "\t\t\t}",
                  "\t\t\tset_global_flag = hl_planet_active_%d" % k,
                  "\t\t}"]
    active = " ".join("AND = { %s has_global_flag = hl_planet_active_%d }" % (on_planet(k), k) for k in range(n))
    unplaced = " ".join(on_planet(k) for k in range(n))
    lines.append("\t}")
    lines.append("\t# game.log: each planet's change (the flags hl_planet_was_active_<k> keep yesterday's state).")
    for k in range(n):
        lines += ["\tif = {",
                  "\t\tlimit = { has_global_flag = hl_planet_active_%d NOT = { has_global_flag = hl_planet_was_active_%d } }"
                  % (k, k),
                  "\t\tset_global_flag = hl_planet_was_active_%d" % k,
                  "\t\tlog = \"[GetDateText]: hl_supply: planet %d active\"" % k,
                  "\t}",
                  "\telse_if = {",
                  "\t\tlimit = { NOT = { has_global_flag = hl_planet_active_%d } has_global_flag = hl_planet_was_active_%d }"
                  % (k, k),
                  "\t\tclr_global_flag = hl_planet_was_active_%d" % k,
                  "\t\tlog = \"[GetDateText]: hl_supply: planet %d inactive\"" % k,
                  "\t}"]
    ground = "OR = { %s NOT = { OR = { %s } } }" % (active, unplaced)  # a state of an active planet, or of none
    lines += ["\t# A country with no state and no division on an active planet: its supply weekly (the loader",
              "\t# also leaves out its units' hourly step, which enters them into the supply areas they stand in).",
              "\tevery_country = {",
              "\t\tif = {",
              "\t\t\tlimit = {",
              "\t\t\t\tOR = {",
              "\t\t\t\t\tany_owned_state = { %s }" % ground,
              "\t\t\t\t\tany_state = { %s divisions_count = { owner = PREV count > 0 } }" % ground,
              "\t\t\t\t}",
              "\t\t\t}",
              "\t\t\tif = {",
              "\t\t\t\tlimit = { has_country_flag = hoi4_loader_supply_inactive }",
              "\t\t\t\tclr_country_flag = hoi4_loader_supply_inactive",
              "\t\t\t\tlog = \"[GetDateText]: hl_supply: [This.GetTag] active\"",
              "\t\t\t}",
              "\t\t}",
              "\t\telse_if = {",
              "\t\t\tlimit = { NOT = { has_country_flag = hoi4_loader_supply_inactive } }",
              "\t\t\tset_country_flag = hoi4_loader_supply_inactive",
              "\t\t\tif = { limit = { any_owned_state = { always = yes } } log = \"[GetDateText]: hl_supply: [This.GetTag] inactive\" }",
              "\t\t}",
              "\t}",
              "}",
              ""]
    write_text(os.path.join(out, "common", "scripted_effects", "hoi4_loader_planets_supply.txt"), "\n".join(lines))
    write_text(os.path.join(out, "common", "on_actions", "hoi4_loader_planets_supply.txt"),
               "# Written by tools/make_planets_map.py: the planets' supply marks once a day (NOTES.md V20).\n"
               "on_actions = {\n\ton_daily = {\n\t\teffect = {\n\t\t\tif = {\n"
               "\t\t\t\tlimit = { check_variable = { global.hl_supply_day < global.num_days } }\n"
               "\t\t\t\thl_supply_planets_update = yes\n\t\t\t}\n\t\t}\n\t}\n}\n")


def write_space_start(out, sp, tags, capitals, variants):
    """The test scenario's start: each country's capital state has a spaceport, paired with its planet's
    first hidden port, and a small space fleet based there (frigates and a cruiser of the starting
    designs)."""
    lines = ["on_actions = {", "\ton_startup = {", "\t\teffect = {",
             "\t\t\tif = {",  # once, whatever scope on_startup runs in
             "\t\t\tlimit = { NOT = { has_global_flag = hl_space_started } }",
             "\t\t\tset_global_flag = hl_space_started"]
    for k, tag in enumerate(tags):
        port = [pt for pt in sp["ports"] if pt["k"] == k and pt["n"] == 0][0]
        cap_state = capitals[tag][0]
        lines += ["\t\t\t%d = {" % cap_state,
                  "\t\t\t\tset_building_level = { type = space_port level = 1 instant_build = yes }",
                  "\t\t\t\tset_variable = { hl_port = %d }" % port["state"],
                  "\t\t\t}",
                  "\t\t\t%d = { set_variable = { hl_port_of = %d } }" % (port["state"], cap_state)]
    lines += ["\t\t\trandom_country = { hl_space_port_sync = yes }"]  # a scripted effect needs a scope
    for tag in tags:
        lines += ["\t\t\t%s = { load_oob = \"%s_space\" }" % (tag, tag)]
    lines += ["\t\t\t}", "\t\t}", "\t}", "}"]
    write_text(os.path.join(out, "common", "on_actions", "hoi4_loader_space_start.txt"), "\n".join(lines) + "\n")
    names = {"ship_hull_light_1": ("space_destroyer", "space_hull_light_1", "Orbital Frigate", 3),
             "ship_hull_cruiser_1": ("space_light_cruiser", "space_hull_cruiser_1", "Orbital Cruiser", 1)}
    for k, tag in enumerate(tags):
        port = [pt for pt in sp["ports"] if pt["k"] == k and pt["n"] == 0][0]
        ships = []
        for hull, (unit, eq, version, count) in names.items():
            if hull not in variants:
                continue
            for i in range(count):
                ships.append("\t\t\tship = { name = \"%s %d\" definition = %s equipment = { %s = { amount = 1 owner = %s version_name = \"%s\" } } }"
                             % (version, i + 1, unit, eq, tag, version))
        # A squadron of two Hyper Frigates beside it (the hyperlane test: the same hull with the hyper engine).
        hyper = ""
        if "ship_hull_light_1_hyper" in variants:
            hs = "\n".join("\t\t\tship = { name = \"Hyper Frigate %d\" definition = space_destroyer equipment = { "
                           "space_hull_light_1 = { amount = 1 owner = %s version_name = \"Hyper Frigate\" } } }" % (i + 1, tag)
                           for i in range(2))
            hyper = ("\tfleet = {\n\t\tname = \"Hyper Squadron\"\n\t\tnaval_base = %d\n\t\ttask_force = {\n"
                     "\t\t\tname = \"Hyper Squadron\"\n\t\t\tlocation = %d\n%s\n\t\t}\n\t}\n" % (port["id"], port["id"], hs))
        if k == 0 and sp["lane_start"] and "ship_hull_light_1_hyper" in variants:
            start = sp["lane_start"]
            race = ""
            for fname, unit, version in (("Lane Test Hyper", "space_destroyer", "Hyper Frigate"),
                                         ("Lane Test Plain", "space_destroyer", "Orbital Frigate")):
                race += ("\tfleet = {\n\t\tname = \"%s\"\n\t\tnaval_base = %d\n\t\ttask_force = {\n\t\t\tname = \"%s\"\n"
                         "\t\t\tlocation = %d\n\t\t\tship = { name = \"%s 1\" definition = %s equipment = { space_hull_light_1 = { "
                         "amount = 1 owner = %s version_name = \"%s\" } } }\n\t\t}\n\t}\n"
                         % (fname, port["id"], fname, start, fname, unit, tag, version))
            write_text(os.path.join(out, "history", "units", "%s_lane_test.txt" % tag), "units = {\n%s}\n" % race)
        if k == 0 and "cv_fighter" in variants:
            cap_state = capitals[tag][0]
            write_text(os.path.join(out, "history", "units", "%s_air_test.txt" % tag),
                       "air_wings = {\n\t%d = {\n\t\tcv_small_plane_airframe_1 = { owner = \"%s\" amount = 10 "
                       "version_name = \"Carrier Fighter\" }\n\t\tname = \"Test Carrier Fighters\"\n\t}\n}\n" % (cap_state, tag))
        write_text(os.path.join(out, "history", "units", "%s_space.txt" % tag),
                   "units = {\n\tfleet = {\n\t\tname = \"First Space Fleet\"\n\t\tnaval_base = %d\n\t\ttask_force = {\n"
                   "\t\t\tname = \"First Space Fleet\"\n\t\t\tlocation = %d\n%s\n\t\t}\n\t}\n%s}\n"
                   % (port["id"], port["id"], "\n".join(ships), hyper))


# --- The mod ---------------------------------------------------------------------------------------

LITE_SEA_GROUP = 3  # a lite copy's sea provinces: up to this many vanilla ones each (NOTES.md V4)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--game", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--tags", default="PLA,PLB")
    ap.add_argument("--gap", type=int, default=256, help="map rows of lake between the copies (a multiple of 256)")
    ap.add_argument("--background", default="", help="an image (PNG, JPEG) shown behind the planets")
    ap.add_argument("--space-height", type=int, default=2048,
                    help="map rows of the space band (a multiple of 256; 0: no space)")
    ap.add_argument("--no-death-star", action="store_true", help="no Death Star (NOTES.md U31) above the space band")
    ap.add_argument("--lite", default="",
                    help="tags (or 'all') whose copy is lite: each state's land provinces one province, its sea provinces "
                         "in groups of up to 3 (NOTES.md V3, V4)")
    ap.add_argument("--space-map", default="",
                    help="a folder with a space map of its own instead of the grid (see plan_space_map; NOTES.md V4)")
    ap.add_argument("--space-planets", default="",
                    help="with --space-map: per tag the key of its planet in the folder's planets.csv")
    ap.add_argument("--planet-sizes", default="",
                    help="each planet's size in space: its hole's side in cells of about 96 pixels, odd, 3 to 9, "
                         "in the order of --tags (default 5 each; a 3 has 8 docks, a 5 16, a 7 24)")
    args = ap.parse_args()
    game, out = args.game, args.out
    tags = [t.strip().upper() for t in args.tags.split(",") if t.strip()]
    copies = len(tags)
    if copies < 1 or any(not re.fullmatch(r"[A-Z][A-Z0-9]{2}", t) for t in tags):
        fail("--tags: three-letter tags, e.g. PLA,PLB")
    lite_tags = set(tags) if args.lite.strip().lower() == "all" else {t.strip().upper() for t in args.lite.split(",") if t.strip()}
    if lite_tags - set(tags):
        fail("--lite: not in --tags: %s" % ", ".join(sorted(lite_tags - set(tags))))
    lite = {k for k, t in enumerate(tags) if t in lite_tags}
    if args.gap <= 0 or args.gap % 256:
        fail("--gap: a positive multiple of 256")
    gap = args.gap
    sizes = [5] * copies
    if args.planet_sizes:
        try:
            sizes = [int(v) for v in args.planet_sizes.split(",")]
        except ValueError:
            fail("--planet-sizes: numbers, e.g. 5,3")
        if len(sizes) != copies or any(v < 3 or v > 9 or v % 2 == 0 for v in sizes):
            fail("--planet-sizes: one odd number from 3 to 9 per tag (%d)" % copies)
    space_h = args.space_height
    if space_h < 0 or space_h % 256:
        fail("--space-height: 0 or a multiple of 256")
    band = args.space_map
    band_keys = [v.strip().lower() for v in args.space_planets.split(",") if v.strip()]
    if band:
        if not os.path.isfile(os.path.join(band, "map", "provinces.bmp")):
            fail("--space-map: no map/provinces.bmp in %s" % band)
        if len(band_keys) != copies:
            fail("--space-planets: one planet per tag (%d)" % copies)
        with open(os.path.join(band, "map", "provinces.bmp"), "rb") as f:
            space_h = struct.unpack_from("<i", f.read(26), 22)[0]  # the band's height
    elif band_keys:
        fail("--space-planets needs --space-map")
    if os.path.abspath(out).lower().startswith(os.path.abspath(game).lower()):
        fail("--out must not be inside the game folder")
    # The space mod's own content needs Pillow: checked before anything is written.
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import space_mod
    if space_h and space_mod.Image is None:
        fail("the Space Command needs Pillow (pip install pillow); nothing written")
    # A run writes the whole mod: what an earlier run wrote and this one does not (e.g. the states of
    # docks a smaller planet no longer has) must go. Only a folder this script made is emptied.
    if os.path.isdir(out) and os.listdir(out):
        try:
            made = 'name="hoi4_loader planets test"' in read_text(os.path.join(out, "descriptor.mod"))
        except OSError:
            made = False
        if not made:
            fail("--out: %s is not empty and not a planets test mod (no descriptor.mod of this script)" % out)
        for name in os.listdir(out):
            path = os.path.join(out, name)
            shutil.rmtree(path) if os.path.isdir(path) and not os.path.islink(path) else os.remove(path)
    vmap = os.path.join(game, "map")

    # Provinces.
    defs = []
    for line in read_text(os.path.join(vmap, "definition.csv")).splitlines():
        f = line.split(";")
        if len(f) >= 8 and f[0].isdigit():
            defs.append(f)
    ids = [int(f[0]) for f in defs]
    if ids != list(range(len(ids))):
        fail("definition.csv: ids not 0..n in order")
    poff = ids[-1]  # vanilla's provinces: 1..poff
    vkind = {int(f[0]): f[4] for f in defs}
    vcol = {int(f[0]): (int(f[1]), int(f[2]), int(f[3])) for f in defs}
    colours = sorted(set(vcol.values()))
    # A lite copy (NOTES.md V3): each state's land provinces are one province, the one with the state's
    # biggest victory point (else its first). rep: vanilla province -> the province it is part of.
    rep = {}
    if lite:
        for path in sorted(glob.glob(os.path.join(game, "history", "states", "*.txt"))):
            st = get(parse(read_text(path)), "state")
            if st is None:
                continue
            provs = [int(v) for _, _, v in (get(st, "provinces") or [])]
            vps = {}
            for hk, _, hv in (get(st, "history") or []):
                if hk == "victory_points" and isinstance(hv, list) and len(hv) == 2:
                    vps[int(hv[0][2])] = float(hv[1][2])
            land = [v for v in provs if vkind.get(v) == "land"]
            if land:
                head = max(land, key=lambda v: (vps.get(v, -1.0), -land.index(v)))
                for v in land:
                    rep[v] = head
        # Its sea provinces in groups of up to LITE_SEA_GROUP, each connected and inside one strategic
        # region (NOTES.md V4: the engine takes at most 65,535 province borders touching water).
        zone = {}
        for path in glob.glob(os.path.join(vmap, "strategicregions", "*.txt")):
            text = re.sub(r"#[^\n]*", "", read_text(path))
            rid = int(re.search(r"\bid\s*=\s*(\d+)", text).group(1))
            for v in re.search(r"provinces\s*=\s*\{([^}]*)\}", text).group(1).split():
                zone[int(v)] = rid
        near = province_neighbours(read_bmp(os.path.join(vmap, "provinces.bmp")),
                                   {bytes((b, g, r)): v for v, (r, g, b) in vcol.items()})
        for v in sorted(p for p in vkind if vkind[p] == "sea"):
            if v in rep:
                continue
            group = [v]
            rep[v] = v
            while len(group) < LITE_SEA_GROUP:
                cand = sorted(q for p in group for q in near.get(p, ()) if vkind.get(q) == "sea" and q not in rep
                              and zone.get(q) == zone.get(v))
                if not cand:
                    break
                group.append(cand[0])
                rep[cand[0]] = v
    # Copy k's provinces: ids in vanilla's order after the copies before it (pmaps[k]: vanilla id -> id).
    pmaps = []
    next_id = 1
    for k in range(copies):
        pm = {0: 0}
        for v in range(1, poff + 1):
            if k not in lite or rep.get(v, v) == v:
                pm[v] = next_id
                next_id += 1
        if k in lite:
            for v, head in rep.items():
                pm[v] = pm[head]
        pmaps.append(pm)

    def head_of(k, v):
        return rep.get(v, v) if k in lite else v

    # Colours: copy 0 keeps vanilla's (a lite copy its heads'); every other copy a colour of its own per
    # province, unused by vanilla and the other copies. cmaps[k]: vanilla colour -> the copy's colour.
    used = set(colours)
    cmaps = []
    seed = 1
    for k in range(copies):
        if k == 0 and k not in lite:
            cmaps.append(None)
            continue
        own = {}
        for v in range(1, poff + 1):
            if head_of(k, v) != v:
                continue
            if k == 0:
                own[v] = vcol[v]
                continue
            while True:
                seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF
                rgb = (seed >> 7 & 255, seed >> 15 & 255, seed >> 23 & 255)
                if rgb not in used and rgb != (0, 0, 0):
                    used.add(rgb)
                    own[v] = rgb
                    break
        cmap = {vcol[v]: own[head_of(k, v)] for v in range(1, poff + 1)}
        cmap[(0, 0, 0)] = (0, 0, 0)
        cmaps.append(cmap)

    prov = read_bmp(os.path.join(vmap, "provinces.bmp"))
    if prov["bpp"] != 24:
        fail("provinces.bmp is not 24-bit")
    map_w, map_h = prov["w"], prov["h"]
    if map_w % 256 or map_h % 256:
        fail("the vanilla map is not a multiple of 256")

    def recolour_rows(rows, cmap):
        """BMP rows (BGR) with every colour mapped by cmap."""
        bgr = {bytes((b, g, r)): bytes((nb, ng, nr)) for (r, g, b), (nr, ng, nb) in cmap.items()}
        n = map_w * 3
        return [b"".join(map(bgr.__getitem__, (row[i:i + 3] for i in range(0, n, 3)))) + row[n:] for row in rows]

    def free_colour(seed):
        c = seed
        while True:
            c = (c * 1103515245 + 12345) & 0xFFFFFF
            rgb = (c >> 16 & 255, c >> 8 & 255, c & 255)
            if rgb not in used and rgb != (0, 0, 0):
                used.add(rgb)
                return rgb

    # The gap's lakes: tiles of 256 x 256 (copy k's gap below it, for k >= 1).
    lake_tiles = map_w // 256
    lakes = []  # (id, rgb, copy above it, column, row of tiles in the gap)
    for k in range(1, copies + (1 if space_h else 0)):  # copies' gaps, and the space band's (k = copies)
        for trow in range(gap // 256):
            for col in range(lake_tiles):
                lakes.append((next_id, free_colour(next_id * 7919), k, col, trow))
                next_id += 1

    def gap_rows(k):
        mine = [l for l in lakes if l[2] == k]
        tiles = [b"".join(bytes((l[1][2], l[1][1], l[1][0])) * 256 for l in mine if l[4] == t) for t in range(gap // 256)]
        return [tiles[r // 256] for r in range(gap)]
    space = None
    # The Death Star needs the grid (its hole); a space map of the mod's own has none.
    ds_on = bool(space_h) and not args.no_death_star and not band
    if band:
        space = plan_space_map(band, map_w, copies * (map_h + gap), band_keys, next_id, free_colour)
        next_id = space["next_id"]
    elif space_h:
        # The Death Star's hole is the last (its ports k = copies).
        space = plan_space(map_w, copies * (map_h + gap), space_h, sizes + ([DS_HOLE] if ds_on else []), next_id, free_colour)
        next_id = space["next_id"]
    ds = None
    if ds_on:
        ds = plan_death_star(map_w, next_id, free_colour, gap)
        next_id = ds["next_id"]
    rows = []
    for k in range(copies):
        if k:
            rows.extend(gap_rows(k))
        rows.extend(prov["rows"] if cmaps[k] is None else recolour_rows(prov["rows"], cmaps[k]))
    if space:
        rows.extend(gap_rows(copies))
        rows.extend(space_map_rows(space, map_w) if band else space_rows(space, map_w))
    if ds:
        rows.extend(death_star_rows(ds, map_w))
    omap = os.path.join(out, "map")
    write_bmp(os.path.join(omap, "provinces.bmp"), prov, rows)
    total_h = len(rows)
    del rows, prov
    print("provinces.bmp: %d x %d, %d copies, gap %d, space %d" % (map_w, total_h, copies, gap, space_h))

    lines = ["0;0;0;0;land;false;unknown;0"]
    for k in range(copies):
        coastal = {head_of(k, int(f[0])) for f in defs[1:] if f[5] == "true"}
        for f in defs[1:]:
            v = int(f[0])
            if head_of(k, v) != v:
                continue
            g = list(f)
            g[0] = str(pmaps[k][v])
            if cmaps[k] is not None:
                g[1], g[2], g[3] = map(str, cmaps[k][vcol[v]])
            if v in coastal:
                g[5] = "true"
            lines.append(";".join(g))
    for lid, (r, g, b), _, _, _ in lakes:
        lines.append("%d;%d;%d;%d;lake;false;lakes;0" % (lid, r, g, b))
    continents = read_text(os.path.join(vmap, "continent.txt"))
    space_continent = len(re.findall(r"^\s*\w+\s*$", continents.split("{", 1)[1].split("}", 1)[0], re.M)) + 1
    if space:
        lines.extend(space_map_definitions(space, space_continent) if band else space_definitions(space, space_continent))
    if ds:
        lines.extend(death_star_definitions(ds, space_continent))
    write_text(os.path.join(omap, "definition.csv"), "\n".join(lines) + "\n")
    extra = (gap + space_h) if space_h else 0  # rows above the copies (the space band's gap and the band)
    if ds:
        extra += gap + DS_H                    # and the Death Star's

    def bmp_painter(name):
        if not ds:
            return None
        return lambda rows, w, scale, gap_row: paint_death_star_bmp(name, rows, w, scale, round(DS_H * scale), gap_row)

    for name in ("heightmap", "terrain", "rivers", "trees", "cities", "world_normal"):
        stack_plain_bmp(os.path.join(vmap, name + ".bmp"), os.path.join(omap, name + ".bmp"), copies, gap, map_h, extra,
                        bmp_painter(name))
    for path in glob.glob(os.path.join(vmap, "terrain", "*.dds")):
        with open(path, "rb") as f:
            hdr = f.read(20)
        h, w = struct.unpack_from("<II", hdr, 12)
        if w * map_h == h * map_w and w >= map_w // 8:  # map-sized (same proportions as the map)
            paint = None
            if ds and os.path.basename(path).startswith("colormap_rgb_cityemissivemask"):
                paint = lambda level, row_bytes, scale: paint_death_star_colormap(level, row_bytes, scale, round(DS_H * scale))
            stack_dds(path, os.path.join(omap, "terrain", os.path.basename(path)), copies, gap, map_h, extra, paint)
            print("terrain/%s: %d x %d stacked" % (os.path.basename(path), w, h))

    zstep = map_h + gap

    def zoff(k):
        return k * zstep

    def fnum(v):
        return ("%.2f" % v)

    # States.
    state_files = sorted(glob.glob(os.path.join(game, "history", "states", "*.txt")))
    states = []
    for path in state_files:
        tree = parse(read_text(path))
        st = get(tree, "state")
        if st is None:
            continue
        states.append((os.path.basename(path), st))
    soff = max(int(get(st, "id")) for _, st in states)

    def remap_state(st, k, tag):
        pm = pmaps[k]
        out_items = []
        for key, op, value in st:
            if key == "id":
                out_items.append((key, op, str(int(value) + k * soff)))
            elif key == "provinces":
                provs = []
                for _, _, v in value:
                    if pm[int(v)] not in provs:
                        provs.append(pm[int(v)])
                out_items.append((key, op, [(None, None, str(p)) for p in provs]))
            elif key == "history":
                hist = [("owner", "=", tag), ("add_core_of", "=", tag), ("set_state_flag", "=", "hl_planet_%d" % k)]
                vps = {}  # province -> its value (a lite copy's merged provinces: the biggest)
                for hk, hop, hv in value:
                    if hk == "victory_points" and isinstance(hv, list) and len(hv) == 2:
                        p, val = pm[int(hv[0][2])], hv[1][2]
                        if p not in vps or float(val) > float(vps[p]):
                            vps[p] = val
                    elif hk == "buildings" and isinstance(hv, list):
                        b, per_prov = [], {}
                        for bk, bop, bv in hv:
                            if bk is not None and bk.isdigit():
                                n = str(pm[int(bk)])
                                if n in per_prov:  # merged provinces: the first of each building
                                    have = {x[0] for x in per_prov[n]}
                                    per_prov[n].extend(x for x in bv if x[0] not in have)
                                else:
                                    per_prov[n] = list(bv)
                                    b.append((n, bop, per_prov[n]))
                            else:
                                b.append((bk, bop, bv))
                        hist.append((hk, hop, b))
                for p, val in vps.items():
                    hist.append(("victory_points", "=", [(None, None, str(p)), (None, None, val)]))
                out_items.append((key, op, hist))
            else:
                out_items.append((key, op, value))
        return out_items

    capitals = {}
    for k, tag in enumerate(tags):
        for fname, st in states:
            sid = int(get(st, "id")) + k * soff
            items = remap_state(st, k, tag)
            name = fname if k == 0 else re.sub(r"^\d+", str(sid), fname)[:-4] + " " + tag + ".txt"
            write_text(os.path.join(out, "history", "states", name), "\n".join(dump([("state", "=", items)])) + "\n")
            if int(get(st, "id")) == 64:
                vps = [v for hk, _, v in get(items, "history") if hk == "victory_points"]
                capitals[tag] = (sid, vps[0][0][2] if vps else get(items, "provinces")[0][2])
    if len(capitals) != copies:
        fail("state 64 (the capitals) not found")
    print("states: %d x %d (ids + %d per copy)" % (len(states), copies, soff))
    # The hidden ports: one state each, owned by their planet's country, naval base 0 (the spaceport
    # script sets it), flagged for the script.
    if space:
        sid = soff * copies
        for pt in space["ports"]:
            sid += 1
            pt["state"] = sid
            tag = tags[pt["k"]] if pt["k"] < copies else DS_TAG
            # The Death Star's hangar docks: not spaceport docks (the spaceport script leaves them alone).
            flags = ("\t\tset_state_flag = hl_port\n\t\tset_state_flag = hl_port_%d\n" % pt["k"] if pt["k"] < copies
                     else "\t\tset_state_flag = hl_death_star_dock\n")
            write_text(os.path.join(out, "history", "states", "%d-Spaceport dock %d %s.txt" % (sid, pt["n"] + 1, tag)),
                       "state = {\n\tid = %d\n\tname = \"STATE_%d\"\n\tmanpower = 1\n\tstate_category = wasteland\n"
                       "\thistory = {\n\t\towner = %s\n\t\tadd_core_of = %s\n%s\t}\n\tprovinces = { %d }\n"
                       # No railway or sea route reaches space: the port supplies itself (as from its spaceport).
                       "\tlocal_supplies = 20.0\n}\n" % (sid, sid, tag, tag, flags, pt["id"]))
        if band:
            print("space: %s, %d x %d, %d sea provinces, %d hidden ports" % (band, space["ws"], space_h, len(space["sea"]), len(space["ports"])))
        else:
            print("space: %d x %d cells, %d sea provinces, %d hidden ports" % (space["nx"], space["ny"], len(space["sea"]), len(space["ports"])))
    # The Death Star's states (its rows of cells), owned by its placeholder.
    if ds:
        by_row = {}
        for pr in ds["provs"]:
            by_row.setdefault(pr["cell"][1], []).append(pr["id"])
        ds["states"] = []
        for n, (sname, srows) in enumerate(DS_STATES):
            sid += 1
            provs = [i for r in srows for i in by_row[r]]
            vp = ""
            if sname == "Superlaser Array":
                ds["vp"] = provs[DS_DISH[0] // DS_CELL]
                vp = "\t\tvictory_points = { %d 25 }\n" % ds["vp"]
            ds["states"].append((sid, sname, provs))
            write_text(os.path.join(out, "history", "states", "%d-Death Star %d.txt" % (sid, n + 1)),
                       "state = {\n\tid = %d\n\tname = \"STATE_%d\"\n\tmanpower = 250000\n\tstate_category = megalopolis\n"
                       "\thistory = {\n\t\towner = %s\n\t\tadd_core_of = %s\n\t\tset_state_flag = hl_death_star\n%s"
                       "\t\tbuildings = { infrastructure = 5 }\n\t}\n\tprovinces = { %s }\n\tlocal_supplies = 50.0\n}\n"
                       % (sid, sid, DS_TAG, DS_TAG, vp, " ".join(str(i) for i in provs)))
        ds["capital"] = ds["states"][-1][0]

    # Strategic regions.
    reg_files = sorted(glob.glob(os.path.join(vmap, "strategicregions", "*.txt")))
    regs = []
    for path in reg_files:
        text = read_text(path)
        rid = int(re.search(r"\bid\s*=\s*(\d+)", text).group(1))
        regs.append((os.path.basename(path), rid, text))
    roff = max(r[1] for r in regs)

    def remap_provinces_block(text, pm):
        def ids(m):
            out = []
            for x in re.sub(r"#[^\n]*", "", m.group(2)).split():
                if pm[int(x)] not in out:
                    out.append(pm[int(x)])
            return m.group(1) + " " + " ".join(map(str, out)) + " " + m.group(3)
        return re.sub(r"(provinces\s*=\s*\{)([^}]*)(\})", ids, text, count=1)

    for k in range(copies):
        for fname, rid, text in regs:
            t = re.sub(r"\bid\s*=\s*\d+", "id=%d" % (rid + k * roff), text, count=1)
            t = remap_provinces_block(t, pmaps[k])
            name = fname if k == 0 else re.sub(r"^\d+", str(rid + k * roff), fname)[:-4] + " " + tags[k] + ".txt"
            write_text(os.path.join(omap, "strategicregions", name), t)
    gap_region = roff * copies + 1
    gap_ids = [l[0] for l in lakes] + ([e[0] if band else e for e in space["edge"]] if space else []) + ([l["id"] for l in ds["lakes"]] if ds else [])
    next_region = gap_region + 1
    if band:
        # The band's zones (their names SPACE_ZONE_<the band's id>, localised from the band's
        # STRATEGICREGION_<id>); a planet's zone holds its ports and lake.
        space["zones"], space["orbits"] = [], []
        by_id = {c["id"]: c for c in space["sea"]}
        for bid, text, provs in space["regions"]:
            if not provs:
                continue
            rid = next_region
            next_region += 1
            t = re.sub(r"\bid\s*=\s*\d+", "id=%d" % rid, text, count=1)
            t = re.sub(r'name\s*=\s*"[^"]*"', 'name="SPACE_ZONE_%d"' % bid, t, count=1)
            t = re.sub(r"(provinces\s*=\s*\{)[^}]*(\})", lambda m: m.group(1) + "\n\t\t" + " ".join(map(str, provs)) + "\n\t" + m.group(2), t, count=1)
            write_text(os.path.join(omap, "strategicregions", "%d-Space zone %d.txt" % (rid, bid)), t)
            space["zones"].append((rid, [by_id.get(p) or {"xy": space["pos"][p], "lake": True} for p in provs]))
    elif space:
        zones = {}
        for c in space["sea"]:
            lane = space["lane_cells"].get(tuple(c["cell"]))
            # A lane's cells: zones of their own (about 6 cells long, each of one lane: two lanes ending at a
            # hole in one zone leave it in pieces, which the game refuses, NOTES.md V4), the rest in the grid.
            key = (c["cell"][0] // 6, c["cell"][1] // 5, 0 if lane is None else 1 + lane)
            zones.setdefault(key, []).append(c)
        space["zones"] = []
        for zk in sorted(zones, key=lambda z: (z[2], z[1], z[0])):
            rid = next_region
            next_region += 1
            for c in zones[zk]:
                c["zone"] = rid
            space["zones"].append((rid, zones[zk]))
            write_text(os.path.join(omap, "strategicregions", "%d-Space zone %d.txt" % (rid, len(space["zones"]))),
                       region_text(rid, "SPACE_ZONE_%d" % len(space["zones"]), [c["id"] for c in zones[zk]],
                                   zones[zk][0]["terrain"]))
        space["orbits"] = []
        for k in range(len(space["holes"])):
            rid = next_region
            next_region += 1
            provs = [pt["id"] for pt in space["ports"] if pt["k"] == k] + [pid for pid, kk in space["inner"] if kk == k]
            space["orbits"].append(rid)
            otag = tags[k] if k < copies else DS_TAG
            write_text(os.path.join(omap, "strategicregions", "%d-Orbit %s.txt" % (rid, otag)),
                       region_text(rid, "SPACE_ORBIT_%s" % otag, provs))
    if ds:
        ds["region"] = next_region
        next_region += 1
        write_text(os.path.join(omap, "strategicregions", "%d-Death Star.txt" % ds["region"]),
                   region_text(ds["region"], "DEATH_STAR_REGION", [pr["id"] for pr in ds["provs"]]))
    if gap_ids:
        base = regs[0][2]
        t = re.sub(r"\bid\s*=\s*\d+", "id=%d" % gap_region, base, count=1)
        t = re.sub(r'name\s*=\s*"[^"]*"', 'name="STRATEGICREGION_PLANET_GAP"', t, count=1)
        t = re.sub(r"(provinces\s*=\s*\{)([^}]*)(\})", lambda m: m.group(1) + " " + " ".join(str(i) for i in gap_ids) + " " + m.group(3), t, count=1)
        t = re.sub(r"\bnaval_terrain\s*=\s*\w+\s*", "", t)
        write_text(os.path.join(omap, "strategicregions", "%d-Planet gap.txt" % gap_region), t)

    # Coordinate lists.
    def copy_lines(name, fn):
        src = read_text(os.path.join(vmap, name)).splitlines()
        res, seen = [], set()
        for k in range(copies):
            for line in src:
                if line.strip():
                    out_line = fn(line, k)
                    if out_line is not None and out_line not in seen:  # a lite copy's merged lines once
                        seen.add(out_line)
                        res.append(out_line)
        return res

    def buildings_line(line, k):
        f = line.split(";")
        f[0] = str(int(f[0]) + k * soff)
        f[4] = fnum(float(f[4]) + zoff(k))
        if int(f[6]) > 0:
            f[6] = str(pmaps[k][int(f[6])])
        return ";".join(f)

    def unitstacks_line(line, k):
        f = line.split(";")
        if head_of(k, int(f[0])) != int(f[0]):  # a lite copy: the merged province's positions only
            return None
        f[0] = str(pmaps[k][int(f[0])])
        f[4] = fnum(float(f[4]) + zoff(k))
        return ";".join(f)

    def weather_line(line, k):
        f = line.split(";")
        f[0] = str(int(f[0]) + k * roff)
        f[3] = fnum(float(f[3]) + zoff(k))
        return ";".join(f)

    def chain_line(line, k):
        f = line.split()
        provs = []
        for p in f[2:]:
            n = pmaps[k][int(p)]
            if not provs or provs[-1] != n:  # a lite copy: a stretch inside a merged province is gone
                provs.append(n)
        if len(provs) < 2:
            return None
        return " ".join([f[0], str(len(provs))] + [str(p) for p in provs])

    def node_line(line, k):
        f = line.split()
        return f[0] + " " + str(pmaps[k][int(f[1])])

    buildings = copy_lines("buildings.txt", buildings_line)
    stacks = copy_lines("unitstacks.txt", unitstacks_line)
    if space:
        # Vanilla's stack kinds for a sea and a land province, all at the cell's centre.
        sea_kinds = [l.split(";")[1] for l in read_text(os.path.join(vmap, "unitstacks.txt")).splitlines() if l.startswith("2753;")]
        land_kinds = [l.split(";")[1] for l in read_text(os.path.join(vmap, "unitstacks.txt")).splitlines() if l.startswith("6521;")]
        for c in space["sea"]:
            x, z = c["xy"]
            stacks.extend("%d;%s;%s;9.50;%s;0.00;0.86" % (c["id"], kd, fnum(x), fnum(z)) for kd in sea_kinds)
        for pt in space["ports"]:
            x, z = pt["xy"]
            ox, oz = pt["out_xy"]
            stacks.extend("%d;%s;%s;10.00;%s;0.00;0.86" % (pt["id"], kd, fnum(x), fnum(z)) for kd in land_kinds)
            # A vanilla coastal one-province state's building positions: per province, per coastal province
            # (naval ones: the sea next to it; the floating harbour: the province itself) and per state.
            bx, bz = map(fnum, pt["bxy"])
            st = pt["state"]
            for kind in ("supply_node", "bunker", "special_project_facility_spawn", "coastal_bunker", "naval_supply_hub",
                         "naval_headquarters", "air_base", "synthetic_refinery", "nuclear_reactor_spawn", "rocket_site_spawn",
                         "radar_station", "fuel_silo", "stronghold_network", "dockyard") + ("industrial_complex",) * 6 + \
                        ("arms_factory",) * 6 + ("anti_air_building",) * 3:
                buildings.append("%d;%s;%s;10.00;%s;0.00;0" % (st, kind, bx, bz))
            buildings.append("%d;naval_base_spawn;%s;10.00;%s;0.00;%d" % (st, bx, bz, pt["sea"]))
            buildings.append("%d;floating_harbor;%s;10.00;%s;0.00;%d" % (st, bx, bz, pt["id"]))
    if ds:
        # The Death Star: a building position of every kind per state (no sea: no naval ones), its units at
        # each province's centre, on its height.
        dz0 = space["z0"] + space_h + gap
        y = fnum(DS_HEIGHT / 10.0)
        land_kinds = [l.split(";")[1] for l in read_text(os.path.join(vmap, "unitstacks.txt")).splitlines() if l.startswith("6521;")]
        centre = {}
        for pr in ds["provs"]:
            cx, cy = pr["cell"]
            centre[pr["id"]] = ((cx + 0.5) * DS_CELL, dz0 + (cy + 0.5) * DS_CELL)
            stacks.extend("%d;%s;%s;%s;%s;0.00;0.86" % (pr["id"], kd, fnum(centre[pr["id"]][0]), y, fnum(centre[pr["id"]][1])) for kd in land_kinds)
        for sid, _, provs in ds["states"]:
            bx, bz = centre[provs[len(provs) // 2]]
            for kind in ("supply_node", "bunker", "special_project_facility_spawn", "air_base", "synthetic_refinery",
                         "nuclear_reactor_spawn", "rocket_site_spawn", "radar_station", "fuel_silo", "stronghold_network") + \
                        ("industrial_complex",) * 6 + ("arms_factory",) * 6 + ("anti_air_building",) * 3:
                buildings.append("%d;%s;%s;%s;%s;0.00;0" % (sid, kind, fnum(bx), y, fnum(bz)))
    write_text(os.path.join(omap, "buildings.txt"), "\n".join(buildings) + "\n")
    write_text(os.path.join(omap, "unitstacks.txt"), "\n".join(stacks) + "\n")
    weather = copy_lines("weatherpositions.txt", weather_line)
    if space:
        for rid, cells in space["zones"]:
            # The position of the zone's province nearest its middle (inside a province of the zone).
            xs = [c["xy"] for c in cells if not c.get("lake")] or [c["xy"] for c in cells]
            mx, mz = sum(a for a, _ in xs) / len(xs), sum(b for _, b in xs) / len(xs)
            x, z = min(xs, key=lambda q: (q[0] - mx) ** 2 + (q[1] - mz) ** 2)
            weather.append("%d;%s;10.00;%s;small" % (rid, fnum(x), fnum(z)))
        for k, rid in enumerate(space["orbits"]):
            x, z = [pt for pt in space["ports"] if pt["k"] == k][0]["xy"]  # in its first port (the middle is a lake)
            weather.append("%d;%s;10.00;%s;small" % (rid, fnum(x), fnum(z)))
        weather.append("%d;%s;10.00;%s;small" % (gap_region, fnum(map_w / 2), fnum(space["z0"] - gap / 2)))
    if ds:
        weather.append("%d;%s;10.00;%s;small" % (ds["region"], fnum(DS_W / 2), fnum(space["z0"] + space_h + gap + DS_H / 2)))
    for k in range(1, copies):  # one in the middle of each gap
        weather.append("%d;%s;10.00;%s;small" % (gap_region, fnum(map_w / 2), fnum(zoff(k) - gap / 2)))
    write_text(os.path.join(omap, "weatherpositions.txt"), "\n".join(weather) + "\n")
    write_text(os.path.join(omap, "railways.txt"), "\n".join(copy_lines("railways.txt", chain_line)) + "\n")
    write_text(os.path.join(omap, "supply_nodes.txt"), "\n".join(copy_lines("supply_nodes.txt", node_line)) + "\n")

    # Adjacencies and their rules.
    rules_text = read_text(os.path.join(vmap, "adjacency_rules.txt"))
    rule_blocks = parse(rules_text)
    rules_out = []
    for k in range(copies):
        for key, op, value in rule_blocks:
            if key != "adjacency_rule":
                continue
            items = []
            for rk, rop, rv in value:
                if rk == "name" and k:
                    rv = '"%s_%s"' % (rv.strip('"'), tags[k])
                elif rk == "required_provinces":
                    req = []
                    for _, _, v in rv:
                        if pmaps[k][int(v)] not in req:
                            req.append(pmaps[k][int(v)])
                    rv = [(None, None, str(v)) for v in req]
                elif rk == "icon":
                    rv = str(pmaps[k][int(rv)])
                items.append((rk, rop, rv))
            rules_out.append((key, op, items))
    write_text(os.path.join(omap, "adjacency_rules.txt"), "\n".join(dump(rules_out)) + "\n")
    adj = read_text(os.path.join(vmap, "adjacencies.csv")).splitlines()
    adj_out = [adj[0]]
    tail = []
    for k in range(copies):
        for line in adj[1:]:
            f = line.split(";")
            if len(f) < 9 or not re.fullmatch(r"\d+", f[0].strip()):  # the end marker, comments
                if k == 0 and line.strip():
                    tail.append(line)
                continue
            for i in (0, 1, 3):
                if f[i].strip() and int(f[i]) >= 0:
                    f[i] = str(pmaps[k][int(f[i])])
            if f[0] == f[1]:  # a lite copy: both ends in one merged province
                continue
            for i in (5, 7):
                if f[i].strip() and int(f[i]) >= 0:
                    f[i] = str(int(f[i]) + zoff(k))
            if k and f[8].strip():
                f[8] = f[8] + "_" + tags[k]
            adj_out.append(";".join(f))
    write_text(os.path.join(omap, "adjacencies.csv"), "\n".join(adj_out + tail) + "\n")

    # The rest of map/ as it is.
    if space:
        write_text(os.path.join(omap, "continent.txt"), re.sub(r"\}", "\tspace\n}", continents, count=1))
    for name in ("default.map", "seasons.txt", "ambient_object.txt", "cities.txt", "colors.txt", "positions.txt") + (() if space else ("continent.txt",)):
        src = os.path.join(vmap, name)
        if os.path.exists(src):
            with open(src, "rb") as f:
                write_bytes(os.path.join(omap, name), f.read())
    for path in glob.glob(os.path.join(vmap, "supplyareas", "*.txt")):
        with open(path, "rb") as f:
            write_bytes(os.path.join(omap, "supplyareas", os.path.basename(path)), f.read())

    # Countries.
    techs = set()
    for path in glob.glob(os.path.join(game, "common", "technologies", "*.txt")):
        techs |= set(re.findall(r"^\t(\w+)\s*=\s*\{", read_text(path), re.M))
    wanted = ["infantry_weapons", "infantry_weapons1", "tech_support", "tech_engineers", "tech_recon",
              "gw_artillery", "early_fighter", "early_bomber", "basic_train", "early_destroyer"]
    # Germany's 1936 technologies (the ship modules for the spaceship designs among them).
    ger_path = glob.glob(os.path.join(game, "history", "countries", "GER - *.txt"))
    ger = parse(read_text(ger_path[0])) if ger_path else []
    for blk in find_blocks(ger, "set_technology", []):
        for tk, _, tv in blk:
            if tk and tv == "1" and tk not in wanted:
                wanted.append(tk)
    have = [t for t in wanted if t in techs]
    # Spaceship designs: Germany's first light / cruiser / heavy hull designs on the space hulls.
    variants = {}
    if space:
        for blk in find_blocks(ger, "create_equipment_variant", []):
            ty = get(blk, "type")
            for hull, label in (("ship_hull_light_1", "Orbital Frigate"), ("ship_hull_cruiser_1", "Orbital Cruiser"),
                                ("ship_hull_heavy_1", "Orbital Battleship")):
                if ty == hull and hull not in variants:
                    items = [("name", "=", '"%s"' % label), ("type", "=", hull.replace("ship_hull", "space_hull"))]
                    items += [(k2, o2, v2) for k2, o2, v2 in blk if k2 == "modules"]
                    variants[hull] = items
                    # The same design with the hyper engine ("Hyper Frigate", ...).
                    size = hull.split("_")[2]
                    hm = [(k2, o2, [(mk, mo, "space_hyper_engine_%s" % size if mk == "fixed_ship_engine_slot" else mv)
                                    for mk, mo, mv in v2]) for k2, o2, v2 in blk if k2 == "modules"]
                    variants[hull + "_hyper"] = [("name", "=", '"%s"' % label.replace("Orbital", "Hyper")),
                                                 ("type", "=", hull.replace("ship_hull", "space_hull"))] + hm
            if ty == "ship_hull_cruiser_1" and "hangar_cruiser" not in variants:
                hm = [(k2, o2, [(mk, mo, "space_hangar" if mk in ("mid_1_custom_slot", "mid_2_custom_slot", "rear_1_custom_slot") else mv)
                                for mk, mo, mv in v2]) for k2, o2, v2 in blk if k2 == "modules"]
                variants["hangar_cruiser"] = [("name", "=", '"Hangar Cruiser"'), ("type", "=", "space_hull_cruiser_1")] + hm
            if ty == "small_plane_airframe_1" and "cv_fighter" not in variants:
                mods = [(k2, o2, v2) for k2, o2, v2 in blk if k2 == "modules"]
                variants["cv_fighter"] = [("name", "=", '"Carrier Fighter"'), ("type", "=", "cv_small_plane_airframe_1")] + mods
            # And a regular design of the same light hull, for the "build a destroyer" test decision.
            if ty == "ship_hull_light_1" and "test_destroyer" not in variants:
                variants["test_destroyer"] = ([("name", "=", '"Test Destroyer"'), ("type", "=", "ship_hull_light_1")]
                                              + [(k2, o2, v2) for k2, o2, v2 in blk if k2 == "modules"])
    palette = [(176, 62, 62), (62, 98, 176), (70, 150, 80), (190, 150, 50), (130, 70, 160), (60, 160, 160)]
    tag_lines = []
    loc = ["l_english:"]
    bookmark_countries = []
    for k, tag in enumerate(tags):
        name = "Earth " + chr(ord("A") + k)
        r, g, b = palette[k % len(palette)]
        tag_lines.append('%s = "countries/%s.txt"' % (tag, name))
        write_text(os.path.join(out, "common", "countries", name + ".txt"),
                   "graphical_culture = western_european_gfx\ngraphical_culture_2d = western_european_2d\n"
                   "color = { %d %d %d }\n" % (r, g, b))
        cap_state, cap_prov = capitals[tag]
        write_text(os.path.join(out, "history", "countries", "%s - %s.txt" % (tag, name)),
                   "capital = %d\noob = \"%s_1936\"\nset_research_slots = 3\nset_convoys = 50\n"
                   "set_technology = {\n%s}\n"
                   "set_politics = {\n\truling_party = neutrality\n\tlast_election = \"1932.1.1\"\n"
                   "\telection_frequency = 48\n\telections_allowed = no\n}\n"
                   "set_popularities = {\n\tdemocratic = 0\n\tfascism = 0\n\tcommunism = 0\n\tneutrality = 100\n}\n"
                   % (cap_state, tag, "".join("\t%s = 1\n" % t for t in have + (["space_hyper_drive"] if space else [])))
                   + "".join("\n".join(dump([("create_equipment_variant", "=", v)])) + "\n" for v in variants.values()))
        regs_txt = "".join("\t\tinfantry = { x = 0 y = %d }\n\t\tinfantry = { x = 1 y = %d }\n\t\tinfantry = { x = 2 y = %d }\n" % (y, y, y) for y in range(3))
        divs = "".join("\tdivision = {\n\t\tname = \"%d. %s Division\"\n\t\tlocation = %s\n\t\tdivision_template = \"Infantry Division\"\n"
                       "\t\tstart_experience_factor = 0.3\n\t}\n" % (i + 1, name, cap_prov) for i in range(12))
        write_text(os.path.join(out, "history", "units", "%s_1936.txt" % tag),
                   "division_template = {\n\tname = \"Infantry Division\"\n\tregiments = {\n%s\t}\n}\n"
                   "units = {\n%s}\n" % (regs_txt, divs))
        for suffix in ("", "_DEF", "_ADJ"):
            loc.append(' %s%s:0 "%s"' % (tag, suffix, name))
        for ideo in ("democratic", "fascism", "communism", "neutrality"):
            for suffix in ("", "_DEF", "_ADJ"):
                loc.append(' %s_%s%s:0 "%s"' % (tag, ideo, suffix, name))
        loc.append(' %s_PLANETS_DESC:0 "All of %s, one of the planets of the loader\'s planets test."' % (tag, name))
        bookmark_countries.append('\t\t"%s" = {\n\t\t\thistory = "%s_PLANETS_DESC"\n\t\t\tideology = neutrality\n'
                                  '\t\t\tideas = { }\n\t\t\tfocuses = { }\n\t\t}\n' % (tag, tag))
        for size, (fw, fh) in (("", (82, 52)), ("medium", (41, 26)), ("small", (10, 7))):
            px = bytearray()
            for y in range(fh):
                for x in range(fw):
                    stripe = fh // 3 <= y < 2 * fh // 3
                    px += bytes((min(255, b + 60), min(255, g + 60), min(255, r + 60), 255) if stripe else (b, g, r, 255))
            tga = struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, fw, fh, 32, 8) + bytes(px)
            write_bytes(os.path.join(out, "gfx", "flags", size, tag + ".tga"), tga)
    if ds:
        # The Death Star's placeholder owner: no units, never in the bookmark; its states go to the builder.
        tag_lines.append('%s = "countries/Death Star.txt"' % DS_TAG)
        write_text(os.path.join(out, "common", "countries", "Death Star.txt"),
                   "graphical_culture = western_european_gfx\ngraphical_culture_2d = western_european_2d\ncolor = { 70 72 78 }\n")
        write_text(os.path.join(out, "history", "countries", "%s - Death Star.txt" % DS_TAG),
                   "capital = %d\nset_research_slots = 1\nset_politics = {\n\truling_party = neutrality\n"
                   "\tlast_election = \"1932.1.1\"\n\telection_frequency = 48\n\telections_allowed = no\n}\n"
                   "set_popularities = {\n\tdemocratic = 0\n\tfascism = 0\n\tcommunism = 0\n\tneutrality = 100\n}\n" % ds["capital"])
        for suffix in ("", "_DEF", "_ADJ"):
            loc.append(' %s%s:0 "%s"' % (DS_TAG, suffix, "Death Star" if suffix != "_ADJ" else "Death Star"))
            for ideo in ("democratic", "fascism", "communism", "neutrality"):
                loc.append(' %s_%s%s:0 "Death Star"' % (DS_TAG, ideo, suffix))
        for size, (fw, fh) in (("", (82, 52)), ("medium", (41, 26)), ("small", (10, 7))):
            px = bytearray()
            for yy in range(fh):
                for xx in range(fw):
                    dx, dy = (xx + 0.5) / fw - 0.5, ((yy + 0.5) / fh - 0.5) * fh / fw
                    on = dx * dx + dy * dy < 0.09
                    px += bytes((120, 118, 114, 255) if on else (30, 28, 26, 255))
            tga = struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, fw, fh, 32, 8) + bytes(px)
            write_bytes(os.path.join(out, "gfx", "flags", size, DS_TAG + ".tga"), tga)
        loc.append(' DEATH_STAR_REGION:0 "Death Star"')
        loc.append(' SPACE_ORBIT_%s:0 "Orbit of the Death Star"' % DS_TAG)
        loc.append(' PLANET_DEATH_STAR:0 "Death Star"')
        loc.append(' VICTORY_POINTS_%d:0 "Superlaser Command"' % ds["vp"])
        for sid, sname, _ in ds["states"]:
            loc.append(' STATE_%d:0 "%s"' % (sid, sname))
    write_text(os.path.join(out, "common", "country_tags", "hoi4_loader_planets.txt"), "\n".join(tag_lines) + "\n")
    write_supply_inactive(out, copies)
    if space:
        write_space_content(out, game, space, tags, loc)
        write_space_tab(out, game, loc)
        write_space_domain(out, loc, space["terrains"])
        write_space_map_mode(out, game, loc)
        write_equipment_bonus_enum(out, game)
        # The space mod's own content (tools/space_mod.py; NOTES.md U28).
        try:
            space_mod.write_space_officer_corps(out, game, loc, write_text, write_bytes, read_text)
        except space_mod.SpaceModError as e:
            fail("the Space Command: %s" % e)
        extra_tests = []
        if ds:
            # The Death Star's construction (tools/space_death_star.py; NOTES.md U31).
            import space_death_star
            space_death_star.write_death_star(out, loc, write_text, {
                "tags": tags, "ds_tag": DS_TAG, "ds_states": ds["states"], "vp": ds["vp"], "capitals": capitals,
                "dock_states": [pt["state"] for pt in space["ports"] if pt["k"] == copies], "tests": extra_tests})
        write_space_tests(out, loc, tags, extra_tests)
        write_space_start(out, space, tags, capitals, variants)
    # Character names (generals, admirals, ministers), the same plain list for every planet.
    males = "Adam Bernard Carl David Emil Felix Georg Henry Isaac Jonas Karl Leon Martin Noah Oscar Paul Robert Simon Thomas Victor"
    females = "Anna Berta Clara Dora Emma Frieda Greta Hanna Ida Julia Klara Lena Maria Nora Olga Paula Rosa Sara Tilda Vera"
    surnames = "Adler Becker Brandt Fischer Graf Hartmann Keller Lang Meyer Neumann Otto Richter Schmidt Vogel Wagner Weber Wolf Zimmer"
    names = "".join("%s = {\n\tmale = { names = { %s } }\n\tfemale = { names = { %s } }\n\tsurnames = { %s }\n"
                    "\tcallsigns = { Alpha Bravo Delta Echo Falcon }\n}\n" % (tag, males, females, surnames)
                    for tag in tags + ([DS_TAG] if ds else []))
    write_text(os.path.join(out, "common", "names", "hoi4_loader_planets_names.txt"), names)

    # Vanilla's countries: only their capital (they own nothing in this scenario, so they do not exist).
    for path in glob.glob(os.path.join(game, "history", "countries", "*.txt")):
        m = re.search(r"^\s*capital\s*=\s*(\d+)", read_text(path), re.M)
        write_text(os.path.join(out, "history", "countries", os.path.basename(path)),
                   "capital = %s\n" % (m.group(1) if m else "1"))

    write_text(os.path.join(out, "common", "bookmarks", "hoi4_loader_planets.txt"),
               "bookmarks = {\n\tbookmark = {\n\t\tname = \"PLANETS_BOOKMARK_NAME\"\n\t\tdesc = \"PLANETS_BOOKMARK_DESC\"\n"
               "\t\tdate = 1936.1.1.12\n\t\tpicture = \"GFX_select_date_1936\"\n\t\tdefault_country = \"%s\"\n\t\tdefault = yes\n%s"
               "\t\t\"---\" = {\n\t\t\thistory = \"PLANETS_BOOKMARK_DESC\"\n\t\t}\n\t}\n}\n" % (tags[0], "".join(bookmark_countries)))
    loc.append(' PLANETS_BOOKMARK_NAME:0 "The Planets"')
    loc.append(' PLANETS_BOOKMARK_DESC:0 "%d copies of the world, one country each (hoi4_loader planets test)."' % copies)
    # No name: the game writes a sea region's name across the map, and the gaps' region surrounds the space
    # map, so its name would run across space.
    loc.append(' STRATEGICREGION_PLANET_GAP:0 ""')
    # The globe: one planet per copy, side by side in the overview (hoi4_loader's globe, NOTES.md Part T).
    planets = []
    for k, tag in enumerate(tags):
        letter = chr(ord("A") + k)
        loc.append(' PLANET_EARTH_%s:0 "%s"' % (letter, space["planets"][k]["name"] if band else "Earth " + letter))
        ox = (k - (copies - 1) / 2.0) * 1.4
        orbit = ""
        if space:
            # Its hole in the space map: the centre of its n x n cells; the disc reaches the hole's corners,
            # so its spaceport docks (only there for their naval bases) lie under the planet, out of sight.
            # The planet's size in space is its hole's.
            cx, cz, radius = space["discs"][k]
            orbit = "\t\torbit = { x = %.0f y = %.0f radius = %d }\n" % (cx, cz, radius)
        runtime = ""
        if space and k == copies - 1 and copies > 1:
            # The last planet tests the globe's runtime keys (NOTES.md U31): hidden while a global flag is
            # set, and a stage drawn as a picture that can't be entered (the "Space tests" decisions).
            runtime = "\t\thidden_by = hl_test_planet_hidden\n"
        planets.append("\tplanet = {\n\t\tname = PLANET_EARTH_%s\n\t\tx = 0  y = %d  width = %d  height = %d\n"
                       "\t\toverview = { x = %.2f y = 0 size = 1 }\n%s%s\t}\n" % (letter, zoff(k), map_w, map_h, ox, orbit, runtime))
    if ds:
        # The Death Star (NOTES.md U31): shown from Project Stardust (hl_death_star_project), its frame
        # (stage 1, closed) until it is finished (stage 2: its own map, open).
        k = copies
        cx, cz, radius = space["discs"][k]
        write_stage_test_image(os.path.join(out, "gfx", "hoi4_loader_planets_test", "death_star_frame.png"))
        planets.append("\tplanet = {\n\t\tname = PLANET_DEATH_STAR\n\t\tx = 0  y = %d  width = %d  height = %d\n"
                       "\t\tnorth = 90  south = -90  polar_cap_north = 90  polar_cap_south = -90\n"
                       "\t\toverview = { x = %.2f y = 0 size = 0.3 }\n\t\torbit = { x = %.0f y = %.0f radius = %d }\n"
                       "\t\tshown_by = hl_death_star_project\n\t\tstages = {\n\t\t\tflag = hl_death_star_stage\n"
                       "\t\t\t1 = { image = \"gfx/hoi4_loader_planets_test/death_star_frame.png\" enter = no }\n\t\t}\n\t}\n"
                       % (space["z0"] + space_h + gap, DS_W, DS_H, (copies / 2.0 + 0.3) * 1.4, cx, cz, radius))
    # The camera may go higher, for the overview (hoi4_loader's camera_range raises the far plane with it).
    write_text(os.path.join(out, "common", "defines", "zz_hoi4_loader_planets.lua"),
               "-- hoi4_loader planets test: a higher camera for the overview of the planets."+"\n"
               "NDefines.NFrontend.CAMERA_MAX_HEIGHT = 6000.0"+"\n")
    space_keys = ""
    if space:
        # The space map: zoomed out past space_height over a planet's globe (NOTES.md Part U).
        space_keys = "\tspace = { x = 0 y = %d width = %d height = %d }\n\tspace_height = 2600\n" % (space["z0"], space["ws"], space_h)
    bg = ""
    if args.background:
        with open(args.background, "rb") as f:
            data = f.read()
        ext = os.path.splitext(args.background)[1].lower() or ".png"
        write_bytes(os.path.join(out, "gfx", "hoi4_loader_planets_test", "space" + ext), data)
        bg = '\tbackground = "gfx/hoi4_loader_planets_test/space%s"\n' % ext
    write_text(os.path.join(out, "common", "hoi4_loader_globe", "hoi4_loader_planets_globe.txt"),
               "# hoi4_loader's globe for the planets test (written by tools/make_planets_map.py).\n"
               "# Flat below 400; a globe from 2200 or once the view reaches past the planet's edge; from 2600 the\n"
               "# overview of all planets, the whole of it at 6000 (the camera's highest, raised in common/defines;\n"
               "# the loader's camera_range moves the far plane with it).\n"
               "globe = {\n\tdefault = yes\n\tflat_height = 400\n\tglobe_height = 2200\n\ttransition = 0.35\n"
               "\tnorth = 82\n\tsouth = -60\n\tpolar_cap_north = 85\n\tpolar_cap_south = -68\n%s"
               "\toverview_height = 2600\n\toverview_full_height = 6000\n%s%s}\n" % (bg, space_keys, "".join(planets)))
    # Victory point names for the copies.
    vp = {}
    for path in glob.glob(os.path.join(game, "localisation", "english", "*.yml")):
        for m in re.finditer(r'^\s*VICTORY_POINTS_(\d+):\d*\s*"(.*)"\s*$', read_text(path), re.M):
            vp[int(m.group(1))] = m.group(2)
    # A copy's ids are vanilla's renumbered (lite copies are packed), so a province's new id may be another
    # province's vanilla key: every head whose id is a vanilla key gets its own name (or none), in
    # localisation/english/replace/ (the only place a mod's key wins over vanilla's).
    vp_loc = ["l_english:"] + [line for line in loc if line.startswith(" VICTORY_POINTS_")]  # the Death Star's
    loc = [line for line in loc if not line.startswith(" VICTORY_POINTS_")]
    for k in range(copies):
        if k == 0 and k not in lite:
            continue
        for pid in range(1, poff + 1):
            if head_of(k, pid) == pid and (pid in vp or pmaps[k][pid] in vp):
                vp_loc.append(' VICTORY_POINTS_%d:0 "%s"' % (pmaps[k][pid], vp.get(pid, "")))
    write_text(os.path.join(out, "localisation", "english", "replace", "hoi4_loader_planets_vp_l_english.yml"),
               "\n".join(vp_loc) + "\n", bom=True)
    write_text(os.path.join(out, "localisation", "english", "hoi4_loader_planets_l_english.yml"), "\n".join(loc) + "\n", bom=True)

    write_text(os.path.join(out, "descriptor.mod"),
               'version="1"\nname="hoi4_loader planets test"\nsupported_version="1.20.*"\n'
               'replace_path="history/states"\nreplace_path="map/strategicregions"\nreplace_path="common/bookmarks"\n')
    write_text(out.rstrip("/\\") + ".mod",
               'version="1"\nname="hoi4_loader planets test"\nsupported_version="1.20.*"\n'
               'replace_path="history/states"\nreplace_path="map/strategicregions"\nreplace_path="common/bookmarks"\n'
               'path="%s"\n' % os.path.abspath(out).replace("\\", "/"))
    print("done: %d planets (%s), map %d x %d, %d provinces, %d states, %d strategic regions"
          % (copies, ", ".join(tags), map_w, total_h, next_id - 1, soff * copies, roff * copies + (1 if lakes else 0)))
    print("planet k lies at z = k * %d (y in the globe settings), %d high" % (zstep, map_h))


if __name__ == "__main__":
    main()
