"""States, countries, continents and strategic regions, grown over the province graph."""
import heapq
import math
from collections import deque

from . import config, edits
from .geography import LAKE, LAND, SEA


def centroids(lab, cw, ch, n, scale):
    """Each province's mean position in map pixels (x, y from the top)."""
    sx, sy, cnt = [0.0] * (n + 1), [0.0] * (n + 1), [0] * (n + 1)
    i = 0
    for y in range(ch):
        for x in range(cw):
            v = lab[i]
            sx[v] += x
            sy[v] += y
            cnt[v] += 1
            i += 1
    return [((sx[v] / cnt[v] + 0.5) * scale, (sy[v] / cnt[v] + 0.5) * scale) if cnt[v] else (0.0, 0.0) for v in range(n + 1)]


def deepest_cells(lab, cw, ch, n):
    """Per province the coarse cell farthest from its border (BFS from the border cells)."""
    total = cw * ch
    dist = [-1] * total
    q = deque()
    for i in range(total):
        v = lab[i]
        x = i % cw
        for j in (i - cw, i + cw, i - 1 if x > 0 else -1, i + 1 if x < cw - 1 else -1):
            if 0 <= j < total and lab[j] != v:
                dist[i] = 0
                q.append(i)
                break
    while q:
        i = q.popleft()
        x = i % cw
        d = dist[i] + 1
        for j in (i - cw, i + cw, i - 1 if x > 0 else -1, i + 1 if x < cw - 1 else -1):
            if 0 <= j < total and dist[j] < 0:
                dist[j] = d
                q.append(j)
    best = [-1] * (n + 1)
    bestd = [-2] * (n + 1)
    for i in range(total):
        v = lab[i]
        if dist[i] > bestd[v]:
            bestd[v] = dist[i]
            best[v] = i
    return best


class Geo:
    """Distances between provinces (the map wraps east-west)."""

    def __init__(self, cent, width):
        self.cent, self.w = cent, width

    def dist(self, a, b):
        (x1, y1), (x2, y2) = self.cent[a], self.cent[b]
        dx = abs(x1 - x2) % self.w
        dx = min(dx, self.w - dx)
        return math.hypot(dx, y1 - y2)

    def dist_xy(self, p, q):
        dx = abs(p[0] - q[0]) % self.w
        dx = min(dx, self.w - dx)
        return math.hypot(dx, p[1] - q[1])


def graph_components(items, near):
    seen, out = set(), []
    for s in items:
        if s in seen:
            continue
        seen.add(s)
        comp, stack = [], [s]
        while stack:
            a = stack.pop()
            comp.append(a)
            for b in near[a]:
                if b not in seen:
                    seen.add(b)
                    stack.append(b)
        out.append(comp)
    return out


