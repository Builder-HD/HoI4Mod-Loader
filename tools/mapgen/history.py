"""History and common files: states, countries, units, bookmark, names, flags, localisation."""
import glob
import os
import re
import struct

from . import config
from .geography import LAND, TERRAINS

# State categories by number of provinces (vanilla common/state_category).
CATEGORIES = ((1, "small_island"), (3, "rural"), (6, "town"), (10, "large_town"), (16, "city"), (99999, "large_city"))
IDEOLOGIES = ("democratic", "fascism", "communism", "neutrality")
TERRAIN_MANPOWER = {"plains": 1.0, "forest": 0.7, "hills": 0.7, "mountain": 0.35, "desert": 0.2, "jungle": 0.4,
                    "marsh": 0.4, "urban": 4.0}


def tga(w, h, pixel):
    """A 32-bit uncompressed TGA (bottom-up), pixel(x, y from the top) -> (r, g, b)."""
    px = bytearray()
    for y in range(h - 1, -1, -1):
        for x in range(w):
            r, g, b = pixel(x, y)
            px += bytes((b, g, r, 255))
    return struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, w, h, 32, 8) + bytes(px)


def flag_painter(rng, colour):
    """A simple flag: stripes (horizontal or vertical), a cross, or a disc on a field."""
    r, g, b = colour
    other = [tuple(rng.randrange(30, 240) for _ in range(3)) for _ in range(2)]
    style = rng.choice(("h3", "v3", "cross", "disc", "h2"))
    cols = [colour] + other

    def paint(x, y, w, h):
        u, v = (x + 0.5) / w, (y + 0.5) / h
        if style == "h3":
            return cols[min(2, int(v * 3))]
        if style == "v3":
            return cols[min(2, int(u * 3))]
        if style == "h2":
            return cols[0] if v < 0.5 else cols[1]
        if style == "cross":
            return cols[1] if abs(u - 0.38) < 0.08 or abs(v - 0.5) < 0.12 else cols[0]
        dx, dy = (u - 0.5) * w / h, v - 0.5
        return cols[1] if dx * dx + dy * dy < 0.07 else cols[0]
    return paint


