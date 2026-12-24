"""Hand-written politics for a generated world, kept in the settings (setting "scenario") and written
again with every generation. Countries and states are named, not numbered (ids change when the map is
generated again): a country by its name, its full name or its tag; a state by its name or the name of
a victory point in it.

  "scenario": {
    "factions": [{"name": "Treaty of the West Duchies", "members": ["Duchy of Dotenland", "Duchy of Ulrichland"]}],
    "opinions": [{"name": "Humiliation of 1908", "value": -60, "from": ["Terra Tilosa"], "to": ["Heria"],
                  "mutual": false}],
    "spirits": [{"name": "Split Monarchy", "desc": "...", "picture": "generic_disjointed_gov",
                 "countries": ["Hesiodia"], "modifiers": {"stability_factor": -0.1}}],
    "state_modifiers": [{"name": "Suppressed Minority", "desc": "...", "states": ["Saltus Vulpium"],
                         "modifiers": {"resistance_target": 0.15}}],
    "cores": [{"states": ["Saltus Vulpium"], "remove": ["Heria"], "add": []}],
    "claims": [{"states": ["Saltus Vulpium"], "countries": ["Terra Tilosa"]}],
    "buildings": [{"at": "Sainte-Jeanne", "buildings": {"coastal_bunker": 3}}],
    "names": [{"country": "Heria", "name": "Aeria", "long": "Grand Duchy of Aeria", "adjective": "Aerian"}]
  }

factions: the first member leads (made from a faction template of its own). opinions: what "from" thinks
of "to" (both ways if mutual), a lasting opinion modifier. spirits: national spirits from the start; with
rules ({"can_not_declare_war": true}), no_guarantees (the country can't guarantee others while it has the
spirit) and ends_when (a game trigger that removes it).
state_modifiers: dynamic modifiers on states from the start (gone_under: countries that end it by owning
the state). releasables: countries that can be released (releasable.py). buildings: province buildings (forts, naval
bases) at the victory point called "at", set to a level. names: countries (or a "state") renamed (tags stay; the other
parts may use the old or the new name). struggles: a decision screen where armed groups of the ideologies
fight each other (struggle.py). reparations: a debt to other countries, paid off on a decision screen
(reparations.py). popularities: the party support a country starts with, {"country": "Aeria", "support":
{"neutrality": 60, "democratic": 40}} (adds up to 100, parties left out have none). no_flips: countries that can't use the game's own decisions to
change the government or hold down its parties (civil war, referendum, raids, bans, press censorship),
and that don't get the game's events that do so. armies: the divisions a country starts with (army.py). foreign_aid:
a country asks others with its ideology for divisions or guns (foreign_aid.py).
cosmetic_tags: names, colours and flags for set_cosmetic_tag; files: script written by hand (extra.py).
"""
import difflib
import glob
import os
import re

from . import army, extra, foreign_aid, releasable, reparations, struggle

KINDS = ("factions", "opinions", "spirits", "state_modifiers", "cores", "claims", "buildings", "names", "struggles", "reparations", "popularities", "no_flips",
         "armies", "foreign_aid", "releasables", "cosmetic_tags", "files")


class ScenarioError(ValueError):
    pass


def key(name):
    return "mapgen_" + (re.sub(r"[^a-z0-9]+", "_", name.lower()).strip("_") or "x")


def _num(v):
    if isinstance(v, bool):
        return "yes" if v else "no"
    return ("%.3f" % v).rstrip("0").rstrip(".") if isinstance(v, float) else str(v)


def _norm(t):
    t = t.strip().lower()
    return t[4:] if t.startswith("the ") else t


class Resolver:
    def __init__(self, names, tags):
        self.country = {}
        for c, tag in enumerate(tags):
            for n in (names["countries"][c], (names.get("long") or names["countries"])[c], tag):
                self.country.setdefault(_norm(n), tag)
        for n, tag in names.get("old_names", {}).items():
            self.country.setdefault(_norm(n), tag)
        self.state = {}
        self.point = {}         # victory point name -> (province, state)
        for k in range(1, len(names["states"])):
            if names["states"][k]:
                self.state.setdefault(_norm(names["states"][k]), k)
        for k, vps in enumerate(names.get("vps") or []):
            for v in vps or []:
                if len(v) > 2 and v[2]:
                    self.state.setdefault(_norm(v[2]), k)
                    self.point.setdefault(_norm(v[2]), (v[0], k))
        for n, k in names.get("old_states", {}).items():
            self.state.setdefault(_norm(n), k)

    def _find(self, table, what, name):
        n = _norm(str(name))
        if n in table:
            return table[n]
        near = difflib.get_close_matches(n, list(table), 3, 0.75)
        raise ScenarioError("scenario: no %s called %r%s" % (what, name, (" (did you mean %s?)" % ", ".join(near)) if near else ""))

    def countries(self, items):
        return [self._find(self.country, "country", x) for x in items]

    def states(self, items):
        return [self._find(self.state, "state", x) for x in items]


