"""The scenario part "struggles": a decision screen where armed groups of the ideologies fight each other.

  {"country": "Lentia", "name": "Street Wars in Lentia", "desc": "...", "spirit": "Street Wars",
   "weekly_growth": 2, "groups": [
     {"ideology": "fascism", "start": 75, "spirit": {"name": "Iron Eagle Militia", "picture": "generic_fascism_rising",
      "desc": "...", "from": 21, "modifiers": {"fascism_drift": 0.1, "war_support_factor": -0.05}}}, ...]}

Every group has a danger from 0 to 100: Subdued to 20, Restless, Violent from 50, Dangerous from 80. Groups
that are not subdued grow every week. The player chooses a group on the screen and acts on it with decisions
for political power. When exactly one group is dangerous and all others are subdued, "spirit" (a national
spirit of the scenario) is removed. A group's own spirit is a dynamic modifier that is there from the danger
"from" on; its modifiers grow with the danger from a tenth (20) to their full value (100).

Files: decisions and their category, a scripted GUI with its window and pictures (drawn here), scripted
effects and localisation, on_actions, dynamic modifiers. An AI country plays it too: it backs the strongest
group and acts on the others."""
import os

from PIL import Image, ImageDraw

from . import dds, ideologies

SUBDUED, VIOLENT, DANGEROUS = 20, 50, 80
LEVELS = (("subdued", "Subdued", "7", (127, 192, 109)), ("restless", "Restless", "Y", (226, 203, 98)),
          ("violent", "Violent", "9", (238, 154, 77)), ("dangerous", "Dangerous", "R", (239, 90, 70)))
IDEOLOGY = {"democratic": ("Democratic", (79, 134, 198)), "communism": ("Communist", (200, 64, 47)),
            "fascism": ("Fascist", (150, 105, 63)), "anarchy": ("Anarchy", (120, 120, 120)),
            "neutrality": ("Non-Aligned", (185, 178, 154)), "theocracy": ("Theocratic", (160, 124, 197))}
# key, name, cost, icon, change for the chosen group, for all others, for its strongest rival, tooltip
ACTIONS = (("talks", "Open talks", 15, "generic_political_discourse", -8, 0, 0),
           ("raids", "Police raids", 25, "generic_police_action", -15, 0, 0),
           ("arrest", "Arrest the leaders", 40, "generic_arrest", -30, 0, 8),
           ("look_away", "Look the other way", 35, "generic_civil_support", 20, -5, 0))
CARD_W, CARD_H, PITCH, METER_W, METER_H = 78, 138, 82, 68, 9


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


def _pictures(out, p, groups):
    """The cards, the frame of the chosen card and the danger meter (a frame per point of danger)."""
    d = os.path.join(out, "gfx", "interface", "mapgen_struggle")
    os.makedirs(d, exist_ok=True)
    for g in groups:
        im = Image.new("RGBA", (CARD_W, CARD_H), (46, 54, 54, 255))
        dr = ImageDraw.Draw(im)
        dr.rectangle((0, 0, CARD_W - 1, CARD_H - 1), outline=(11, 14, 14, 255))
        dr.rectangle((0, 0, CARD_W - 1, 3), fill=IDEOLOGY[g["ideology"]][1] + (255,))
        dds.write(os.path.join(d, "card_%s.dds" % g["ideology"]), im, "BGRA")
    im = Image.new("RGBA", (CARD_W, CARD_H), (0, 0, 0, 0))
    ImageDraw.Draw(im).rectangle((0, 0, CARD_W - 1, CARD_H - 1), outline=(224, 180, 76, 255), width=2)
    dds.write(os.path.join(d, "chosen.dds"), im, "BGRA")
    im = Image.new("RGBA", (METER_W * 101, METER_H), (11, 14, 14, 255))
    dr = ImageDraw.Draw(im)
    for k in range(101):
        x = k * METER_W
        dr.rectangle((x, 0, x + METER_W - 1, METER_H - 1), outline=(85, 96, 93, 255))
        w = round((METER_W - 2) * k / 100.0)
        if w:
            dr.rectangle((x + 1, 1, x + w, METER_H - 2), fill=LEVELS[_level(k)][3] + (255,))
        for t in (SUBDUED, DANGEROUS):
            m = x + 1 + round((METER_W - 2) * t / 100.0)
            dr.line((m, 0, m, METER_H - 1), fill=(217, 216, 205, 255))
    dds.write(os.path.join(d, "meter.dds"), im, "BGRA")