def spread_seeds(rng, items, k, pos, geo):
    """k items spread out: dart throwing over a grid of their positions, the spacing shrunk until k fit."""
    items = list(items)
    if k >= len(items):
        return items
    order = items[:]
    rng.shuffle(order)
    xs = [pos(a)[0] for a in items]
    ys = [pos(a)[1] for a in items]
    area = max(1.0, (max(xs) - min(xs) + 1) * (max(ys) - min(ys) + 1))
    spacing = math.sqrt(area / k) * 1.1
    while True:
        cell = spacing
        grid = {}
        kept = []
        for a in order:
            x, y = pos(a)
            gx, gy = int(x // cell), int(y // cell)
            ok = True
            for yy in (gy - 1, gy, gy + 1):
                for xx in (gx - 1, gx, gx + 1):
                    for b in grid.get((xx, yy), ()):
                        if geo.dist_xy((x, y), pos(b)) < spacing:
                            ok = False
                            break
                    if not ok:
                        break
                if not ok:
                    break
            if ok:
                kept.append(a)
                grid.setdefault((gx, gy), []).append(a)
                if len(kept) == k:
                    return kept
        spacing *= 0.85


def grow(seeds, near, step, speed=None):
    """Dijkstra from seeds over a graph: item -> index of its seed. speed: per seed, > 1 grows faster."""
    owner = {}
    heap = [(0.0, k, s) for k, s in enumerate(seeds)]
    heapq.heapify(heap)
    best = {s: 0.0 for s in seeds}
    while heap:
        d, k, a = heapq.heappop(heap)
        if a in owner:
            continue
        owner[a] = k
        f = 1.0 / speed[k] if speed else 1.0
        for b in near[a]:
            if b in owner:
                continue
            nd = d + step(a, b) * f
            if nd < best.get(b, 1e30):
                best[b] = nd
                heapq.heappush(heap, (nd, k, b))
    return owner


def partition(rng, comp, near, pos, geo, target, lloyd=1):
    """Split a connected component into about len/target contiguous groups: list of lists."""
    k = max(1, int(round(len(comp) / float(target))))
    if k == 1:
        return [list(comp)]
    dist = lambda a, b: geo.dist_xy(pos(a), pos(b))
    seeds = spread_seeds(rng, comp, k, pos, geo)
    for it in range(lloyd + 1):
        owner = grow(seeds, near, dist)
        groups = [[] for _ in seeds]
        for a in comp:
            groups[owner[a]].append(a)
        if it == lloyd:
            break
        # Re-seed at the member nearest each group's middle (the member with the least total distance
        # to a sample of the group).
        new = []
        for g in groups:
            sample = g if len(g) <= 12 else [g[rng.randrange(len(g))] for _ in range(12)]
            new.append(min(g, key=lambda a: sum(dist(a, b) for b in sample)))
        seeds = new
    return [g for g in groups if g]


def graphs(prov, pairs):
    """Land, sea and lake provinces, and the land-land and sea-sea neighbours."""
    n, pcls = prov["n"], prov["pcls"]
    land = [p for p in range(1, n + 1) if pcls[p] == LAND]
    sea = [p for p in range(1, n + 1) if pcls[p] == SEA]
    lakes = [p for p in range(1, n + 1) if pcls[p] == LAKE]
    lnear = [set() for _ in range(n + 1)]
    snear = [set() for _ in range(n + 1)]
    for (a, b), e in pairs.items():
        if pcls[a] == LAND and pcls[b] == LAND:
            lnear[a].add(b)
            lnear[b].add(a)
        elif pcls[a] == SEA and pcls[b] == SEA:
            snear[a].add(b)
            snear[b].add(a)
    return land, sea, lakes, lnear, snear


def build(s, d, prov, pairs, cent, progress=None, extra_states=None):
    """States, countries, continents, regions. Returns a dict (all ids from 1). extra_states: groups of
    provinces that are made states of their own (hand edits, edits.state_groups)."""
    rng = config.sub_rng(s, "politics")
    geo = Geo(cent, d["w"])
    ppos = lambda p: cent[p]
    land, sea, lakes, lnear, snear = graphs(prov, pairs)

    # States: each landmass split into groups of about provinces_per_state.
    lcomps = graph_components(land, lnear)
    lcomps.sort(key=len, reverse=True)
    states = []
    for comp in lcomps:
        states.extend(partition(rng, comp, lnear, ppos, geo, float(s["provinces_per_state"])))
    states, _ = edits.carve([None] + states, extra_states)
    state_of = {}
    for k in range(1, len(states)):
        for p in states[k]:
            state_of[p] = k
    ns = len(states) - 1
    if progress:
        progress("politics: %d states" % ns)
    snear_st = [set() for _ in range(ns + 1)]
    for a in land:
        for b in lnear[a]:
            sa, sb = state_of[a], state_of[b]
            if sa != sb:
                snear_st[sa].add(sb)
    scent = [None] + [(sum(cent[p][0] for p in g) / len(g), sum(cent[p][1] for p in g) / len(g)) for g in states[1:]]
    sdist = lambda a, b: geo.dist_xy(scent[a], scent[b])
    spos = lambda a: scent[a]

    # Countries: seeds shared out over the landmasses by size; landmasses without one join the nearest.
    k = max(1, int(s["countries"]))
    scomps = graph_components(range(1, ns + 1), snear_st)
    scomps.sort(key=len, reverse=True)
    total = float(sum(len(c) for c in scomps))
    alloc = [k * len(c) / total for c in scomps]
    give = [int(a) for a in alloc]
    rest = k - sum(give)
    for i in sorted(range(len(scomps)), key=lambda i: alloc[i] - give[i], reverse=True)[:rest]:
        give[i] += 1
    for i, c in enumerate(scomps):
        give[i] = min(give[i], len(c))
    var = float(s["country_size_variation"])
    country_of = {}
    countries = []
    for i, c in enumerate(scomps):
        if not give[i]:
            continue
        seeds = spread_seeds(rng, c, give[i], spos, geo)
        speed = [math.exp(var * rng.uniform(-1.0, 1.0)) for _ in seeds]
        owner = grow(seeds, snear_st, sdist, speed)
        base = len(countries)
        for _ in seeds:
            countries.append([])
        for st in c:
            countries[base + owner[st]].append(st)
    for i, c in enumerate(scomps):
        if give[i]:
            continue
        mid = (sum(scent[st][0] for st in c) / len(c), sum(scent[st][1] for st in c) / len(c))
        best = min(range(len(countries)), key=lambda j: min(geo.dist_xy(mid, scent[st]) for st in countries[j]))
        countries[best].extend(c)
    countries = [g for g in countries if g]
    for j, g in enumerate(countries):
        for st in g:
            country_of[st] = j
    # Capitals: the country's state with the most provinces (ties: nearest the country's middle).
    capitals = []
    for g in countries:
        mid = (sum(scent[st][0] for st in g) / len(g), sum(scent[st][1] for st in g) / len(g))
        capitals.append(max(g, key=lambda st: (len(states[st]), -geo.dist_xy(scent[st], mid))))
    if progress:
        progress("politics: %d countries" % len(countries))
    return finish(s, rng, geo, cent, pairs, prov, states, countries, capitals, (land, sea, lakes, lnear, snear),
                  int(s["continents"]), progress)


def finish(s, rng, geo, cent, pairs, prov, states, countries, capitals, graph, continents, progress=None):
    """Continents and strategic regions for given states ([None, [provinces]...]), countries ([[states]...])
    and capitals (a state per country). Returns politics' dict."""
    land, sea, lakes, lnear, snear = graph
    pcls = prov["pcls"]
    ppos = lambda p: cent[p]
    lcomps = graph_components(land, lnear)
    lcomps.sort(key=len, reverse=True)
    state_of = {}
    for k in range(1, len(states)):
        for p in states[k]:
            state_of[p] = k
    ns = len(states) - 1
    country_of = {}
    for j, g in enumerate(countries):
        for st in g:
            country_of[st] = j
    snear_st = [set() for _ in range(ns + 1)]
    for a in land:
        for b in lnear[a]:
            sa, sb = state_of[a], state_of[b]
            if sa != sb:
                snear_st[sa].add(sb)
    scent = [None] + [(sum(cent[p][0] for p in g) / len(g), sum(cent[p][1] for p in g) / len(g)) for g in states[1:]]
    spos = lambda a: scent[a]
    scomps = graph_components(range(1, ns + 1), snear_st)
    scomps.sort(key=len, reverse=True)

    # Continents: the biggest landmasses; the rest join the nearest.
    nc = max(1, min(continents, len(lcomps)))
    cont_of = {}
    mids = []
    for i, comp in enumerate(lcomps[:nc]):
        for p in comp:
            cont_of[p] = i + 1
        mids.append((sum(cent[p][0] for p in comp) / len(comp), sum(cent[p][1] for p in comp) / len(comp)))
    for comp in lcomps[nc:]:
        mid = (sum(cent[p][0] for p in comp) / len(comp), sum(cent[p][1] for p in comp) / len(comp))
        c = min(range(nc), key=lambda j: geo.dist_xy(mid, mids[j])) + 1
        for p in comp:
            cont_of[p] = c

    # Strategic regions: land regions of whole states (contiguous), sea regions of sea provinces.
    regions = []
    for c in scomps:
        for g in partition(rng, c, snear_st, spos, geo, float(s["states_per_region"])):
            regions.append({"sea": False, "provinces": [p for st in g for p in states[st]], "states": g})
    nland_regions = len(regions)
    scomps_sea = graph_components(sea, snear)
    scomps_sea.sort(key=len, reverse=True)
    for c in scomps_sea:
        for g in partition(rng, c, snear, ppos, geo, float(s["sea_provinces_per_region"])):
            regions.append({"sea": True, "provinces": g, "states": []})
    region_of = {}
    for r, reg in enumerate(regions):
        for p in reg["provinces"]:
            region_of[p] = r + 1
    # Lakes: the region of the land they touch most.
    shore = {}
    for (a, b), e in pairs.items():
        for p, q in ((a, b), (b, a)):
            if pcls[p] == LAKE and pcls[q] == LAND and e[0] > shore.get(p, (0, None))[0]:
                shore[p] = (e[0], q)
    for p in lakes:
        best = region_of[shore[p][1]] if p in shore else None
        if best is None:
            best = 1
        region_of[p] = best
        regions[best - 1]["provinces"].append(p)
    if progress:
        progress("politics: %d strategic regions (%d land)" % (len(regions), nland_regions))
    return {"states": states, "state_of": state_of, "countries": countries, "country_of": country_of,
            "capitals": capitals, "continents": nc, "continent_of": cont_of, "regions": regions,
            "region_of": region_of, "state_near": snear_st, "land_near": lnear, "sea_near": snear,
            "state_centre": scent, "geo": geo, "landmasses": lcomps}
