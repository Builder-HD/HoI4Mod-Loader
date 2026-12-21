"""rivers.bmp: rivers that flow downhill to the sea or a lake and meander, in vanilla's pixel rules.

Vanilla's rivers.bmp (NOTES.md Part W): 255 land, 254 water; a river is a line of pixels joined at their
sides; its first pixel is 0 (source), a tributary's last pixel, the one beside the river it joins, is 1;
the other pixels give the width, 3 (narrowest) to 11; a river ends at the water without a marker.

The courses come from a lattice of nodes `step` pixels apart: a priority flood from the water gives every
land node the neighbour it drains into, the catchment counts nodes upstream, and nodes with enough
catchment carry a river. Each river (a main stem from the water up, then each tributary up from the node
it joins, downstream ones first) is drawn as a curve: its nodes smoothed (no lattice corners), bent to and
fro (meanders about a third of a lattice step wide), then traced pixel by pixel. A river ends where it
reaches the water, or where it first touches a river already drawn (the join pixel); one that would touch
a river in a way vanilla's rules do not allow, or would end on dry land, is left out."""
import heapq
import math
import random
from array import array

LAND_PX, WATER_PX = 255, 254
SOURCE, JOIN = 0, 1
WIDTHS = (3, 4, 6, 7, 9, 10, 11)  # the widths vanilla uses, narrow to wide
N4 = ((1, 0), (-1, 0), (0, 1), (0, -1))
DIAG = ((1, 1), (1, -1), (-1, 1), (-1, -1))
STATS = {"water": 0, "join": 0, "short": 0, "touch": 0, "dry": 0}   # why rivers ended or were left out


