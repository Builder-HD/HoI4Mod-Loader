"""A world from Azgaar's Fantasy Map Generator (azgaar.github.io): its full JSON export (Export > JSON, Full).

Taken from the export: the land and lakes (cell polygons), heights, biomes, rivers, countries (Azgaar's
states), provinces (they become one or more HoI4 states each), towns (burgs: victory points, urban land,
ports, factories), population (manpower), development (infrastructure), deposits (resources), roads and
trails (railways), forms of government (ideologies), names and colours. Azgaar's cells are too coarse
for HoI4's provinces, so the generator still cuts its own, but never across an Azgaar province border.
Not used: markers, religions, markets, military, zones, notes."""
import json
import math
import os
import re
import unicodedata
from array import array
from collections import deque

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageMath

from . import config, edits, noise
from .geography import LAKE, LAND, SEA, T_INDEX
from .provinces import Warp

MARGIN_X = 0.04        # ocean added left and right (the map wraps east-west), share of Azgaar's width
# Ocean at the top and bottom: more at the top, where the main menu's title band covers the map.
MARGIN_TOP, MARGIN_BOTTOM = 0.02, 0.02   # ocean above and below (the logo frame sits above the top edge)
SEA_LEVEL = 20         # Azgaar's heights: 0..100, land from 20; metres = (h - 18) ** heightExponent
HILLS_M, MOUNTAIN_M = 400.0, 1100.0
# Metres to the generator's elev (heightmap = 96 + 130 elev), so the terrains' mean heights come out near
# vanilla's (plains 102, hills 115, mountains 129): up to the hills linear to 0.1, to the mountains 0.2,
# above that compressed (Azgaar's peaks reach 5,000 m and more).
HILLS_E, MOUNTAIN_E = 0.1, 0.2


def elev_of(m):
    if m <= HILLS_M:
        return HILLS_E * m / HILLS_M
    if m <= MOUNTAIN_M:
        return HILLS_E + (MOUNTAIN_E - HILLS_E) * (m - HILLS_M) / (MOUNTAIN_M - HILLS_M)
    return min(0.9, MOUNTAIN_E + (m - MOUNTAIN_M) / 9000.0)
URBAN_SHARE = 0.015    # land drawn urban around cities (by population)
# Building slots per state category (vanilla common/state_category): factories stay within them.
SLOTS = {"rural": 2, "town": 4, "large_town": 5, "city": 6, "large_city": 8, "metropolis": 10}

BIOME_TERRAIN = {"Marine": "plains", "Hot desert": "desert", "Cold desert": "desert", "Savanna": "plains",
                 "Grassland": "plains", "Tropical seasonal forest": "jungle", "Temperate deciduous forest": "forest",
                 "Tropical rainforest": "jungle", "Temperate rainforest": "forest", "Taiga": "forest",
                 "Tundra": "plains", "Glacier": "mountain", "Wetland": "marsh"}
# Azgaar's goods that mark a deposit of a HoI4 resource.
GOOD_RESOURCE = {"Oil": "oil", "Tar": "oil", "Iron": "steel", "Coal": "coal", "Clay": "aluminium",
                 "Tin": "tungsten", "Copper": "chromium", "Silver": "chromium"}
FORM_IDEOLOGY = {"Republic": "democratic", "Monarchy": "neutrality", "Union": "neutrality",
                 "Theocracy": "theocracy", "Anarchy": "anarchy"}
TINCTURES = {"argent": (235, 235, 235), "or": (240, 190, 40), "gules": (190, 25, 35), "azure": (30, 70, 165),
             "sable": (25, 25, 25), "vert": (25, 120, 50), "purpure": (115, 45, 125), "murrey": (130, 30, 70),
             "sanguine": (140, 20, 20), "tenne": (200, 100, 30), "tenné": (200, 100, 30)}

_cache = {}


def load(path):
    """The export at path (cached while the file is unchanged)."""
    try:
        st = os.stat(path)
    except OSError:
        raise config.SettingsError("azgaar: no file %s" % path)
    k = (os.path.abspath(path), st.st_mtime, st.st_size)
    if k not in _cache:
        try:
            with open(path, encoding="utf-8") as f:
                raw = json.load(f)
        except (OSError, ValueError) as e:
            raise config.SettingsError("azgaar: %s is not JSON (%s)" % (path, e))
        _cache.clear()
        _cache[k] = AzMap(raw)
    return _cache[k]


def ascii_name(text):
    """A name safe for file names: accents dropped, other characters out."""
    t = unicodedata.normalize("NFKD", text).encode("ascii", "ignore").decode("ascii")
    t = "".join(ch for ch in t if ch.isalnum() or ch in " -'")
    return t.strip() or "Country"


def polygon_area(pts):
    a = 0.0
    for (x0, y0), (x1, y1) in zip(pts, pts[1:] + pts[:1]):
        a += x0 * y1 - x1 * y0
    return abs(a) / 2.0


