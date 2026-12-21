"""Hand edits of a generated map, kept in the settings by map position (setting "edits").

Province ids change whenever the map is generated again (other province sizes, a new import), so the
edits name places, not ids:

  "edits": {
    "states": [{"size": [w, h], "spacing": 4, "points": [[x, y], ...]}],
    "no_straits": [{"size": [w, h], "a": [x, y], "b": [x, y], "radius": 80}]
  }

states: a new state of the land provinces that lie in an area. The area is given by points spaced
`spacing` px apart over it (on a map of `size`; other sizes are scaled). A province is in it when it holds
at least half the points its area would hold, else the province with most points is. The provinces
leave their states (a state left empty goes); the new state belongs to the country most of them did.
no_straits: no strait between a province within `radius` px of a and one within `radius` px of b.
"""
import math

from .geography import LAND


def _scale(e, d):
    ew, eh = e.get("size") or (d["w"], d["h"])
    return d["w"] / float(ew), d["h"] / float(eh)


def state_groups(s, d, img, ids, counts, pcls):
    """The provinces of each "states" edit: [[province, ...], ...] (land only; empty edits left out)."""
    out = []
    w, h = d["w"], d["h"]
    px = img.load()
    for e in (s.get("edits") or {}).get("states", []):
        fx, fy = _scale(e, d)
        sp = float(e.get("spacing", 4))
        per_point = (sp * fx) * (sp * fy)
        hits = {}
        for x, y in e.get("points", []):
            xx, yy = int(x * fx) % w, min(h - 1, max(0, int(y * fy)))
            p = ids.get(bytes(px[xx, yy]))
            if p and pcls[p] == LAND:
                hits[p] = hits.get(p, 0) + 1
        group = [p for p, k in hits.items() if k >= 0.5 * counts[p] / per_point]
        if not group and hits:
            group = [max(hits, key=hits.get)]
        if group:
            out.append(sorted(group))
    return out


def carve(states, groups):
    """states: [None, [provinces]...]. Each group leaves its states and is appended as a new state
    (a province in two groups stays in the first). Emptied states go. Returns (states, origin): origin[k]
    is the old index of state k (for a new state: the old state most of its provinces came from)."""
    if not groups:
        return states, list(range(len(states)))
    state_of = {}
    for k in range(1, len(states)):
        for p in states[k]:
            state_of[p] = k
    taken, new = set(), []
    for g in groups:
        g = [p for p in g if p in state_of and p not in taken]
        if g:
            taken.update(g)
            votes = {}
            for p in g:
                votes[state_of[p]] = votes.get(state_of[p], 0) + 1
            new.append((g, max(votes, key=votes.get)))
    out, origin = [None], [None]
    for k in range(1, len(states)):
        rest = [p for p in states[k] if p not in taken]
        if rest:
            out.append(rest)
            origin.append(k)
    for g, k in new:
        out.append(g)
        origin.append(k)
    return out, origin


def drop_straits(s, d, lines, cent):
    """adjacencies.csv lines without the straits a "no_straits" edit names. cent: province -> (x, y) px."""
    rules = (s.get("edits") or {}).get("no_straits", [])
    if not rules:
        return lines, 0
    w = d["w"]

    def near(p, pt, r):
        c = cent[p]
        dx = abs(c[0] - pt[0])
        return math.hypot(min(dx, w - dx), c[1] - pt[1]) <= r

    out, dropped = [], 0
    for line in lines:
        f = line.split(";")
        if len(f) > 2 and f[0].isdigit() and f[1].isdigit() and f[2] == "sea":
            a, b = int(f[0]), int(f[1])
            hit = False
            for e in rules:
                fx, fy = _scale(e, d)
                pa = (e["a"][0] * fx, e["a"][1] * fy)
                pb = (e["b"][0] * fx, e["b"][1] * fy)
                r = float(e.get("radius", 80)) * fx
                if (near(a, pa, r) and near(b, pb, r)) or (near(a, pb, r) and near(b, pa, r)):
                    hit = True
                    break
            if hit:
                dropped += 1
                continue
        out.append(line)
    return out, dropped