def draw(water, elev, land_px, density, seam_ocean, seed=0):
    """water: 'L' image (255 water, 0 land), elev: 'F' image (same size). density 0..1 (0: no rivers).

    Returns (bytes of the rivers.bmp indices, number of rivers)."""
    w, h = water.size
    wat = water.tobytes()
    out = bytearray(LAND_PX if v == 0 else WATER_PX for v in wat)
    if density <= 0:
        return bytes(out), 0
    ev = array("f")
    ev.frombytes(elev.tobytes())
    step = max(8, int(round(land_px ** 0.5 / 2.0)))
    nx, ny = w // step, h // step
    off = step // 2
    rng = random.Random("%s:rivers" % seed)

    def pix(n):
        return (n % nx) * step + off, (n // nx) * step + off

    def is_water(x, y):
        return wat[y * w + (x % w)] != 0

    def segment(a, b):
        """Pixels from node a towards node b along the lattice line, b's pixel excluded."""
        (x0, y0), (x1, y1) = pix(a), pix(b)
        if y0 == y1:
            if abs(x1 - x0) > step:  # across the seam
                d = 1 if x1 < x0 else -1
            else:
                d = 1 if x1 > x0 else -1
            return [((x0 + d * i) % w, y0) for i in range(step)]
        d = 1 if y1 > y0 else -1
        return [(x0, y0 + d * i) for i in range(step)]

    n_nodes = nx * ny
    node_water = bytearray(1 if is_water(*pix(n)) else 0 for n in range(n_nodes))

    def neighbours(n):
        x, y = n % nx, n // nx
        if x > 0:
            yield n - 1
        elif not seam_ocean and nx * step == w:
            yield n + nx - 1
        if x < nx - 1:
            yield n + 1
        elif not seam_ocean and nx * step == w:
            yield n - nx + 1
        if y > 0:
            yield n - nx
        if y < ny - 1:
            yield n + nx

    # Priority flood from the water: each land node drains into the node it was reached from.
    parent = array("i", [-1]) * n_nodes
    seen = bytearray(n_nodes)
    heap = []
    for n in range(n_nodes):
        if node_water[n]:
            seen[n] = 1
            x, y = pix(n)
            heapq.heappush(heap, (ev[y * w + x], n))
    order = []
    while heap:
        level, n = heapq.heappop(heap)
        for m in neighbours(n):
            if seen[m]:
                continue
            # The line from m down to n must stay on land, apart from the water n itself.
            if any(is_water(x, y) for x, y in segment(m, n)):
                continue
            seen[m] = 1
            parent[m] = n
            order.append(m)
            x, y = pix(m)
            heapq.heappush(heap, (max(level, ev[y * w + x]), m))

    acc = array("i", [1]) * n_nodes
    for m in reversed(order):
        acc[parent[m]] += acc[m]

    # Catchment (in nodes) for a river: about 60 land provinces at density 0, 9 at density 1.
    need = max(2, int(land_px * 60 * (1.05 - min(1.0, density)) ** 2 / (step * step)))
    main_child = {}
    for m in order:
        if acc[m] >= need:
            p = parent[m]
            if p not in main_child or acc[m] > acc[main_child[p]]:
                main_child[p] = m
    # Chains, downstream first: a main stem starts at the water, a tributary at the node it joins.
    chains = []
    for m in order:
        if acc[m] < need:
            continue
        p = parent[m]
        if node_water[p] or main_child.get(p) != m:
            nodes = [m]
            while nodes[-1] in main_child:
                nodes.append(main_child[nodes[-1]])
            chains.append((p, nodes))

    def width_of(m):
        return WIDTHS[min(len(WIDTHS) - 1, max(0, (acc[m] // need).bit_length() - 1))]

    rivers = 0
    for end, nodes in chains:
        if len(nodes) < 2:
            continue
        up = list(reversed(nodes))               # source first
        pts, seg = course([pix(n) for n in up] + [pix(end)], w, step, rng)
        path, widths = trace(pts, [width_of(up[min(k, len(up) - 1)]) for k in seg], w, h)
        if commit(path, widths, out, wat, w, h, int(step * 2.5)):
            rivers += 1
    return bytes(out), rivers


def course(raw, w, step, rng):
    """A river's curve through lattice points raw (source first): (points every half pixel, the index of
    the lattice segment each point is on)."""
    xs, ys = [float(raw[0][0])], [float(raw[0][1])]
    for x, y in raw[1:]:
        x = float(x)
        while x - xs[-1] > w / 2:   # unwrap across the seam
            x -= w
        while xs[-1] - x > w / 2:
            x += w
        xs.append(x)
        ys.append(float(y))
    n = len(xs)
    # Smooth the lattice corners (1-2-1, three times), the ends kept.
    for _ in range(3):
        xs = [xs[0]] + [(xs[i - 1] + 2 * xs[i] + xs[i + 1]) / 4.0 for i in range(1, n - 1)] + [xs[-1]]
        ys = [ys[0]] + [(ys[i - 1] + 2 * ys[i] + ys[i + 1]) / 4.0 for i in range(1, n - 1)] + [ys[-1]]
    # Catmull-Rom through the smoothed points, every half pixel.
    dense, seg = [], []
    for i in range(n - 1):
        p0 = (xs[max(0, i - 1)], ys[max(0, i - 1)])
        p1, p2 = (xs[i], ys[i]), (xs[i + 1], ys[i + 1])
        p3 = (xs[min(n - 1, i + 2)], ys[min(n - 1, i + 2)])
        k = max(2, int(math.hypot(p2[0] - p1[0], p2[1] - p1[1]) * 2))
        for j in range(k):
            t = j / float(k)
            t2, t3 = t * t, t * t * t
            dense.append(tuple(0.5 * (2 * p1[c] + (p2[c] - p0[c]) * t + (2 * p0[c] - 5 * p1[c] + 4 * p2[c] - p3[c]) * t2
                                      + (3 * p1[c] - p0[c] - 3 * p2[c] + p3[c]) * t3) for c in (0, 1)))
            seg.append(i)
    dense.append((xs[-1], ys[-1]))
    seg.append(n - 2)
    # Meanders: a sideways offset of two waves along the river, growing over the first step from the source.
    amp = step * rng.uniform(0.25, 0.38)
    l1 = step * rng.uniform(2.0, 3.2)
    l2 = l1 * rng.uniform(0.35, 0.5)
    f1, f2 = rng.uniform(0, 6.3), rng.uniform(0, 6.3)
    pts = []
    s = 0.0
    for i, (x, y) in enumerate(dense):
        a, b = dense[max(0, i - 2)], dense[min(len(dense) - 1, i + 2)]
        tx, ty = b[0] - a[0], b[1] - a[1]
        tl = math.hypot(tx, ty) or 1.0
        if i:
            s += math.hypot(x - dense[i - 1][0], y - dense[i - 1][1])
        o = amp * min(1.0, s / step) * (0.7 * math.sin(2 * math.pi * s / l1 + f1) + 0.3 * math.sin(2 * math.pi * s / l2 + f2))
        pts.append((x - ty / tl * o, y + tx / tl * o))
    return pts, seg


def _wrap_dx(a, b, w):
    return (b - a + w // 2) % w - w // 2


def trace(pts, vals, w, h):
    """A curve as a line of pixels joined at their sides, without loops or pixels that touch across a
    bend. vals: a value per point, kept per pixel. Returns (pixels, values)."""
    path, pv = [], []
    for (x, y), v in zip(pts, vals):
        px, py = int(math.floor(x)) % w, min(h - 1, max(0, int(math.floor(y))))
        if path:
            lx, ly = path[-1]
            if (px, py) == (lx, ly):
                continue
            dx, dy = _wrap_dx(lx, px, w), py - ly
            if abs(dx) > 1 or abs(dy) > 1:
                continue
            if dx and dy:
                path.append(((lx + dx) % w, ly))
                pv.append(v)
        path.append((px, py))
        pv.append(v)
    changed = True
    while changed:
        changed = False
        # Loops out: back at a pixel already on the line, drop the loop.
        where, np_, nv = {}, [], []
        for p, v in zip(path, pv):
            if p in where:
                k = where[p]
                for q in np_[k + 1:]:
                    where.pop(q, None)
                del np_[k + 1:], nv[k + 1:]
                changed = True
                continue
            where[p] = len(np_)
            np_.append(p)
            nv.append(v)
        path, pv = np_, nv
        # Shortcuts: a pixel beside a later one (other than the next) joins it directly.
        i = 0
        while i < len(path):
            x, y = path[i]
            for k in range(min(len(path) - 1, i + 16), i + 1, -1):
                qx, qy = path[k]
                if abs(_wrap_dx(x, qx, w)) + abs(qy - y) == 1:
                    del path[i + 1:k], pv[i + 1:k]
                    changed = True
                    break
            i += 1
    return path, pv


def commit(path, vals, out, wat, w, h, reach):
    """Write one river if it ends well: at the water, or beside one pixel of a river it may join (its last
    pixel the join marker). A river whose curve ends on dry land (a tributary whose main river meandered
    away) is led straight to the nearest river pixel within `reach`. Returns whether it was written."""
    def at(x, y):
        return out[y * w + (x % w)] if 0 <= y < h else WATER_PX

    def is_river(x, y):
        return at(x, y) <= 11

    def wet(x, y):
        return not 0 <= y < h or wat[y * w + (x % w)] != 0

    def can_join(p):
        # Not a source or a join marker, and at most two river neighbours (three after the join).
        x, y = p
        if at(x, y) in (SOURCE, JOIN):
            return False
        return sum(1 for dx, dy in N4 if is_river(x + dx, y + dy)) <= 2

    keep = []        # (x, y, width)
    own = set()

    def walk(pixels):
        """Add pixels until the river ends: "water", "join", "touch" (a contact it cannot join, or its own
        line), or None (the pixels ran out)."""
        for (x, y), v in pixels:
            if wet(x, y):
                return "water" if keep else "touch"
            if keep and any(((x + dx) % w, y + dy) in own and ((x + dx) % w, y + dy) != keep[-1][:2] for dx, dy in N4):
                return "touch"
            n4 = [((x + dx) % w, y + dy) for dx, dy in N4 if is_river(x + dx, y + dy)]
            dg = [((x + dx) % w, y + dy) for dx, dy in DIAG if is_river(x + dx, y + dy)]
            if n4 or dg:
                if len(n4) == 1 and can_join(n4[0]) and all(
                        abs(_wrap_dx(n4[0][0], d[0], w)) + abs(d[1] - n4[0][1]) == 1 for d in dg):
                    keep.append((x, y, JOIN))
                    return "join"
                if not n4 and len(dg) == 1 and keep and can_join(dg[0]):
                    d = dg[0]
                    for qx, qy in ((x, d[1]), (d[0], y)):
                        qx %= w
                        if wet(qx, qy) or is_river(qx, qy) or (qx, qy) in own:
                            continue
                        if any(((qx + dx) % w, qy + dy) != d and is_river(qx + dx, qy + dy) for dx, dy in N4):
                            continue
                        if any(((qx + dx) % w, qy + dy) in own and ((qx + dx) % w, qy + dy) != (x, y) for dx, dy in N4):
                            continue
                        keep.append((x, y, v))
                        keep.append((qx, qy, JOIN))
                        return "join"
                return "touch"
            keep.append((x, y, v))
            own.add((x, y))
            if any(wet(x + dx, y + dy) for dx, dy in N4):
                return "water"
        return None

    ending = walk(zip(path, vals))
    if ending is None and keep:
        # Led to the nearest river pixel (if one is near), straight, a step at a time.
        lx, ly, lv = keep[-1]
        best = None
        for dy in range(-reach, reach + 1):
            for dx in range(-reach, reach + 1):
                if dx * dx + dy * dy < (best[0] if best else reach * reach + 1) and is_river(lx + dx, ly + dy):
                    best = (dx * dx + dy * dy, dx, dy)
        if best:
            ext = []
            cx, cy, tx, ty = 0, 0, best[1], best[2]
            while abs(tx - cx) + abs(ty - cy) > 1 and len(ext) < 3 * reach:
                if abs(tx - cx) >= abs(ty - cy):
                    cx += 1 if tx > cx else -1
                else:
                    cy += 1 if ty > cy else -1
                ext.append((((lx + cx) % w, ly + cy), lv))
            ending = walk(ext)
    if ending in (None, "touch") or len(keep) < 4:
        STATS["short" if ending not in (None, "touch") else (ending or "dry")] += 1
        return False
    STATS[ending] += 1
    for k, (x, y, v) in enumerate(keep):
        out[y * w + x] = SOURCE if k == 0 else v
    return True