class AzMap:
    def __init__(self, raw):
        try:
            info, pack = raw["info"], raw["pack"]
            self.W, self.H = float(info["width"]), float(info["height"])
            cells, verts = pack["cells"], pack["vertices"]
            vp = [v["p"] for v in verts]
            self.poly = [[tuple(vp[v]) for v in c["v"]] for c in cells]
            self.h = [c["h"] for c in cells]
        except (KeyError, TypeError, IndexError):
            raise config.SettingsError("azgaar: not a full JSON export of Azgaar's map (Export > JSON, Full)")
        self.name = info.get("mapName") or "Azgaar world"
        self.exponent = float(raw.get("settings", {}).get("heightExponent", 2) or 2)
        n = len(cells)
        self.n = n
        self.centre = [tuple(c["p"]) for c in cells]
        self.feature = [c.get("f", 0) for c in cells]
        self.biome = [c.get("biome", 0) for c in cells]
        self.state = [c.get("state", 0) for c in cells]
        self.province = [c.get("province", 0) for c in cells]
        self.pop = [c.get("pop", 0) or 0 for c in cells]
        self.dev = [c.get("development", 0) or 0 for c in cells]
        self.good = [c.get("good", 0) or 0 for c in cells]
        self.near = [c.get("c", []) for c in cells]
        self.features = {f["i"]: f for f in pack.get("features", []) if isinstance(f, dict)}
        self.biome_names = [b.get("name", "") for b in pack.get("biomes", [])]
        self.goods = {g["i"]: g.get("name", "") for g in pack.get("goods", []) if isinstance(g, dict)}
        self.states = {s["i"]: s for s in pack.get("states", []) if isinstance(s, dict) and s.get("i")
                       and not s.get("removed")}
        self.provinces = {p["i"]: p for p in pack.get("provinces", []) if isinstance(p, dict) and p.get("i")
                          and not p.get("removed")}
        self.burgs = [b for b in pack.get("burgs", []) if isinstance(b, dict) and b.get("i") and not b.get("removed")
                      and "x" in b and "y" in b]
        self.rivers = [r for r in pack.get("rivers", []) if isinstance(r, dict)]
        self.routes = [r for r in pack.get("routes", []) if isinstance(r, dict)]
        self.cultures = {c["i"]: c for c in pack.get("cultures", []) if isinstance(c, dict) and "i" in c}
        self.name_bases = raw.get("nameBases", []) or []
        self.land = [hh >= SEA_LEVEL for hh in self.h]
        self.lake = [not self.land[i] and self.features.get(self.feature[i], {}).get("type") == "lake" for i in range(n)]
        self.land_area = sum(polygon_area(self.poly[i]) for i in range(n) if self.land[i] and len(self.poly[i]) >= 3)
        if self.land_area <= 0:
            raise config.SettingsError("azgaar: the map has no land")
        self.zone, self.zone_key = self._zones()

    def _zones(self):
        """Per cell its zone (land only): its Azgaar province, else its state; unowned land the zone of its
        owned neighbours (else the nearest owned cell's). Returns (zones, zone -> ("p", id) or ("s", id))."""
        n = self.n
        keys = {}
        zone = [0] * n
        for i in range(n):
            if not self.land[i]:
                continue
            pr = self.province[i] if self.province[i] in self.provinces else 0
            st = self.state[i] if self.state[i] in self.states else 0
            k = ("p", pr) if pr else ("s", st) if st else None
            if k:
                zone[i] = keys.setdefault(k, len(keys) + 1)
        todo = [i for i in range(n) if self.land[i] and not zone[i]]
        while todo:
            left = []
            for i in todo:
                votes = {}
                for j in self.near[i]:
                    if 0 <= j < n and zone[j]:
                        votes[zone[j]] = votes.get(zone[j], 0) + 1
                if votes:
                    zone[i] = max(votes, key=votes.get)
                else:
                    left.append(i)
            if len(left) == len(todo):
                break
            todo = left
        if todo:
            owned = [i for i in range(n) if zone[i]]
            if not owned:  # no countries at all: one for the whole world
                keys[("s", 0)] = 1
                for i in todo:
                    zone[i] = 1
            else:
                for i in todo:
                    cx, cy = self.centre[i]
                    j = min(owned, key=lambda j: (self.centre[j][0] - cx) ** 2 + (self.centre[j][1] - cy) ** 2)
                    zone[i] = zone[j]
        return zone, {v: k for k, v in keys.items()}

    def zone_state(self, z):
        kind, i = self.zone_key[z]
        return self.provinces[i].get("state", 0) if kind == "p" else i

    def aspect(self):
        return self.W * (1 + 2 * MARGIN_X) / (self.H * (1 + MARGIN_TOP + MARGIN_BOTTOM))

    def land_share(self):
        return self.land_area / (self.W * self.H * (1 + 2 * MARGIN_X) * (1 + MARGIN_TOP + MARGIN_BOTTOM))

    def frame(self, w, h):
        """(k, ox, oy): map pixel = (ox + x * k, oy + y * k) for Azgaar's (x, y)."""
        my = 1 + MARGIN_TOP + MARGIN_BOTTOM
        k = min(w / (self.W * (1 + 2 * MARGIN_X)), h / (self.H * my))
        return k, (w - self.W * k) / 2.0, (h - self.H * k * my) / 2.0 + self.H * k * MARGIN_TOP

    def name_list(self, culture):
        """Place names of a culture's name base (Azgaar's own lists), or []."""
        c = self.cultures.get(culture, {})
        base = c.get("base")
        nb = None
        if isinstance(base, int) and 0 <= base < len(self.name_bases):
            nb = self.name_bases[base]
        else:
            nb = next((b for b in self.name_bases if isinstance(b, dict) and b.get("id") == base), None)
        if not isinstance(nb, dict):
            return []
        names = (nb.get("places") or {}).get("names") if isinstance(nb.get("places"), dict) else None
        if not names and isinstance(nb.get("b"), str):
            names = nb["b"].split(",")
        return [x.strip() for x in names or [] if x and x.strip()]


