"""rivers.bmp: rivers that flow downhill to the sea or a lake, in vanilla's pixel rules.

Vanilla's rivers.bmp (NOTES.md Part W): 255 land, 254 water; a river is a line of pixels joined at their
sides; its first pixel is 0 (source), a tributary's last pixel, the one beside the river it joins, is 1;
the other pixels give the width, 3 (narrowest) to 11; a river ends at the water without a marker.

The rivers follow a lattice of nodes `step` pixels apart (at least 4): a priority flood from the water
gives every land node the neighbour it drains into, the catchment counts nodes upstream, and edges with
enough catchment are drawn as straight lattice lines. Lattice lines are at least 4 pixels apart, so rivers
touch only where one joins another."""
import heapq
from array import array

LAND_PX, WATER_PX = 255, 254
SOURCE, JOIN = 0, 1
WIDTHS = (3, 4, 6, 7, 9, 10, 11)  # the widths vanilla uses, narrow to wide


def draw(water, elev, land_px, density, seam_ocean):
    """water: 'L' image (255 water, 0 land), elev: 'F' image (same size). density 0..1 (0: no rivers).

    Returns (bytes of the rivers.bmp indices, number of rivers)."""
    w, h = water.size
    wat = water.tobytes()
    out = bytearray(LAND_PX if v == 0 else WATER_PX for v in wat)
    if density <= 0:
        return bytes(out), 0
    ev = array("f")
    ev.frombytes(elev.tobytes())
    step = max(4, int(round(land_px ** 0.5 / 4.0)))
    nx, ny = w // step, h // step
    off = step // 2

    def pix(n):
        return (n % nx) * step + off, (n // nx) * step + off

    def is_water(x, y):
        return wat[y * w + x] != 0

    def segment(a, b):
        """Pixels from node a towards node b, b's pixel excluded (a straight lattice line)."""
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
            seg = segment(m, n)
            # The line from m down to n must stay on land, apart from the water n itself.
            if any(is_water(x, y) for x, y in seg):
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
    has_child = set()
    children = {}
    for m in order:
        if acc[m] >= need:
            p = parent[m]
            has_child.add(p)
            children.setdefault(p, []).append(m)
            if p not in main_child or acc[m] > acc[main_child[p]]:
                main_child[p] = m
    rivers = 0
    joined = set()   # nodes a tributary already joins: a second one would give the pixel four river neighbours
    skipped = set()  # tributaries left out for that, with everything upstream of them
    drawn = []
    for m in order:  # downstream first
        if acc[m] < need:
            continue
        p = parent[m]
        if p in skipped:
            skipped.add(m)
            continue
        if not node_water[p] and main_child.get(p) != m:
            if p in joined:
                skipped.add(m)
                continue
            joined.add(p)
        drawn.append(m)
    for m in drawn:
        p = parent[m]
        width = WIDTHS[min(len(WIDTHS) - 1, max(0, (acc[m] // need).bit_length() - 1))]
        seg = segment(m, p)
        if node_water[p]:
            seg = [q for q in seg if not is_water(*q)]
        for x, y in seg:
            out[y * w + x] = width
        if m not in has_child or all(c in skipped for c in children.get(m, ())):
            x, y = seg[0]
            out[y * w + x] = SOURCE
            rivers += 1
        if not node_water[p] and main_child.get(p) != m:
            x, y = seg[-1]
            out[y * w + x] = JOIN
    return bytes(out), rivers
