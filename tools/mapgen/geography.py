"""Land, heights and terrain on the coarse grid (one cell = scale x scale map pixels)."""
import math
from array import array

from PIL import Image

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
    if progress:
        progress("geography: terrain")
    terr = assign_terrain(rng, s, w, h, cls, elev)
    return {"cw": w, "ch": h, "cls": cls, "terr": terr, "elev": elev}


def assign_terrain(rng, s, w, h, cls, elev):
    """Each land cell's terrain, the shares of s['terrain'] met over land cells by ranking."""
    ridge = noise.to_array(noise.fbm(rng, w, h, 18, octaves=5, persistence=0.55))
    moist = noise.to_array(noise.fbm(rng, w, h, 10, octaves=5, persistence=0.5))
    urb = noise.to_array(noise.fbm(rng, w, h, 120, octaves=2, persistence=0.5))
    mix = s["terrain"]
    total = float(sum(max(0.0, float(mix.get(t, 0))) for t in TERRAINS)) or 1.0
    share = {t: max(0.0, float(mix.get(t, 0))) / total for t in TERRAINS}
    land = [i for i in range(w * h) if cls[i] == LAND]
    nl = len(land)
    terr = bytearray(w * h)  # plains by default
    free = set(land)

    def lat(i):
        y = i // w
        return abs((y + 0.5) / h - 0.5) * 2.0  # 0 at the equator, 1 at the poles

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
    rough = lambda i: elev[i] * 0.55 + ridge[i] * 0.45
    take("mountain", rough)
    take("hills", rough)
    take("desert", lambda i: (1.0 - moist[i]) * 0.7 + (1.0 - abs(lat(i) - 0.35)) * 0.3)
    take("jungle", lambda i: moist[i] * 0.5 + (1.0 - lat(i)) * 0.8)
    take("marsh", lambda i: moist[i] * 0.6 - elev[i] * 0.8)
    take("forest", lambda i: moist[i] * 0.7 + lat(i) * 0.3)
    take("urban", lambda i: urb[i])
    return terr