def rename(sc, names, tags, file_name):
    """Gives countries and states their new names, before the history is written. file_name: name -> file name."""
    todo = (sc or {}).get("names", [])
    if not todo:
        return 0
    check(sc)
    R = Resolver(names, tags)
    count = len(todo)
    for k, n in [(R.states([n["state"]])[0], n) for n in todo if "state" in n]:
        names.setdefault("old_states", {}).setdefault(names["states"][k], k)
        names["states"][k] = n["name"]
    todo = [n for n in todo if "state" not in n]
    at = [tags.index(R.countries([n["country"]])[0]) for n in todo]
    names["long"] = list(names.get("long") or names["countries"])
    names["files"] = list(names.get("files") or names["countries"])
    old = names.setdefault("old_names", {})
    for c, n in zip(at, todo):
        old[names["countries"][c]] = old[names["long"][c]] = tags[c]
        names["countries"][c] = n["name"]
        names["long"][c] = n.get("long") or n["name"]
        names["adjectives"][c] = n.get("adjective") or n["name"] + ("n" if n["name"][-1] in "aeiou" else "ian")
        names["files"][c] = file_name(n["name"])
    return count


def set_province_buildings(text, prov, levels):
    """A state's history text with the province's buildings set (its block made when there is none)."""
    m = re.search(r"\n(\s*)%d\s*=\s*\{\n([^{}]*)\}" % prov, text[text.index("history"):])
    if m:
        off = text.index("history")
        body = m.group(2)
        for b in levels:
            body = re.sub(r"[ \t]*%s\s*=[^\n]*\n" % re.escape(b), "", body)
        ind = m.group(1).split("\n")[-1]
        body = "".join("%s\t%s = %d\n" % (ind, b, v) for b, v in levels.items()) + body
        return text[:off + m.start(2)] + body + text[off + m.end(2):]
    block = "\t\t\t%d = {\n%s\t\t\t}\n" % (prov, "".join("\t\t\t\t%s = %d\n" % (b, v) for b, v in levels.items()))
    new, n = re.subn(r"(\n\s*buildings\s*=\s*\{\n)", lambda m: m.group(1) + block, text, count=1)
    if not n:
        new = re.sub(r"(history\s*=\s*\{\n)", lambda m: m.group(1) + "\t\tbuildings = {\n" + block + "\t\t}\n", text, count=1)
    return new


def check(sc):
    if not isinstance(sc, dict):
        raise ScenarioError("scenario: a dict")
    for k in sc:
        if k not in KINDS:
            raise ScenarioError("scenario: unknown part %r (%s)" % (k, ", ".join(KINDS)))


GUARANTEE = "DIPLOMACY_GUARANTEE_ENABLE_TRIGGER = {\n"


def forbid_guarantees(out, game, spirits, write_text):
    """The game has no rule or modifier that forbids guarantees, only this trigger: the mod gets the game's
    file with a check for the spirits in front."""
    rel = os.path.join("common", "scripted_triggers", "diplomacy_scripted_triggers.txt")
    with open(os.path.join(game, rel), encoding="utf-8-sig") as f:
        text = f.read()
    if text.count(GUARANTEE) != 1:
        raise ScenarioError("scenario: no_guarantees: the game's guarantee trigger was not found in %s" % rel)
    add = "".join("\tif = {\n\t\tlimit = { has_idea = %s }\n\t\tcustom_trigger_tooltip = {\n"
                  "\t\t\ttooltip = %s_no_guarantees_tt\n\t\t\talways = no\n\t\t}\n\t}\n" % (k, k) for k in spirits)
    write_text(os.path.join(out, rel), text.replace(GUARANTEE, GUARANTEE + add))


# "Communism/Fascism on the Rise", "... Debates Democracy" (referendums), and the three uprisings from 70% support on.
FLIP_EVENTS = (1, 7, 14, 21, 22, 23)


