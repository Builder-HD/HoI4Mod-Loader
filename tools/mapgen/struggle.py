"""The scenario part "struggles": a decision screen where armed groups of the ideologies fight each other.

  {"country": "Lentia", "name": "Street Wars in Lentia", "desc": "...", "spirit": "Street Wars",
   "weekly_growth": 2, "groups": [
     {"ideology": "fascism", "start": 75, "spirit": {"name": "Iron Eagle Militia", "picture": "generic_fascism_rising",
      "desc": "...", "from": 21, "modifiers": {"fascism_drift": 0.1, "war_support_factor": -0.05}}}, ...]}

Every group has a danger from 0 to 100: Subdued to 20, Restless, Violent from 50, Dangerous from 80. Groups
that are not subdued grow every week. The player chooses a group on the screen and acts on it with decisions
(ACTIONS), which cost political power and more (stability, war support, manpower, guns, consumer goods) and have
a cooldown. Arresting the leaders takes a group out for good: only while its party has less than ARREST_BELOW
support, and the country loses as much stability as the party has support. A favor for a group starts a mission
(FAVORS). Random events (EVENTS) come while the struggle goes on. When exactly one group is dangerous and all
others are subdued, "spirit" (a national spirit of the scenario) is removed. With "civil_war": {"support": 60, "size": 0.5, "join_support": 7.5, "join_size": 0.12} a dangerous group whose
party has more than "support" percent demands the government. If the country gives in, the party rules; if it
refuses, a civil war starts, and every other party with more than "join_support" percent rises at the same time with
a smaller part of the country, whatever its group's danger and even if its leaders are arrested. The rebels take their
supporters with them: the country keeps none of the risen parties' support. A group's "rebels" ({"name", "long", "adjective", "color"}) is what
its country is called then (a cosmetic tag with a flag drawn here).
All rebels fight with militia only: "militia" is their division template (army.py; named by "militia" in "rebels", or "<adjective> Militia") with
"per_state" divisions in each of their states and "per_border_state" more along the front. "volunteers" is a template
the country itself gets then, "per_border_state" divisions along the front. The country keeps its whole army.
The winner's own spirit then gives way to its "reward" ({"name", "picture", "desc", "effects",
"modifiers"}), a lasting national spirit; "effects" is the text about it on the card.
A group's own spirit is a dynamic modifier that is there from the danger
"from" on; its modifiers grow with the danger from a tenth (20) to their full value (100).

Files: decisions and their category, events, ideas, a scripted GUI with its window and pictures (drawn here), scripted
effects and localisation, on_actions, dynamic modifiers. An AI country plays it too: it backs the strongest
group and acts on the others."""
import os

from PIL import Image, ImageDraw

from . import army, dds, ideologies

SUBDUED, VIOLENT, DANGEROUS = 20, 50, 80
LEVELS = (("subdued", "Subdued", "7", (127, 192, 109)), ("restless", "Restless", "Y", (226, 203, 98)),
          ("violent", "Violent", "9", (238, 154, 77)), ("dangerous", "Dangerous", "R", (239, 90, 70)))
IDEOLOGY = {"democratic": ("Democratic", (79, 134, 198)), "communism": ("Communist", (200, 64, 47)),
            "fascism": ("Fascist", (150, 105, 63)), "anarchy": ("Anarchy", (120, 120, 120)),
            "neutrality": ("Non-Aligned", (185, 178, 154)), "theocracy": ("Theocratic", (160, 124, 197))}
ARREST_BELOW = 10           # percent of party support
# An outcome is a dict: danger of the groups "c" (the chosen one), "rest" (all but the chosen one), "all", "rival" (the
# strongest group but the chosen one), "a" and "b" (the two of an event), "f" (the favor's), "r" (the riot's);
# "sway" (party support, percent, by group), stab, ws, pp (percent, percent, points), men, guns, idea (of IDEAS).
# key, name, text, icon, political power, cooldown in days, AI weight, outcome
ACTIONS = (
    ("talks", "Open talks", "Sit down with them. The others will call it weakness.", "generic_political_discourse",
     25, 21, 5, {"c": -12, "rest": 1}),
    ("raids", "Police raids", "Doors are kicked in before dawn.", "generic_police_action",
     30, 35, 20, {"c": -16, "stab": -2, "men": -1000}),
    ("ban", "Ban their newspapers", "What nobody prints, fewer people believe.", "generic_confiscation",
     35, 60, 8, {"c": -6, "sway": {"c": -4}, "stab": -3}),
    ("arrest", "Arrest the leaders", "Without its leaders the group is finished for good. Its voters will not forget it.",
     "generic_arrest", 60, 90, 40, {"rival": 8}),
    ("look_away", "Look the other way", "The police find other things to do.", "generic_civil_support",
     35, 45, 20, {"c": 20, "rest": -5, "stab": -2, "ws": -2}),
    ("arm", "Arm their militia", "Crates without labels leave the arsenal at night.", "generic_military",
     20, 90, 5, {"c": 30, "rest": -3, "stab": -4, "men": -3000, "guns": -500}),
    ("relief", "Bread and coal", "Warm kitchens in their districts. Somebody has to pay for it.", "generic_welfare",
     30, 90, 5, {"c": -14, "sway": {"c": -1}, "stab": 3, "idea": "relief"}),
    ("curfew", "Declare a curfew", "After eight the streets belong to the state.", "generic_protection",
     40, 120, 5, {"all": -7, "stab": -3, "idea": "curfew"}),
    ("army", "Send in the army", "Soldiers clear the barricades. Some of them do not come back.", "generic_army_support",
     25, 120, 10, {"c": -28, "stab": -5, "ws": -4, "men": -6000}))
# key, name, text, picture, days, modifiers
IDEAS = (("relief", "Bread and Coal", "The state feeds whole districts.", "generic_economic_crisis", 90, {"consumer_goods_factor": 0.1}),
         ("curfew", "Curfew", "Night shifts are cancelled, and the shops close early.", "generic_disjointed_gov", 60,
          {"consumer_goods_factor": 0.1, "industrial_capacity_factory": -0.05}),
         ("strike", "Strike Wages", "Higher wages, longer breaks.", "generic_economic_crisis", 60, {"consumer_goods_factor": 0.08}))
# key, mission, days, icon, what has to be delivered (None: built): trigger, effect, name of the delivery
FAVORS = (
    ("infra", "Favor: roads for [?%s_site.GetName]", 180, "generic_construction", None),
    ("factory", "Favor: work for their people", 270, "generic_factory", None),
    ("men", "Favor: men for their guard", 60, "generic_pickelhaube", ("has_manpower > 7999", "add_manpower = -8000", "Send them 8000 men")),
    ("trucks", "Favor: trucks", 180, "generic_trucks", ("has_equipment = { motorized_equipment > 99 }",
     "add_equipment_to_stockpile = { type = motorized_equipment amount = -100 }", "Hand over 100 trucks")),
    ("guns", "Favor: rifles", 120, "generic_military", ("has_equipment = { infantry_equipment > 999 }",
     "add_equipment_to_stockpile = { type = infantry_equipment amount = -1000 }", "Hand over 1000 rifles")),
    ("support", "Favor: field equipment", 150, "generic_industry", ("has_equipment = { support_equipment > 99 }",
     "add_equipment_to_stockpile = { type = support_equipment amount = -100 }", "Hand over 100 support equipment")))
