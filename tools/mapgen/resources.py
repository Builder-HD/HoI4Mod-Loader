"""Strategic resources per state, in vanilla's amounts.

Vanilla 1.20 (history/states, 1,081 states, 10,154 land provinces): per land province steel 0.258, coal
0.144, chromium 0.141, tungsten 0.134, aluminium 0.119, oil 0.119, rubber 0.102; the share of states that
have each: steel 16%, coal 14%, chromium, aluminium 9%, oil, tungsten 8%, rubber 4%. A generated world gets
the same totals for its number of land provinces. Which states get them: their terrain (ores in hills and
mountains, oil in deserts, marshes and plains, rubber in jungles), times a few clusters per resource (so
deposits gather in regions), times a random factor. Deposits given by an imported map (anchors) always get
the resource, and more of it."""
import math

PER_PROVINCE = {"steel": 0.258, "coal": 0.144, "chromium": 0.141, "tungsten": 0.134, "aluminium": 0.119,
                "oil": 0.119, "rubber": 0.102}
STATE_SHARE = {"steel": 0.16, "coal": 0.14, "chromium": 0.09, "tungsten": 0.08, "aluminium": 0.09,
               "oil": 0.08, "rubber": 0.04}
# Weight of a province of each terrain, per resource.
WEIGHT = {
    "steel":     {"hills": 1.0, "mountain": 1.0, "plains": 0.2, "forest": 0.25, "desert": 0.2, "jungle": 0.1, "marsh": 0.05, "urban": 0.2},
    "coal":      {"hills": 0.9, "mountain": 0.5, "plains": 0.4, "forest": 0.5, "desert": 0.1, "jungle": 0.1, "marsh": 0.3, "urban": 0.3},
    "chromium":  {"hills": 0.7, "mountain": 1.0, "plains": 0.1, "forest": 0.15, "desert": 0.3, "jungle": 0.1, "marsh": 0.0, "urban": 0.05},
    "tungsten":  {"hills": 0.5, "mountain": 1.0, "plains": 0.05, "forest": 0.1, "desert": 0.2, "jungle": 0.1, "marsh": 0.0, "urban": 0.05},
    "aluminium": {"hills": 0.7, "mountain": 0.4, "plains": 0.25, "forest": 0.3, "desert": 0.2, "jungle": 0.8, "marsh": 0.1, "urban": 0.1},
    "oil":       {"hills": 0.1, "mountain": 0.0, "plains": 0.35, "forest": 0.15, "desert": 1.0, "jungle": 0.3, "marsh": 1.0, "urban": 0.1},
    "rubber":    {"hills": 0.0, "mountain": 0.0, "plains": 0.0, "forest": 0.02, "desert": 0.0, "jungle": 1.0, "marsh": 0.1, "urban": 0.0},
}


def assign(rng, pol, terrain, anchors=None, factor=1.0):
    """Per state (index 1..) a dict resource -> amount. terrain: per province its terrain name.
    anchors: {state: {resource: deposits}} that must get the resource. factor: share of vanilla's amounts
    (and of the states that have each)."""
    states = pol["states"]
    geo, scent = pol["geo"], pol["state_centre"]
    ns = len(states) - 1
    out = [None] + [{} for _ in range(ns)]
    if ns == 0 or factor <= 0:
        return out
    anchors = anchors or {}
    nland = sum(len(states[k]) for k in range(1, ns + 1))
    for res in sorted(PER_PROVINCE):
        wt = WEIGHT[res]
        base = [0.0] + [sum(wt.get(terrain[p], 0.0) for p in states[k]) for k in range(1, ns + 1)]
        # Clusters: a few centres; a state's factor falls off with distance to the nearest.
        nclus = max(2, int(round(ns * STATE_SHARE[res] * min(1.0, factor) / 4.0)))
        cand = [k for k in range(1, ns + 1) if base[k] > 0]
        if not cand and not any(res in a for a in anchors.values()):
            continue
        centres = [scent[rng.choice(cand)] for _ in range(nclus)] if cand else []
        reach = math.sqrt(max(1.0, _area(pol)) / max(1, nclus)) * 0.6
        score = [0.0] * (ns + 1)
        for k in range(1, ns + 1):
            near = min((geo.dist_xy(scent[k], c) for c in centres), default=reach * 3)
            score[k] = base[k] * (0.25 + math.exp(-(near / reach) ** 2)) * rng.uniform(0.5, 1.5)
            if res in anchors.get(k, {}):
                score[k] = max(score[k], 1.0) * (2.0 + anchors[k][res])
        want = max(1, int(round(ns * STATE_SHARE[res] * factor)))
        forced = [k for k in range(1, ns + 1) if res in anchors.get(k, {})]
        rest = sorted((k for k in range(1, ns + 1) if score[k] > 0 and k not in forced), key=lambda k: -score[k])
        pick = forced + rest[:max(0, want - len(forced))]
        if not pick:
            continue
        total = PER_PROVINCE[res] * nland * factor
        ssum = sum(score[k] for k in pick) or 1.0
        for k in pick:
            amt = int(round(total * score[k] / ssum))
            if amt >= 1:
                out[k][res] = amt
    return out


def _area(pol):
    """Rough area the states cover (bounding box of their centres, in map pixels squared)."""
    pts = [c for c in pol["state_centre"][1:] if c]
    if not pts:
        return 1.0
    xs, ys = [p[0] for p in pts], [p[1] for p in pts]
    return (max(xs) - min(xs) + 1) * (max(ys) - min(ys) + 1)