def write(out, items, resolve, key, spirits, write_text, error):
    """items: the setting. resolve: country name -> tag. spirits: names of the scenario's national spirits.
    error: the exception to raise. Returns (localisation, start-up effects)."""
    loc, startup = [], []
    deco, cats, guis, windows, sprites, effects, texts, weekly, dyn = [], [], [], [], [], [], [], [], []
    for it in items:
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
        _pictures(out, p, groups)

        # The state of the screen from the dangers: pictures, counts, the groups' spirits, the end.
        e = ["%s_update = {" % p, "set_variable = { %s_dangerous = 0 }" % p, "set_variable = { %s_subdued = 0 }" % p,
             "set_temp_variable = { best = -1 }"]
        for k, g in zip(idx, groups):
            v = "%s_d%d" % (p, k)
            e += ["clamp_variable = { var = %s min = 0 max = 100 }" % v, "round_variable = %s" % v,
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
            e += ["if = {", "limit = {", "check_variable = { %s > %d }" % (v, frm - 1), "NOT = { %s }" % has, "}",
                  "add_dynamic_modifier = { modifier = %s }" % m, "}",
                  "if = {", "limit = {", "check_variable = { %s < %d }" % (v, frm), has, "}",
                  "remove_dynamic_modifier = { modifier = %s }" % m, "}"]
        e += ["if = {", "limit = {", "NOT = { has_country_flag = %s_over }" % p, "check_variable = { %s_dangerous = 1 }" % p,
              "check_variable = { %s_subdued = %d }" % (p, n - 1), "}", "set_country_flag = %s_over" % p,
              "set_country_flag = { flag = %s_over_recent days = 30 value = 1 }" % p]
        if it.get("spirit"):
            e.append("remove_ideas = %s" % key(it["spirit"]))
        e += ["}", "force_update_dynamic_modifier = yes", "}"]
        effects += e

        # Start, weekly growth, the AI's choice of group.
        startup += ["%s = {" % tag] + ["set_variable = { %s_d%d = %d }" % (p, k, int(g["start"])) for k, g in zip(idx, groups)]
        first = max(idx, key=lambda k: groups[k - 1]["start"])
        startup += ["set_variable = { %s_chosen = %d }" % (p, first), "%s_update = yes" % p, "}"]
        w = ["on_weekly_%s = {" % tag, "effect = {", "if = {", "limit = { NOT = { has_country_flag = %s_over } }" % p]
        for k in idx:
            w += ["if = {", "limit = { check_variable = { %s_d%d > %d } }" % (p, k, SUBDUED),
                  "add_to_variable = { %s_d%d = %d }" % (p, k, grow), "}"]
        w += ["%s_update = yes" % p, "if = {", "limit = { is_ai = yes }", "set_variable = { %s_chosen = %s_top }" % (p, p),
              "set_temp_variable = { best = %d }" % SUBDUED]
        for k in idx:
            w += ["if = {", "limit = {", "NOT = { check_variable = { %s_top = %d } }" % (p, k),
                  "check_variable = { %s_d%d > best }" % (p, k), "}", "set_temp_variable = { best = %s_d%d }" % (p, k),
                  "set_variable = { %s_chosen = %d }" % (p, k), "}"]
        weekly += w + ["}", "}", "}", "}"]

        # Decisions.
        cats += ["%s = {" % p, "icon = generic_crisis", "priority = 200", "scripted_gui = %s_ui" % p,
                 "allowed = { original_tag = %s }" % tag, "visible = {", "OR = {", "NOT = { has_country_flag = %s_over }" % p,
                 "has_country_flag = %s_over_recent" % p, "}", "}", "visible_when_empty = yes", "}"]
        deco.append("%s = {" % p)
        for a, title, cost, icon, own, others, rival in ACTIONS:
            q = "%s_%s" % (p, a)
            tip = "[%s_chosen_name]: %s danger" % (p, "%+d" % own)
            tip += "\\nEvery other group: %+d danger" % others if others else ""
            tip += "\\nIts strongest rival: %+d danger" % rival if rival else ""
            loc += [(q, title), (q + "_desc", ""), (q + "_tt", tip)]
            deco += ["%s = {" % q, "icon = %s" % icon, "cost = %d" % cost, "days_re_enable = 0",
                     "visible = { NOT = { has_country_flag = %s_over } }" % p, "complete_effect = {",
                     "custom_effect_tooltip = %s_tt" % q, "hidden_effect = {", "%s = yes" % q, "}", "}",
                     "ai_will_do = {", "base = 0", "modifier = {", "add = %d" % (20 if a != "talks" else 5),
                     ("check_variable = { %s_chosen = %s_top }" if a == "look_away" else
                      "NOT = { check_variable = { %s_chosen = %s_top } }") % (p, p), "}", "}", "}"]
            f = ["%s = {" % q, "set_temp_variable = { best = -1 }", "set_temp_variable = { rival = 0 }"]
            if rival:
                for k in idx:
                    f += ["if = {", "limit = {", "NOT = { check_variable = { %s_chosen = %d } }" % (p, k),
                          "check_variable = { %s_d%d > best }" % (p, k), "}",
                          "set_temp_variable = { best = %s_d%d }" % (p, k), "set_temp_variable = { rival = %d }" % k, "}"]
            for k in idx:
                f += ["if = {", "limit = { check_variable = { %s_chosen = %d } }" % (p, k),
                      "add_to_variable = { %s_d%d = %d }" % (p, k, own), "}"]
                if others:
                    f += ["else = {", "add_to_variable = { %s_d%d = %d }" % (p, k, others), "}"]
                if rival:
                    f += ["if = {", "limit = { check_variable = { rival = %d } }" % k,
                          "add_to_variable = { %s_d%d = %d }" % (p, k, rival), "}"]
            effects += f + ["%s_update = yes" % p, "}"]
        deco.append("}")

        # The screen.
        x0 = (502 - (n * PITCH - (PITCH - CARD_W))) // 2
        h = CARD_H + 66
        win = ["containerWindowType = {", 'name = "%s_window"' % p, "position = { x = 0 y = 0 }",
               "size = { width = 100%% height = %d }" % h]

        def text(nm, x, y, wd, font, fmt="center"):
            return ["instantTextBoxType = {", 'name = "%s"' % nm, "position = { x = %d y = %d }" % (x, y), 'font = "%s"' % font,
                    'text = "%s_%s"' % (p, nm), "maxWidth = %d" % wd, "maxHeight = 20", "format = %s" % fmt,
                    "alwaystransparent = yes", "}"]
        trig, prop, eff = [], [], []
        for k, g in zip(idx, groups):
            x, i = x0 + (k - 1) * PITCH, g["ideology"]
            win += ["buttonType = {", 'name = "card%d"' % k, 'quadTextureSprite = "GFX_%s_card_%s"' % ("mapgen_struggle", i),
                    "position = { x = %d y = 6 }" % x, 'buttonText = ""', 'buttonFont = "hoi_16mbs"',
                    "pdx_tooltip = %s_card%d_tt" % (p, k), "clicksound = click_default", "}"]
            for nm, spr, ix, iy in (("logo%d" % k, "GFX_ideology_%s_group" % i, x + (CARD_W - 66) // 2, 32),
                                    ("meter%d" % k, "GFX_mapgen_struggle_meter", x + (CARD_W - METER_W) // 2, 122),
                                    ("chosen%d" % k, "GFX_mapgen_struggle_chosen", x, 6)):
                win += ["iconType = {", 'name = "%s"' % nm, 'spriteType = "%s"' % spr, "position = { x = %d y = %d }" % (ix, iy),
                        "alwaystransparent = yes", "}"]
            win += text("name%d" % k, x, 14, CARD_W, "hoi_16mbs") + text("level%d" % k, x, 102, CARD_W, "hoi_16mbs")
            eff += ["card%d_click = {" % k, "set_variable = { %s_chosen = %d }" % (p, k), "}"]
            trig += ["chosen%d_visible = { check_variable = { %s_chosen = %d } }" % (k, p, k)]
            prop += ["meter%d = { frame = %s_frame%d }" % (k, p, k)]
            loc += [("%s_name%d" % (p, k), name[k]), ("%s_level%d" % (p, k), "[%s_level_of_%d]" % (p, k))]
            tip = "§H%s§!: [?%s_d%d|0] of 100 danger\\nClick to choose this group." % (name[k], p, k)
            if g.get("spirit"):
                tip += "\\n\\n§H%s§!: a national spirit from %d danger on. It grows with the danger." % (
                    g["spirit"]["name"], int(g["spirit"].get("from", SUBDUED + 1)))
            loc.append(("%s_card%d_tt" % (p, k), tip))
            texts += ["defined_text = {", "name = %s_level_of_%d" % (p, k)]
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
        texts += ["defined_text = {", "name = %s_chosen_name" % p]
        for k in idx:
            texts += ["text = {", "trigger = { check_variable = { %s_chosen = %d } }" % (p, k), "localization_key = %s_name%d" % (p, k), "}"]
        texts.append("}")
        loc += [(p + "_dangerous_text", "Dangerous groups: §Y[?%s_dangerous|0]§! (needs exactly 1)" % p),
                (p + "_subdued_text", "Subdued groups: §Y[?%s_subdued|0]§! (needs %d)" % (p, n - 1)),
                (p + "_chosen_text", "Chosen group: §Y[%s_chosen_name]§!" % p),
                (p + "_over_text", "§7The streets are quiet.§! One group is left standing.")]
        sprites += [g["ideology"] for g in groups if g["ideology"] not in sprites]

    loc += [("mapgen_struggle_level_%s" % k, "§%s%s§!" % (c, t)) for k, t, c, _ in LEVELS]
    spr = ["spriteTypes = {"]
    for i in sprites:
        spr += ["spriteType = {", 'name = "GFX_mapgen_struggle_card_%s"' % i,
                'texturefile = "gfx/interface/mapgen_struggle/card_%s.dds"' % i, 'effectFile = "gfx/FX/buttonstate.lua"', "}"]
    spr += ["spriteType = {", 'name = "GFX_mapgen_struggle_chosen"', 'texturefile = "gfx/interface/mapgen_struggle/chosen.dds"', "}",
            "spriteType = {", 'name = "GFX_mapgen_struggle_meter"', 'texturefile = "gfx/interface/mapgen_struggle/meter.dds"',
            "noOfFrames = 101", "}", "}"]
    f = lambda *a: os.path.join(out, *a)
    write_text(f("common", "decisions", "categories", "mapgen_struggle.txt"), _script(cats))
    write_text(f("common", "decisions", "mapgen_struggle.txt"), _script(deco))
    write_text(f("common", "scripted_guis", "mapgen_struggle.txt"), _script(["scripted_gui = {"] + guis + ["}"]))
    write_text(f("common", "scripted_effects", "mapgen_struggle.txt"), _script(effects))
    write_text(f("common", "scripted_localisation", "mapgen_struggle.txt"), _script(texts))
    write_text(f("common", "on_actions", "mapgen_struggle.txt"), _script(["on_actions = {"] + weekly + ["}"]))
    if dyn:
        write_text(f("common", "dynamic_modifiers", "mapgen_struggle.txt"), _script(dyn))
    write_text(f("interface", "mapgen_struggle.gui"), _script(["guiTypes = {"] + windows + ["}"]))
    write_text(f("interface", "mapgen_struggle.gfx"), _script(spr))
    return loc, startup