FAVOR_COST, FAVOR_COOLDOWN = 10, 60
FAVOR_FAILED = {"f": 15, "stab": -8, "men": -4000}
RIOT_DAYS, RIOT_DIVISIONS = 35, 3
RIOT_CALMED, RIOT_LOST = {"r": -15, "stab": 3}, {"r": 20, "stab": -6, "men": -2000}
EVENT_CHANCE, EVENT_PAUSE = 45, 28      # percent a week, days without another one
# key, title, text, picture, options (name, AI weight, outcome). @a, @b: names of the event's groups.
EVENTS = (
    ("clash", "Clash on the Market Square", "@a and @b met on the market square with clubs and pistols. Nobody agrees on who came first. The stalls are still burning.",
     "generic_riot", (("Send the police between them.", 10, {"a": -8, "b": -8, "stab": -2, "men": -500}),
                      ("Let them bleed each other.", 6, {"a": 8, "b": -14, "stab": -3}),
                      ("Bring both to one table.", 6, {"a": -5, "b": -5, "pp": -25}))),
    ("strike", "The Factories Stand Still", "Pickets of @a block the gates. They want higher wages, and @b offers to clear the gates for us.",
     "generic_strike", (("Pay the wages.", 10, {"a": -10, "idea": "strike"}),
                        ("Clear the gates with soldiers.", 6, {"a": 6, "men": -1500, "stab": -3, "ws": 2}),
                        ("Take @b's offer.", 5, {"a": -10, "b": 12, "stab": -1}))),
    ("editor", "An Editor Is Shot", "The editor of the biggest paper lies dead on his own steps. He had written against @a for months. @a says it was @b.",
     "journalists_speech", (("Give him a state funeral.", 8, {"a": -8, "b": -4, "stab": 2, "pp": -30}),
                            ("@a did it.", 10, {"a": -4, "b": 6, "sway": {"a": -3}, "stab": -2}),
                            ("@b did it.", 6, {"a": 6, "b": -12, "sway": {"b": -3}, "stab": -2}))),
    ("cellar", "Rifles in the Cellar", "Behind a wall in a wine cellar the police found crates of rifles. They belong to @a.",
     "generic_rifles", (("Take them for the army.", 10, {"a": 7, "guns": 800}),
                        ("Put them back and watch who comes.", 8, {"a": -14, "pp": -20}),
                        ("Tell @b where they are.", 3, {"a": -8, "b": 14, "stab": -2}))),
    ("order", "An Offer of Order", "The men of @a offer to patrol the streets for us, in uniform and for free. @b calls it a coup.",
     "generic_rally", (("Give them armbands.", 5, {"a": 16, "b": -12, "stab": 4}),
                       ("Only the police patrol here.", 10, {"a": -4, "stab": -1, "men": -1000}),
                       ("Let @b patrol too.", 4, {"a": 7, "b": 9, "stab": 3, "ws": 2}))),
    ("students", "Students on the March", "Ten thousand students march behind the flags of @a. They have not broken a window yet.",
     "worker_protests", (("Let them march.", 10, {"a": 6, "sway": {"a": 3}, "stab": 2}),
                         ("Disperse them.", 8, {"a": -8, "sway": {"a": -2}, "stab": -4}),
                         ("Send their professors to talk to them.", 6, {"a": -6, "pp": -20}))),
    ("bomb", "A Bomb in the Post Office", "The bomb went off before opening time. The letter that claims it is signed by @a, but the paper comes from a printer of @b.",
     "generic_ruins", (("Search every house of @a.", 8, {"a": -15, "stab": -4, "men": -500}),
                       ("Search the printer of @b.", 8, {"b": -15, "stab": -4, "men": -500}),
                       ("Say it was the gas.", 5, {"a": 8, "b": 4, "stab": 1}))),
    ("riot", "Riot in [?%s_riot.GetName]", "@a has taken the town hall of [?%s_riot.GetName] and thrown the mayor into the fountain. The garrison is too small to do anything.",
     "generic_riot", (("Send the army.", 6, {"riot": 1}),
                      ("Let it burn out.", 10, {"a": 12, "stab": -4}),
                      ("Give them what they want.", 5, {"a": 6, "sway": {"a": 3}, "pp": -30}))))
CARD_W, CARD_H, PITCH, METER_W, METER_H = 78, 156, 82, 68, 9


def _script(lines):
    """Lines of game script, indented by their braces."""
    out, depth = [], 0
    for l in lines:
        d = depth - (1 if l.startswith("}") else 0)
        out.append("\t" * d + l)
        depth += l.count("{") - l.count("}")
    if depth:
        raise ValueError("struggle: unbalanced braces")
    return "\n".join(out) + "\n"


def _level(d):
    return 0 if d <= SUBDUED else 1 if d < VIOLENT else 2 if d < DANGEROUS else 3


def _num(v):
    return ("%.4f" % v).rstrip("0").rstrip(".")


def draw_card(color):
    im = Image.new("RGBA", (CARD_W, CARD_H), (46, 54, 54, 255))
    dr = ImageDraw.Draw(im)
    dr.rectangle((0, 0, CARD_W - 1, CARD_H - 1), outline=(11, 14, 14, 255))
    dr.rectangle((0, 0, CARD_W - 1, 3), fill=color + (255,))
    return im


def draw_chosen():
    im = Image.new("RGBA", (CARD_W, CARD_H), (0, 0, 0, 0))
    ImageDraw.Draw(im).rectangle((0, 0, CARD_W - 1, CARD_H - 1), outline=(224, 180, 76, 255), width=2)
    return im


def draw_meter(color, marks=()):
    """101 frames, one for every percent. color: percent -> (r, g, b)."""
    im = Image.new("RGBA", (METER_W * 101, METER_H), (11, 14, 14, 255))
    dr = ImageDraw.Draw(im)
    for k in range(101):
        x = k * METER_W
        dr.rectangle((x, 0, x + METER_W - 1, METER_H - 1), outline=(85, 96, 93, 255))
        w = round((METER_W - 2) * k / 100.0)
        if w:
            dr.rectangle((x + 1, 1, x + w, METER_H - 2), fill=color(k) + (255,))
        for t in marks:
            m = x + 1 + round((METER_W - 2) * t / 100.0)
            dr.line((m, 0, m, METER_H - 1), fill=(217, 216, 205, 255))
    return im


def _pictures(out, groups):
    """The cards, the frame of the chosen card, the bars over an arrested group and the danger meter."""
    d = os.path.join(out, "gfx", "interface", "mapgen_struggle")
    os.makedirs(d, exist_ok=True)
    for g in groups:
        dds.write(os.path.join(d, "card_%s.dds" % g["ideology"]), draw_card(IDEOLOGY[g["ideology"]][1]), "BGRA")
    dds.write(os.path.join(d, "chosen.dds"), draw_chosen(), "BGRA")
    im = Image.new("RGBA", (CARD_W, CARD_H), (0, 0, 0, 0))
    dr = ImageDraw.Draw(im)
    dr.rectangle((1, 26, CARD_W - 2, 96), fill=(11, 14, 14, 130))
    for x in range(8, CARD_W - 4, 12):
        dr.rectangle((x, 26, x + 3, 96), fill=(120, 126, 124, 255), outline=(11, 14, 14, 255))
    dds.write(os.path.join(d, "locked.dds"), im, "BGRA")
    dds.write(os.path.join(d, "meter.dds"), draw_meter(lambda k: LEVELS[_level(k)][3], (SUBDUED, DANGEROUS)), "BGRA")


def text_box(p, nm, x, y, wd, font, fmt="center"):
    return ["instantTextBoxType = {", 'name = "%s"' % nm, "position = { x = %d y = %d }" % (x, y), 'font = "%s"' % font,
            'text = "%s_%s"' % (p, nm), "maxWidth = %d" % wd, "maxHeight = 20", "format = %s" % fmt,
            "alwaystransparent = yes", "}"]


def icon(nm, sprite, x, y):
    return ["iconType = {", 'name = "%s"' % nm, 'spriteType = "%s"' % sprite, "position = { x = %d y = %d }" % (x, y),
            "alwaystransparent = yes", "}"]


def _outcome(p, o, groups):
    """An outcome as (lines the game explains itself, hidden lines, tooltip about the danger)."""
    who = {"c": "[%s_chosen_name]" % p, "rest": "Every other group", "all": "Every group", "rival": "Its strongest rival",
           "a": "[%s_a_name]" % p, "b": "[%s_b_name]" % p, "f": "[%s_f_name]" % p, "r": "[%s_r_name]" % p}
    show, hide, tip = [], [], []
    for w in who:
        if o.get(w):
            tip.append("%s: §Y%+d§! danger" % (who[w], o[w]))
            hide += ["set_temp_variable = { by = %d }" % o[w], "%s_hit_%s = yes" % (p, w)]
    for w, v in o.get("sway", {}).items():
        tip.append("%s: §Y%+d%%§! party support" % (who[w], v))
        for k, g in enumerate(groups, 1):
            hide += ["if = {", "limit = { check_variable = { %s_%s = %d } }" % (p, w, k),
                     "add_popularity = { ideology = %s popularity = %s }" % (g["ideology"], _num(v / 100.0)), "}"]
    for f, e, d in (("stab", "add_stability", 100.0), ("ws", "add_war_support", 100.0), ("pp", "add_political_power", 1), ("men", "add_manpower", 1)):
        if o.get(f):
            show.append("%s = %s" % (e, _num(o[f] / d)))
    if o.get("guns"):
        show.append("add_equipment_to_stockpile = { type = infantry_equipment amount = %d }" % o["guns"])
    if o.get("idea"):
        show.append("add_timed_idea = { idea = %s_%s_idea days = %d }" % (p, o["idea"], [x[4] for x in IDEAS if x[0] == o["idea"]][0]))
    return show, hide, "\\n".join(tip)


