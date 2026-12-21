"""Provinces: seeds, growth on the coarse grid, then the full-size bitmap with bent borders."""
import heapq
import math
from array import array
from collections import deque

from PIL import Image

from . import config, noise
from .geography import LAND, LAKE, SEA


def components(cw, ch, cls):
    """Connected areas of one class (4-neighbours, the seam a barrier): (comp array, list of (class, cells))."""
    n = cw * ch
    comp = array("i", [-1]) * n
    comps = []
    for start in range(n):
        if comp[start] >= 0:
            continue
        c = cls[start]
        k = len(comps)
        comp[start] = k
        stack = [start]
        cells = []
        while stack:
            i = stack.pop()
            cells.append(i)
            x = i % cw
            for j in (i - cw, i + cw, i - 1 if x > 0 else -1, i + 1 if x < cw - 1 else -1):
                if 0 <= j < n and comp[j] < 0 and cls[j] == c:
                    comp[j] = k
                    stack.append(j)
        comps.append((c, cells))
    return comp, comps


def clean_classes(cw, ch, cls, min_cells):
    """Land too small for a province becomes water; water enclosed and too small becomes land."""
    for _ in range(2):
        comp, comps = components(cw, ch, cls)
        changed = False
        for c, cells in comps:
            if len(cells) >= min_cells[c]:
                continue
            # Its neighbouring class (the first found): small land -> sea, small water -> land.
            new = SEA if c == LAND else LAND
            for i in cells:
                cls[i] = new
            changed = True
        if not changed:
            break


