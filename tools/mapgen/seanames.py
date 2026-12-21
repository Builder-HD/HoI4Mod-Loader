"""Names of the sea regions, by their shape and their coast: gulfs and bays where land closes round them,
straits and sounds between two landmasses, seas and banks off an open coast, deeps and basins out in
the open ocean, inland seas after the water's own name. The coast's names come from the states there.
"""
from collections import deque

from .geography import LAND, SEA

GULF = ("Gulf of {}", "Bay of {}", "{} Bay", "{} Bight", "{} Gulf")
STRAIT = ("Strait of {}", "{} Sound", "{} Channel", "Straits of {}", "{} Narrows")
COAST = ("Sea of {}", "{} Sea", "{} Banks", "{} Shallows", "{} Waters", "{} Coast")
DEEP = ("{} Deep", "{} Basin", "{} Expanse", "{} Trench", "{} Abyss", "{} Reach", "Sea of {}")
INLAND = ("Sea of {}", "{} Sea")
# Patterns that read well with a name of several words.
LONG_OK = {"Gulf of {}", "Bay of {}", "Strait of {}", "Straits of {}", "Sea of {}"}


def name_seas(pol, pcls, pairs, state_names, word_near, rng, body_name=None):
    """{region index: name} for the sea regions of pol["regions"].
    pairs: (a, b) -> [contact px, ...]; state_names[k]: state k's name; word_near(k): a new name word for the
    open sea off state k (its culture); body_name(provinces): the water's own name or None."""
    regions = pol["regions"]
    state_of = pol["state_of"]
    sea_regs = [r for r, reg in enumerate(regions) if reg["sea"]]
    if not sea_regs:
        return {}
    reg_of = {}
    for r in sea_regs:
        for p in regions[r]["provinces"]:
            if pcls[p] == SEA:
                reg_of[p] = r
    mass_of = {}
    for i, comp in enumerate(pol.get("landmasses", [])):
        for p in comp:
            mass_of[p] = i
    # Per sea province: its land contacts; per region: land and open-sea contact, states, landmasses.
    land_c = {r: 0 for r in sea_regs}
    sea_c = {r: 0 for r in sea_regs}
    st_c = {r: {} for r in sea_regs}
    mass_c = {r: {} for r in sea_regs}
    coastal = set()
    for (a, b), e in pairs.items():
        for p, q in ((a, b), (b, a)):
            r = reg_of.get(p)
            if r is None:
                continue
            if pcls[q] == LAND:
                land_c[r] += e[0]
                coastal.add(p)
                k = state_of.get(q)
                if k:
                    st_c[r][k] = st_c[r].get(k, 0) + e[0]
                m = mass_of.get(q)
                if m is not None:
                    mass_c[r][m] = mass_c[r].get(m, 0) + e[0]
            elif pcls[q] == SEA and reg_of.get(q) != r:
                sea_c[r] += e[0]
    # The nearest coast's state for every sea province (multi-source search over the sea).
    near_state = {}
    dq = deque()
    for (a, b), e in pairs.items():
        for p, q in ((a, b), (b, a)):
            if p in coastal and pcls[q] == LAND and state_of.get(q) and p not in near_state:
                near_state[p] = state_of[q]
    dq.extend(near_state)
    snear = pol["sea_near"]
    while dq:
        p = dq.popleft()
        for q in snear[p]:
            if q in reg_of and q not in near_state:
                near_state[q] = near_state[p]
                dq.append(q)
    # Bodies of water: the biggest is the open ocean; regions of smaller ones are inland seas.
    body = {}
    sizes = []
    for p in reg_of:
        if p in body:
            continue
        i = len(sizes)
        body[p] = i
        dq.append(p)
        n = 0
        while dq:
            x = dq.popleft()
            n += 1
            for q in snear[x]:
                if q in reg_of and q not in body:
                    body[q] = i
                    dq.append(q)
        sizes.append(n)
    main_body = max(range(len(sizes)), key=lambda i: sizes[i]) if sizes else -1
    body_regs = {}
    for r in sea_regs:
        ps = [p for p in regions[r]["provinces"] if p in body]
        if ps:
            body_regs.setdefault(body[ps[0]], []).append(r)

    used = set()
    out = {}

    def pick(patterns, bases, r):
        bases = [b for b in bases if b]
        for b in bases:
            pats = [p for p in patterns if " " not in b or p in LONG_OK] or list(patterns)
            rng.shuffle(pats)
            for pat in pats:
                nm = pat.format(b)
                if nm not in used:
                    return nm
        b = bases[0] if bases else "Open"
        for side in ("Outer", "Inner", "Northern", "Southern", "Eastern", "Western", "Far", "Near"):
            nm = "%s %s" % (side, patterns[0].format(b))
            if nm not in used:
                return nm
        return "%s %d" % (patterns[0].format(b), r + 1)

    order = sorted(sea_regs, key=lambda r: -len(regions[r]["provinces"]))
    for r in order:
        provs = [p for p in regions[r]["provinces"] if p in reg_of]
        coast_states = sorted(st_c[r], key=lambda k: -st_c[r][k])
        coast_names = [state_names[k] for k in coast_states[:3]]
        open_c = land_c[r] + sea_c[r]
        enclosure = land_c[r] / float(open_c) if open_c else 0.0
        masses = sorted(mass_c[r].values(), reverse=True)
        two_shores = len(masses) >= 2 and masses[1] >= 0.2 * masses[0]
        b = body.get(provs[0]) if provs else None
        if b is not None and b != main_body and len(body_regs.get(b, [])) <= 2:
            own = body_name(provs) if body_name else None
            nm = pick(INLAND, [own] + coast_names, r)
        elif not coast_states:
            votes = {}
            for p in provs:
                k = near_state.get(p)
                if k:
                    votes[k] = votes.get(k, 0) + 1
            k = max(votes, key=votes.get) if votes else None
            nm = pick(DEEP, [word_near(k), word_near(k)], r)
        elif two_shores and enclosure > 0.35:
            nm = pick(STRAIT, coast_names, r)
        elif enclosure > 0.5:
            nm = pick(GULF, coast_names, r)
        else:
            nm = pick(COAST, coast_names + [word_near(coast_states[0])], r)
        used.add(nm)
        out[r] = nm
    return out