def forbid_flips(out, game, tags, write_text):
    """The mod gets the game's decision categories with the three "on the rise" ones not allowed for these countries."""
    rel = os.path.join("common", "decisions", "categories", "00_decision_categories.txt")
    with open(os.path.join(game, rel), encoding="utf-8-sig") as f:
        text = f.read()
    for i in ("fascism", "democratic", "communism"):
        text, n = re.subn(r"(\n%s_on_the_rise = \{[^{}]*?\n\tallowed = \{\n)" % i,
                          lambda m: m.group(1) + "".join("\t\tNOT = { original_tag = %s }\n" % t for t in tags), text, count=1)
        if not n:
            raise ScenarioError("scenario: no_flips: %s_on_the_rise was not found in %s" % (i, rel))
    write_text(os.path.join(out, rel), text)
    # The raids, bans and censorship are single decisions of "political_actions": hidden one by one.
    rel = os.path.join("common", "decisions", "political_decisions.txt")
    with open(os.path.join(game, rel), encoding="utf-8-sig") as f:
        text = f.read()
    hide = "".join("\t\t\tNOT = { original_tag = %s }\n" % t for t in tags)
    parts = re.split(r"(?m)^(?=(?:\t| {4})\w+ = \{)", text)
    n = 0
    for k, part in enumerate(parts):
        if re.match(r"\s+(anti_\w+_raids|ban_\w+_party|institute_press_censorship_\w+) = \{", part):
            parts[k], m = re.subn(r"(\n\s+visible = \{[^\n]*\n)", lambda m: m.group(1) + hide, part, count=1)
            if not m:
                raise ScenarioError("scenario: no_flips: a decision without visible: %s" % part.split()[0])
            n += 1
    if n < 12:
        raise ScenarioError("scenario: no_flips: only %d of the raids, bans and censorship decisions found in %s" % (n, rel))
    write_text(os.path.join(out, rel), "".join(parts))
    rel = os.path.join("events", "PoliticalEvents.txt")
    with open(os.path.join(game, rel), encoding="utf-8-sig") as f:
        text = f.read()
    hide = "".join("\t\tNOT = { original_tag = %s }\n" % t for t in tags)
    for i in FLIP_EVENTS:
        text, n = re.subn(r"(\n\tid = political\.%d\n(?:(?!\n\}).)*?\n\ttrigger = \{[^\n]*\n)" % i, lambda m: m.group(1) + hide, text, count=1, flags=re.S)
        if not n:
            raise ScenarioError("scenario: no_flips: event political.%d was not found in %s" % (i, rel))
    write_text(os.path.join(out, rel), text)


