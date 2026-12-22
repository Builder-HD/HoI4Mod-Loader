"""The scenario part "reparations": a debt to several countries, paid off on a decision screen of its own.

  {"country": "Lentia", "name": "War Reparations", "desc": "...", "picture": "generic_economic_crisis",
   "to": ["Oursaine", "Aeria"], "modifiers": {"consumer_goods_factor": 0.85},
   "payment": {"cost": 20, "percent": 10, "days": 30, "modifiers": {"consumer_goods_factor": 0.1}}}

The country owes 100% to each country in "to" (2 to 6). "name" is a national spirit (a dynamic modifier): its
modifiers are at full strength while everything is owed and shrink with the total debt. A payment costs political
power and takes "percent" off the debt to the chosen country; its own modifiers last for "days", and the same
country can be paid again after that. While at war with a country, the debt to it can be dropped for free. The
debt to a country that no longer exists lapses. The spirit and the screen end when nothing is owed.

The screen looks like the one of struggle.py: a card for every country, with its flag from the mod."""
import os

from PIL import Image

from . import dds
from .struggle import CARD_H, CARD_W, METER_W, PITCH, _num, _script, draw_card, draw_chosen, draw_meter, icon, text_box

DIR = "gfx/interface/mapgen_reparations"


def write(out, items, resolve, key, names, write_text, error):
    """items: the setting. resolve: country name -> tag. names: tag -> short name. Returns (localisation, start-up effects)."""
    loc, startup = [], []
    deco, cats, guis, windows, effects, texts, weekly, dyn, ideas = [], [], [], [], [], [], [], [], []
    d = os.path.join(out, *DIR.split("/"))
    os.makedirs(d, exist_ok=True)
    dds.write(os.path.join(d, "chosen.dds"), draw_chosen(), "BGRA")
    dds.write(os.path.join(d, "meter.dds"), draw_meter(lambda k: (239, 90, 70) if k > 66 else (238, 154, 77) if k > 33 else (127, 192, 109)), "BGRA")
    sprites = []
    for it in items:
        tag, p = resolve(it["country"]), key("reparations " + it["name"] + " " + resolve(it["country"]))
        to = [resolve(c) for c in it["to"]]
        n = len(to)
        if not 2 <= n <= 6 or len(set(to)) != n or tag in to:
            raise error("scenario: reparations %r: 2 to 6 different other countries" % it["name"])
        pay = {"cost": 20, "percent": 10, "days": 30, "modifiers": {}, **it.get("payment", {})}
        idx = range(1, n + 1)
        m = p + "_spirit"
        loc += [(p, it["name"]), (p + "_desc", it.get("desc", "")), (m, it["name"]), (m + "_desc", it.get("desc", ""))]

        e = ["%s_update = {" % p, "set_variable = { %s_total = 0 }" % p]
        for k, t in zip(idx, to):
            v = "%s_owed%d" % (p, k)
            e += ["if = {", "limit = { NOT = { country_exists = %s } }" % t, "set_variable = { %s = 0 }" % v, "}",
                  "clamp_variable = { var = %s min = 0 max = 100 }" % v, "set_variable = { %s_frame%d = %s }" % (p, k, v),
                  "add_to_variable = { %s_frame%d = 1 }" % (p, k), "add_to_variable = { %s_total = %s }" % (p, v)]
        e.append("divide_variable = { %s_total = %d }" % (p, n))
        dyn += ["%s = {" % m, "enable = { always = yes }", "icon = GFX_idea_%s" % it.get("picture", "generic_economic_crisis")]
        for mod, full in it["modifiers"].items():
            w = "%s_%s" % (m, mod)
            dyn.append("%s = %s" % (mod, w))
            e += ["set_variable = { %s = %s_total }" % (w, p), "multiply_variable = { %s = %s }" % (w, _num(full)), "divide_variable = { %s = 100 }" % w]
        dyn.append("}")
        first_mod, full = list(it["modifiers"].items())[0]
        has = "has_dynamic_modifier = { modifier = %s }" % m
        e += ["if = {", "limit = {", "check_variable = { %s_total > 0 }" % p, "NOT = { %s }" % has, "}", "add_dynamic_modifier = { modifier = %s }" % m, "}",
              "if = {", "limit = {", "check_variable = { %s_total = 0 }" % p, has, "}", "remove_dynamic_modifier = { modifier = %s }" % m,
              "set_country_flag = %s_over" % p, "set_country_flag = { flag = %s_over_recent days = 30 value = 1 }" % p, "}",
              "force_update_dynamic_modifier = yes", "}"]
        effects += e
        startup += ["%s = {" % tag] + ["set_variable = { %s_owed%d = 100 }" % (p, k) for k in idx] + [
            "set_variable = { %s_c = 1 }" % p, "%s_update = yes" % p, "}"]

        # Every week: lapsed debts, and the AI looks at a country it owes to (one it is at war with first).
        weekly += ["on_weekly_%s = {" % tag, "effect = {", "if = {", "limit = { NOT = { has_country_flag = %s_over } }" % p, "%s_update = yes" % p,
                   "if = {", "limit = { is_ai = yes }"]
        for war in (False, True):
            for k, t in zip(idx, to):
                weekly += ["if = {", "limit = {", "check_variable = { %s_owed%d > 0 }" % (p, k),
                           "has_war_with = %s" % t if war else "NOT = { has_country_flag = %s_paid%d }" % (p, k), "}", "set_variable = { %s_c = %d }" % (p, k), "}"]
        weekly += ["}", "}", "}", "}"]

        running = "NOT = { has_country_flag = %s_over }" % p
        cats += ["%s = {" % p, "icon = generic_economy", "priority = 190", "scripted_gui = %s_ui" % p, "allowed = { original_tag = %s }" % tag,
                 "visible = {", "OR = {", running, "has_country_flag = %s_over_recent" % p, "}", "}", "visible_when_empty = yes", "}"]
        owed, unpaid, war = ["OR = {"], ["OR = {"], ["OR = {"]
        paid, drop = [], []
        for k, t in zip(idx, to):
            is_k = "check_variable = { %s_c = %d }" % (p, k)
            left = "check_variable = { %s_owed%d > 0 }" % (p, k)
            owed += ["AND = {", is_k, left, "}"]
            unpaid += ["AND = {", is_k, "NOT = { has_country_flag = %s_paid%d }" % (p, k), "}"]
            war += ["AND = {", is_k, left, "has_war_with = %s" % t, "}"]
            i = "%s_payment%d" % (p, k)
            loc += [(i, "Reparations Payment: %s" % names[t]), (i + "_desc", "Trains full of goods leave the country.")]
            ideas += ["%s = {" % i, "picture = %s" % it.get("picture", "generic_economic_crisis"), "allowed = { always = no }", "removal_cost = -1",
                      "modifier = {"] + ["%s = %s" % (x, _num(y)) for x, y in pay["modifiers"].items()] + ["}", "}"]
            paid += ["if = {", "limit = { %s }" % is_k, "subtract_from_variable = { %s_owed%d = %d }" % (p, k, pay["percent"]),
                     "set_country_flag = { flag = %s_paid%d days = %d value = 1 }" % (p, k, pay["days"]),
                     "add_timed_idea = { idea = %s days = %d }" % (i, pay["days"]), "}"]
            drop += ["if = {", "limit = { %s }" % is_k, "set_variable = { %s_owed%d = 0 }" % (p, k), "}"]
        owed, unpaid, war = owed + ["}"], unpaid + ["}"], war + ["}"]
        q, z = p + "_pay", p + "_drop"
        burden = "".join("\\n%s: §R%+d%%§! for %d days" % ({"consumer_goods_factor": "Consumer goods"}.get(x, x), round(y * 100), pay["days"])
                         for x, y in pay["modifiers"].items())
        loc += [(q, "Pay [%s_chosen_name]" % p), (q + "_desc", "One more shipment, one line less on the bill."),
                (q + "_tt", "Debt to [%s_chosen_name]: §G-%d%%§!%s" % (p, pay["percent"], burden)),
                (q + "_cool_tt", "[%s_chosen_name] was not paid in the last %d days" % (p, pay["days"])),
                (z, "Illegally drop the reparations to [%s_chosen_name]" % p), (z + "_desc", "We are at war with them. Let them come and collect."),
                (z + "_tt", "Debt to [%s_chosen_name]: §Gnothing left§!" % p)]
        deco += ["%s = {" % p, "%s = {" % q, "icon = generic_fundraising", "cost = %d" % pay["cost"], "days_re_enable = 0", "visible = {", running] + owed + ["}",
                 "available = {", "custom_trigger_tooltip = {", "tooltip = %s_cool_tt" % q] + unpaid + ["}", "}", "complete_effect = {",
                 "custom_effect_tooltip = %s_tt" % q, "hidden_effect = {"] + paid + ["%s_update = yes" % p, "}", "}", "ai_will_do = { base = 5 }", "}",
                 "%s = {" % z, "icon = generic_break_treaty", "cost = 0", "days_re_enable = 0", "visible = {", running] + war + ["}", "complete_effect = {",
                 "custom_effect_tooltip = %s_tt" % z, "hidden_effect = {"] + drop + ["%s_update = yes" % p, "}", "}", "ai_will_do = { base = 100 }", "}", "}"]

        # The screen.
        x0 = (502 - (n * PITCH - (PITCH - CARD_W))) // 2
        win = ["containerWindowType = {", 'name = "%s_window"' % p, "position = { x = 0 y = 0 }", "size = { width = 100%% height = %d }" % (CARD_H + 66)]
        trig, prop, eff = [], [], []
        texts += ["defined_text = {", "name = %s_chosen_name" % p]
        for k in idx:
            texts += ["text = {", "trigger = { check_variable = { %s_c = %d } }" % (p, k), "localization_key = %s_name%d" % (p, k), "}"]
        texts.append("}")
        for k, t in zip(idx, to):
            x = x0 + (k - 1) * PITCH
            if t not in sprites:
                sprites.append(t)
                im = draw_card((168, 138, 74))
                with Image.open(os.path.join(out, "gfx", "flags", t + ".tga")) as f:
                    flag = f.convert("RGBA").resize((66, 42), Image.LANCZOS)
                im.paste((11, 14, 14, 255), (5, 43, 73, 87))
                im.paste(flag, (6, 44), flag)
                dds.write(os.path.join(d, "card_%s.dds" % t), im, "BGRA")
            win += ["buttonType = {", 'name = "card%d"' % k, 'quadTextureSprite = "GFX_mapgen_reparations_card_%s"' % t,
                    "position = { x = %d y = 6 }" % x, 'buttonText = ""', 'buttonFont = "hoi_16mbs"', "pdx_tooltip = %s_card%d_tt" % (p, k),
                    "clicksound = click_default", "}"]
            win += icon("meter%d" % k, "GFX_mapgen_reparations_meter", x + (CARD_W - METER_W) // 2, 124) + icon("chosen%d" % k, "GFX_mapgen_reparations_chosen", x, 6)
            win += text_box(p, "name%d" % k, x, 18, CARD_W, "hoi_16mbs") + text_box(p, "state%d" % k, x, 102, CARD_W, "hoi_16mbs")
            eff += ["card%d_click = {" % k, "set_variable = { %s_c = %d }" % (p, k), "}"]
            trig.append("chosen%d_visible = { check_variable = { %s_c = %d } }" % (k, p, k))
            prop.append("meter%d = { frame = %s_frame%d }" % (k, p, k))
            loc += [("%s_name%d" % (p, k), names[t]), ("%s_state%d" % (p, k), "[%s_state_of_%d]" % (p, k)),
                    ("%s_owes%d" % (p, k), "§Y[?%s_owed%d|0]%%§!" % (p, k)),
                    ("%s_card%d_tt" % (p, k), "§H%s§!: we still owe §Y[?%s_owed%d|0]%%§!\\nClick to choose this country." % (names[t], p, k))]
            texts += ["defined_text = {", "name = %s_state_of_%d" % (p, k), "text = {", "trigger = { check_variable = { %s_owed%d = 0 } }" % (p, k),
                      "localization_key = mapgen_reparations_settled", "}", "text = {", "localization_key = %s_owes%d" % (p, k), "}", "}"]
        y = CARD_H + 14
        for nm, yy, fnt in (("total_text", y, "hoi_16mbs"), ("over_text", y + 22, "hoi_18mbs"), ("chosen_text", y + 22, "hoi_18mbs")):
            win += text_box(p, nm, x0, yy, 486, fnt, "left")
        windows += win + ["}"]
        trig += ["over_text_visible = { has_country_flag = %s_over }" % p, "chosen_text_visible = { %s }" % running]
        guis += ["%s_ui = {" % p, "context_type = decision_category", 'window_name = "%s_window"' % p, "effects = {"] + eff + [
            "}", "triggers = {"] + trig + ["}", "properties = {"] + prop + ["}", "ai_enabled = { always = no }", "}"]
        loc += [(p + "_total_text", "Still owed in all: §Y[?%s_total|0]%%§!   Consumer goods: §R[?%s_%s|+%%0]§!" % (p, m, first_mod)
                 if first_mod == "consumer_goods_factor" else "Still owed in all: §Y[?%s_total|0]%%§!" % p),
                (p + "_chosen_text", "Chosen country: §Y[%s_chosen_name]§!" % p), (p + "_over_text", "§7Nothing is owed any more.§!")]

    loc.append(("mapgen_reparations_settled", "§7Settled§!"))
    spr = ["spriteTypes = {"]
    for t in sprites:
        spr += ["spriteType = {", 'name = "GFX_mapgen_reparations_card_%s"' % t, 'texturefile = "%s/card_%s.dds"' % (DIR, t), 'effectFile = "gfx/FX/buttonstate.lua"', "}"]
    spr += ["spriteType = {", 'name = "GFX_mapgen_reparations_chosen"', 'texturefile = "%s/chosen.dds"' % DIR, "}",
            "spriteType = {", 'name = "GFX_mapgen_reparations_meter"', 'texturefile = "%s/meter.dds"' % DIR, "noOfFrames = 101", "}", "}"]
    for path, lines in ((("common", "decisions", "categories"), cats), (("common", "decisions"), deco), (("common", "scripted_guis"), ["scripted_gui = {"] + guis + ["}"]),
                        (("common", "scripted_effects"), effects), (("common", "scripted_localisation"), texts), (("common", "on_actions"), ["on_actions = {"] + weekly + ["}"]),
                        (("common", "dynamic_modifiers"), dyn), (("common", "ideas"), ["ideas = {", "country = {"] + ideas + ["}", "}"])):
        write_text(os.path.join(out, *path, "mapgen_reparations.txt"), _script(lines))
    write_text(os.path.join(out, "interface", "mapgen_reparations.gui"), _script(["guiTypes = {"] + windows + ["}"]))
    write_text(os.path.join(out, "interface", "mapgen_reparations.gfx"), _script(spr))
    return loc, startup
