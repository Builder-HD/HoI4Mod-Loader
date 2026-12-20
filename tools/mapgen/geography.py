"""Land, heights and terrain on the coarse grid (one cell = scale x scale map pixels)."""
import heapq
import math
from array import array

from PIL import Image, ImageFilter

from . import config, noise

LAND, SEA, LAKE = 0, 1, 2
TERRAINS = ("plains", "forest", "hills", "mountain", "desert", "jungle", "marsh", "urban")
T_INDEX = {t: i for i, t in enumerate(TERRAINS)}


def wrap_dx(a, b, period):
    d = abs(a - b) % period
    return min(d, period - d)


def continent_mask(rng, s, w, h):
    """About 1 at continents' middles, 0 away from them (an 'F' image, w x h)."""
    k = max(1, int(s["continents"]))
    var = float(s["continent_size_variation"])
    weights = [math.exp(var * rng.uniform(-1.2, 1.2)) for _ in range(k)]
    total = sum(weights)
    land = float(s["land_share"])
    lw, lh = max(16, w // 8), max(8, h // 8)
    seam = bool(s["seam_ocean"])
    cont = []
    for wt in weights:
        area = land * lw * lh * wt / total
        r = math.sqrt(area / math.pi) * 1.25
        x0, x1 = (0.12, 0.88) if seam else (0.0, 1.0)
        cx = rng.uniform(x0, x1) * lw
        cy = rng.uniform(0.22, 0.78) * lh
        # Stretched a little east-west or north-south.
        sx = math.exp(rng.uniform(-0.35, 0.45))
        cont.append((cx, cy, r, sx, 1.0 / sx))
    vals = []
    for y in range(lh):
        for x in range(lw):
            best = 0.0
            for cx, cy, r, sx, sy in cont:
                dx = (wrap_dx(x, cx, lw) if not seam else abs(x - cx)) / sx
                dy = (y - cy) / sy
                v = 1.0 - (dx * dx + dy * dy) / (r * r)
                if v > best:
                    best = v
            vals.append(best)
    small = Image.new("F", (lw, lh))
    small.putdata(vals)
    return small.resize((w, h), Image.Resampling.BICUBIC)


def generate(s, d, scale, progress=None):
    """The coarse grid's classes, heights and terrains.

    Returns a dict: cw, ch, cls (bytearray LAND/SEA/LAKE), terr (bytearray terrain index, land only),
    elev (array 'f': land 0..1 above sea level, water < 0)."""
    w, h = d["w"] // scale, d["h"] // scale
    rng = config.sub_rng(s, "geography")
    mask = noise.to_array(continent_mask(rng, s, w, h))
    base = noise.to_array(noise.fbm(rng, w, h, 6 + 2 * int(s["continents"]), octaves=7, persistence=0.55))
    detail = noise.to_array(noise.fbm(rng, w, h, 40, octaves=4, persistence=0.5))
    isl = float(s["islands"])
    n = w * h
    e = array("f", bytes(4 * n))
    polar = bool(s["polar_ocean"])
    seam = bool(s["seam_ocean"])
    edge_y = max(2, int(h * 0.035))
    edge_x = max(2, int(w * 0.02))
    for i in range(n):
        v = 0.62 * mask[i] + 1.1 * (base[i] - 0.45) + isl * 0.5 * (detail[i] - 0.5)
        e[i] = v
    for y in range(h):
        row = y * w
        fy = 1.0
        if polar:
            dy = min(y, h - 1 - y)
            if dy < edge_y * 3:
                fy = dy / float(edge_y * 3)
        for x in range(w):
            f = fy
            if seam:
                dx = min(x, w - 1 - x)
                if dx < edge_x * 3:
                    f = min(f, dx / float(edge_x * 3))
            if f < 1.0:
                e[row + x] -= (1.0 - f) * 2.0
    if progress:
        progress("geography: heights")
    t = noise.quantile(e, 1.0 - float(s["land_share"]), rng)
    emax = max(e)
    cls = bytearray(n)
    elev = array("f", bytes(4 * n))
    span = max(1e-6, emax - t)
    for i in range(n):
        v = e[i]
        if v > t:
            cls[i] = LAND
            elev[i] = (v - t) / span
        else:
            cls[i] = SEA
            elev[i] = (v - t) / span
    if polar:
        for x in range(w):
            for y in (0, 1, h - 2, h - 1):
                cls[y * w + x] = SEA
    if seam:
        for y in range(h):
            for x in (0, 1, w - 2, w - 1):
                cls[y * w + x] = SEA
    land_heights(rng, s, w, h, cls, elev)
    lakes = make_lakes(rng, s, d, w, h, cls, elev)
    if progress:
        progress("geography: %d lakes; climate" % lakes)
    temp, moist = climate(rng, s, w, h, cls, elev)
    if progress:
        progress("geography: terrain")
    terr = assign_terrain(rng, s, w, h, cls, elev, temp, moist)
    return {"cw": w, "ch": h, "cls": cls, "terr": terr, "elev": elev}


def smoothstep(a, b, v):
    t = min(1.0, max(0.0, (v - a) / (b - a)))
    return t * t * (3 - 2 * t)


def land_heights(rng, s, w, h, cls, elev):
    """Land heights 0..1 (the coastline stays): a gentle rise inland, and mountain ranges, long crests
    from ridged noise, in belts that cover part of the land (so not every continent has a high middle)."""
    n = w * h
    k = max(1, int(s["continents"]))
    mask = Image.new("L", (w, h))
    mask.putdata([255 if c == LAND else 0 for c in cls])
    inland = noise.to_array(mask.filter(ImageFilter.GaussianBlur(max(2.0, w / 70.0))).convert("F"))
    ridge = noise.to_array(noise.ridged(rng, w, h, 10 + 2 * k, octaves=5, persistence=0.5))
    belt = noise.to_array(noise.fbm(rng, w, h, 3 + k // 2, octaves=3, persistence=0.5))
    detail = noise.to_array(noise.fbm(rng, w, h, 60, octaves=3, persistence=0.5))
    hi = 0.0
    for i in range(n):
        if cls[i] != LAND:
            continue
        r = ridge[i]
        r2 = r * r
        v = 0.015 + 0.07 * (inland[i] / 255.0) + 0.75 * r2 * r2 * smoothstep(0.36, 0.56, belt[i]) \
            + 0.025 * (detail[i] - 0.5)
        elev[i] = v
        if v > hi:
            hi = v

    for i in range(n):
        if cls[i] == LAND:
            elev[i] = max(0.005, elev[i] / hi)


def climate(rng, s, w, h, cls, elev):
    """Temperature and moisture, 0..1 each, for land cells.

    Temperature falls from the equator (the map's middle row) to the poles and with height. Moisture:
    winds carry it off the sea along each row (from the east in the tropics and the polar band, from
    the west between them); it rains out over land with distance and where the land rises, so
    interiors and lee sides of ranges are dry. Latitude adds wet tropics and temperate belts and dry
    subtropics and polar band."""
    n = w * h
    temp = array("f", bytes(4 * n))
    wet = array("f", bytes(4 * n))
    decay = math.exp(-1.0 / max(4.0, 0.18 * w))   # humidity kept per cell over flat land
    lift = 5.0                                   # humidity lost per unit of height climbed
    for y in range(h):
        lat = abs((y + 0.5) / h - 0.5) * 2.0
        step = 1 if 1.0 / 3 <= lat < 2.0 / 3 else -1  # westerlies blow east (x up), trade and polar winds west
        row = y * w
        start = next((x for x in range(w) if cls[row + x] != LAND), None)
        m = 1.0 if start is not None else 0.5
        x = start if start is not None else 0
        prev_e = 0.0
        for _ in range(w):
            i = row + x
            if cls[i] != LAND:
                m = min(1.0, m + 0.08)
                prev_e = 0.0
            else:
                e = elev[i]
                rise = e - prev_e
                before = m
                m *= decay
                if rise > 0:
                    m *= math.exp(-lift * rise)
                wet[i] = 0.55 * m + 4.0 * (before - m)  # humidity left plus what just fell
                prev_e = e
            x = (x + step) % w
        band = 0.7 + 0.3 * math.cos(3.0 * math.pi * lat)
        t_lat = 1.0 - lat ** 1.3
        for x in range(w):
            i = row + x
            if cls[i] == LAND:
                wet[i] *= 0.45 + 0.55 * band
                temp[i] = t_lat - 0.55 * elev[i]
    # Smooth the moisture a little (rows are swept one by one) and add some unevenness.
    r = max(1, w // 200)
    im = noise.from_array(wet, w, h)
    if r > 1:  # (box blur takes no float images: down and up again)
        im = im.resize((max(1, w // r), max(1, h // r)), Image.Resampling.BOX).resize((w, h), Image.Resampling.BILINEAR)
    wet = noise.to_array(im)
    jit = noise.to_array(noise.fbm(rng, w, h, 7, octaves=5, persistence=0.55))
    tj = noise.to_array(noise.fbm(rng, w, h, 5, octaves=3, persistence=0.5))
    for i in range(n):
        if cls[i] == LAND:
            wet[i] = min(1.0, max(0.0, wet[i] + 0.7 * (jit[i] - 0.5)))
            temp[i] = temp[i] + 0.35 * (tj[i] - 0.5)
    return temp, wet


def make_lakes(rng, s, d, w, h, cls, elev):
    """Lakes: enclosed seas up to three land provinces large, and lakes grown from low inland cells.

    s['lakes'] 0..1: at 1 about one lake per 40 land provinces (vanilla: 126 lakes, 10,154 land provinces).
    Lake cells get a height just below sea level. Returns the number of lakes."""
    cell_px = (d["w"] // w) ** 2
    lake_cells = max(4, d["land_px"] / cell_px)
    n = w * h

    def nbrs(i):
        x, y = i % w, i // w
        yield i - x + (x + 1) % w
        yield i - x + (x - 1) % w
        if y > 0:
            yield i - w
        if y < h - 1:
            yield i + w

    # Enclosed seas: every sea component but the largest, if small.
    comp = array("i", [-1]) * n
    comps = []
    for i in range(n):
        if cls[i] != SEA or comp[i] >= 0:
            continue
        k = len(comps)
        comp[i] = k
        stack, cells = [i], []
        while stack:
            j = stack.pop()
            cells.append(j)
            for m in nbrs(j):
                if cls[m] == SEA and comp[m] < 0:
                    comp[m] = k
                    stack.append(m)
        comps.append(cells)
    count = 0
    if comps:
        biggest = max(range(len(comps)), key=lambda k: len(comps[k]))
        for k, cells in enumerate(comps):
            if k != biggest and len(cells) <= 3 * lake_cells:
                for j in cells:
                    cls[j] = LAKE
                count += 1
    want = int(round(float(s["lakes"]) * (sum(1 for c in cls if c == LAND) / lake_cells) / 40.0))
    if want <= 0:
        return count
    # Distance (in cells) from water, to keep grown lakes off the coasts and apart.
    dist = array("i", [-1]) * n
    queue = [i for i in range(n) if cls[i] != LAND]
    for i in queue:
        dist[i] = 0
    head = 0
    while head < len(queue):
        j = queue[head]
        head += 1
        for m in nbrs(j):
            if dist[m] < 0:
                dist[m] = dist[j] + 1
                queue.append(m)
    margin = 3
    cand = [i for i in range(n) if cls[i] == LAND and dist[i] > margin + 1]
    cand.sort(key=lambda i: elev[i])
    cand = cand[:max(want * 20, len(cand) // 3)]  # the low third
    rng.shuffle(cand)
    grown = 0
    for seed in cand:
        if grown >= want:
            break
        if cls[seed] != LAND or any(cls[m] == LAKE for m in nbrs(seed)):
            continue
        size = int(lake_cells * rng.uniform(0.5, 1.8))
        heap, done, got = [(elev[seed], seed)], {seed}, []
        while heap and len(got) < size:
            _, j = heapq.heappop(heap)
            if cls[j] != LAND or dist[j] <= margin or any(cls[m] == LAKE for m in nbrs(j)):
                continue
            got.append(j)
            for m in nbrs(j):
                if m not in done:
                    done.add(m)
                    heapq.heappush(heap, (elev[m], m))
        if len(got) < lake_cells * 0.4:
            continue
        for j in got:
            cls[j] = LAKE
            elev[j] = -0.02
        grown += 1
    return count + grown


def assign_terrain(rng, s, w, h, cls, elev, temp, moist):
    """Each land cell's terrain, the shares of s['terrain'] met over land cells by ranking: mountains on
    the highest crests, hills on their flanks and other high ground, then deserts where it is warm and
    dry, jungle where it is hot and wet, marsh on low wet ground, forest where it is wet enough."""
    rough = noise.to_array(noise.fbm(rng, w, h, 30, octaves=4, persistence=0.55))
    upland = noise.to_array(noise.fbm(rng, w, h, 24, octaves=4, persistence=0.6))
    urb = noise.to_array(noise.fbm(rng, w, h, 160, octaves=2, persistence=0.5))

    def subtropic(i):  # 1 at a third of the way from the equator to a pole, the arid belt
        lat = abs((i // w + 0.5) / h - 0.5) * 2.0
        return max(0.0, 1.0 - abs(lat - 0.33) * 3.0)

    mix = s["terrain"]
    total = float(sum(max(0.0, float(mix.get(t, 0))) for t in TERRAINS)) or 1.0
    share = {t: max(0.0, float(mix.get(t, 0))) / total for t in TERRAINS}
    land = [i for i in range(w * h) if cls[i] == LAND]
    nl = len(land)
    terr = bytearray(w * h)  # plains by default
    free = set(land)

    def take(name, key):
        want = int(round(share[name] * nl))
        if want <= 0 or not free:
            return
        cand = sorted(free, key=key, reverse=True)[:want]
        k = T_INDEX[name]
        for i in cand:
            terr[i] = k
            free.discard(i)

    # Relief first (mountains, hills), then climate, then urban spots.
    take("mountain", lambda i: elev[i] + 0.04 * rough[i])
    take("hills", lambda i: elev[i] + 0.3 * upland[i] + 0.2 * rough[i])
    take("desert", lambda i: (1.0 - moist[i]) + 0.4 * min(temp[i], 0.75) + 0.2 * subtropic(i) + 0.15 * rough[i])
    take("jungle", lambda i: moist[i] + 1.2 * temp[i] + 0.2 * rough[i])
    take("marsh", lambda i: moist[i] - 3.0 * elev[i] + 0.4 * rough[i])
    take("forest", lambda i: moist[i] - 0.4 * abs(temp[i] - 0.45) + 0.3 * rough[i])
    take("urban", lambda i: urb[i] - 0.5 * elev[i])
    return terr