def _smooth(im, r):
    """A Pillow 'F' image smoothed over about r pixels (box down, bilinear up)."""
    if r <= 1:
        return im
    w, h = im.size
    small = im.resize((max(1, w // r), max(1, h // r)), Image.Resampling.BOX)
    return small.resize((w, h), Image.Resampling.BILINEAR)


def _round_cells(az, img, tc, w, h, cell_px):
    """Rounds the corners of the cells drawn in img ("I", cell + 1, 0 outside). Azgaar's cells come from a
    jittered square grid, so coasts and borders along them are staircases of near right angles. A mode
    filter over about 0.6 of a cell rounds them (single cells stay). It runs on colours that differ within
    two steps of the cell graph, so the colour a pixel gets names one cell next to its own."""
    n = az.n
    col = [0] * n
    for i in range(n):
        used = set()
        for j in az.near[i]:
            if 0 <= j < n:
                used.add(col[j])
                used.update(col[k] for k in az.near[j] if 0 <= k < n)
        c = 1
        while c in used:
            c += 1
        if c > 255:
            return img            # not colourable in a byte: left as drawn
        col[i] = c
    cim = Image.new("L", (w, h), 0)
    dr = ImageDraw.Draw(cim)
    for i, poly in enumerate(az.poly):
        if len(poly) >= 3:
            dr.polygon([tc(p) for p in poly], fill=col[i])
    size = max(3, int(cell_px * 0.6) | 1)
    mode = cim.filter(ImageFilter.ModeFilter(size))
    diff = ImageChops.difference(cim, mode).tobytes()
    mb = mode.tobytes()
    lab = array("i")
    lab.frombytes(img.tobytes())
    old = array("i", lab)
    r = size // 2
    for m in re.finditer(rb"[^\x00]", diff):
        q = m.start()
        c = mb[q]
        if c == 0:
            lab[q] = 0
            continue
        o = old[q] - 1
        new = -1
        if o >= 0:
            for j in az.near[o]:
                if 0 <= j < n and col[j] == c:
                    new = j
                    break
            else:
                for j in az.near[o]:
                    if 0 <= j < n:
                        new = next((k for k in az.near[j] if 0 <= k < n and col[k] == c), -1)
                        if new >= 0:
                            break
        else:                     # outside the cells: the cell of that colour nearby
            x, y = q % w, q // w
            for dy in range(-r, r + 1, 2):
                for dx in range(-r, r + 1, 2):
                    xx, yy = x + dx, y + dy
                    if 0 <= xx < w and 0 <= yy < h:
                        k = old[yy * w + xx] - 1
                        if k >= 0 and col[k] == c:
                            new = k
                            break
                if new >= 0:
                    break
        if new >= 0:
            lab[q] = new + 1
    return Image.frombytes("I", (w, h), lab.tobytes())


def _smooth_coasts(az, img, w, h, cell_px, rng, tc):
    """Smooths the line between land and water at the scale of a cell (the staircase of cell edges is a
    cell long): the land mask blurred by 0.4 of a cell and cut at half, keeping a disc round every cell's
    centre (a fifth of a cell) and a line to each neighbour on the same side (0.3 of a cell wide) on
    its side, so single-cell islands and lakes stay. The cut is moved by
    fractal noise (ragged shores). A pixel that changes side takes the cell of the nearest pixel on its
    new side."""
    n = az.n
    lab = array("i")
    lab.frombytes(img.tobytes())
    is_land = bytes([0]) + bytes(255 if az.land[c] else 0 for c in range(n))
    lm = bytes(is_land[v] for v in lab)
    land = Image.frombytes("L", (w, h), lm)
    # Cores: a disc round each cell's centre stays on the cell's side (single cells survive; the
    # shore between centres is free).
    core_land, core_water = Image.new("L", (w, h), 0), Image.new("L", (w, h), 0)
    dl, dw = ImageDraw.Draw(core_land), ImageDraw.Draw(core_water)
    r = max(1.0, cell_px * 0.22)
    lw = max(1, int(round(cell_px * 0.3)))
    for i in range(n):
        if len(az.poly[i]) >= 3:
            x, y = tc(az.centre[i])
            dr = dl if az.land[i] else dw
            dr.ellipse((x - r, y - r, x + r, y + r), fill=255)
            for j in az.near[i]:    # and a line to each neighbour on the same side: one-cell channels
                if i < j < n and len(az.poly[j]) >= 3 and az.land[j] == az.land[i]:   # and isthmuses hold
                    x2, y2 = tc(az.centre[j])
                    if abs(x2 - x) < w / 2:
                        dr.line((x, y, x2, y2), fill=255, width=lw)
    core_land = ImageChops.darker(core_land, land)          # only where the cell was drawn
    core_water = ImageChops.darker(core_water, ImageChops.invert(land))
    blur = land.filter(ImageFilter.GaussianBlur(max(1.0, cell_px * 0.4)))
    rough = noise.fbm(rng, w, h, max(8, int(w / (cell_px * 0.8))), octaves=5, persistence=0.6)
    soft = ImageMath.lambda_eval(lambda a: (a["b"] > 127.5 + (a["n"] - 0.5) * 600) * 255,
                                 b=blur.convert("F"), n=rough).convert("L")
    new = ImageChops.lighter(core_land, ImageChops.darker(soft, ImageChops.invert(core_water)))
    nb = new.tobytes()
    changed = [m.start() for m in re.finditer(rb"[^\x00]", ImageChops.difference(new, land).tobytes())]
    _fill_from_side(lab, w, h, changed, nb.__getitem__, nb)
    return Image.frombytes("I", (w, h), lab.tobytes())


def _fill_from_side(lab, w, h, changed, side_of, target):
    """Gives each changed pixel (lab -1 meanwhile) the cell of the nearest pixel that is not changed and
    whose side_of equals the pixel's target (4-neighbour spread). Pixels left unreached keep old."""
    todo = set(changed)
    old = {q: lab[q] for q in changed}
    for q in changed:
        lab[q] = -1
    frontier = deque()
    for q in changed:
        x = q % w
        for r in (q - 1 if x > 0 else -1, q + 1 if x < w - 1 else -1, q - w, q + w):
            if 0 <= r < w * h and r not in todo and side_of(r) == target[q]:
                lab[q] = lab[r]
                frontier.append(q)
                break
    while frontier:
        q = frontier.popleft()
        x = q % w
        for r in (q - 1 if x > 0 else -1, q + 1 if x < w - 1 else -1, q - w, q + w):
            if 0 <= r < w * h and lab[r] == -1 and target[r] == target[q]:
                lab[r] = lab[q]
                frontier.append(r)
    for q in changed:
        if lab[q] == -1:
            lab[q] = old[q]


def _smooth_zones(az, img, w, h, cell_px):
    """Smooths the borders between Azgaar's provinces (states and countries follow them; they are cell
    edges, so staircases): a mode filter over 0.9 of a cell on the land, on colours that differ between
    provinces up to two steps apart. A pixel that changes province takes the nearest cell of it."""
    n = az.n
    zn = az.zone
    nz = max(zn) + 1 if n else 1
    zadj = [set() for _ in range(nz)]
    for i in range(n):
        a = zn[i]
        if a and az.land[i]:
            for j in az.near[i]:
                if 0 <= j < n and az.land[j] and zn[j] and zn[j] != a:
                    zadj[a].add(zn[j])
    col = [0] * nz
    for z in range(1, nz):
        used = set()
        for y in zadj[z]:
            used.add(col[y])
            used.update(col[k] for k in zadj[y])
        c = 1
        while c in used:
            c += 1
        if c > 255:
            return img
        col[z] = c
    lab = array("i")
    lab.frombytes(img.tobytes())
    zcol = bytes([0]) + bytes(col[zn[c]] if az.land[c] and zn[c] else 0 for c in range(n))
    cb = bytes(zcol[v] for v in lab)
    mode = Image.frombytes("L", (w, h), cb).filter(ImageFilter.ModeFilter(max(3, int(cell_px * 0.9) | 1)))
    mb = mode.tobytes()
    zone_at = lambda q: zn[lab[q] - 1] if lab[q] > 0 and az.land[lab[q] - 1] else 0
    target, changed = {}, []
    for m in re.finditer(rb"[^\x00]", ImageChops.difference(Image.frombytes("L", (w, h), cb), mode).tobytes()):
        q = m.start()
        if cb[q] == 0 or mb[q] == 0:
            continue                  # water, or land the filter would make water: as drawn
        z = zone_at(q)
        t = next((y for y in zadj[z] if col[y] == mb[q]), 0)
        if t:
            target[q] = t
            changed.append(q)
    _fill_from_side(lab, w, h, changed, zone_at, _Target(target))
    return Image.frombytes("I", (w, h), lab.tobytes())


class _Target(dict):
    """target zone per changed pixel; other pixels: none."""
    def __missing__(self, key):
        return None


def geography(az, s, d, scale, progress=None):
    """The coarse grid from the export: like geography.generate's dict, plus zone (Azgaar province per land
    cell), cell (Azgaar cell per coarse cell, -1 outside) and burg (coarse cell per burg)."""
    w, h = d["w"] // scale, d["h"] // scale
    n = w * h
    rng = config.sub_rng(s, "geography")
    k, ox, oy = az.frame(d["w"], d["h"])
    ks, oxs, oys = k / scale, ox / scale, oy / scale

    def tc(p):
        return oxs + p[0] * ks, oys + p[1] * ks

    img = Image.new("I", (w, h), 0)
    dr = ImageDraw.Draw(img)
    for i, poly in enumerate(az.poly):
        if len(poly) >= 3:
            dr.polygon([tc(p) for p in poly], fill=i + 1)
    cell_px = math.sqrt(az.W * az.H / max(1, az.n)) * ks
    img = _round_cells(az, img, tc, w, h, cell_px)
    img = _smooth_coasts(az, img, w, h, cell_px, rng, tc)
    img = _smooth_zones(az, img, w, h, cell_px)
    # Bend the cells' straight edges (coasts and borders): a warp of about half a cell.
    tile = max(2, int(cell_px / 2))
    while tile > 2 and (w % tile or h % tile):
        tile -= 1
    # Three bends, each finer: a broad one (over a cell and more) so long smoothed borders and coasts
    # wander, then two that roughen them (one alone leaves long straight runs between its kinks).
    bend = min(1.0, 0.4 + float(s["border_roughness"]))
    for t, f in ((max(2, int(cell_px * 1.2)), 0.3), (tile, 0.45), (max(2, tile // 3), 0.45)):
        while t > 2 and (w % t or h % t):
            t -= 1
        if w % t == 0 and h % t == 0:
            warp = Warp(rng, w, h, t, t * f * bend)
            img = img.transform((w, h), Image.Transform.MESH, warp.mesh(1), resample=Image.Resampling.NEAREST)
    cell = array("i")
    cell.frombytes(img.tobytes())
    for i in range(n):
        cell[i] -= 1
    if progress:
        progress("azgaar: %d cells drawn on %d x %d" % (az.n, w, h))

    cls = bytearray(n)
    zone = array("i", bytes(4 * n))
    for i in range(n):
        c = cell[i]
        if c < 0:
            cls[i] = SEA
        elif az.land[c]:
            cls[i] = LAND
            zone[i] = az.zone[c]
        else:
            cls[i] = LAKE if az.lake[c] else SEA

    # Heights: Azgaar's per cell (in metres), smoothed over half a cell, with a little detail.
    ev = [elev_of(max(0.0, (hh - 18) ** az.exponent)) if hh >= SEA_LEVEL else 0.0 for hh in az.h]
    base = array("f", (ev[c] if c >= 0 and cls[i] == LAND else 0.0 for i, c in enumerate(cell)))
    sm = noise.to_array(_smooth(noise.from_array(base, w, h), max(1, int(cell_px / 2))))
    detail = noise.to_array(noise.fbm(rng, w, h, max(8, w // 24), octaves=4))
    rid = noise.to_array(noise.ridged(rng, w, h, max(8, w // 40), octaves=4))
    # Uneven hill and mountain edges (Azgaar's smooth domes would ring every range with an even band of hills).
    edge = noise.to_array(noise.fbm(rng, w, h, max(8, w // 30), octaves=4, persistence=0.6))
    # Rivers: Azgaar's carved into the heights, so the river drawer's flow follows them.
    rmask = Image.new("L", (w, h), 0)
    rd = ImageDraw.Draw(rmask)
    for r in az.rivers:
        pts = [tc(az.centre[c]) for c in r.get("cells", []) if isinstance(c, int) and 0 <= c < az.n]
        if len(pts) >= 2:
            rd.line(pts, fill=255, width=max(1, int(round(cell_px * 0.2))))
    rm = rmask.filter(ImageFilter.GaussianBlur(max(1.0, cell_px * 0.3))).tobytes()
    elev = array("f", bytes(4 * n))
    terr = bytearray(n)
    hills_e, mount_e = HILLS_E, MOUNTAIN_E
    btr = [T_INDEX[BIOME_TERRAIN.get(name, "plains")] for name in az.biome_names] or [0]
    # Biome edges: each cell takes the biome of a point moved by noise (up to most of an Azgaar cell), so
    # forests and deserts end in ragged lines, not along the cells' straight edges.
    bcells = max(4.0, w / (cell_px * 1.5))
    bx = noise.to_array(noise.fbm(rng, w, h, bcells, octaves=5, persistence=0.6))
    by = noise.to_array(noise.fbm(rng, w, h, bcells, octaves=5, persistence=0.6))
    bamp = cell_px * 1.6
    for i in range(n):
        if cls[i] != LAND:
            elev[i] = -0.1
            continue
        e = sm[i]
        v = edge[i] - 0.5
        t = (T_INDEX["mountain"] if e >= mount_e * (1.0 - 0.5 * v) else
             T_INDEX["hills"] if e >= hills_e * (1.0 - 1.6 * v) else None)
        if t is None:
            xx = min(w - 1, max(0, int(i % w + (bx[i] - 0.5) * 2.0 * bamp)))
            yy = min(h - 1, max(0, int(i // w + (by[i] - 0.5) * 2.0 * bamp)))
            c = cell[yy * w + xx]
            if c < 0 or not az.land[c]:
                c = cell[i]
            b = az.biome[c] if c >= 0 else 0
            t = btr[b] if 0 <= b < len(btr) else 0
        terr[i] = t
        m = min(1.0, max(0.0, (e - hills_e) / (mount_e - hills_e + 1e-6)))
        e = e + 0.012 * (detail[i] - 0.5) + 0.12 * m * rid[i] ** 2 - 0.05 * rm[i] / 255.0
        elev[i] = max(0.004, e)

    # Burgs: their coarse cell (the nearest land), cities drawn urban by population.
    burg_cell = []
    for b in az.burgs:
        x, y = tc((b["x"], b["y"]))
        burg_cell.append(_nearest_land(cls, w, h, int(x), int(y)))
    big = [(bi, b) for bi, b in enumerate(az.burgs) if b.get("capital") or b.get("group") in ("city", "capital")]
    spop = sum(max(0.5, b.get("population", 1)) for _, b in big) or 1.0
    land_cells = cls.count(LAND)
    c = math.sqrt(URBAN_SHARE * land_cells / (math.pi * spop))
    # Cities and towns: built-up land of their population's size, in irregular shapes (lobes along a few
    # directions, a ragged edge from noise, some loose blocks around), not discs.
    ufield = noise.to_array(noise.fbm(rng, w, h, max(8, w // 5), octaves=3, persistence=0.6))
    urban = T_INDEX["urban"]
    bigset = {bi for bi, _ in big}
    towns = sorted(((bi, b) for bi, b in enumerate(az.burgs) if bi not in bigset and b.get("group") == "town"),
                   key=lambda t: -t[1].get("population", 0))
    towns = towns[:len(towns) // 5]              # the larger towns only (the rest stay villages on the map)
    for bi, b in big + towns:
        i = burg_cell[bi]
        if i is None:
            continue
        r = c * math.sqrt(max(0.5, b.get("population", 1))) * (1.0 if bi in bigset else 0.8)
        if r < 0.8:
            continue
        x0, y0 = i % w, i // w
        p1, p2, p3 = rng.uniform(0, 6.3), rng.uniform(0, 6.3), rng.uniform(0, 6.3)
        k1 = rng.choice((2, 3, 3, 4))
        ri = int(r * 2.7) + 2       # the shape's reach: lobes up to 1.63 x (1 + the noise's 0.6) x r
        for yy in range(max(0, y0 - ri), min(h, y0 + ri + 1)):
            for xx in range(max(0, x0 - ri), min(w, x0 + ri + 1)):
                j = yy * w + xx
                if cls[j] != LAND:
                    continue
                dx, dy = xx - x0, yy - y0
                a = math.atan2(dy, dx)
                lobe = 1.0 + 0.35 * math.sin(k1 * a + p1) + 0.18 * math.sin((k1 + 2) * a + p2) + 0.1 * math.sin(a + p3)
                score = math.sqrt(dx * dx + dy * dy) / (r * lobe) - 0.6 * (ufield[j] - 0.5) * 2.0
                if score < 1.0 or (dx == 0 and dy == 0):
                    terr[j] = urban
    if progress:
        progress("azgaar: heights, terrain, %d rivers carved, %d burgs" % (len(az.rivers), len(az.burgs)))
    return {"cw": w, "ch": h, "cls": cls, "terr": terr, "elev": elev, "zone": zone, "cell": cell,
            "burg": burg_cell, "az": az, "tc": tc}


def _nearest_land(cls, w, h, x, y, radius=12):
    x, y = min(w - 1, max(0, x)), min(h - 1, max(0, y))
    if cls[y * w + x] == LAND:
        return y * w + x
    for r in range(1, radius + 1):
        best = None
        for dy in range(-r, r + 1):
            for dx in range(-r, r + 1):
                if max(abs(dx), abs(dy)) != r:
                    continue
                xx, yy = x + dx, y + dy
                if 0 <= xx < w and 0 <= yy < h and cls[yy * w + xx] == LAND:
                    dd = dx * dx + dy * dy
                    if best is None or dd < best[0]:
                        best = (dd, yy * w + xx)
        if best:
            return best[1]
    return None


def burg_provinces(geo, prov):
    """Per burg its land province (None if it fell in the water)."""
    lab, pcls = prov["lab"], prov["pcls"]
    out = []
    for i in geo["burg"]:
        p = lab[i] if i is not None else None
        out.append(p if p is not None and pcls[p] == LAND else None)
    return out


def urban_provinces(geo, prov):
    """Provinces of capitals and cities: drawn urban whatever their land votes."""
    az = geo["az"]
    bp = burg_provinces(geo, prov)
    return {bp[bi] for bi, b in enumerate(az.burgs) if bp[bi] and (b.get("capital") or b.get("group") in ("city", "capital"))}


def politics(az, s, d, prov, pairs, cent, geo, progress=None, extra_states=None):
    """Countries from Azgaar's states, states from its provinces (each connected piece split by
    provinces_per_state; islands and exclaves are states of their own)."""
    from . import politics as pl
    rng = config.sub_rng(s, "politics")
    G = pl.Geo(cent, d["w"])
    graph = pl.graphs(prov, pairs)
    land, sea, lakes, lnear, snear = graph
    lab, zone = prov["lab"], geo["zone"]
    pz = [0] * (prov["n"] + 1)
    for i, v in enumerate(lab):
        if zone[i]:
            pz[v] = zone[i]
    by_zone = {}
    for p in land:
        by_zone.setdefault(pz[p], []).append(p)
    pps = float(s["provinces_per_state"])
    ppos = lambda p: cent[p]
    states, state_zone = [None], [None]
    for z in sorted(by_zone):
        provs = by_zone[z]
        znear = {p: [q for q in lnear[p] if pz[q] == z] for p in provs}
        comps = sorted(pl.graph_components(provs, znear), key=len, reverse=True)
        # Each connected piece of the province is split on its own: an island or an exclave is never
        # part of a state on another piece of land.
        groups = []
        for c in comps:
            groups.extend(pl.partition(rng, c, znear, ppos, G, pps))
        for g in groups:
            states.append(g)
            state_zone.append(z)
    states, origin = edits.carve(states, extra_states)
    state_zone = [None] + [state_zone[o] for o in origin[1:]]
    if progress:
        progress("azgaar: %d states from %d provinces" % (len(states) - 1, len(by_zone)))
    # Countries: Azgaar's states, in their order.
    by_state = {}
    for k in range(1, len(states)):
        by_state.setdefault(az.zone_state(state_zone[k]), []).append(k)
    order = sorted(by_state)
    countries = [by_state[a] for a in order]
    country_state = order  # country -> Azgaar state id
    bp = burg_provinces(geo, prov)
    state_of = {}
    for k in range(1, len(states)):
        for p in states[k]:
            state_of[p] = k
    capitals = []
    for c, a in enumerate(order):
        cap = None
        st = az.states.get(a)
        if st and st.get("capital"):
            bi = next((j for j, b in enumerate(az.burgs) if b["i"] == st["capital"]), None)
            if bi is not None and bp[bi] in state_of and state_of[bp[bi]] in countries[c]:
                cap = state_of[bp[bi]]
        if cap is None:
            cap = max(countries[c], key=lambda k: len(states[k]))
        capitals.append(cap)
    # Continents: landmasses of at least 2% of the land.
    big = [c for c in pl.graph_components(land, lnear) if len(c) >= 0.02 * len(land)]
    pol = pl.finish(s, rng, G, cent, pairs, prov, states, countries, capitals, graph, max(1, min(30, len(big))), progress)
    pol["state_zone"] = state_zone
    pol["country_state"] = country_state
    pol["burg_province"] = bp
    return pol


def details(az, s, prov, pol, geo, coastal, terrain_manpower):
    """Victory points, ports, state sizes and buildings, resource deposits: per state."""
    states, country_of = pol["states"], pol["country_of"]
    ns = len(states) - 1
    lab, cell = prov["lab"], geo["cell"]
    state_of = pol["state_of"]
    n = prov["n"]
    # Rural population and development per province (a cell's shared out over its coarse cells).
    cnt = {}
    for c in cell:
        if c >= 0:
            cnt[c] = cnt.get(c, 0) + 1
    ppop = [0.0] * (n + 1)
    pdev = [0.0] * (n + 1)
    pc = [0] * (n + 1)
    deposits = {}
    for i, c in enumerate(cell):
        if c < 0 or not az.land[c]:
            continue
        v = lab[i]
        ppop[v] += az.pop[c] / cnt[c]
        pdev[v] += az.dev[c]
        pc[v] += 1
        g = az.goods.get(az.good[c])
        res = GOOD_RESOURCE.get(g)
        if res and v in state_of:
            deposits.setdefault(state_of[v], {}).setdefault(res, set()).add(c)
    # Burgs: victory points (one per province, the largest burg), ports, urban population per state.
    bp = pol["burg_province"]
    caps = {pol["capitals"][c] for c in range(len(pol["countries"]))}
    vp_of = {}
    urban = [0.0] * (ns + 1)
    ports = {}
    for bi, b in enumerate(az.burgs):
        p = bp[bi]
        if p is None or p not in state_of:
            continue
        k = state_of[p]
        pop = float(b.get("population", 0) or 0)
        urban[k] += pop
        if p not in vp_of or pop > vp_of[p][0]:
            vp_of[p] = (pop, b)
        if b.get("port") and coastal[p]:
            level = 3 if b.get("capital") else 2 if b.get("group") == "city" else 1
            ports[p] = max(ports.get(p, 0), level)
    vps = [[] for _ in range(ns + 1)]
    for p, (pop, b) in vp_of.items():
        k = state_of[p]
        v = 1 if pop < 5 else 2 if pop < 10 else 3 if pop < 15 else 5 if pop < 25 else 8 if pop < 40 else 10
        if b.get("capital") and k in caps:
            v = max(15, 2 * v)
        vps[k].append((p, v, b.get("name") or "Town", pop))
    for k in range(1, ns + 1):
        vps[k].sort(key=lambda t: -t[3])
    # Manpower: vanilla-like totals (as a generated map's) shared by population.
    pops = [0.0] * (ns + 1)
    total_mp = 0.0
    for k in range(1, ns + 1):
        pops[k] = sum(ppop[p] for p in states[k]) + urban[k]
        total_mp += sum(45000 * terrain_manpower[prov["terrain"][p]] for p in states[k]) + 5000
    ptot = sum(pops) or 1.0
    # Factories: about one per state on average, shared by urban population; capitals at least 3.
    utot = sum(u ** 1.2 for u in urban) or 1.0
    fact_total = ns * 1.0 + 4 * len(pol["countries"])
    data = [None]
    for k in range(1, ns + 1):
        u = urban[k]
        cat = ("metropolis" if u >= 60 else "large_city" if u >= 35 else "city" if u >= 20 else "large_town" if u >= 10
               else "town" if u >= 4 else "rural")
        f = min(SLOTS[cat], int(round(fact_total * u ** 1.2 / utot)))
        arms = f // 3
        ind = f - arms
        dev = sum(pdev[p] for p in states[k]) / max(1, sum(pc[p] for p in states[k]))
        infra = max(1, min(5, 1 + int(round(dev / 12.0))))
        if k in caps:
            ind, arms, infra = max(ind, 3), max(arms, 1), min(5, infra + 1)
            if SLOTS[cat] < ind + arms:
                cat = "large_town" if ind + arms <= 5 else "city" if ind + arms <= 6 else cat
        data.append({"manpower": max(1000, int(total_mp * pops[k] / ptot)), "category": cat,
                     "industrial_complex": ind, "arms_factory": arms, "infrastructure": infra})
    port_list = [[] for _ in range(ns + 1)]
    for p, level in ports.items():
        port_list[state_of[p]].append((p, level))
    anchors = {k: {r: len(cs) for r, cs in v.items()} for k, v in deposits.items()}
    return {"vps": vps, "ports": port_list, "state_data": data, "anchors": anchors}


def main_vp(pol, det):
    """Per state the victory point province (its largest burg's), None where it has no burg."""
    return [None] + [det["vps"][k][0][0] if det["vps"][k] else None for k in range(1, len(pol["states"]))]


def make_names(az, s, pol, det, namer, rng):
    """Names (history.make_names' dict) from the export, plus long names, file names and flag colours."""
    from .names import CULTURES
    states, countries = pol["states"], pol["countries"]
    out = {"countries": [], "files": [], "long": [], "adjectives": [], "colours": [], "flags": [], "ideology": [],
           "people": [], "states": [None] * len(states), "cities": [None] * len(states), "regions": [],
           "continents": [None]}
    used_states = set()
    for c, a in enumerate(pol["country_state"]):
        st = az.states.get(a, {})
        name = st.get("name") or namer.word(c % len(CULTURES))
        full = st.get("fullName") or name
        form = st.get("formName") or ""
        adj = None
        if " of " not in full and form and full.endswith(" " + form):
            adj = full[: -len(form) - 1].strip()
        if not adj:
            adj = name + ("n" if name[-1] in "aeiou" else "ian")
        out["countries"].append(name)
        out["files"].append(ascii_name(name))
        out["long"].append(full)
        out["adjectives"].append(adj)
        col = st.get("color", "")
        try:
            rgb = (int(col[1:3], 16), int(col[3:5], 16), int(col[5:7], 16))
        except (ValueError, TypeError, IndexError):
            rgb = tuple(rng.randrange(30, 230) for _ in range(3))
        out["colours"].append(rgb)
        out["flags"].append(_flag_colours(st.get("coa"), rgb))
        out["ideology"].append(FORM_IDEOLOGY.get(st.get("form"), "neutrality"))
        cu = hash_culture(st.get("culture", c))
        out["people"].append({"male": [namer.word(cu, 1, False) for _ in range(10)],
                              "female": [namer.word(cu, 1, False) + "a" for _ in range(10)],
                              "surnames": [namer.word(cu, 2, False) for _ in range(12)]})
    # States: the part with its Azgaar province's centre (else the largest part) keeps the province's name;
    # other parts take their largest burg's name, else a name from the culture's list.
    by_zone = {}
    for k in range(1, len(states)):
        by_zone.setdefault(pol["state_zone"][k], []).append(k)
    burg_state = {}
    for bi, p in enumerate(pol["burg_province"]):
        if p in pol["state_of"]:
            burg_state[az.burgs[bi]["i"]] = pol["state_of"][p]
    for z, ks in sorted(by_zone.items()):
        kind, i = az.zone_key[z]
        src = az.provinces.get(i, {}) if kind == "p" else az.states.get(i, {})
        main_name = src.get("name") or namer.word(z % len(CULTURES))
        centre_burg = src.get("burg") if kind == "p" else src.get("capital")
        main = burg_state.get(centre_burg)
        if main not in ks:
            main = max(ks, key=lambda k: len(states[k]))
        culture = az.states.get(az.zone_state(z), {}).get("culture", 0)
        pool = list(az.name_list(culture))
        rng.shuffle(pool)
        for k in ks:
            if k == main:
                nm = main_name
            elif det["vps"][k] and det["vps"][k][0][2] not in used_states:
                nm = det["vps"][k][0][2]
            else:
                nm = next((x for x in pool if x not in used_states), None) or namer.word(z % len(CULTURES))
            if nm in used_states:
                nm = "%s %s" % (main_name, ("North", "South", "East", "West", "Upper", "Lower")[k % 6])
            used_states.add(nm)
            out["states"][k] = nm
            out["cities"][k] = det["vps"][k][0][2] if det["vps"][k] else nm
    # Regions: land after their largest Azgaar province, sea after Azgaar's waters.
    taken = {}
    for r, reg in enumerate(pol["regions"]):
        if reg["sea"]:
            nm = _sea_name(az, pol, reg)
        else:
            big = max(reg["states"], key=lambda k: len(states[k]))
            nm = out["states"][big]
        taken[nm] = taken.get(nm, 0) + 1
        out["regions"].append(nm if taken[nm] == 1 else "%s %d" % (nm, taken[nm]))
    # Continents: the Azgaar landmass (feature) most of their provinces are on.
    for c in range(1, pol["continents"] + 1):
        out["continents"].append(_continent_name(az, pol, c) or namer.word(c % len(CULTURES), 2))
    out["world"] = az.name
    return out


def hash_culture(x):
    from .names import CULTURES
    return sum(ord(ch) for ch in str(x)) % len(CULTURES)


def _flag_colours(coa, fallback):
    """Field and charge colours of Azgaar's coat of arms (its tinctures), else the country colour."""
    cols = []
    if isinstance(coa, dict):
        for t in [coa.get("t1")] + [ch.get("t") for ch in coa.get("charges", []) if isinstance(ch, dict)] + \
                [(coa.get("division") or {}).get("t") if isinstance(coa.get("division"), dict) else None]:
            if isinstance(t, str):
                for part in t.split("-"):
                    if part in TINCTURES and TINCTURES[part] not in cols:
                        cols.append(TINCTURES[part])
    if not cols:
        cols = [fallback]
    while len(cols) < 3:
        cols.append(tuple(255 - v for v in cols[0]) if len(cols) == 1 else fallback)
    return cols[:3]


def sea_namers(az, pol, nm, namer, rng):
    """For seanames.name_seas: a new name of the culture of the state's people, and the water's own name
    (Azgaar's name of a lake or sea that is not an ocean)."""
    used = set(nm["states"][1:]) | set(nm["cities"][1:])
    pools = {}

    def word_near(k):
        culture = 0
        if k:
            culture = az.states.get(az.zone_state(pol["state_zone"][k]), {}).get("culture", 0)
        pool = pools.get(culture)
        if pool is None:
            pool = [x for x in az.name_list(culture) if x not in used and len(x) <= 16]
            rng.shuffle(pool)
            pools[culture] = pool
        while pool:
            x = pool.pop()
            if x not in used:
                used.add(x)
                return x
        return namer.word(hash_culture(culture))

    def body_name(provs):
        votes = {}
        for p in provs:
            f = pol.get("_prov_feature", {}).get(p)
            if f:
                votes[f] = votes.get(f, 0) + 1
        if not votes:
            return None
        f = az.features.get(max(votes, key=votes.get), {})
        if f.get("type") == "ocean" or not f.get("name"):
            return None
        return f["name"]

    return word_near, body_name


def _sea_name(az, pol, reg):
    """The Azgaar water most of the region's provinces lie in, by name and kind ('North Ocean')."""
    votes = {}
    for p in reg["provinces"]:
        f = pol.get("_prov_feature", {}).get(p)
        if f:
            votes[f] = votes.get(f, 0) + 1
    if votes:
        f = az.features.get(max(votes, key=votes.get), {})
        nm, kind = f.get("name"), (f.get("subtype") or f.get("type") or "sea")
        if nm:
            kind = kind.replace("_", " ").title()
            return nm if kind.lower() in nm.lower() else "%s %s" % (nm, kind)
    return "Outer Ocean"


def _continent_name(az, pol, c):
    votes = {}
    for p, cc in pol["continent_of"].items():
        if cc == c:
            f = pol.get("_prov_feature", {}).get(p)
            if f:
                votes[f] = votes.get(f, 0) + 1
    if not votes:
        return None
    return az.features.get(max(votes, key=votes.get), {}).get("name")


def province_features(az, prov, geo):
    """Per province the Azgaar feature (ocean, island, lake) of its first coarse cell."""
    out = {}
    for i, v in enumerate(prov["lab"]):
        if v not in out:
            c = geo["cell"][i]
            out[v] = az.feature[c] if c >= 0 else 0
    return out


def railways(az, geo, prov, pol, vp):
    """Railway lines from Azgaar's roads (level 2) and trails (level 1); every state's victory point is then
    joined to its country's network (level 1) over its own land."""
    w = geo["cw"]
    lab, pcls = prov["lab"], prov["pcls"]
    lnear = pol["land_near"]
    cls = geo["cls"]
    edges = {}

    def add(a, b, level):
        e = (min(a, b), max(a, b))
        if edges.get(e, 0) < level:
            edges[e] = level

    def path(a, b, limit=60):
        """Shortest land path a..b (provinces), None when farther than limit steps."""
        if a == b:
            return [a]
        prev = {a: None}
        q = deque([(a, 0)])
        while q:
            x, dd = q.popleft()
            if dd >= limit:
                continue
            for y in lnear[x]:
                if y not in prev:
                    prev[y] = x
                    if y == b:
                        out = [b]
                        while prev[out[-1]] is not None:
                            out.append(prev[out[-1]])
                        return out[::-1]
                    q.append((y, dd + 1))
        return None

    for r in az.routes:
        level = 2 if r.get("group") == "roads" else 1 if r.get("group") == "trails" else 0
        if not level:
            continue
        seq = []
        for pt in r.get("points", []):
            if len(pt) < 2:
                continue
            x, y = geo["tc"]((pt[0], pt[1]))
            i = _nearest_land(cls, w, geo["ch"], int(x), int(y), radius=4)
            if i is None:
                continue
            p = lab[i]
            if pcls[p] == LAND and (not seq or seq[-1] != p):
                seq.append(p)
        for a, b in zip(seq, seq[1:]):
            pth = path(a, b)
            if pth:
                for x, y in zip(pth, pth[1:]):
                    add(x, y, level)
    # Every state's victory point joined to its country's capital network, over the country's land.
    states, country_of = pol["states"], pol["country_of"]
    owner = {}
    for k in range(1, len(states)):
        for p in states[k]:
            owner[p] = country_of[k]
    adj = {}
    for (a, b) in edges:
        adj.setdefault(a, set()).add(b)
        adj.setdefault(b, set()).add(a)
    for c, g in enumerate(pol["countries"]):
        cap = pol["capitals"][c]
        reached = set()
        todo = sorted(g, key=lambda st: (st != cap, -len(states[st])))
        for st in todo:
            start = vp[st]
            if start in reached:
                continue
            if not reached:
                # The capital: its whole rail component.
                comp, q = {start}, deque([start])
                while q:
                    x = q.popleft()
                    for y in adj.get(x, ()):
                        if y not in comp and owner.get(y) == c:
                            comp.add(y)
                            q.append(y)
                reached |= comp
                continue
            # BFS over the country's land to the reached network (or give up: an island state).
            prev = {start: None}
            q = deque([start])
            hit = None
            while q and hit is None:
                x = q.popleft()
                for y in lnear[x]:
                    if y in prev or owner.get(y) != c:
                        continue
                    prev[y] = x
                    if y in reached:
                        hit = y
                        break
                    q.append(y)
            if hit is None:
                continue
            line = [hit]
            while prev[line[-1]] is not None:
                line.append(prev[line[-1]])
            for x, y in zip(line, line[1:]):
                add(x, y, 1)
                adj.setdefault(x, set()).add(y)
                adj.setdefault(y, set()).add(x)
            # Everything now joined to the network.
            comp, q = set(line), deque(line)
            while q:
                x = q.popleft()
                for y in adj.get(x, ()):
                    if y not in comp and y not in reached and owner.get(y) == c:
                        comp.add(y)
                        q.append(y)
            reached |= comp
    return chains(edges)


def chains(edges):
    """Railway lines from edges {(a, b): level}: maximal chains of one level through provinces with two
    such edges. Lines: 'level count p1 p2 ...'."""
    lines = []
    by_level = {}
    for e, lv in edges.items():
        by_level.setdefault(lv, []).append(e)
    for lv in sorted(by_level, reverse=True):
        adj = {}
        for a, b in by_level[lv]:
            adj.setdefault(a, []).append(b)
            adj.setdefault(b, []).append(a)
        used = set()

        def walk(start, nxt):
            seq = [start, nxt]
            used.add((min(start, nxt), max(start, nxt)))
            while len(adj[seq[-1]]) == 2:
                a, b = adj[seq[-1]]
                cand = b if a == seq[-2] else a
                e = (min(seq[-1], cand), max(seq[-1], cand))
                if e in used or cand in seq:
                    break
                used.add(e)
                seq.append(cand)
            return seq

        for p in sorted(adj):
            if len(adj[p]) == 2:
                continue
            for q in sorted(adj[p]):
                if (min(p, q), max(p, q)) not in used:
                    seq = walk(p, q)
                    lines.append("%d %d %s" % (lv, len(seq), " ".join(map(str, seq))))
        for a, b in sorted(by_level[lv]):  # loops (every province with two edges)
            if (a, b) not in used:
                seq = walk(a, b)
                lines.append("%d %d %s" % (lv, len(seq), " ".join(map(str, seq))))
    return lines
