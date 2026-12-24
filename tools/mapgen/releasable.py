"""Countries that do not exist at the start but have cores, so they can be released (effect release = TAG, the
release menu or a peace treaty). Part "releasables" of the scenario:

  {"name": "Norheim", "long": "Free State of Norheim", "adjective": "Norse", "capital": "Borgen",
   "states": ["Borgen", "Ulvvern"], "colour": [110, 150, 185], "flag": [[...], [...], [...]], "flag_style": "cross",
   "ideology": "neutrality", "support": {...}, "names": {"communism": "Norse People's Republic"},
   "male": [...], "female": [...], "surnames": [...]}

names: the full name under an ideology (else long). The owner keeps its own cores."""
import os
import random

from . import history
from .names import make_tags

TEMPLATE = ("division_template = {\n\tname = \"Infantry Division\"\n\tregiments = {\n%s\t}\n}\n"
            % "".join("\t\tinfantry = { x = %d y = %d }\n" % (x, y) for x in range(3) for y in range(3)))


def add_tags(items, tags, taken, resolver, norm):
    """Gives each country a free tag and makes its name known to the other parts. Returns the tags."""
    new = make_tags([it["name"] for it in items], set(taken) | set(tags))
    for it, tag in zip(items, new):
        for n in (it["name"], it.get("long"), tag):
            if n:
                resolver.country.setdefault(norm(n), tag)
    return new


def write(out, items, new_tags, R, names, game, year, file_name, write_text, write_bytes, error):
    """Returns (localisation pairs, {state: [history lines]})."""
    ideos = history.IDEOLOGIES + tuple(sorted(set(names["ideology"]) - set(history.IDEOLOGIES)))
    techs = "".join("\t%s = 1\n" % t for t in history.starting_techs(game))
    loc, cores, tag_lines, people = [], {}, [], []
    for it, tag in zip(items, new_tags):
        name, long, adj = it["name"], it.get("long") or it["name"], it.get("adjective") or it["name"]
        fname, states = file_name(name), R.states(it["states"])
        capital = R.states([it["capital"]])[0]
        if capital not in states:
            raise error("scenario: releasables: the capital of %r is not one of its states" % name)
        ruling = it.get("ideology", "neutrality")
        support = it.get("support") or {i: 100 - 5 * (len(ideos) - 1) if i == ruling else 5 for i in ideos}
        for i in list(support) + [ruling] + list(it.get("names", {})):
            if i not in ideos:
                raise error("scenario: releasables: no ideology %r (%s)" % (i, ", ".join(ideos)))
        if sum(support.values()) != 100:
            raise error("scenario: releasables: the support of %r adds up to %s, not 100" % (name, sum(support.values())))
        for st in states:
            cores.setdefault(st, []).append("add_core_of = %s" % tag)
        colour = tuple(it.get("colour", (128, 128, 128)))
        tag_lines.append('%s = "countries/%s.txt"\n' % (tag, fname))
        write_text(os.path.join(out, "common", "countries", fname + ".txt"),
                   "graphical_culture = western_european_gfx\ngraphical_culture_2d = western_european_2d\n"
                   "color = { %d %d %d }\n" % colour)
        write_text(os.path.join(out, "history", "countries", "%s - %s.txt" % (tag, fname)),
                   "capital = %d\noob = \"%s_%s\"\nset_research_slots = 3\nset_technology = {\n%s}\n"
                   "set_politics = {\n\truling_party = %s\n\tlast_election = \"%d.1.1\"\n\telection_frequency = 48\n"
                   "\telections_allowed = %s\n}\nset_popularities = {\n%s}\n"
                   % (capital, tag, year, techs, ruling, int(year) - 4, "yes" if ruling == "democratic" else "no",
                      "".join("\t%s = %d\n" % (i, support.get(i, 0)) for i in ideos)))
        write_text(os.path.join(out, "history", "units", "%s_%s.txt" % (tag, year)), TEMPLATE)
        for ideo in ("",) + ideos:
            full, k = it.get("names", {}).get(ideo, long), tag + ("_" + ideo if ideo else "")
            loc += [(k, full), (k + "_DEF", "the " + full if full != name else full), (k + "_ADJ", adj)]
        flag = it.get("flag")
        paint = history.flag_painter(random.Random(tag), colour, [tuple(x) for x in flag] if flag else None, it.get("flag_style"))
        for size, (w, h) in (("", (82, 52)), ("medium", (41, 26)), ("small", (10, 7))):
            write_bytes(os.path.join(out, "gfx", "flags", size, tag + ".tga"), history.tga(w, h, lambda x, y: paint(x, y, w, h)))
        if it.get("surnames"):
            row = lambda key: " ".join('"%s"' % n for n in it.get(key) or it["surnames"])
            people.append("%s = {\n\tmale = { names = { %s } }\n\tfemale = { names = { %s } }\n\tsurnames = { %s }\n"
                          "\tcallsigns = { Alpha Bravo Delta Echo Falcon }\n}\n" % (tag, row("male"), row("female"), row("surnames")))
    write_text(os.path.join(out, "common", "country_tags", "mapgen_releasables.txt"), "".join(tag_lines))
    if people:
        write_text(os.path.join(out, "common", "names", "mapgen_releasables.txt"), "".join(people))
    return loc, cores