def write(out, sc, names, tags, write_text, write_bytes, game, world):
    """Writes the scenario's files and changes the written history. Returns a short summary."""
    if not sc:
        return ""
    check(sc)
    R = Resolver(names, tags)
    loc = []
    country_add = {}        # tag -> [lines for its history]
    state_hist = {}         # state -> [lines for its history block]
    startup = []            # effects at the game's start
    core_drop = {}          # state -> {tags}
    templates, opinions, ideas, dyn = [], [], [], []
    no_guarantees = []      # spirits that forbid guarantees
    count = dict.fromkeys(KINDS, 0)

    if sc.get("releasables"):   # first: the other parts may name these countries
        new = releasable.add_tags(sc["releasables"], tags, world["taken_tags"], R, _norm)
        more_loc, state_hist = releasable.write(out, sc["releasables"], new, R, names, game, world["year"], world["file_name"],
                                                write_text, write_bytes, ScenarioError)
        loc += more_loc
        count["releasables"] = len(new)

    for f in sc.get("factions", []):
        members = R.countries(f["members"])
        k = key(f["name"])
        loc.append((k, f["name"]))
        templates.append("faction_template_%s = {\n\tname = %s\n\tmanifest = faction_manifest_strength_in_unity\n"
                         "\ticon = %s\n\tvisible = { always = no }\n\tgoals = {\n\t\tfaction_goal_a_military_base\n"
                         "\t\tfaction_goal_the_atomic_race\n\t}\n\tdefault_rules = {\n\t\tjoining_rule_has_no_offensive_war\n"
                         "\t\tdismissal_rule_offensive_war\n\t\tchange_leader_rule_manpower\n\t}\n}\n"
                         % (k, k, f.get("icon", "GFX_faction_logo_generic")))
        lines = ["create_faction_from_template = faction_template_%s" % k]
        lines += ["add_to_faction = %s" % t for t in members[1:] if t != members[0]]
        country_add.setdefault(members[0], []).extend(lines)
        count["factions"] += 1

    for o in sc.get("opinions", []):
        k = key(o["name"])
        loc.append((k, o["name"]))
        opinions.append("\t%s = {\n\t\tvalue = %s\n\t}\n" % (k, _num(o["value"])))
        src, dst = R.countries(o["from"]), R.countries(o["to"])
        pairs = [(a, b) for a in src for b in dst if a != b]
        if o.get("mutual"):
            pairs += [(b, a) for a, b in pairs]
        for a, b in pairs:
            country_add.setdefault(a, []).append("add_opinion_modifier = { target = %s modifier = %s }" % (b, k))
        count["opinions"] += 1

    for sp in sc.get("spirits", []):
        k = key(sp["name"])
        loc.append((k, sp["name"]))
        if sp.get("desc"):
            loc.append((k + "_desc", sp["desc"]))
        mods = "".join("\t\t\t\t%s = %s\n" % (m, _num(v)) for m, v in sp.get("modifiers", {}).items())
        more = ""
        if sp.get("rules"):
            more += "\t\t\trule = {\n%s\t\t\t}\n" % "".join("\t\t\t\t%s = %s\n" % (r, _num(v)) for r, v in sp["rules"].items())
        if sp.get("ends_when"):
            more += "\t\t\tcancel = { %s }\n" % sp["ends_when"]
        if sp.get("no_guarantees"):
            no_guarantees.append(k)
            loc.append((k + "_no_guarantees_tt", "Not possible because of the %s" % sp["name"]))
        ideas.append("\t\t%s = {\n\t\t\tpicture = %s\n\t\t\tallowed = { always = no }\n\t\t\tremoval_cost = -1\n"
                     "\t\t\tmodifier = {\n%s\t\t\t}\n%s\t\t}\n" % (k, sp.get("picture", "generic_disjointed_gov"), mods, more))
        for t in R.countries(sp["countries"]):
            country_add.setdefault(t, []).append("add_ideas = %s" % k)
        count["spirits"] += 1

    for sm in sc.get("state_modifiers", []):
        k = key(sm["name"])
        loc.append((k, sm["name"]))
        if sm.get("desc"):
            loc.append((k + "_desc", sm["desc"]))
        mods = "".join("\t%s = %s\n" % (m, _num(v)) for m, v in sm.get("modifiers", {}).items())
        gone = R.countries(sm.get("gone_under", []))
        if gone:
            mods += "\tremove_trigger = {\n\t\tOWNER = {\n\t\t\tOR = {\n%s\t\t\t}\n\t\t}\n\t}\n" % "".join(
                "\t\t\t\toriginal_tag = %s\n" % t for t in gone)
        dyn.append("%s = {\n\ticon = %s\n%s}\n" % (k, sm.get("icon", "GFX_modifiers_generic_military_plans"), mods))
        for st in R.states(sm["states"]):
            state_hist.setdefault(st, []).append("add_dynamic_modifier = { modifier = %s }" % k)
        count["state_modifiers"] += 1

    for c in sc.get("cores", []):
        sts = R.states(c["states"])
        for st in sts:
            gone = R.countries(c.get("remove", []))
            core_drop.setdefault(st, set()).update(gone)
            # The game gives the owner a core on a state nobody has one on (as vanilla's Raj): remove it at
            # the start as well.
            startup.extend("%d = { remove_core_of = %s }" % (st, t) for t in gone)
            state_hist.setdefault(st, []).extend("add_core_of = %s" % t for t in R.countries(c.get("add", [])))
        count["cores"] += 1

    for c in sc.get("claims", []):
        for st in R.states(c["states"]):
            state_hist.setdefault(st, []).extend("add_claim_by = %s" % t for t in R.countries(c["countries"]))
        count["claims"] += 1

    built = {}              # state -> [(province, {building: level})]
    for b in sc.get("buildings", []):
        p, st = R._find(R.point, "victory point", b["at"])
        built.setdefault(st, []).append((p, {k: int(v) for k, v in b["buildings"].items()}))
        count["buildings"] += 1

    if sc.get("struggles"):
        more_loc, start = struggle.write(out, sc["struggles"], lambda c: R.countries([c])[0], key,
                                         [sp["name"] for sp in sc.get("spirits", [])], write_text, ScenarioError, game,
                                         {R.countries([a["country"]])[0]: [t["name"] for t in a["templates"]] for a in sc.get("armies", [])})
        loc += more_loc
        startup += start
        count["struggles"] = len(sc["struggles"])
    if sc.get("reparations"):
        more_loc, start = reparations.write(out, sc["reparations"], lambda c: R.countries([c])[0], key, dict(zip(tags, names["countries"])),
                                            write_text, ScenarioError)
        loc += more_loc
        startup += start
        count["reparations"] = len(sc["reparations"])

    if sc.get("armies"):
        army.write(out, sc["armies"], R, tags, world, write_text, struggle._script, ScenarioError)
        count["armies"] = len(sc["armies"])
    if sc.get("foreign_aid"):
        loc += foreign_aid.write(out, sc["foreign_aid"], lambda c: R.countries([c])[0], key, write_text, ScenarioError)
        count["foreign_aid"] = len(sc["foreign_aid"])

    if sc.get("cosmetic_tags"):     # after the struggles, which write the same file
        loc += extra.write_cosmetics(out, sc["cosmetic_tags"], game, list(struggle.IDEOLOGY), write_text, write_bytes)
        count["cosmetic_tags"] = len(sc["cosmetic_tags"])

    popular = {}            # tag -> {ideology: percent}
    for pp in sc.get("popularities", []):
        if sum(pp["support"].values()) != 100:
            raise ScenarioError("scenario: popularities of %r add up to %s, not 100" % (pp["country"], sum(pp["support"].values())))
        popular[R.countries([pp["country"]])[0]] = pp["support"]
        count["popularities"] += 1

    if sc.get("no_flips"):
        forbid_flips(out, game, R.countries(sc["no_flips"]), write_text)
        count["no_flips"] = len(sc["no_flips"])

    # Files of their own.
    if templates:
        write_text(os.path.join(out, "common", "factions", "templates", "mapgen_scenario.txt"), "".join(templates))
    if opinions:
        write_text(os.path.join(out, "common", "opinion_modifiers", "mapgen_scenario.txt"),
                   "opinion_modifiers = {\n%s}\n" % "".join(opinions))
    if ideas:
        write_text(os.path.join(out, "common", "ideas", "mapgen_scenario.txt"),
                   "ideas = {\n\tcountry = {\n%s\t}\n}\n" % "".join(ideas))
    if no_guarantees:
        forbid_guarantees(out, game, no_guarantees, write_text)
    if dyn:
        write_text(os.path.join(out, "common", "dynamic_modifiers", "mapgen_scenario.txt"), "".join(dyn))
    if startup:
        write_text(os.path.join(out, "common", "on_actions", "mapgen_scenario_on_actions.txt"),
                   "on_actions = {\n\ton_startup = {\n\t\teffect = {\n%s\t\t}\n\t}\n}\n"
                   % "".join("\t\t\t%s\n" % l for l in startup))
    if loc:
        write_text(os.path.join(out, "localisation", "english", "mapgen_scenario_l_english.yml"),
                   "l_english:\n" + "".join(' %s:0 "%s"\n' % (k, v.replace('"', "'")) for k, v in loc), bom=True)

    # The written history, changed in place.
    for tag, support in popular.items():
        path = glob.glob(os.path.join(out, "history", "countries", "%s - *.txt" % tag))[0]
        with open(path, encoding="utf-8-sig") as f:
            text = f.read()
        head, block, rest = re.match(r"(.*?set_popularities = \{\n)([^}]*)(\}.*)", text, re.S).groups()
        known = re.findall(r"(\w+) =", block)
        for i in support:
            if i not in known:
                raise ScenarioError("scenario: popularities: no ideology %r (%s)" % (i, ", ".join(known)))
        write_text(path, head + "".join("\t%s = %d\n" % (i, support.get(i, 0)) for i in known) + rest)
    for tag, lines in country_add.items():
        path = glob.glob(os.path.join(out, "history", "countries", "%s - *.txt" % tag))[0]
        with open(path, encoding="utf-8-sig") as f:
            text = f.read()
        write_text(path, text.rstrip("\n") + "\n\n# Scenario (setting \"scenario\")\n" + "".join(l + "\n" for l in lines))
    for st in set(state_hist) | set(core_drop) | set(built):
        path = glob.glob(os.path.join(out, "history", "states", "%d-*.txt" % st))[0]
        with open(path, encoding="utf-8-sig") as f:
            text = f.read()
        for t in core_drop.get(st, ()):
            text = re.sub(r"\n\s*add_core_of\s*=\s*%s\b[^\n]*" % t, "", text)
        add = "".join("\t\t%s\n" % l for l in state_hist.get(st, []))
        text = re.sub(r"(history\s*=\s*\{\n)", lambda m: m.group(1) + add, text, count=1)
        for p, levels in built.get(st, ()):
            text = set_province_buildings(text, p, levels)
        write_text(path, text)
    if sc.get("files"):             # last: they may not replace a file from above
        extra.write_files(out, sc["files"], R, write_text, ScenarioError)
        count["files"] = len(sc["files"])
    return ", ".join("%d %s" % (n, k.replace("_", " ")) for k, n in count.items() if n)
