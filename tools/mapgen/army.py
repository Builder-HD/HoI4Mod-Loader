"""The scenario part "armies": the divisions a country starts with, instead of the generated ones.

  {"country": "Lentia",
   "templates": [{"name": "Royal Guard Division", "columns": [["infantry", 4], ["infantry", 3]], "support": ["artillery", "recon"],
                  "priority": 2, "counter": 76, "locked": true, "recruit": true, "cap": 4}],
   "divisions": [{"template": "Royal Guard Division", "at": [["capital", 1], ["Aeria", 3]],
                  "equipment": 0.1, "manpower": 0.1, "experience": 0.2, "label": "Royal Guard"}]}

A template: "columns" of battalions (kind, how many), "priority" 0 (reserves), 1 or 2 (elite), "counter" the number of
the game's picture. "locked" can't be edited or deleted; with "recruit" it can still be recruited, up to "cap" divisions.
Divisions stand in the capital or along the border with a country or a state ("at": place, how many), spread over it.
"equipment" and "manpower" are parts of the full strength, or ranges ([0.7, 0.8]) each division gets its own value from.
The first templates come first in the designer; templates without divisions may be listed too."""
import glob
import os
import random

PLACE = "capital"


def template(t):
    """The lines of a division template, for a units file and for an effect."""
    e = ["division_template = {", 'name = "%s"' % t["name"], "priority = %d" % t.get("priority", 1)]
    if "counter" in t:
        e.append("template_counter = %d" % t["counter"])
    if t.get("locked"):
        e.append("is_locked = yes")
    if t.get("recruit"):
        e.append("force_allow_recruiting = yes")
    if "cap" in t:
        e.append("division_cap = %d" % t["cap"])
    e.append("regiments = {")
    for x, (kind, n) in enumerate(t["columns"]):
        e += ["%s = { x = %d y = %d }" % (kind, x, y) for y in range(n)]
    e.append("}")
    if t.get("support"):
        e += ["support = {"] + ["%s = { x = 0 y = %d }" % (kind, y) for y, kind in enumerate(t["support"])] + ["}"]
    return e + ["}"]


def create(name, owner, count, experience=0.2):
    """The effect that makes full divisions of a template in the state in scope."""
    return ["create_unit = {", 'division = "name = \\"%s\\" division_template = \\"%s\\" start_experience_factor = %s '
            'start_equipment_factor = 1 start_manpower_factor = 1"' % (name, name, experience),
            "owner = %s" % owner, "allow_spawning_on_enemy_provs = no", "count = %d" % count, "}"]


def spread(points, n, cent):
    """n of the provinces, as far from each other as possible (again from the start when there are too few)."""
    far = lambda a, b: (cent[a][0] - cent[b][0]) ** 2 + (cent[a][1] - cent[b][1]) ** 2
    mid = (sum(cent[p][0] for p in points) / len(points), sum(cent[p][1] for p in points) / len(points))
    got = [max(points, key=lambda p: ((cent[p][0] - mid[0]) ** 2 + (cent[p][1] - mid[1]) ** 2, p))]
    while len(got) < min(n, len(points)):
        got.append(max((p for p in points if p not in got), key=lambda p: (min(far(p, q) for q in got), p)))
    return [got[i % len(got)] for i in range(n)]


def factor(value, key):
    """A part of the full strength; from a range, a value that is always the same for the same key."""
    if not isinstance(value, list):
        return value
    return round(random.Random(key).uniform(*value), 2)


def write(out, items, R, tags, world, write_text, script, error):
    """items: the setting. R: the scenario's names. world: states, country_of, capitals, vp, near, cent of the map."""
    states, owner = world["states"], world["country_of"]
    state_of = {p: k for k in range(1, len(states)) for p in states[k]}
    for it in items:
        tag = R.countries([it["country"]])[0]
        c = tags.index(tag)
        known = {t["name"] for t in it["templates"]}
        lines = sum((template(t) for t in it["templates"]), []) + ["units = {"]
        used = set()
        for d in it["divisions"]:
            if d["template"] not in known:
                raise error("scenario: armies: no template called %r" % d["template"])
            number = 0
            for place, n in d["at"]:
                if place == PLACE:
                    where = [world["vp"][world["capitals"][c]]] * n
                else:
                    try:
                        t = tags.index(R.countries([place])[0])
                        there = lambda k: owner[k] == t
                    except error:
                        st = R.states([place])[0]
                        there = lambda k: k == st
                    line = sorted(p for k in range(1, len(states)) if owner[k] == c for p in states[k]
                                  if any(q in state_of and there(state_of[q]) for q in world["near"][p]))
                    if not line:
                        raise error("scenario: armies: %s has no border with %r" % (it["country"], place))
                    free = [p for p in line if p not in used]
                    where = spread(free if len(free) >= n else line, n, world["cent"])
                used.update(where)
                for p in where:
                    number += 1
                    lines += ["division = {", 'name = "%d. %s"' % (number, d.get("label") or d["template"]), "location = %d" % p,
                              'division_template = "%s"' % d["template"], "start_experience_factor = %s" % d.get("experience", 0.2)]
                    lines += ["start_%s_factor = %s" % (w, factor(d[w], "%s %s %d %s" % (tag, d["template"], number, w)))
                              for w in ("equipment", "manpower") if w in d] + ["}"]
        path = glob.glob(os.path.join(out, "history", "units", tag + "_[0-9][0-9][0-9][0-9].txt"))[0]
        write_text(path, script(lines + ["}"]))