def write(out, game, s, prov, pol, pos, names, tags, write_text, write_bytes, rng):
    """Every history/common/localisation file of the new world. Returns the localisation lines."""
    states, country_of, countries = pol["states"], pol["country_of"], pol["countries"]
    vp = pos["vp"]
    coast = pos["coast"]
    terr_of = prov["terrain"]
    loc = ["l_english:"]
    loc_replace = ["l_english:"]
    capitals = pol["capitals"]
    date = s["start_date"]
    year = date.split(".")[0]

    # States.
    ports = {}  # country -> [(naval base level, province, state)]
    for k in range(1, len(states)):
        c = country_of[k]
        tag = tags[c]
        provs = states[k]
        cat = next(name for lim, name in CATEGORIES if len(provs) <= lim)
        man = int(sum(45000 * TERRAIN_MANPOWER[terr_of[p]] for p in provs) * rng.uniform(0.7, 1.3)) + 5000
        is_cap = capitals[c] == k
        if is_cap:
            cat = "city" if len(provs) < 10 else "large_city"
            man = int(man * 2.5)
        vpv = 15 if is_cap else rng.choice((1, 1, 1, 2, 3, 5))
        infra = 3 if is_cap else rng.choice((1, 2, 2, 3))
        ind = (3 if is_cap else rng.choice((0, 0, 1, 1, 2)))
        arms = (2 if is_cap else rng.choice((0, 0, 0, 1)))
        b = ["\t\t\tinfrastructure = %d" % infra]
        if ind:
            b.append("\t\t\tindustrial_complex = %d" % ind)
        if arms:
            b.append("\t\t\tarms_factory = %d" % arms)
        if is_cap:
            b.append("\t\t\tair_base = 3")
        port = vp[k] if vp[k] in coast else next((p for p in provs if p in coast), None)
        if port is not None and (is_cap or rng.random() < 0.3):
            level = 3 if is_cap else 1
            b.append("\t\t\t%d = {\n\t\t\t\tnaval_base = %d\n\t\t\t}" % (port, level))
            ports.setdefault(c, []).append((level, port, k))
        text = ("state={\n\tid=%d\n\tname=\"STATE_%d\"\n\tmanpower = %d\n\tstate_category = %s\n\n\thistory={\n"
                "\t\towner = %s\n\t\tadd_core_of = %s\n\t\tvictory_points = { %d %d }\n\t\tbuildings = {\n%s\n\t\t}\n\t}\n\n"
                "\tprovinces={\n\t\t%s\n\t}\n\n\tlocal_supplies=0.0\n}\n"
                % (k, k, man, cat, tag, tag, vp[k], vpv, "\n".join(b), " ".join(str(p) for p in provs)))
        write_text(os.path.join(out, "history", "states", "%d-%s.txt" % (k, names["states"][k])), text)
        loc_replace.append(' STATE_%d:0 "%s"' % (k, names["states"][k]))
        loc_replace.append(' VICTORY_POINTS_%d:0 "%s"' % (vp[k], names["cities"][k]))

    # Countries.
    techs = starting_techs(game)
    tag_lines = []
    bookmark = []
    names_txt = []
    by_size = sorted(range(len(countries)), key=lambda c: -len(countries[c]))
    for c, g in enumerate(countries):
        tag, name = tags[c], names["countries"][c]
        col = names["colours"][c]
        tag_lines.append('%s = "countries/%s.txt"' % (tag, name))
        write_text(os.path.join(out, "common", "countries", name + ".txt"),
                   "graphical_culture = western_european_gfx\ngraphical_culture_2d = western_european_2d\n"
                   "color = { %d %d %d }\n" % col)
        ideology = names["ideology"][c]
        pops = {i: 5 for i in IDEOLOGIES}
        pops[ideology] = 85
        write_text(os.path.join(out, "history", "countries", "%s - %s.txt" % (tag, name)),
                   "capital = %d\noob = \"%s_%s\"\nset_research_slots = 3\nset_convoys = 20\n"
                   "set_technology = {\n%s}\n"
                   "set_politics = {\n\truling_party = %s\n\tlast_election = \"%d.1.1\"\n"
                   "\telection_frequency = 48\n\telections_allowed = %s\n}\n"
                   "set_popularities = {\n%s}\n%s"
                   % (capitals[c], tag, year, "".join("\t%s = 1\n" % t for t in techs), ideology, int(year) - 4,
                      "yes" if ideology == "democratic" else "no",
                      "".join("\t%s = %d\n" % (i, pops[i]) for i in IDEOLOGIES),
                      navy(out, tag, year, c, g, ports, names, write_text)))
        cap_vp = vp[capitals[c]]
        ndiv = max(2, min(24, len(g) // 2 + 2))
        regs = "".join("\t\tinfantry = { x = 0 y = %d }\n\t\tinfantry = { x = 1 y = %d }\n\t\tinfantry = { x = 2 y = %d }\n"
                       % (y, y, y) for y in range(3))
        divs = "".join("\tdivision = {\n\t\tname = \"%d. Division\"\n\t\tlocation = %d\n\t\tdivision_template = \"Infantry Division\"\n"
                       "\t\tstart_experience_factor = 0.2\n\t}\n" % (i + 1, vp[g[i % len(g)]]) for i in range(ndiv))
        write_text(os.path.join(out, "history", "units", "%s_%s.txt" % (tag, year)),
                   "division_template = {\n\tname = \"Infantry Division\"\n\tregiments = {\n%s\t}\n}\n"
                   "units = {\n%s}\n" % (regs, divs))
        adj = names["adjectives"][c]
        for suffix, text in (("", name), ("_DEF", name), ("_ADJ", adj)):
            loc.append(' %s%s:0 "%s"' % (tag, suffix, text))
            for ideo in IDEOLOGIES:
                loc.append(' %s_%s%s:0 "%s"' % (tag, ideo, suffix, text))
        loc.append(' %s_MAPGEN_DESC:0 "%s, %d states."' % (tag, name, len(g)))
        paint = flag_painter(rng, col)
        for size, (fw, fh) in (("", (82, 52)), ("medium", (41, 26)), ("small", (10, 7))):
            write_bytes(os.path.join(out, "gfx", "flags", size, tag + ".tga"), tga(fw, fh, lambda x, y: paint(x, y, fw, fh)))
        names_txt.append("%s = {\n\tmale = { names = { %s } }\n\tfemale = { names = { %s } }\n\tsurnames = { %s }\n"
                         "\tcallsigns = { Alpha Bravo Delta Echo Falcon }\n}\n"
                         % (tag, " ".join(names["people"][c]["male"]), " ".join(names["people"][c]["female"]),
                            " ".join(names["people"][c]["surnames"])))
    for c in by_size[:min(len(countries), 7)]:
        bookmark.append('\t\t"%s" = {\n\t\t\thistory = "%s_MAPGEN_DESC"\n\t\t\tideology = %s\n\t\t\tideas = { }\n'
                        '\t\t\tfocuses = { }\n\t\t}\n' % (tags[c], tags[c], names["ideology"][c]))
    prefix = "mapgen"
    write_text(os.path.join(out, "common", "country_tags", "%s_countries.txt" % prefix), "\n".join(tag_lines) + "\n")
    write_text(os.path.join(out, "common", "names", "%s_names.txt" % prefix), "".join(names_txt))
    write_text(os.path.join(out, "common", "bookmarks", "%s.txt" % prefix),
               "bookmarks = {\n\tbookmark = {\n\t\tname = \"MAPGEN_BOOKMARK_NAME\"\n\t\tdesc = \"MAPGEN_BOOKMARK_DESC\"\n"
               "\t\tdate = %s\n\t\tpicture = \"GFX_select_date_1936\"\n\t\tdefault_country = \"%s\"\n\t\tdefault = yes\n%s"
               "\t\t\"---\" = {\n\t\t\thistory = \"MAPGEN_BOOKMARK_DESC\"\n\t\t}\n\t}\n}\n"
               % (date, tags[by_size[0]], "".join(bookmark)))
    loc.append(' MAPGEN_BOOKMARK_NAME:0 "%s"' % names["world"])
    loc.append(' MAPGEN_BOOKMARK_DESC:0 "A generated world: %d countries, %d states."' % (len(countries), len(states) - 1))

    # Vanilla's countries: only a capital (they own nothing here, so they do not exist).
    for path in glob.glob(os.path.join(game, "history", "countries", "*.txt")):
        write_text(os.path.join(out, "history", "countries", os.path.basename(path)), "capital = 1\n")

    # Strategic regions' and continents' names.
    for r, reg in enumerate(pol["regions"]):
        loc_replace.append(' STRATEGICREGION_%d:0 "%s"' % (r + 1, names["regions"][r]))
    for c in range(1, pol["continents"] + 1):
        key, name = config.continent_key(c), names["continents"][c]
        loc_replace.append(' %s:0 "%s"' % (key, name))
        loc_replace.append(' %s_adj:0 "%s"' % (key, name))
    write_text(os.path.join(out, "localisation", "english", "%s_l_english.yml" % prefix), "\n".join(loc) + "\n", bom=True)
    write_text(os.path.join(out, "localisation", "english", "replace", "%s_map_l_english.yml" % prefix),
               "\n".join(loc_replace) + "\n", bom=True)


# A navy of destroyers, as vanilla's Romania: with Man the Guns a ship_hull_light_1 variant created in the
# country's history, without it destroyer_1. Each gets its own naval OOB file, picked with has_dlc.
NAVY_TECHS_MTG = ("basic_naval_mines", "early_ship_hull_light", "basic_battery", "basic_torpedo", "basic_depth_charges")
NAVY_TECHS_LEGACY = ("early_destroyer",)
DD_VARIANT = """	create_equipment_variant = {
		name = "Mapgen Destroyer"
		type = ship_hull_light_1
		parent_version = 0
		modules = {
			fixed_ship_battery_slot = ship_light_battery_1
			fixed_ship_anti_air_slot = ship_anti_air_1
			fixed_ship_fire_control_system_slot = ship_fire_control_system_0
			fixed_ship_radar_slot = empty
			fixed_ship_engine_slot = light_ship_engine_1
			fixed_ship_torpedo_slot = ship_torpedo_1
			mid_1_custom_slot = ship_mine_layer_1
			rear_1_custom_slot = empty
		}
	}
"""


def navy(out, tag, year, c, states_of_country, ports, names, write_text):
    """Writes the country's naval OOB files (none without a naval base) and returns the history lines."""
    if c not in ports:
        return ""
    level, port, k = max(ports[c])
    count = max(2, min(10, len(states_of_country) // 3 + 1))
    cities = [names["cities"][st] for st in states_of_country]
    fleet_name = "%s Fleet" % names["adjectives"][c]
    for kind, equip in (("mtg", 'ship_hull_light_1 = { amount = 1 owner = %s version_name = "Mapgen Destroyer" }' % tag),
                        ("legacy", "destroyer_1 = { amount = 1 owner = %s }" % tag)):
        ships = "".join('\t\t\tship = { name = "%s" definition = destroyer equipment = { %s } }\n'
                        % (cities[i % len(cities)] + ("" if i < len(cities) else " %d" % (i // len(cities) + 1)), equip)
                        for i in range(count))
        write_text(os.path.join(out, "history", "units", "%s_%s_naval_%s.txt" % (tag, year, kind)),
                   "units = {\n\tfleet = {\n\t\tname = \"%s\"\n\t\tnaval_base = %d\n\t\ttask_force = {\n"
                   "\t\t\tname = \"%s\"\n\t\t\tlocation = %d\n%s\t\t}\n\t}\n}\n"
                   % (fleet_name, port, fleet_name, port, ships.replace("\t\t\tship", "\t\t\tship")))
    return ("if = {\n\tlimit = { has_dlc = \"Man the Guns\" }\n\tset_technology = {\n%s\t}\n%s"
            "\tset_naval_oob = \"%s_%s_naval_mtg\"\n"
            "\telse = {\n\t\tset_technology = {\n%s\t\t}\n\t\tset_naval_oob = \"%s_%s_naval_legacy\"\n\t}\n}\n"
            % ("".join("\t\t%s = 1\n" % t for t in NAVY_TECHS_MTG), DD_VARIANT, tag, year,
               "".join("\t\t\t%s = 1\n" % t for t in NAVY_TECHS_LEGACY), tag, year))


def starting_techs(game):
    """A small vanilla country's 1936 technologies (Hungary's), else a basic list."""
    have = set()
    for path in glob.glob(os.path.join(game, "common", "technologies", "*.txt")):
        with open(path, encoding="utf-8-sig", errors="replace") as f:
            have |= set(re.findall(r"^\t(\w+)\s*=\s*\{", f.read(), re.M))
    want = ["infantry_weapons", "infantry_weapons1", "tech_support", "tech_engineers", "tech_recon", "gw_artillery",
            "early_fighter", "basic_train"]
    for path in glob.glob(os.path.join(game, "history", "countries", "HUN - *.txt")):
        with open(path, encoding="utf-8-sig", errors="replace") as f:
            text = f.read()
        m = re.search(r"set_technology\s*=\s*\{([^}]*)\}", text)
        if m:
            for t, v in re.findall(r"(\w+)\s*=\s*(\d+)", re.sub(r"#[^\n]*", "", m.group(1))):
                if v == "1" and t not in want:
                    want.append(t)
    return [t for t in want if t in have]


def make_names(rng, s, pol, namer):
    """Names for everything: countries (with a culture each), states, cities, regions, continents, people."""
    from .names import CULTURES
    countries = pol["countries"]
    culture = [rng.randrange(len(CULTURES)) for _ in countries]
    out = {"countries": [], "adjectives": [], "colours": [], "ideology": [], "people": [],
           "states": [None] * len(pol["states"]), "cities": [None] * len(pol["states"]), "regions": [],
           "continents": [None]}
    weights = (("democratic", 3), ("fascism", 2), ("communism", 2), ("neutrality", 5))
    used_cols = []
    for c, g in enumerate(countries):
        cu = culture[c]
        name = namer.word(cu)
        out["countries"].append(name)
        out["adjectives"].append(name + ("n" if name[-1] in "aeiou" else "ian"))
        for _ in range(50):
            col = tuple(rng.randrange(30, 230) for _ in range(3))
            if all(sum(abs(a - b) for a, b in zip(col, u)) > 90 for u in used_cols):
                break
        used_cols.append(col)
        out["colours"].append(col)
        tot = sum(wt for _, wt in weights)
        x = rng.uniform(0, tot)
        for ideo, wt in weights:
            x -= wt
            if x <= 0:
                break
        out["ideology"].append(ideo)
        out["people"].append({"male": [namer.word(cu, 1, False) for _ in range(10)],
                              "female": [namer.word(cu, 1, False) + "a" for _ in range(10)],
                              "surnames": [namer.word(cu, 2, False) for _ in range(12)]})
        for st in g:
            out["states"][st] = namer.word(cu)
            out["cities"][st] = namer.word(cu, 2, False)
    for reg in pol["regions"]:
        base = namer.word(rng.randrange(len(CULTURES)))
        out["regions"].append(("Sea of " + base) if reg["sea"] else base)
    for c in range(pol["continents"]):
        out["continents"].append(namer.word(rng.randrange(len(CULTURES)), 2))
    out["world"] = namer.word(rng.randrange(len(CULTURES)), 2)
    return out