def place_seeds(rng, cw, ch, cells, count, var, field):
    """count seeds spread over cells (dart throwing; local spacing varied by field)."""
    if count <= 1 or len(cells) <= 1:
        return [cells[len(cells) // 2]]
    spacing = math.sqrt(len(cells) / float(count)) * 0.75
    grid = {}
    gs = max(1.0, spacing)
    seeds = []
    tries = count * 40
    while len(seeds) < count and tries > 0:
        tries -= 1
        i = cells[rng.randrange(len(cells))]
        x, y = i % cw, i // cw
        f = math.exp(var * (field[i] - 0.5) * 2.4)
        r = spacing * f
        gx, gy = int(x / gs), int(y / gs)
        reach = int(r / gs) + 1
        ok = True
        for yy in range(gy - reach, gy + reach + 1):
            for xx in range(gx - reach, gx + reach + 1):
                for (sx, sy, sr) in grid.get((xx, yy), ()):
                    lim = min(r, sr)
                    if (sx - x) ** 2 + (sy - y) ** 2 < lim * lim:
                        ok = False
                        break
                if not ok:
                    break
            if not ok:
                break
        if ok:
            seeds.append(i)
            grid.setdefault((gx, gy), []).append((x, y, r))
    return seeds or [cells[len(cells) // 2]]


def grow(cw, ch, cls, seeds, wx, wy):
    """Multi-source growth from seeds, each label staying in its seed's class and connected. A cell goes to
    the seed nearest in straight line in a bent space (cell i at (wx[i], wy[i])): borders are curved, not the
    straight and diagonal runs of step-counting growth. Returns labels."""
    n = cw * ch
    lab = array("i", [-1]) * n
    dist = array("f", [1e30]) * n
    heap = []
    for k, i in enumerate(seeds):
        dist[i] = 0.0
        heap.append((0.0, i, k))
    heapq.heapify(heap)
    pop, push = heapq.heappop, heapq.heappush
    sx = [wx[i] for i in seeds]
    sy = [wy[i] for i in seeds]
    while heap:
        dd, i, k = pop(heap)
        if lab[i] >= 0:
            continue
        lab[i] = k
        c = cls[i]
        x = i % cw
        ax, ay = sx[k], sy[k]
        for j in (i - cw, i + cw, i - 1 if x > 0 else -1, i + 1 if x < cw - 1 else -1):
            if 0 <= j < n and lab[j] < 0 and cls[j] == c:
                ex, ey = wx[j] - ax, wy[j] - ay
                nd = ex * ex + ey * ey
                if nd < dist[j]:
                    dist[j] = nd
                    push(heap, (nd, j, k))
    return lab


def bent_positions(rng, cw, ch, spacing, rough):
    """Cell positions moved by smooth noise of a few octaves (about a third of a province at roughness 0.5)."""
    amp = spacing * 1.4 * rough
    cells = max(2.0, cw / (spacing * 2.5))
    fx = noise.to_array(noise.fbm(rng, cw, ch, cells, octaves=5, persistence=0.6))
    fy = noise.to_array(noise.fbm(rng, cw, ch, cells, octaves=5, persistence=0.6))
    wx = array("f", ((i % cw) + (fx[i] - 0.5) * 2.0 * amp for i in range(cw * ch)))
    wy = array("f", ((i // cw) + (fy[i] - 0.5) * 2.0 * amp for i in range(cw * ch)))
    return wx, wy


def merge_small(cw, ch, cls, lab, nlab, min_cells):
    """Labels with fewer cells than their class's minimum join the neighbour of the same class they touch most."""
    for _ in range(3):
        size = [0] * nlab
        for v in lab:
            size[v] += 1
        # Class per label (any cell).
        lcls = [0] * nlab
        for i, v in enumerate(lab):
            lcls[v] = cls[i]
        small = {k for k in range(nlab) if 0 < size[k] < min_cells[lcls[k]]}
        if not small:
            return
        touch = {}
        n = cw * ch
        for i in range(n):
            a = lab[i]
            if a not in small:
                continue
            x = i % cw
            for j in (i - cw, i + cw, i - 1 if x > 0 else -1, i + 1 if x < cw - 1 else -1):
                if 0 <= j < n:
                    b = lab[j]
                    if b != a and cls[j] == cls[i]:
                        t = touch.setdefault(a, {})
                        t[b] = t.get(b, 0) + 1
        target = {}
        for a in small:
            t = touch.get(a)
            if t:
                target[a] = max(t, key=t.get)
        if not target:
            return
        # Resolve chains (a -> b -> c) once per pass.
        for i in range(n):
            v = lab[i]
            if v in target:
                lab[i] = target[v]


def zone_keys(cw, ch, cls, zone, min_land):
    """Growth keys: class, land cls + 4 * zone. Land without a zone (land made by clean_classes) takes its
    neighbours' zone; a piece of a zone too small for a province joins the land zone it touches most."""
    n = cw * ch
    q = deque(i for i in range(n) if cls[i] == LAND and zone[i])
    while q:
        i = q.popleft()
        x = i % cw
        for j in (i - cw, i + cw, i - 1 if x > 0 else -1, i + 1 if x < cw - 1 else -1):
            if 0 <= j < n and cls[j] == LAND and not zone[j]:
                zone[j] = zone[i]
                q.append(j)
    for i in range(n):
        if cls[i] != LAND:
            zone[i] = 0
    for _ in range(3):
        key = array("i", (c + 4 * z for c, z in zip(cls, zone)))
        comp, comps = components(cw, ch, key)
        changed = False
        for k, (kv, cells) in enumerate(comps):
            if kv % 4 != LAND or len(cells) >= min_land:
                continue
            touch = {}
            for i in cells:
                x = i % cw
                for j in (i - cw, i + cw, i - 1 if x > 0 else -1, i + 1 if x < cw - 1 else -1):
                    if 0 <= j < n and cls[j] == LAND and comp[j] != k:
                        touch[zone[j]] = touch.get(zone[j], 0) + 1
            if touch:
                z = max(touch, key=touch.get)
                for i in cells:
                    zone[i] = z
                changed = True
        if not changed:
            break
    return array("i", (c + 4 * z for c, z in zip(cls, zone)))


def build(s, d, geo, progress=None):
    """Coarse labels -> provinces. Returns a dict with the coarse labels and per province its class."""
    cw, ch, cls = geo["cw"], geo["ch"], geo["cls"]
    scale = d["w"] // cw
    rng = config.sub_rng(s, "provinces")
    cell_px = scale * scale
    land_cells = d["land_px"] / cell_px
    sea_cells = d["sea_px"] / cell_px
    min_cells = {LAND: max(3, int(land_cells * 0.2)), SEA: max(3, int(sea_cells * 0.08)), LAKE: max(3, int(land_cells * 0.2))}
    clean_classes(cw, ch, cls, min_cells)
    # Zones (an imported map's provinces): land provinces grow inside their zone only. The growth runs on
    # keys class + 4 * zone, so key % 4 is the class.
    key = cls
    if geo.get("zone") is not None:
        key = zone_keys(cw, ch, cls, geo["zone"], min_cells[LAND])
        min_cells = {k: min_cells[k % 4] for k in set(key)}
    comp, comps = components(cw, ch, key)
    field = noise.to_array(noise.fbm(rng, cw, ch, 12, octaves=4))
    var = float(s["size_variation"])
    seeds = []
    for c, cells in comps:
        c %= 4
        per = land_cells if c == LAND else sea_cells if c == SEA else land_cells
        count = max(1, int(round(len(cells) / per)))
        seeds.extend(place_seeds(rng, cw, ch, cells, count, var, field))
        if progress and len(seeds) % 1000 < count:
            progress("provinces: %d seeds" % len(seeds))
    wx, wy = bent_positions(rng, cw, ch, math.sqrt(land_cells), float(s["border_roughness"]))
    if progress:
        progress("provinces: growing %d" % len(seeds))
    lab = grow(cw, ch, key, seeds, wx, wy)
    del wx, wy
    merge_small(cw, ch, key, lab, len(seeds), min_cells)
    # Renumber: land first, then sea, then lakes, each in order of first cell (ids 1..N).
    first = {}
    for i, v in enumerate(lab):
        if v not in first:
            first[v] = i
    order = sorted(first, key=lambda v: (cls[first[v]], first[v]))
    remap = {v: k + 1 for k, v in enumerate(order)}
    out = array("i", (remap[v] for v in lab))
    pcls = [None] + [cls[first[v]] for v in order]
    return {"lab": out, "n": len(order), "pcls": pcls, "scale": scale, "cw": cw, "ch": ch}


def colours(rng, n):
    used = {(0, 0, 0)}
    out = [None]
    for _ in range(n):
        while True:
            c = (rng.randrange(256), rng.randrange(256), rng.randrange(256))
            if c not in used:
                used.add(c)
                out.append(c)
                break
    return out


class Warp:
    """A smooth bend of the map: output pixel -> source position, from displaced mesh corners."""

    def __init__(self, rng, w, h, tile, amp):
        self.w, self.h, self.tile = w, h, tile
        nx, ny = w // tile, h // tile
        self.nx, self.ny = nx, ny
        fx = noise.to_array(noise.fbm(rng, nx + 1, ny + 1, max(2, nx // 4), octaves=3))
        fy = noise.to_array(noise.fbm(rng, nx + 1, ny + 1, max(2, nx // 4), octaves=3))
        self.dx = array("f", bytes(4 * (nx + 1) * (ny + 1)))
        self.dy = array("f", bytes(4 * (nx + 1) * (ny + 1)))
        for j in range(ny + 1):
            for i in range(nx + 1):
                k = j * (nx + 1) + i
                # The edges stay: the seam (x) and the top and bottom rows (y).
                self.dx[k] = 0.0 if i in (0, nx) else (fx[k] - 0.5) * 2.0 * amp
                self.dy[k] = 0.0 if j in (0, ny) else (fy[k] - 0.5) * 2.0 * amp

    def corner(self, i, j):
        k = j * (self.nx + 1) + i
        return i * self.tile + self.dx[k], j * self.tile + self.dy[k]

    def mesh(self, scale):
        """Image.transform MESH data: output tiles -> source quads, in source pixels (output / scale)."""
        out = []
        t = self.tile
        for j in range(self.ny):
            for i in range(self.nx):
                box = (i * t, j * t, (i + 1) * t, (j + 1) * t)
                quad = []
                for (a, b) in ((i, j), (i, j + 1), (i + 1, j + 1), (i + 1, j)):
                    x, y = self.corner(a, b)
                    quad.extend((x / scale, y / scale))
                out.append((box, quad))
        return out

    def displacement(self, x, y):
        """The source offset at output pixel (x, y) (bilinear in its tile)."""
        t = self.tile
        i = min(self.nx - 1, max(0, int(x // t)))
        j = min(self.ny - 1, max(0, int(y // t)))
        u, v = (x - i * t) / t, (y - j * t) / t
        n1 = self.nx + 1
        k00, k10, k01, k11 = j * n1 + i, j * n1 + i + 1, (j + 1) * n1 + i, (j + 1) * n1 + i + 1
        dx = (self.dx[k00] * (1 - u) * (1 - v) + self.dx[k10] * u * (1 - v) + self.dx[k01] * (1 - u) * v + self.dx[k11] * u * v)
        dy = (self.dy[k00] * (1 - u) * (1 - v) + self.dy[k10] * u * (1 - v) + self.dy[k01] * (1 - u) * v + self.dy[k11] * u * v)
        return dx, dy

    def to_output(self, sx, sy):
        """The output pixel whose source is (sx, sy) (in output-size units), by fixed-point iteration."""
        x, y = sx, sy
        for _ in range(4):
            dx, dy = self.displacement(x, y)
            x, y = sx - dx, sy - dy
        return min(self.w - 1, max(0, int(x))), min(self.h - 1, max(0, int(y)))


def make_warp(s, d, scale):
    rng = config.sub_rng(s, "warp")
    # Tiles about a third of a land province across; bends up to 30% of a tile (no folds).
    tile = max(8, min(64, int(math.sqrt(d["land_px"]) / 2)))
    while d["w"] % tile or d["h"] % tile:
        tile -= 1
    amp = tile * 0.3 * min(1.0, float(s["border_roughness"]) * 2)
    return Warp(rng, d["w"], d["h"], tile, amp)


def render(cw, ch, values, w, h, warp, scale, mode="RGB", resample=Image.Resampling.NEAREST):
    """A coarse grid (bytes in mode) drawn at full size through the warp."""
    small = Image.frombytes(mode, (cw, ch), bytes(values))
    return small.transform((w, h), Image.Transform.MESH, warp.mesh(scale), resample=resample)