def _rebel_flag(out, tag, kind, color):
    """A flag in the three sizes of the game: the rebels' colour and a light figure, another one for every group."""
    dark = sum(color) < 330
    fig = (236, 232, 218) if dark else (40, 40, 44)

    def paint(x, y, w, h):
        u, v = (x + 0.5) / w, (y + 0.5) / h
        r = ((u - 0.5) * w / h) ** 2 + (v - 0.5) ** 2
        on = (0.36 < v < 0.64, abs(u - 0.5) < 0.09 or abs(v - 0.5) < 0.14, r < 0.09, v > u, r < 0.09 and not r < 0.045,
              abs(u - 0.34) < 0.08 or abs(v - 0.5) < 0.12)[kind % 6]
        return (fig if on else tuple(color)) + (255,)
    for size, w, h in (("", 82, 52), ("medium", 41, 26), ("small", 10, 7)):
        im = Image.new("RGBA", (w, h))
        im.putdata([paint(x, y, w, h) for y in range(h) for x in range(w)])
        d = os.path.join(out, "gfx", "flags", size)
        os.makedirs(d, exist_ok=True)
        im.save(os.path.join(d, tag + ".tga"))


def write(out, items, resolve, key, spirits, write_text, error, game, armies=None):
    """items: the setting. resolve: country name -> tag. spirits: names of the scenario's national spirits.
    error: the exception to raise. armies: tag -> names of the templates of its own, which rebels lose. Returns (localisation, start-up effects)."""
    loc, startup = [], []
    deco, cats, guis, windows, sprites, effects, texts, weekly, dyn = [], [], [], [], [], [], [], [], []
    events, ideas = ["add_namespace = mapgen_struggle"], []
    cosmetic = []           # (tag, colour)
    for number, it in enumerate(items):
        tag, p, groups = resolve(it["country"]), key("struggle " + it["name"]), it["groups"]
        n = len(groups)
        if not 2 <= n <= 6:
            raise error("scenario: struggle %r: 2 to 6 groups" % it["name"])
        if it.get("spirit") and it["spirit"] not in spirits:
            raise error("scenario: struggle %r: no spirit called %r" % (it["name"], it["spirit"]))
        for g in groups:
            i = g["ideology"]
            if i not in IDEOLOGY:
                raise error("scenario: struggle: no ideology %r (%s)" % (i, ", ".join(IDEOLOGY)))
            if i in ideologies.EXTRA and not os.path.isfile(os.path.join(out, "interface", "mapgen_ideologies.gfx")):
                raise error("scenario: struggle: no country of the map has the ideology %r" % i)
        grow = int(it.get("weekly_growth", 2))
        idx = range(1, n + 1)
        name = [None] + [g.get("label") or IDEOLOGY[g["ideology"]][0] for g in groups]
        loc += [(p, it["name"]), (p + "_desc", it.get("desc", ""))]
        _pictures(out, groups)

        # The state of the screen from the dangers: pictures, counts, the groups' spirits, the end.
        e = ["%s_update = {" % p, "set_variable = { %s_dangerous = 0 }" % p, "set_variable = { %s_subdued = 0 }" % p,
             "set_temp_variable = { best = -1 }"]
        for k, g in zip(idx, groups):
            v = "%s_d%d" % (p, k)
            e += ["if = {", "limit = { check_variable = { %s_locked%d = 1 } }" % (p, k), "set_variable = { %s = 0 }" % v, "}",
                  "clamp_variable = { var = %s min = 0 max = 100 }" % v, "round_variable = %s" % v,
                  "set_variable = { %s_frame%d = %s }" % (p, k, v), "add_to_variable = { %s_frame%d = 1 }" % (p, k),
                  "if = {", "limit = { check_variable = { %s > %d } }" % (v, DANGEROUS - 1),
                  "add_to_variable = { %s_dangerous = 1 }" % p, "}",
                  "if = {", "limit = { check_variable = { %s < %d } }" % (v, SUBDUED + 1),
                  "add_to_variable = { %s_subdued = 1 }" % p, "}",
                  "if = {", "limit = { check_variable = { %s > best } }" % v,
                  "set_temp_variable = { best = %s }" % v, "set_variable = { %s_top = %d }" % (p, k), "}"]
            sp = g.get("spirit")
            if not sp:
                continue
            m = "%s_%s" % (p, g["ideology"])
            loc += [(m, sp["name"]), (m + "_desc", sp.get("desc", ""))]
            d = ["%s = {" % m, "enable = { always = yes }", "icon = GFX_idea_%s" % sp.get("picture", "generic_disjointed_gov")]
            for mod, full in sp["modifiers"].items():
                w = "%s_%s" % (m, mod)
                d.append("%s = %s" % (mod, w))
                e += ["set_variable = { %s = %s }" % (w, v), "subtract_from_variable = { %s = %d }" % (w, SUBDUED),
                      "clamp_variable = { var = %s min = 0 }" % w,
                      "multiply_variable = { %s = %s }" % (w, _num(full)), "multiply_variable = { %s = 0.9 }" % w,
                      "divide_variable = { %s = %d }" % (w, 100 - SUBDUED), "add_to_variable = { %s = %s }" % (w, _num(full / 10.0))]
            dyn += d + ["}"]
            has = "has_dynamic_modifier = { modifier = %s }" % m
            frm = int(sp.get("from", SUBDUED + 1))
            e += ["if = {", "limit = {", "check_variable = { %s > %d }" % (v, frm - 1), "NOT = { %s }" % has,
                  "NOT = { has_country_flag = %s_over }" % p, "}",
                  "add_dynamic_modifier = { modifier = %s }" % m, "}",
                  "if = {", "limit = {", "check_variable = { %s < %d }" % (v, frm), has, "}",
                  "remove_dynamic_modifier = { modifier = %s }" % m, "}"]
        e += ["if = {", "limit = {", "NOT = { has_country_flag = %s_over }" % p, "check_variable = { %s_dangerous = 1 }" % p,
              "check_variable = { %s_subdued = %d }" % (p, n - 1), "}", "set_country_flag = %s_over" % p,
              "set_country_flag = { flag = %s_over_recent days = 30 value = 1 }" % p]
        if it.get("spirit"):
            e.append("remove_ideas = %s" % key(it["spirit"]))
        for k, g in zip(idx, groups):
            rw = g.get("reward")
            if not rw:
                continue
            m, i = "%s_%s" % (p, g["ideology"]), "%s_%s_reward" % (p, g["ideology"])
            loc += [(i, rw["name"]), (i + "_desc", rw.get("desc", ""))]
            ideas += ["%s = {" % i, "picture = %s" % rw.get("picture", "generic_disjointed_gov"), "allowed = { always = no }", "removal_cost = -1",
                      "modifier = {"] + ["%s = %s" % (x, _num(y)) for x, y in rw["modifiers"].items()] + ["}", "}"]
            e += ["if = {", "limit = { check_variable = { %s_d%d > %d } }" % (p, k, DANGEROUS - 1), "add_ideas = %s" % i]
            if g.get("spirit"):
                e += ["if = {", "limit = { has_dynamic_modifier = { modifier = %s } }" % m, "remove_dynamic_modifier = { modifier = %s }" % m, "}"]
            e.append("}")
        e += ["%s_end_favor = yes" % p, "if = {", "limit = { has_active_mission = %s_calm }" % p, "remove_mission = %s_calm" % p, "}"]
        e += ["}", "force_update_dynamic_modifier = yes", "}"]
        effects += e

        # Start, weekly growth, the AI's choice of group.
        startup += ["%s = {" % tag] + ["set_variable = { %s_d%d = %d }" % (p, k, int(g["start"])) for k, g in zip(idx, groups)]
        startup += ["set_variable = { %s_locked%d = 0 }" % (p, k) for k in idx]
        startup += ["set_variable = { %s_%s = 0 }" % (p, w) for w in ("a", "b", "f", "r", "x", "rival", "site", "riot", "goal", "hurt_f", "hurt_i")]
        first = max(idx, key=lambda k: groups[k - 1]["start"])
        startup += ["set_variable = { %s_c = %d }" % (p, first), "%s_update = yes" % p, "}"]
        w = ["on_weekly_%s = {" % tag, "effect = {", "if = {", "limit = {", "tag = %s" % tag, "NOT = { has_country_flag = %s_over }" % p, "}"]
        for k in idx:
            w += ["if = {", "limit = { check_variable = { %s_d%d > %d } }" % (p, k, SUBDUED),
                  "add_to_variable = { %s_d%d = %d }" % (p, k, grow), "}"]
        w += ["%s_update = yes" % p, "if = {", "limit = { is_ai = yes }", "set_variable = { %s_c = %s_top }" % (p, p),
              "set_temp_variable = { best = %d }" % SUBDUED]
        for k in idx:
            w += ["if = {", "limit = {", "NOT = { check_variable = { %s_top = %d } }" % (p, k),
                  "check_variable = { %s_d%d > best }" % (p, k), "}", "set_temp_variable = { best = %s_d%d }" % (p, k),
                  "set_variable = { %s_c = %d }" % (p, k), "}"]
        w += ["}", "if = {", "limit = {", "NOT = { has_country_flag = %s_over }" % p, "NOT = { has_country_flag = %s_calm_days }" % p, "}",
              "random = {", "chance = %d" % EVENT_CHANCE, "%s_event = yes" % p, "}"]
        w += ["}", "}"]
        war = it.get("civil_war")
        if war:
            war = {"support": 60, "size": 0.5, "join_support": 7.5, "join_size": 0.12, **war}
            w += ["if = {", "limit = {", "tag = %s" % tag, "has_civil_war = no", "NOT = { has_country_flag = %s_war }" % p, "NOT = { has_country_flag = %s_asked }" % p, "}"]
            for k, g in zip(idx, groups):
                w += ["if = {", "limit = {", "check_variable = { %s_d%d > %d }" % (p, k, DANGEROUS - 1),
                      "check_variable = { party_popularity@%s > %s }" % (g["ideology"], _num(war["support"] / 100.0)),
                      "NOT = { has_government = %s }" % g["ideology"], "}", "set_variable = { %s_x = %d }" % (p, k),
                      "set_country_flag = { flag = %s_asked days = 30 value = 1 }" % p,
                      "country_event = { id = mapgen_struggle.%d }" % ((number + 1) * 100 + 80), "}"]
            w.append("}")
        weekly += w + ["}", "}"]

        # Decisions.
        running = "NOT = { has_country_flag = %s_over }" % p
        cats += ["%s = {" % p, "icon = generic_crisis", "priority = 200", "scripted_gui = %s_ui" % p,
                 "allowed = { original_tag = %s }" % tag, "visible = {", "tag = %s" % tag, "OR = {", running,
                 "has_country_flag = %s_over_recent" % p, "}", "}", "visible_when_empty = yes", "}"]
        deco.append("%s = {" % p)
        free = ["custom_trigger_tooltip = {", "tooltip = %s_free_tt" % p, "OR = {"]
        few = ["custom_trigger_tooltip = {", "tooltip = %s_few_tt" % p, "OR = {"]
        for k, g in zip(idx, groups):
            is_k = "check_variable = { %s_c = %d }" % (p, k)
            free += ["AND = {", is_k, "check_variable = { %s_locked%d = 0 }" % (p, k), "}"]
            few += ["AND = {", is_k, "check_variable = { party_popularity@%s < %s }" % (g["ideology"], _num(ARREST_BELOW / 100.0)), "}"]
        free, few = free + ["}", "}"], few + ["}", "}"]
        loc += [(p + "_free_tt", "The leaders of [%s_chosen_name] are not arrested" % p),
                (p + "_few_tt", "[%s_chosen_name] has less than %d%% party support (now §Y[%s_chosen_support]§!)" % (p, ARREST_BELOW, p))]

        def cooldown(q, days):
            loc.append((q + "_cool_tt", "Not used in the last %d days" % days))
            return (["custom_trigger_tooltip = {", "tooltip = %s_cool_tt" % q, "NOT = { has_country_flag = %s_cool }" % q, "}"],
                    ["set_country_flag = { flag = %s_cool days = %d value = 1 }" % (q, days)])
        for a, title, desc, pic, cost, days, ai, o in ACTIONS:
            q = "%s_%s" % (p, a)
            show, hide, tip = _outcome(p, o, groups)
            can, start = cooldown(q, days)
            if "all" not in o:
                can += free
            if o.get("stab", 0) < 0:
                can.append("has_stability > %s" % _num(-o["stab"] / 100.0))
            if o.get("men", 0) < 0:
                can.append("has_manpower > %d" % (-o["men"] - 1))
            if o.get("guns", 0) < 0:
                can.append("has_equipment = { infantry_equipment > %d }" % (-o["guns"] - 1))
            if a == "arrest":
                can += few
                tip = "[%s_chosen_name]: the leaders are arrested. The group is out for good.\\n%s\\nStability: §R-[%s_chosen_support]§! (the party's support)" % (p, tip, p)
                hide = ["%s_find_rival = yes" % p] + hide
                for k, g in zip(idx, groups):
                    hide += ["if = {", "limit = { check_variable = { %s_c = %d } }" % (p, k), "set_variable = { %s_locked%d = 1 }" % (p, k),
                             "set_temp_variable = { cut = party_popularity@%s }" % g["ideology"], "multiply_temp_variable = { cut = -1 }",
                             "add_stability = cut", "if = {", "limit = { check_variable = { %s_f = %d } }" % (p, k), "%s_end_favor = yes" % p, "}", "}"]
            loc += [(q, title), (q + "_desc", desc), (q + "_tt", tip)]
            deco += ["%s = {" % q, "icon = %s" % pic, "cost = %d" % cost, "days_re_enable = 0", "visible = { %s }" % running,
                     "available = {"] + can + ["}", "complete_effect = {", "custom_effect_tooltip = %s_tt" % q] + show + [
                     "hidden_effect = {"] + start + hide + ["%s_update = yes" % p, "}", "}", "ai_will_do = {", "base = 0", "modifier = {", "add = %d" % ai,
                     ("check_variable = { %s_c = %s_top }" if o.get("c", 0) > 0 else
                      "NOT = { check_variable = { %s_c = %s_top } }") % (p, p), "}", "}", "}"]

        # The favor: a decision that starts one of the missions, and the deliveries.
        q = p + "_favor"
        can, start = cooldown(q, FAVOR_COOLDOWN)
        loc += [(q, "Do them a favor"), (q + "_desc", "Everybody wants something. You only learn what after you have said yes."),
                (q + "_busy_tt", "No other favor is owed"),
                (q + "_tt", "[%s_chosen_name] asks for one thing, and a mission starts: roads, a factory, men, trucks, rifles or support equipment."
                 "\\n§GDone:§! they owe you one, and you choose how they pay it back."
                 "\\n§RNot done in time:§! you lose %d%% stability and %d men, and they wreck a factory or a road." % (p, -FAVOR_FAILED["stab"], -FAVOR_FAILED["men"]))]
        deco += ["%s = {" % q, "icon = generic_fundraising", "cost = %d" % FAVOR_COST, "days_re_enable = 0", "visible = { %s }" % running,
                 "available = {"] + can + free + ["custom_trigger_tooltip = {", "tooltip = %s_busy_tt" % q, "check_variable = { %s_f = 0 }" % p, "}", "}",
                 "complete_effect = {", "custom_effect_tooltip = %s_tt" % q, "hidden_effect = {"] + start + [
                 "set_variable = { %s_f = %s_c }" % (p, p), "%s_start_favor = yes" % p, "}", "}", "ai_will_do = { base = 0 }", "}"]
        base = (number + 1) * 100
        needs = {"infra": "any_owned_state = { is_core_of = ROOT infrastructure < 5 }", "trucks": "has_tech = motorised_infantry"}
        begin, stop = ["%s_start_favor = {" % p, "clr_country_flag = %s_given" % p, "random_list = {"], ["%s_end_favor = {" % p, "set_variable = { %s_f = 0 }" % p]
        show, hide, tip = _outcome(p, FAVOR_FAILED, groups)
        loc += [(p + "_failed_tt", tip + "\\nThey wreck a factory or a road."), (p + "_given_tt", "They have what they asked for"),
                (p + "_thanks_tt", "§G[%s_f_name] owes you one.§! You choose how they pay it back." % p),
                (p + "_infra_tt", "The infrastructure of [?%s_site.GetName] is higher than §Y[?%s_goal|0]§!" % (p, p)),
                (p + "_factory_tt", "More than §Y[?%s_goal|0]§! factories (now §Y[?num_of_factories|0]§!)" % p)]
        for a, title, days, pic, give in FAVORS:
            m = "%s_favor_%s" % (p, a)
            loc += [(m, title.replace("%s", p)), (m + "_desc", "We gave our word to [%s_f_name]." % p)]
            begin += ["10 = {"] + (["modifier = {", "factor = 0", "NOT = { %s }" % needs[a], "}"] if a in needs else [])
            if a == "infra":
                begin += ["random_owned_state = {", "limit = { is_core_of = ROOT infrastructure < 5 }",
                          "ROOT = {", "set_variable = { %s_site = PREV }" % p, "}", "}",
                          "var:%s_site = { ROOT = { set_variable = { %s_goal = PREV.infrastructure_level } } }" % (p, p)]
                done = ["custom_trigger_tooltip = {", "tooltip = %s_infra_tt" % p,
                        "var:%s_site = { check_variable = { infrastructure_level > ROOT.%s_goal } }" % (p, p), "}"]
            elif a == "factory":
                begin.append("set_variable = { %s_goal = num_of_factories }" % p)
                done = ["custom_trigger_tooltip = {", "tooltip = %s_factory_tt" % p, "check_variable = { num_of_factories > %s_goal }" % p, "}"]
            else:
                done = ["custom_trigger_tooltip = {", "tooltip = %s_given_tt" % p, "has_country_flag = %s_given" % p, "}"]
            begin += ["activate_mission = %s" % m, "}"]
            stop += ["if = {", "limit = { has_active_mission = %s }" % m, "remove_mission = %s" % m, "}"]
            deco += ["%s = {" % m, "icon = %s" % pic, "allowed = { original_tag = %s }" % tag, "activation = { always = no }", "available = {"] + done + [
                "}"] + (["highlight_states = {", "highlight_state_targets = { state = var:%s_site }" % p, "}"] if a == "infra" else []) + [
                "days_mission_timeout = %d" % days, "is_good = no", "fire_only_once = no", "complete_effect = {",
                "custom_effect_tooltip = %s_thanks_tt" % p, "hidden_effect = { country_event = { id = mapgen_struggle.%d } }" % (base + 90), "}",
                "timeout_effect = {", "custom_effect_tooltip = %s_failed_tt" % p] + show + ["hidden_effect = {"] + hide + [
                "%s_update = yes" % p, "country_event = { id = mapgen_struggle.%d }" % (base + 91), "}", "}", "}"]
            if give:
                d = m + "_give"
                loc += [(d, give[2]), (d + "_desc", "")]
                deco += ["%s = {" % d, "icon = %s" % pic, "cost = 0", "days_re_enable = 0", "visible = {", "has_active_mission = %s" % m,
                         "NOT = { has_country_flag = %s_given }" % p, "}", "available = { %s }" % give[0], "complete_effect = {", give[1],
                         "hidden_effect = { set_country_flag = %s_given }" % p, "}", "ai_will_do = { base = 100 }", "}"]
        effects += begin + ["}", "}"] + stop + ["}"]

        # The riot: divisions have to be in its state in time.
        m = p + "_calm"
        good, bad = _outcome(p, RIOT_CALMED, groups), _outcome(p, RIOT_LOST, groups)
        loc += [(m, "Calm the riot in [?%s_riot.GetName]" % p), (m + "_desc", "The town hall is still in the hands of [%s_r_name]." % p),
                (m + "_tt", "At least %d of our divisions are in [?%s_riot.GetName]" % (RIOT_DIVISIONS, p)), (m + "_good_tt", good[2]),
                (m + "_bad_tt", bad[2] + "\\nThe roads of [?%s_riot.GetName] are wrecked." % p),
                (m + "_start_tt", "A mission starts: have §Y%d divisions§! in §Y[?%s_riot.GetName]§! within %d days."
                 "\\n§GDone:§! %d danger for them and %+d%% stability.\\n§RNot done:§! %+d danger, %d%% stability, %d men, and the roads there are wrecked."
                 % (RIOT_DIVISIONS, p, RIOT_DAYS, RIOT_CALMED["r"], RIOT_CALMED["stab"], RIOT_LOST["r"], RIOT_LOST["stab"], -RIOT_LOST["men"]))]
        deco += ["%s = {" % m, "icon = generic_army_support", "allowed = { original_tag = %s }" % tag, "activation = { always = no }",
                 "available = {", "custom_trigger_tooltip = {", "tooltip = %s_tt" % m,
                 "divisions_in_state = { state = var:%s_riot size > %d }" % (p, RIOT_DIVISIONS - 1), "}", "}",
                 "highlight_states = {", "highlight_state_targets = { state = var:%s_riot }" % p, "}",
                 "days_mission_timeout = %d" % RIOT_DAYS, "is_good = no", "fire_only_once = no",
                 "complete_effect = {", "custom_effect_tooltip = %s_good_tt" % m] + good[0] + ["hidden_effect = {"] + good[1] + ["%s_update = yes" % p, "}", "}",
                 "timeout_effect = {", "custom_effect_tooltip = %s_bad_tt" % m] + bad[0] + ["hidden_effect = {"] + bad[1] + [
                 "var:%s_riot = { damage_building = { type = infrastructure damage = 2 } }" % p, "%s_update = yes" % p, "}", "}", "}"]
        deco.append("}")

        # Danger for a group by its role, the strongest rival, the two groups of an event and the event.
        for w in ("c", "a", "b", "f", "r", "rival", "rest", "all"):
            effects.append("%s_hit_%s = {" % (p, w))
            for k in idx:
                if w == "all":
                    effects.append("add_to_variable = { %s_d%d = by }" % (p, k))
                else:
                    c = "check_variable = { %s_%s = %d }" % (p, "c" if w == "rest" else w, k)
                    effects += ["if = {", "limit = { %s }" % ("NOT = { %s }" % c if w == "rest" else c), "add_to_variable = { %s_d%d = by }" % (p, k), "}"]
            effects.append("}")
        effects += ["%s_find_rival = {" % p, "set_temp_variable = { best = -1 }", "set_variable = { %s_rival = 0 }" % p]
        for k in idx:
            effects += ["if = {", "limit = {", "NOT = { check_variable = { %s_c = %d } }" % (p, k), "check_variable = { %s_locked%d = 0 }" % (p, k),
                        "check_variable = { %s_d%d > best }" % (p, k), "}", "set_temp_variable = { best = %s_d%d }" % (p, k),
                        "set_variable = { %s_rival = %d }" % (p, k), "}"]
        effects += ["}", "%s_event = {" % p]
        for w in "ab":
            effects += ["set_variable = { %s_%s = 0 }" % (p, w), "set_temp_variable = { best = -1 }"]
            for k in idx:
                effects += ["set_temp_variable = { roll = 0 }", "randomize_temp_variable = { var = roll distribution = uniform min = 0 max = 1 }",
                            "if = {", "limit = {", "check_variable = { %s_d%d > %d }" % (p, k, SUBDUED) if w == "a" else
                            "NOT = { check_variable = { %s_a = %d } }" % (p, k), "check_variable = { %s_locked%d = 0 }" % (p, k),
                            "check_variable = { roll > best }", "}", "set_temp_variable = { best = roll }", "set_variable = { %s_%s = %d }" % (p, w, k), "}"]
        effects += ["if = {", "limit = {", "check_variable = { %s_a > 0 }" % p, "check_variable = { %s_b > 0 }" % p, "}",
                    "set_country_flag = { flag = %s_calm_days days = %d value = 1 }" % (p, EVENT_PAUSE), "random_list = {"]
        for z, (a, title, desc, pic, options) in enumerate(EVENTS, 1):
            v = "mapgen_struggle.%d" % (base + z)
            effects += ["10 = {"] + (["modifier = {", "factor = 0", "has_active_mission = %s_calm" % p, "}"] if a == "riot" else []) + [
                "country_event = { id = %s }" % v, "}"]
            named = lambda s: s.replace("%s", p).replace("@a", "[%s_a_name]" % p).replace("@b", "[%s_b_name]" % p)     # no colour: light paper
            loc += [(v + ".t", named(title)), (v + ".d", named(desc))]
            events += ["country_event = {", "id = %s" % v, "title = %s.t" % v, "desc = %s.d" % v, "picture = GFX_report_event_%s" % pic,
                       "is_triggered_only = yes"]
            if a == "riot":
                events += ["immediate = {", "hidden_effect = {", "random_owned_controlled_state = {", "limit = {", "is_core_of = ROOT", "infrastructure > 1",
                           "industrial_complex > 0", "NOT = { is_capital = yes }", "}", "ROOT = { set_variable = { %s_riot = PREV } }" % p, "}", "}", "}"]
            for c, (nm, ai, o) in zip("abc", options):
                show, hide, tip = _outcome(p, o, groups)
                loc += [("%s.%s" % (v, c), named(nm))]
                if o.get("riot"):
                    tip, hide = loc[[x[0] for x in loc].index(p + "_calm_start_tt")][1], [
                        "set_variable = { %s_r = %s_a }" % (p, p), "activate_mission = %s_calm" % p]
                loc.append(("%s.%s_tt" % (v, c), tip))
                events += ["option = {", "name = %s.%s" % (v, c), "ai_chance = { base = %d }" % ai, "custom_effect_tooltip = %s.%s_tt" % (v, c)] + show + [
                    "hidden_effect = {"] + hide + ["%s_update = yes" % p, "}", "}"]
            events.append("}")
        effects += ["}", "}", "}"]

        # What comes after a favor.
        def after(num, title, desc, pic, immediate, options):
            v = "mapgen_struggle.%d" % (base + num)
            loc.extend([(v + ".t", title), (v + ".d", desc)])
            events.extend(["country_event = {", "id = %s" % v, "title = %s.t" % v, "desc = %s.d" % v, "picture = GFX_report_event_%s" % pic, "is_triggered_only = yes"])
            events.extend(["immediate = {", "hidden_effect = {"] + immediate + ["}", "}"] if immediate else [])
            for c, (nm, tip, show, hide) in zip("abc", options):
                loc.extend([("%s.%s" % (v, c), nm), ("%s.%s_tt" % (v, c), tip)])
                events.extend(["option = {", "name = %s.%s" % (v, c), "custom_effect_tooltip = %s.%s_tt" % (v, c)] + show + ["hidden_effect = {"] + hide + [
                    "%s_end_favor = yes" % p, "%s_update = yes" % p, "}", "}"])
            events.append("}")
        f = "[%s_f_name]" % p
        opts = []
        for nm, o in (("Then go home and stay there.", {"f": -25}), ("Then deal with the others.", {"f": 15, "all": -10}), ("Then stand with the crown for once.", {"f": 5, "stab": 5, "ws": 3})):
            show, hide, tip = _outcome(p, o, groups)
            opts.append((nm, tip, show, hide))
        after(90, "A Favor Returned", "The people of %s got what they asked for. Tonight their messenger is at the door. They owe us one." % f,
              "generic_handshake", [], opts)
        wreck = []
        for w, lim in (("f", "industrial_complex > 0"), ("i", "infrastructure > 1")):
            wreck += ["set_variable = { %s_hurt_%s = 0 }" % (p, w), "random_owned_controlled_state = {", "limit = { is_core_of = ROOT %s }" % lim,
                      "ROOT = { set_variable = { %s_hurt_%s = PREV } }" % (p, w), "}"]
        hurt = lambda w, b: ["if = {", "limit = { check_variable = { %s_hurt_%s > 0 } }" % (p, w),
                             "var:%s_hurt_%s = { damage_building = { type = %s damage = 2 } }" % (p, w, b), "}"]
        after(91, "A Word Broken", "We did not keep our word to %s, and they have not forgotten it. Their men are out tonight with petrol and crowbars, and we can only guard one place." % f,
              "generic_ruins", wreck, [
                  ("Guard the roads.", "A factory in §Y[?%s_hurt_f.GetName]§! is damaged." % p, [], hurt("f", "industrial_complex")),
                  ("Guard the factories.", "The infrastructure of §Y[?%s_hurt_i.GetName]§! is damaged." % p, [], hurt("i", "infrastructure"))])
        if war:
            # The demand, the civil war and the groups that join it.
            x = "[%s_x_name]" % p
            v = "mapgen_struggle.%d" % (base + 80)
            loc += [(v + ".t", "%s: Hand Over the Government" % x),
                    (v + ".d", "Most of the country stands behind the %s party now, and so do the men with the rifles. Their leader puts a sheet of paper on the desk. It is our resignation, and only the signature is missing." % x),
                    (v + ".a", "Sign it."), (v + ".a_tt", "§Y%s§! takes over the government. There is no civil war." % x),
                    (v + ".b", "Tear it up."), (v + ".b_tt", "§RA civil war starts§! against §Y%s§!.\\nEvery other party with more than %s%% support rises up at the same moment, with a smaller part of the country.\\nThe rebels take their supporters with them."
                                                % (x, _num(war["join_support"])))]
            yes, no = [], []
            militia = {"columns": [["militia", 3], ["militia", 3]], "counter": 13, "per_state": 1, "per_border_state": 1, "guns": 2000, **war.get("militia", {})}
            tech = ["if = {", "limit = { NOT = { has_tech = militia_tech } }", "set_technology = { militia_tech = 1 popup = no }", "}"]
            front = lambda who: ["any_neighbor_state = { owner = { original_tag = %s NOT = { tag = %s } } }" % (tag, who)]
            risings, muster = [], []
            for k, g in zip(idx, groups):
                i, r, j = g["ideology"], g.get("rebels"), base + 80 + k
                ct = "%s_REBEL_%s" % (tag, i.upper())
                if not r:
                    raise error("scenario: struggle %r: civil_war needs \"rebels\" for %s" % (it["name"], i))
                cosmetic.append((ct, r["color"]))
                _rebel_flag(out, ct, k - 1, r["color"])
                full = r.get("long") or r["name"]
                for s in [""] + ["_" + q for q in IDEOLOGY]:
                    loc += [(ct + s, full), (ct + s + "_DEF", "the " + full), (ct + s + "_ADJ", r["adjective"])]
                me = "limit = { check_variable = { %s_x = %d } }" % (p, k)
                reward = "%s_%s_reward" % (p, i)

                target = "event_target:%s_rebel%d" % (p, k)

                def join(share):
                    """A later rising. The game starts only one civil war in a country at a time, so this is a new country (as
                    vanilla's Vichy France): a town with industry and the states around it, militia, war with everybody."""
                    state = ["controller = { tag = ROOT }", "NOT = { is_capital = yes }"]
                    e = ["set_temp_variable = { want = num_owned_states }", "multiply_temp_variable = { want = %s }" % _num(share),
                         "round_temp_variable = want", "clamp_temp_variable = { var = want min = 2 max = 12 }", "subtract_from_temp_variable = { want = 1 }",
                         "create_dynamic_country = {", "original_tag = %s" % tag, "save_global_event_target_as = %s_rebel%d" % (p, k),
                         "set_cosmetic_tag = %s" % ct, "inherit_technology = ROOT",
                         "ROOT = {", "random_owned_state = {", "limit = {"] + state + ["industrial_complex > 0", "}",
                         "%s = { transfer_state = PREV }" % target, "}", "}",
                         "for_loop_effect = {", "end = want", "ROOT = {", "random_owned_state = {", "limit = {"] + state + [
                         "any_neighbor_state = { is_owned_by = %s }" % target, "}", "%s = { transfer_state = PREV }" % target, "}", "}", "}",
                         "every_state = {", "limit = { is_core_of = ROOT }", "add_core_of = PREV", "}",
                         "random_owned_state = {", "limit = { industrial_complex > 0 }", "PREV = { set_capital = { state = PREV } }", "}",
                         "set_politics = { ruling_party = %s elections_allowed = no }" % i, "set_popularities = { %s = 100 }" % i,
                         ]
                    e += ["set_country_flag = %s_%s" % (p, q) for q in ("over", "war")]
                    e += ["declare_war_on = { target = ROOT type = civil_war }", "add_civil_war_target = ROOT"]
                    for k2 in idx:
                        if k2 != k:
                            o = "event_target:%s_rebel%d" % (p, k2)
                            e += ["if = {", "limit = {", "has_global_flag = %s_risen%d" % (p, k2), "country_exists = %s" % o, "}",
                                  "declare_war_on = { target = %s type = civil_war }" % o, "add_civil_war_target = %s" % o, "}"]
                    return e + ["}", "set_global_flag = %s_risen%d" % (p, k)]

                def rise(size):
                    """The first rising, a civil war of the game."""
                    e = ["start_civil_war = {", "ideology = %s" % i, "size = %s" % _num(size), "army_ratio = 0",
                         "set_cosmetic_tag = %s" % ct, "set_popularities = { %s = 100 }" % i, "save_global_event_target_as = %s_rebel%d" % (p, k)]
                    e += ["set_country_flag = %s_%s" % (p, q) for q in ("over", "war")]
                    for g2 in groups:
                        if g2.get("spirit"):
                            m = "%s_%s" % (p, g2["ideology"])
                            e += ["if = {", "limit = { has_dynamic_modifier = { modifier = %s } }" % m, "remove_dynamic_modifier = { modifier = %s }" % m, "}"]
                        if g2.get("reward") and g2 is not g:
                            e += ["if = {", "limit = { has_idea = %s_%s_reward }" % (p, g2["ideology"]), "remove_ideas = %s_%s_reward" % (p, g2["ideology"]), "}"]
                    for idea in ([key(it["spirit"])] if it.get("spirit") else []):
                        e += ["if = {", "limit = { has_idea = %s }" % idea, "remove_ideas = %s" % idea, "}"]
                    return e + ["}", "set_global_flag = %s_risen%d" % (p, k)]
                yes += ["if = {", me, "set_politics = { ruling_party = %s elections_allowed = no }" % i, "set_cosmetic_tag = %s" % ct, "}"]
                no += ["if = {", me] + rise(war["size"])
                if g.get("reward"):
                    no += ["if = {", "limit = { has_idea = %s }" % reward, "remove_ideas = %s" % reward,
                           "event_target:%s_rebel%d = { if = { limit = { NOT = { has_idea = %s } } add_ideas = %s } }" % (p, k, reward, reward), "}"]
                no += ["}", "if = {", "limit = {", "NOT = { check_variable = { %s_x = %d } }" % (p, k), "NOT = { has_government = %s }" % i,
                       "check_variable = { party_popularity@%s > %s }" % (i, _num(war["join_support"] / 100.0)), "}",
                       "set_country_flag = %s_joins%d" % (p, k), "}"]
                w2 = "mapgen_struggle.%d" % j
                loc += [(w2 + ".t", "Another Flag: %s" % full), (w2 + ".d", "While the armies march against each other, the %s party has raised its own flag over the towns it holds. It fights for nobody but itself." % name[k]),
                        (w2 + ".a", "One more front.")]
                events += ["country_event = {", "id = %s" % w2, "title = %s.t" % w2, "desc = %s.d" % w2, "picture = GFX_report_event_generic_battle", "is_triggered_only = yes",
                           "option = {", "name = %s.a" % w2, "}", "}"]
                risings += ["%s_rise%d = {" % (p, k), "if = {", "limit = {", "has_civil_war = yes", "check_variable = { num_owned_states > 4 }",
                            "any_owned_state = {", "controller = { tag = ROOT }", "NOT = { is_capital = yes }", "industrial_complex > 0", "}", "}"] + join(
                            war["join_size"]) + ["country_event = { id = %s }" % w2, "}", "}"]
                # Their army: militia everywhere, more along the front. The country's divisions there go home.
                own = {**militia, "name": r.get("militia") or r["adjective"] + " Militia"}
                muster += ["if = {", "limit = {", "has_global_flag = %s_risen%d" % (p, k), "country_exists = %s" % target, "}", "%s = {" % target] + tech
                for t in (armies or {}).get(tag, []) + ([war["volunteers"]["name"]] if war.get("volunteers") else []):
                    muster += ["if = {", 'limit = { has_template = "%s" }' % t, 'delete_unit_template_and_units = { division_template = "%s" }' % t, "}"]
                muster += army.template(own) + ["add_equipment_to_stockpile = { type = infantry_equipment amount = %d }" % own["guns"],
                                                "every_owned_state = {", "teleport_armies = { limit = { NOT = { tag = %s } } }" % target]
                muster += army.create(own["name"], "PREV", own["per_state"]) + ["}", "every_owned_state = {", "limit = {"] + front(target) + ["}"]
                muster += army.create(own["name"], "PREV", own["per_border_state"]) + ["}", "}", "}"]
            # The support is looked at before the war starts, for the war changes it.
            # The support of the rebels goes to the government's party: "want" is what it has in the end (the game shares
            # a change out among all others). It first gets a little, so that something is left when all are gone.
            joins, leave = [], []
            for g in groups:
                leave += ["if = {", "limit = { has_government = %s }" % g["ideology"], "add_popularity = { ideology = %s popularity = 0.05 }" % g["ideology"],
                          "set_temp_variable = { want = party_popularity@%s }" % g["ideology"], "}"]
            goes = lambda k: ["if = {", "limit = {", "OR = {", "check_variable = { %s_x = %d }" % (p, k), "has_country_flag = %s_joins%d" % (p, k), "}", "}"]
            for k, g in zip(idx, groups):
                leave += goes(k) + ["add_to_temp_variable = { want = party_popularity@%s }" % g["ideology"], "}"]
            for k, g in zip(idx, groups):
                leave += goes(k) + [
                          "set_temp_variable = { gone = party_popularity@%s }" % g["ideology"], "multiply_temp_variable = { gone = -1 }",
                          "add_popularity = { ideology = %s popularity = gone }" % g["ideology"], "}"]
            for g in groups:
                leave += ["if = {", "limit = { has_government = %s }" % g["ideology"], "subtract_from_temp_variable = { want = party_popularity@%s }" % g["ideology"],
                          "add_popularity = { ideology = %s popularity = want }" % g["ideology"], "}"]
            for k, g in zip(idx, groups):
                joins += ["if = {", "limit = { has_country_flag = %s_joins%d }" % (p, k), "clr_country_flag = %s_joins%d" % (p, k),
                          "%s_rise%d = yes" % (p, k), "}"]
            blocks, depth, start = [], 0, 0
            for z, l in enumerate(no):
                depth += l.count("{") - l.count("}")
                if depth == 0:
                    blocks.append(no[start:z + 1])
                    start = z + 1
            looks = [b for b in blocks if any("_joins" in l for l in b)]
            wars = [b for b in blocks if b not in looks]
            quiet = ["set_country_flag = %s_over" % p, "set_country_flag = %s_war" % p, "set_country_flag = { flag = %s_over_recent days = 30 value = 1 }" % p,
                     "%s_end_favor = yes" % p, "if = {", "limit = { has_active_mission = %s_calm }" % p, "remove_mission = %s_calm" % p, "}"]
            if it.get("spirit"):
                quiet += ["if = {", "limit = { has_idea = %s }" % key(it["spirit"]), "remove_ideas = %s" % key(it["spirit"]), "}"]
            for g in groups:
                if g.get("spirit"):
                    m = "%s_%s" % (p, g["ideology"])
                    quiet += ["if = {", "limit = { has_dynamic_modifier = { modifier = %s } }" % m, "remove_dynamic_modifier = { modifier = %s }" % m, "}"]
            if war.get("volunteers"):
                v2 = war["volunteers"]
                muster += tech + ["if = {", 'limit = { NOT = { has_template = "%s" } }' % v2["name"]] + army.template(v2) + ["}"]
                muster += ["every_owned_state = {", "limit = {", "is_controlled_by = ROOT"] + front("ROOT") + ["}"] + army.create(v2["name"], "PREV", v2.get("per_border_state", 1)) + ["}"]
            joins.append("%s_muster = yes" % p)
            effects += risings + ["%s_muster = {" % p] + muster + ["}"]
            effects += ["%s_give_in = {" % p] + yes + ["}", "%s_refuse = {" % p] + sum(looks, []) + quiet + sum(wars, []) + leave + joins + ["}"]
            events += ["country_event = {", "id = %s" % v, "title = %s.t" % v, "desc = %s.d" % v, "picture = GFX_report_event_generic_rally2", "is_triggered_only = yes",
                       "option = {", "name = %s.a" % v, "ai_chance = { base = 40 }", "custom_effect_tooltip = %s.a_tt" % v, "hidden_effect = { %s_give_in = yes }" % p, "}",
                       "option = {", "name = %s.b" % v, "ai_chance = { base = 60 }", "custom_effect_tooltip = %s.b_tt" % v, "hidden_effect = { %s_refuse = yes }" % p, "}", "}"]
        for a, nm, desc, pic, days, mods in IDEAS:
            d = "%s_%s_idea" % (p, a)
            loc += [(d, nm), (d + "_desc", desc)]
            ideas += ["%s = {" % d, "picture = %s" % pic, "allowed = { always = no }", "removal_cost = -1", "modifier = {"] + [
                "%s = %s" % (x, _num(y)) for x, y in mods.items()] + ["}", "}"]

        # The screen.
        x0 = (502 - (n * PITCH - (PITCH - CARD_W))) // 2
        h = CARD_H + 66
        win = ["containerWindowType = {", 'name = "%s_window"' % p, "position = { x = 0 y = 0 }",
               "size = { width = 100%% height = %d }" % h]

        text = lambda *a: text_box(p, *a)
        trig, prop, eff = [], [], []
        for k, g in zip(idx, groups):
            x, i = x0 + (k - 1) * PITCH, g["ideology"]
            win += ["buttonType = {", 'name = "card%d"' % k, 'quadTextureSprite = "GFX_%s_card_%s"' % ("mapgen_struggle", i),
                    "position = { x = %d y = 6 }" % x, 'buttonText = ""', 'buttonFont = "hoi_16mbs"',
                    "pdx_tooltip = %s_card%d_tt" % (p, k), "clicksound = click_default", "}"]
            for nm, spr, ix, iy in (("logo%d" % k, "GFX_ideology_%s_group" % i, x + (CARD_W - 66) // 2, 32),
                                    ("meter%d" % k, "GFX_mapgen_struggle_meter", x + (CARD_W - METER_W) // 2, 122),
                                    ("locked%d" % k, "GFX_mapgen_struggle_locked", x, 6),
                                    ("chosen%d" % k, "GFX_mapgen_struggle_chosen", x, 6)):
                win += icon(nm, spr, ix, iy)
            win += text("name%d" % k, x, 14, CARD_W, "hoi_16mbs") + text("level%d" % k, x, 102, CARD_W, "hoi_16mbs")
            win += text("support%d" % k, x, 136, CARD_W, "hoi_16mbs")
            eff += ["card%d_click = {" % k, "set_variable = { %s_c = %d }" % (p, k), "}"]
            trig += ["locked%d_visible = { check_variable = { %s_locked%d = 1 } }" % (k, p, k), "chosen%d_visible = { check_variable = { %s_c = %d } }" % (k, p, k)]
            prop += ["meter%d = { frame = %s_frame%d }" % (k, p, k)]
            loc += [("%s_name%d" % (p, k), name[k]), ("%s_level%d" % (p, k), "[%s_level_of_%d]" % (p, k)),
                    ("%s_support%d" % (p, k), "[?party_popularity_100@%s|0]%%" % i)]
            tip = "§H%s§!: [?%s_d%d|0] of 100 danger\\nParty support: [?party_popularity_100@%s|1]%%\\nClick to choose this group." % (name[k], p, k, i)
            if g.get("spirit"):
                tip += "\\n\\n§H%s§!: a national spirit from %d danger on. It grows with the danger." % (
                    g["spirit"]["name"], int(g["spirit"].get("from", SUBDUED + 1)))
            if g.get("reward"):
                tip += "\\n\\n§GIf this group wins:§! §H%s§!\\n%s" % (g["reward"]["name"], g["reward"].get("effects", ""))
            loc.append(("%s_card%d_tt" % (p, k), tip))
            texts += ["defined_text = {", "name = %s_level_of_%d" % (p, k),
                      "text = {", "trigger = { check_variable = { %s_locked%d = 1 } }" % (p, k), "localization_key = mapgen_struggle_level_arrested", "}"]
            for (lk, _, _, _), top in zip(LEVELS, (SUBDUED + 1, VIOLENT, DANGEROUS, None)):
                texts += ["text = {"] + (["trigger = { check_variable = { %s_d%d < %d } }" % (p, k, top)] if top else []) + [
                    "localization_key = mapgen_struggle_level_%s" % lk, "}"]
            texts.append("}")
        y = CARD_H + 14
        win += text("dangerous_text", x0, y, 240, "hoi_16mbs", "left") + text("subdued_text", x0 + 246, y, 240, "hoi_16mbs", "left")
        win += text("over_text", x0, y + 22, 486, "hoi_18mbs", "left") + text("chosen_text", x0, y + 22, 486, "hoi_18mbs", "left") + ["}"]
        trig += ["over_text_visible = { has_country_flag = %s_over }" % p, "chosen_text_visible = { NOT = { has_country_flag = %s_over } }" % p]
        windows += win
        guis += ["%s_ui = {" % p, "context_type = decision_category", 'window_name = "%s_window"' % p, "effects = {"] + eff + [
            "}", "triggers = {"] + trig + ["}", "properties = {"] + prop + ["}", "ai_enabled = { always = no }", "}"]
        for nm, w, what in [("chosen_name", "c", "name"), ("chosen_support", "c", "support")] + [(w + "_name", w, "name") for w in "abfrx"]:
            texts += ["defined_text = {", "name = %s_%s" % (p, nm)]
            for k in idx:
                texts += ["text = {", "trigger = { check_variable = { %s_%s = %d } }" % (p, w, k), "localization_key = %s_%s%d" % (p, what, k), "}"]
            texts.append("}")
        loc += [(p + "_dangerous_text", "Dangerous groups: §Y[?%s_dangerous|0]§! (needs exactly 1)" % p),
                (p + "_subdued_text", "Subdued groups: §Y[?%s_subdued|0]§! (needs %d)" % (p, n - 1)),
                (p + "_chosen_text", "Chosen group: §Y[%s_chosen_name]§!" % p),
                (p + "_over_text", "[%s_over_state]" % p), (p + "_quiet", "§7The streets are quiet.§! One group is left standing."),
                (p + "_at_war", "§RCivil war.§! The fight has left the streets.")]
        texts += ["defined_text = {", "name = %s_over_state" % p, "text = {", "trigger = { has_country_flag = %s_war }" % p, "localization_key = %s_at_war" % p, "}",
                  "text = {", "localization_key = %s_quiet" % p, "}", "}"]
        sprites += [g["ideology"] for g in groups if g["ideology"] not in sprites]

    loc += [("mapgen_struggle_level_%s" % k, "§%s%s§!" % (c, t)) for k, t, c, _ in LEVELS] + [("mapgen_struggle_level_arrested", "§gArrested§!")]
    spr = ["spriteTypes = {"]
    for i in sprites:
        spr += ["spriteType = {", 'name = "GFX_mapgen_struggle_card_%s"' % i,
                'texturefile = "gfx/interface/mapgen_struggle/card_%s.dds"' % i, 'effectFile = "gfx/FX/buttonstate.lua"', "}"]
    spr += ["spriteType = {", 'name = "GFX_mapgen_struggle_chosen"', 'texturefile = "gfx/interface/mapgen_struggle/chosen.dds"', "}",
            "spriteType = {", 'name = "GFX_mapgen_struggle_locked"', 'texturefile = "gfx/interface/mapgen_struggle/locked.dds"', "}",
            "spriteType = {", 'name = "GFX_mapgen_struggle_meter"', 'texturefile = "gfx/interface/mapgen_struggle/meter.dds"',
            "noOfFrames = 101", "}", "}"]
    f = lambda *a: os.path.join(out, *a)
    write_text(f("common", "decisions", "categories", "mapgen_struggle.txt"), _script(cats))
    write_text(f("common", "decisions", "mapgen_struggle.txt"), _script(deco))
    write_text(f("common", "scripted_guis", "mapgen_struggle.txt"), _script(["scripted_gui = {"] + guis + ["}"]))
    write_text(f("common", "scripted_effects", "mapgen_struggle.txt"), _script(effects))
    write_text(f("common", "scripted_localisation", "mapgen_struggle.txt"), _script(texts))
    write_text(f("common", "on_actions", "mapgen_struggle.txt"), _script(["on_actions = {"] + weekly + ["}"]))
    write_text(f("events", "mapgen_struggle.txt"), _script(events))
    write_text(f("common", "ideas", "mapgen_struggle.txt"), _script(["ideas = {", "country = {"] + ideas + ["}", "}"]))
    if cosmetic:            # the game reads only this one file: its own plus ours
        with open(os.path.join(game, "common", "countries", "cosmetic.txt"), encoding="utf-8-sig") as src:
            text = src.read()
        write_text(f("common", "countries", "cosmetic.txt"), text.rstrip() + "\n\n" + "".join(
            "%s = {\n\tcolor = rgb { %d %d %d }\n\tcolor_ui = rgb { %d %d %d }\n}\n" % ((t,) + tuple(c) * 2) for t, c in cosmetic))
    if dyn:
        write_text(f("common", "dynamic_modifiers", "mapgen_struggle.txt"), _script(dyn))
    write_text(f("interface", "mapgen_struggle.gui"), _script(["guiTypes = {"] + windows + ["}"]))
    write_text(f("interface", "mapgen_struggle.gfx"), _script(spr))
    return loc, startup
