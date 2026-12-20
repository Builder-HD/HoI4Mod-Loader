"""Positions on the map: points inside provinces, buildings.txt, unitstacks.txt, weather, supply, railways."""
from collections import deque

from .geography import LAKE, LAND, SEA

# Per state (count), per province, per coastal province: vanilla's building position kinds (buildings.txt).
STATE_KINDS = (("arms_factory", 6), ("industrial_complex", 6), ("air_base", 1), ("anti_air_building", 3),
               ("synthetic_refinery", 1), ("nuclear_reactor_spawn", 1), ("rocket_site_spawn", 1),
               ("radar_station", 1), ("fuel_silo", 1), ("stronghold_network", 1))
PROVINCE_KINDS = ("bunker", "supply_node", "special_project_facility_spawn")
COAST_KINDS = ("naval_base_spawn", "coastal_bunker", "floating_harbor", "naval_supply_hub", "naval_headquarters")


def f2(v):
    return "%.2f" % v


class Points:
    """Map points (x, y from the top) inside provinces, checked against the province bitmap."""

    def __init__(self, prov_img, colours, height_img):
        self.px = prov_img.load()
        self.hx = height_img.load()
        self.w, self.h = prov_img.size
        self.col = colours

    def inside(self, p, x, y):
        return 0 <= x < self.w and 0 <= y < self.h and self.px[x, y] == self.col[p]

    def find(self, p, x, y, radius=64):
        """(x, y) if in province p, else the nearest pixel of p found within radius (spiral), else None."""
        x, y = int(x), int(y)
        if self.inside(p, x, y):
            return x, y
        for r in range(1, radius + 1):
            for dx in range(-r, r + 1):
                for dy in (-r, r):
                    if self.inside(p, x + dx, y + dy):
                        return x + dx, y + dy
            for dy in range(-r + 1, r):
                for dx in (-r, r):
                    if self.inside(p, x + dx, y + dy):
                        return x + dx, y + dy
        return None

    def game(self, x, y, water=False):
        """x;y;z text of map point (x, y from the top): z counts from the bottom, y is the height."""
        hy = 9.5 if water else max(9.5, self.hx[x, y] / 10.0)
        return "%s;%s;%s" % (f2(x + 0.5), f2(hy), f2(self.h - y - 0.5))


