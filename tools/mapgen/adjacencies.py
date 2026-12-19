"""map/adjacencies.csv: straits between landmasses and impassable mountain borders.

Vanilla's format: `From;To;Type;Through;start_x;start_y;stop_x;stop_y;adjacency_rule_name;Comment`, a
strait as `a;b;sea;<sea province>;-1;-1;-1;-1;;name`, an impassable border as
`a;b;impassable;-1;-1;-1;-1;-1;;name`, the list closed by `-1;-1;;-1;-1;-1;-1;-1;-1`."""
from collections import deque

from .geography import LAND, SEA

HEADER = "From;To;Type;Through;start_x;start_y;stop_x;stop_y;adjacency_rule_name;Comment"
END = "-1;-1;;-1;-1;-1;-1;-1;-1"


def province_heights(lab, elev, n):
    """Mean coarse height per province."""
    tot = [0.0] * (n + 1)
    cnt = [0] * (n + 1)
    for v, e in zip(lab, elev):
        tot[v] += e
        cnt[v] += 1
    return [tot[p] / cnt[p] if cnt[p] else 0.0 for p in range(n + 1)]


def landmasses(land, lnear):
    comp = {}
    k = 0
    for p in land:
        if p in comp:
            continue
        k += 1
        comp[p] = k
        queue = deque([p])
        while queue:
            q = queue.popleft()
            for r in lnear[q]:
                if r not in comp:
                    comp[r] = k
                    queue.append(r)
    return comp


def straits(s, d, pcls, pairs, comp):
    """One strait per pair of landmasses: the closest two coastal provinces on one sea province, if they
    are within s['straits'] * 2.5 * a land province's width. Returns [(a, b, sea province)]."""
    factor = float(s.get("straits", 1.0))
    if factor <= 0:
        return []
    maxd = factor * 2.5 * d["land_px"] ** 0.5
    w = d["w"]
    shore = {}  # sea province -> [(land province, border pixel)]
    for (a, b), e in pairs.items():
        if pcls[a] == LAND and pcls[b] == SEA:
            shore.setdefault(b, []).append((a, e[1]))
        elif pcls[a] == SEA and pcls[b] == LAND:
            shore.setdefault(a, []).append((b, e[2]))
    best = {}
    for sea, coast in shore.items():
        for i in range(len(coast)):
            a, (xa, ya) = coast[i]
            for j in range(i + 1, len(coast)):
                b, (xb, yb) = coast[j]
                ca, cb = comp[a], comp[b]
                if ca == cb:
                    continue
                dx = abs(xa - xb)
                dx = min(dx, w - dx)
                dist = (dx * dx + (ya - yb) ** 2) ** 0.5
                if dist > maxd:
                    continue
                key = (min(ca, cb), max(ca, cb))
                if key not in best or dist < best[key][0]:
                    best[key] = (dist, min(a, b), max(a, b), sea)
    return sorted((a, b, sea) for _, a, b, sea in best.values())


def impassable(s, pcls, terrain, heights, lnear):
    """The highest borders between two mountain provinces, s['impassable'] (0..1) of them, skipping any
    that would cut a landmass apart. Returns [(a, b)]."""
    share = float(s.get("impassable", 0.0))
    if share <= 0:
        return []
    cand = sorted(((heights[a] + heights[b], a, b) for a in range(1, len(pcls)) if pcls[a] == LAND
                   and terrain[a] == "mountain" for b in lnear[a] if b > a and terrain[b] == "mountain"),
                  reverse=True)
    want = int(round(share * len(cand)))
    near = {p: set(q) for p, q in enumerate(lnear)}
    out = []
    for _, a, b in cand:
        if len(out) >= want:
            break
        near[a].discard(b)
        near[b].discard(a)
        # Still connected without this border?
        seen, queue, found = {a}, deque([a]), False
        while queue and not found:
            q = queue.popleft()
            for r in near[q]:
                if r == b:
                    found = True
                    break
                if r not in seen:
                    seen.add(r)
                    queue.append(r)
        if found:
            out.append((a, b))
        else:
            near[a].add(b)
            near[b].add(a)
    return out


def build(s, d, prov, pol, pairs, lab, elev, names_of_sea=None):
    """The lines of adjacencies.csv and counts."""
    n, pcls = prov["n"], prov["pcls"]
    lnear = pol["land_near"]
    land = [p for p in range(1, n + 1) if pcls[p] == LAND]
    comp = landmasses(land, lnear)
    st = straits(s, d, pcls, pairs, comp)
    heights = province_heights(lab, elev, n)
    imp = impassable(s, pcls, prov["terrain"], heights, lnear)
    lines = [HEADER]
    for a, b, sea in st:
        lines.append("%d;%d;sea;%d;-1;-1;-1;-1;;Strait" % (a, b, sea))
    for a, b in imp:
        lines.append("%d;%d;impassable;-1;-1;-1;-1;-1;;Mountains" % (a, b))
    lines.append(END)
    return lines, {"straits": len(st), "impassable": len(imp)}
