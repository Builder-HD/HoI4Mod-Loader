"""The scenario part "foreign_aid": a country asks others with its ideology for help.

  {"country": "Lentia", "name": "Foreign Aid", "desc": "...", "ideology": "neutrality", "in_civil_war": true,
   "cost": 25, "days": 90, "count": 2, "guns": 500, "manpower": 200, "template": {a template, see army.py}}

A decision for every country with the ideology ("in_civil_war": only while the asking country, still of that ideology,
is in one). The asked country gets an event and sends "count" divisions, or guns and manpower, or nothing: the better its
opinion of the asking country, the more it helps (ODDS). It can be asked again after "days"."""
import os

from . import army
from .struggle import _script

# Opinion from (None: any less), chances in percent: divisions, guns, nothing.
ODDS = ((None, 1, 4, 95), (-25, 5, 20, 75), (0, 15, 35, 50), (25, 30, 45, 25), (50, 50, 40, 10))


def write(out, items, resolve, key, write_text, error):
    """Returns the localisation."""
    loc, cats, deco, events = [], [], [], ["add_namespace = mapgen_aid"]
    for number, it in enumerate(items):
        tag, p, t = resolve(it["country"]), key("aid " + it["name"] + " " + resolve(it["country"])), it["template"]
        i, n, ev = it["ideology"], it.get("count", 2), lambda k: "mapgen_aid.%d" % (number * 10 + k)
        when = ["tag = %s" % tag, "has_government = %s" % i] + (["has_civil_war = yes"] if it.get("in_civil_war", True) else [])
        q = p + "_ask"
        cats += ["%s = {" % p, "icon = generic_foreign_policy", "priority = 180", "allowed = { original_tag = %s }" % tag, "visible = {"] + when + ["}", "}"]
        deco += ["%s = {" % p, "%s = {" % q, "icon = generic_army_support", "cost = %d" % it.get("cost", 25), "days_re_enable = 0",
                 "target_root_trigger = {"] + when + ["}", "target_trigger = {", "FROM = {", "NOT = { original_tag = %s }" % tag,
                 "has_government = %s" % i, "has_capitulated = no", "NOT = { has_war_with = ROOT }", "}", "}", "visible = {"] + when + ["}",
                 "available = {", "custom_trigger_tooltip = {", "tooltip = %s_wait_tt" % p, "FROM = { NOT = { has_country_flag = %s_asked } }" % p, "}", "}",
                 "complete_effect = {", "custom_effect_tooltip = %s_tt" % q, "hidden_effect = {", "FROM = {",
                 "set_country_flag = { flag = %s_asked days = %d value = 1 }" % (p, it.get("days", 90)), "country_event = { id = %s days = 2 }" % ev(1),
                 "}", "}", "}", "ai_will_do = { base = 1 }", "}", "}"]
        rows = "\\n".join("%s: §G%d%%§! / §Y%d%%§! / §R%d%%§!" % ("Opinion below %d" % ODDS[1][0] if o is None else "Opinion %d or more" % o, a, b, c)
                          for o, a, b, c in reversed(ODDS))
        loc += [(p, it["name"]), (p + "_desc", it.get("desc", "")), (q, "[FROM.GetFlag] Ask [FROM.GetNameDef] for aid"),
                (q + "_desc", "Our envoy leaves tonight, with a letter and a very short list of things we can offer in return."),
                (p + "_wait_tt", "They have not been asked in the last %d days" % it.get("days", 90)),
                (q + "_tt", "Their opinion of us: §Y[?FROM.opinion@%s|+0]§!\\nThey send §G%d divisions§!, §Y%d guns and %d men§!, or §Rnothing§!:\\n%s"
                 % (tag, n, it["guns"], it["manpower"], rows)),
                (ev(1) + ".t", "[FROM.GetNameDef] Asks for Aid"),
                (ev(1) + ".d", "An envoy of [FROM.GetNameDef] waits in the hall. There is war at home, the envoy says, and few friends are left. Anything would help."),
                (ev(1) + ".a", "Send the Foreign Legion."), (ev(1) + ".b", "Send guns and a few volunteers."), (ev(1) + ".c", "Send our best wishes.")]
        events += ["country_event = {", "id = %s" % ev(1), "title = %s.t" % ev(1), "desc = %s.d" % ev(1), "picture = GFX_report_event_generic_handshake",
                   "is_triggered_only = yes"]
        for c, z in zip("abc", (1, 2, 3)):
            events += ["option = {", "name = %s.%s" % (ev(1), c), "ai_chance = {", "base = 1"]
            for j, row in enumerate(ODDS):
                events += ["modifier = {", "factor = %d" % row[z]]
                if row[0] is not None:
                    events.append("has_opinion = { target = FROM value > %d }" % (row[0] - 1))
                if j + 1 < len(ODDS):
                    events.append("NOT = { has_opinion = { target = FROM value > %d } }" % (ODDS[j + 1][0] - 1))
                events.append("}")
            events += ["}", "FROM = { country_event = { id = %s days = 1 } }" % ev(z + 1), "}"]
        events.append("}")
        unit = army.create(t["name"], "ROOT", n, 0.3)
        gifts = ((2, "The Foreign Legion Arrives", "[FROM.GetNameDef] has sent soldiers. They step off the train with foreign badges and rifles of their own, and ask where the front is.",
                  "generic_army", "Show them the way.", "§G%d %ss§! join our army." % (n, t["name"]),
                  ["if = {", "limit = { NOT = { has_template = \"%s\" } }" % t["name"]] + army.template(t) + ["}", "if = {", "limit = { capital_scope = { is_controlled_by = ROOT } }",
                   "capital_scope = {"] + unit + ["}", "}", "else = {", "random_owned_controlled_state = {"] + unit + ["}", "}"], []),
                 (3, "Crates from Abroad", "[FROM.GetNameDef] will not send its army, but a goods train has crossed the border at night. The crates are marked as farm tools.",
                  "generic_handshake", "Strange farm tools.", "", [],
                  ["add_equipment_to_stockpile = { type = infantry_equipment amount = %d }" % it["guns"], "add_manpower = %d" % it["manpower"]]),
                 (4, "Best Wishes", "[FROM.GetNameDef] has answered our letter. It is polite, it is long, and it promises nothing.",
                  "generic_sign_treaty2", "We are on our own.", "They send §Rnothing§!.", [], []))
        for z, title, desc, pic, nm, tip, hide, show in gifts:
            v = ev(z)
            loc += [(v + ".t", title), (v + ".d", desc), (v + ".a", nm)] + ([(v + ".a_tt", tip)] if tip else [])
            events += ["country_event = {", "id = %s" % v, "title = %s.t" % v, "desc = %s.d" % v, "picture = GFX_report_event_%s" % pic, "is_triggered_only = yes",
                       "option = {", "name = %s.a" % v] + (["custom_effect_tooltip = %s.a_tt" % v] if tip else []) + show + (
                       ["hidden_effect = {"] + hide + ["}"] if hide else []) + ["}", "}"]
    for path, lines in ((("common", "decisions", "categories"), cats), (("common", "decisions"), deco), (("events",), events)):
        write_text(os.path.join(out, *path, "mapgen_foreign_aid.txt"), _script(lines))
    return loc