def interior_points(pts, prov, geo_cells, warp, scale, deepest, progress=None):
    """Per province a point inside it: its deepest coarse cell, carried through the bend."""
    cw = prov["cw"]
    out = [None] * (prov["n"] + 1)
    missing = []
    for p in range(1, prov["n"] + 1):
        i = deepest[p]
        sx, sy = ((i % cw) + 0.5) * scale, ((i // cw) + 0.5) * scale
        x, y = warp.to_output(sx, sy)
        q = pts.find(p, x, y, radius=scale * 4 + warp.tile)
        if q is None:
            missing.append(p)
        out[p] = q
    if missing:
        raise RuntimeError("no point found inside provinces %s" % missing[:20])
    return out


def build(s, d, prov, pol, pairs, near, pts, inner, rng, vp_given=None, rails=None):
    """The text of buildings.txt, unitstacks.txt, weatherpositions.txt, supply_nodes.txt, railways.txt,
    and the victory point province of each state. vp_given: per state a province (None: the default);
    rails(vp) -> railway lines (default: railways())."""
    pcls = prov["pcls"]
    states = pol["states"]
    # The coast: per land province its longest border with a sea province (pixels on both sides).
    coast = {}
    for (a, b), e in pairs.items():
        for land_p, sea_p, lp, sp in ((a, b, e[1], e[2]), (b, a, e[2], e[1])):
            if pcls[land_p] == LAND and pcls[sea_p] == SEA:
                if land_p not in coast or e[0] > coast[land_p][0]:
                    coast[land_p] = (e[0], sea_p, lp, sp)
    # Victory point province of each state: the one nearest the state's middle.
    geo = pol["geo"]
    vp = [None]
    for k in range(1, len(states)):
        mid = pol["state_centre"][k]
        if vp_given and vp_given[k] in states[k]:
            vp.append(vp_given[k])
        else:
            vp.append(min(states[k], key=lambda p: geo.dist_xy(inner[p], mid)))

    lines = []
    for k in range(1, len(states)):
        provs = [vp[k]] + [p for p in states[k] if p != vp[k]]
        n = 0
        for kind, count in STATE_KINDS:
            for c in range(count):
                p = provs[n % len(provs)]
                n += 1
                x, y = inner[p]
                ox, oy = rng.randint(-2, 2), rng.randint(-2, 2)
                if pts.inside(p, x + ox, y + oy):
                    x, y = x + ox, y + oy
                lines.append("%d;%s;%s;%s;0" % (k, kind, pts.game(x, y), f2(rng.uniform(-3.14, 3.14))))
        for p in provs:
            x, y = inner[p]
            for kind in PROVINCE_KINDS:
                lines.append("%d;%s;%s;%s;0" % (k, kind, pts.game(x, y), f2(rng.uniform(-3.14, 3.14))))
        first = True
        for p in provs:
            if p not in coast:
                continue
            _, sea_p, (lx, ly), (sx, sy) = coast[p]
            rot = f2(rng.uniform(-3.14, 3.14))
            for kind in COAST_KINDS:
                if kind == "floating_harbor":
                    lines.append("%d;%s;%s;%s;%d" % (k, kind, pts.game(sx, sy, water=True), rot, sea_p))
                elif kind == "naval_base_spawn":
                    lines.append("%d;%s;%s;%s;%d" % (k, kind, pts.game(lx, ly), rot, sea_p))
                else:
                    lines.append("%d;%s;%s;%s;0" % (k, kind, pts.game(lx, ly), rot))
            if first:
                lines.append("%d;dockyard;%s;%s;0" % (k, pts.game(lx, ly), rot))
                first = False
    buildings = lines

    # Unit stacks (vanilla's pattern, NOTES.md Part W): per province 0, 9, 10, 21, 38; per neighbour (at most
    # 8, in id order) 1..n and 22..21+n, sea provinces also 11..10+n and 30..29+n; coastal land 19 and 20.
    # Kinds for neighbours a province does not have crash the game at the start. Neighbour entries lie
    # half-way to the shared border.
    stacks = []
    for p in range(1, prov["n"] + 1):
        if pcls[p] == LAKE:
            continue
        x, y = inner[p]
        water = pcls[p] == SEA
        extra = "0.86" if water else "0.22"
        nb = sorted(near[p])[:8]
        n = len(nb)
        here = pts.game(x, y, water=water)
        toward = []
        for q in nb:
            e = pairs[(min(p, q), max(p, q))]
            bx, by = e[1] if p < q else e[2]
            mx, my = (x + bx) // 2, (y + by) // 2
            toward.append(pts.game(mx, my, water=water) if pts.inside(p, mx, my) else here)
        kinds = [(k, here) for k in (0, 9, 10, 21, 38)]
        kinds += [(1 + i, toward[i]) for i in range(n)] + [(22 + i, toward[i]) for i in range(n)]
        if water:
            kinds += [(11 + i, toward[i]) for i in range(n)] + [(30 + i, toward[i]) for i in range(n)]
        elif any(pcls[q] == SEA for q in near[p]):
            kinds += [(19, here), (20, here)]
        for k, where in sorted(kinds):
            stacks.append("%d;%d;%s;0.00;%s" % (p, k, where, extra))

    # Weather: one position per region, in its province nearest its middle.
    weather = []
    for r, reg in enumerate(pol["regions"]):
        ps = reg["provinces"]
        mx = sum(inner[p][0] for p in ps) / len(ps)
        my = sum(inner[p][1] for p in ps) / len(ps)
        p = min(ps, key=lambda q: geo.dist_xy(inner[q], (mx, my)))
        x, y = inner[p]
        weather.append("%d;%s;small" % (r + 1, pts.game(x, y, water=pcls[p] != LAND)))

    # Supply nodes at every state's victory point; railways from each state's to its country's capital.
    supply = ["1 %d" % vp[k] for k in range(1, len(states))]
    rails = rails(vp) if rails else railways(pol, vp)
    return {"buildings": buildings, "unitstacks": stacks, "weather": weather, "supply": supply,
            "railways": rails, "vp": vp, "coast": coast}


def railways(pol, vp):
    """Railway lines (level count provinces...): per country a tree over its own land from each landmass's
    main victory point, every state's victory point joined to it."""
    states, country_of, lnear = pol["states"], pol["country_of"], pol["land_near"]
    owner = {}
    for k in range(1, len(states)):
        for p in states[k]:
            owner[p] = country_of[k]
    lines = []
    railed = set()
    for c, g in enumerate(pol["countries"]):
        cap = pol["capitals"][c]
        # Roots: the capital first, then the biggest state of each part of the country not reached yet.
        todo = sorted(g, key=lambda st: (st != cap, -len(states[st])))
        parent = {}
        for st in todo:
            root = vp[st]
            if root in parent:
                continue
            parent[root] = None
            q = deque([root])
            while q:
                a = q.popleft()
                for b in lnear[a]:
                    if b not in parent and owner.get(b) == c:
                        parent[b] = a
                        q.append(b)
        for st in todo:
            path = [vp[st]]
            while parent.get(path[-1]) is not None and path[-1] not in railed:
                path.append(parent[path[-1]])
            for p in path:
                railed.add(p)
            if len(path) >= 2:
                level = 3 if st == cap else 2
                lines.append("%d %d %s" % (level, len(path), " ".join(str(p) for p in path)))
    return lines
