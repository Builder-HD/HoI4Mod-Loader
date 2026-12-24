"""The whole run: settings -> a map mod on disk. Stages report progress and can be cancelled."""
import glob
import os
import re
import shutil
import sys
import time

from . import (adjacencies, azgaar, config, edits, geography, graph, history, names, politics, positions, provinces,
               resources, scenario, seanames, textures, validate)
from .geography import LAKE, LAND, SEA, TERRAINS

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from make_planets_map import read_text, write_bytes, write_text  # noqa: E402  (CRLF writers, shared)

MARKER = "mapgen_settings.json"


class Cancelled(Exception):
    pass


def mod_name_clash(mod_dir, name, own_folder):
    """Other mods in mod_dir with the same name= (in a .mod file or a descriptor.mod): HoI4 then loads none."""
    clash = []
    own = os.path.normcase(os.path.abspath(own_folder))
    for path in glob.glob(os.path.join(mod_dir, "*.mod")) + glob.glob(os.path.join(mod_dir, "*", "descriptor.mod")):
        try:
            text = read_text(path)
        except OSError:
            continue
        m = re.search(r'^\s*name\s*=\s*"([^"]*)"', text, re.M)
        if not m or m.group(1) != name:
            continue
        if path.endswith("descriptor.mod"):
            folder = os.path.dirname(path)
        else:
            pm = re.search(r'^\s*path\s*=\s*"([^"]*)"', text, re.M)
            folder = pm.group(1) if pm else path[:-4]
            if not os.path.isabs(folder):
                folder = os.path.join(os.path.dirname(mod_dir), folder)
        if os.path.normcase(os.path.abspath(folder)) != own:
            clash.append(path)
    return clash


def prepare_out(out):
    """An empty output folder: a new one, or one this generator wrote before (its settings file in it)."""
    if os.path.isdir(out) and os.listdir(out):
        if not os.path.isfile(os.path.join(out, MARKER)):
            raise config.SettingsError("%s is not empty and was not written by the map generator (no %s)" % (out, MARKER))
        for name in os.listdir(out):
            path = os.path.join(out, name)
            if os.path.isdir(path) and not os.path.islink(path):
                shutil.rmtree(path)
            else:
                os.remove(path)
    os.makedirs(out, exist_ok=True)


def coarse_scale(d):
    """Map pixels per coarse cell: the finest that keeps the grid at most 6 million cells and a land
    province at most about 150 cells."""
    for scale in (1, 2, 4, 8):
        if d["w"] % scale or d["h"] % scale:
            continue
        if d["w"] * d["h"] / scale ** 2 <= 6e6 and d["land_px"] / scale ** 2 <= 150:
            return scale
    return 8


def run(settings, progress=print, cancel=lambda: False, write=True, keep_preview=False):
    """Generate. Returns a summary dict. progress(text) is called between steps; cancel() -> True stops.
    keep_preview: the summary also holds "_political", a small PIL image of the countries."""
    t0 = time.time()
    s = config.merge(settings)
    d = config.check(s)

    def step(text):
        if cancel():
            raise Cancelled()
        progress("%6.1f s  %s" % (time.time() - t0, text))

    game = s["game"]
    if not os.path.isfile(os.path.join(game, "map", "definition.csv")):
        raise config.SettingsError("game: no map/definition.csv in %s" % game)
    name = s["mod_name"].strip()
    out = s["out"] or (os.path.join(config.default_mod_dir(), config.slug(name)) if name else "")
    s["out"] = out
    if write:
        if not out or not name:
            raise config.SettingsError("mod_name is needed")
        if os.path.abspath(out).lower().startswith(os.path.abspath(game).lower()):
            raise config.SettingsError("out must not be inside the game folder")
        clash = mod_name_clash(os.path.dirname(os.path.abspath(out)), name, out)
        if clash:
            raise config.SettingsError("mod name %r is already used by %s: HoI4 would load no mod" % (name, ", ".join(clash)))
    scale = coarse_scale(d)
    step("map %d x %d, land provinces about %d px, sea %d px, coarse grid 1:%d" % (d["w"], d["h"], d["land_px"], d["sea_px"], scale))

    az = config.source(s)
    geo = azgaar.geography(az, s, d, scale, step) if az else geography.generate(s, d, scale, step)
    seas = big_lakes_to_sea(geo, float(s["lake_seas"]) * d["sea_px"] / scale ** 2)
    step("geography done%s" % (", %d big lakes made seas" % seas if seas else ""))
    prov = provinces.build(s, d, geo, step)
    n = prov["n"]
    step("provinces: %d (land %d, sea %d, lakes %d)" % (n, sum(1 for c in prov["pcls"][1:] if c == LAND),
                                                     sum(1 for c in prov["pcls"][1:] if c == SEA),
                                                     sum(1 for c in prov["pcls"][1:] if c == LAKE)))
    cw, ch = geo["cw"], geo["ch"]
    lab, pcls = prov["lab"], prov["pcls"]
    # Each province's terrain: the most common terrain of its cells (land), ocean / lakes for water.
    votes = {}
    for i, v in enumerate(lab):
        if pcls[v] == LAND:
            key = (v, geo["terr"][i])
            votes[key] = votes.get(key, 0) + 1
    best = {}
    for (v, t), c in votes.items():
        if c > best.get(v, (0, 0))[0]:
            best[v] = (c, t)
    prov["terrain"] = [None] + [TERRAINS[best[v][1]] if pcls[v] == LAND else ("ocean" if pcls[v] == SEA else "lakes")
                                for v in range(1, n + 1)]
    if az:
        for p in azgaar.urban_provinces(geo, prov):
            prov["terrain"][p] = "urban"
    rng = config.sub_rng(s, "colours")
    cols = provinces.colours(rng, n)
    warp = provinces.make_warp(s, d, scale)
    cells = b"".join(bytes(cols[v]) for v in lab)
    img = provinces.render(cw, ch, cells, d["w"], d["h"], warp, scale)
    del cells
    cls_full = provinces.render(cw, ch, geo["cls"], d["w"], d["h"], warp, scale, mode="L")
    step("provinces.bmp drawn")
    counts, unknown = graph.pixel_counts(img, cols)
    gone = [p for p in range(1, n + 1) if counts[p] == 0]
    if unknown or gone:
        raise RuntimeError("drawing lost provinces %s / %d unknown pixels" % (gone[:10], unknown))
    ids = {bytes(c): i for i, c in enumerate(cols) if c is not None}
    for x, y, v in graph.fix_corners(img, ids, pcls, counts, step):
        cls_full.putpixel((x, y), pcls[v])
    pairs, seam = graph.scan(img, ids, step)
    step("neighbours: %d pairs (%d across the seam)" % (len(pairs), len(seam)))
    near = graph.neighbours(pairs, n)
    coastal = [False] * (n + 1)
    for p in range(1, n + 1):
        if pcls[p] == LAND:
            coastal[p] = any(pcls[q] == SEA for q in near[p])
        elif pcls[p] == SEA:
            coastal[p] = any(pcls[q] == LAND for q in near[p])
    cent = politics.centroids(lab, cw, ch, n, scale)
    extra = edits.state_groups(s, d, img, ids, counts, pcls)
    if extra:
        step("edits: %d states by hand (%d provinces)" % (len(extra), sum(len(g) for g in extra)))
    det = None
    if az:
        pol = azgaar.politics(az, s, d, prov, pairs, cent, geo, step, extra)
        pol["_prov_feature"] = azgaar.province_features(az, prov, geo)
        det = azgaar.details(az, s, prov, pol, geo, coastal, history.TERRAIN_MANPOWER)
    else:
        pol = politics.build(s, d, prov, pairs, cent, step, extra)
    deepest = politics.deepest_cells(lab, cw, ch, n)

    summary = {"width": d["w"], "height": d["h"], "provinces": n,
               "land": sum(1 for c in pcls[1:] if c == LAND), "sea": sum(1 for c in pcls[1:] if c == SEA),
               "lakes": sum(1 for c in pcls[1:] if c == LAKE), "coastal_land": sum(1 for p in range(1, n + 1) if pcls[p] == LAND and coastal[p]),
               "states": len(pol["states"]) - 1, "countries": len(pol["countries"]), "regions": len(pol["regions"]),
               "min_province_px": min(counts[1:])}
    summary["sea_nodes"] = summary["sea"] + summary["coastal_land"]
    summary["naval_table_bytes"] = summary["sea_nodes"] * (summary["sea_nodes"] + 1)
    summary.update(config.sea_node_notes(summary["sea_nodes"], n, d["w"] * d["h"]))
    if summary["sea_nodes"] > config.SEA_NODE_LIMIT:
        raise config.SettingsError("%d sea nodes: more than %d" % (summary["sea_nodes"], config.SEA_NODE_LIMIT))
    if not write:
        summary["preview"] = {"geo": geo, "prov": prov, "pol": pol, "cols": cols}
        return summary

    prepare_out(out)
    config.save(s, os.path.join(out, MARKER))  # first: a folder left by a failed run is still ours to clear
    omap = os.path.join(out, "map")
    os.makedirs(omap, exist_ok=True)
    img.save(os.path.join(omap, "provinces.bmp"), "BMP")
    step("provinces.bmp written")
    textures.write_all(out, game, s, d, geo, warp, scale, cls_full, step)
    from PIL import Image
    height = Image.open(os.path.join(omap, "heightmap.bmp"))
    height.load()
    pts = positions.Points(img, cols, height)
    inner = positions.interior_points(pts, prov, geo, warp, scale, deepest)
    if az:
        pos = positions.build(s, d, prov, pol, pairs, near, pts, inner, config.sub_rng(s, "positions"),
                              vp_given=azgaar.main_vp(pol, det), rails=lambda vp: azgaar.railways(az, geo, prov, pol, vp))
    else:
        pos = positions.build(s, d, prov, pol, pairs, near, pts, inner, config.sub_rng(s, "positions"))
    step("positions")

    # definition.csv
    lines = ["0;0;0;0;land;false;unknown;0"]
    for p in range(1, n + 1):
        r, g, b = cols[p]
        kind = "land" if pcls[p] == LAND else "sea" if pcls[p] == SEA else "lake"
        lines.append("%d;%d;%d;%d;%s;%s;%s;%d" % (p, r, g, b, kind, "true" if coastal[p] else "false", prov["terrain"][p],
                                                 pol["continent_of"].get(p, 0) if pcls[p] == LAND else 0))
    write_text(os.path.join(omap, "definition.csv"), "\n".join(lines) + "\n")
    for fname, key in (("buildings.txt", "buildings"), ("unitstacks.txt", "unitstacks"), ("weatherpositions.txt", "weather"),
                       ("supply_nodes.txt", "supply"), ("railways.txt", "railways")):
        write_text(os.path.join(omap, fname), "\n".join(pos[key]) + "\n")
    write_text(os.path.join(omap, "continent.txt"),
               "continents = {\n%s}\n" % "".join("\t%s\n" % config.continent_key(c) for c in
                                                   range(1, max(pol["continents"], len(config.VANILLA_CONTINENTS)) + 1)))
    adj_lines, adj_count = adjacencies.build(s, d, prov, pol, pairs, lab, geo["elev"])
    adj_lines, dropped = edits.drop_straits(s, d, adj_lines, cent)
    if dropped:
        step("edits: %d straits left out" % dropped)
    summary.update(adj_count)
    write_text(os.path.join(omap, "adjacencies.csv"), "\n".join(adj_lines) + "\n")
    write_text(os.path.join(omap, "adjacency_rules.txt"), "# No adjacency rules on this map (written by the map generator).\n")
    vmap = os.path.join(game, "map")
    for fname in ("default.map", "seasons.txt", "cities.txt", "colors.txt", "positions.txt"):
        with open(os.path.join(vmap, fname), "rb") as f:
            write_bytes(os.path.join(omap, fname), f.read())
    write_text(os.path.join(omap, "ambient_object.txt"), ambient_objects(read_text(os.path.join(vmap, "ambient_object.txt")),
                                                                         d["w"], d["h"]))
    write_text(os.path.join(omap, "supplyareas", "1-SupplyArea.txt"),
               "supply_area={\n\tid=1\n\tname=\"SUPPLYAREA_1\"\n\tvalue=10\n\tstates={\n\t\t1\n\t}\n}\n")
    write_regions(omap, game, pol, inner, pcls, near, d)
    step("map files")

    namer = names.Namer(config.sub_rng(s, "names"))
    if az:
        nm = azgaar.make_names(az, s, pol, det, namer, config.sub_rng(s, "names2"))
        nm.update(vps=det["vps"], ports=det["ports"], state_data=det["state_data"])
    else:
        nm = history.make_names(config.sub_rng(s, "names2"), s, pol, namer)
    sea_rng = config.sub_rng(s, "seanames")
    if az:
        word_near, body_name = azgaar.sea_namers(az, pol, nm, namer, sea_rng)
    else:
        cu = nm["culture"]
        word_near = lambda k: namer.word(cu[pol["country_of"][k]] if k in pol["country_of"] else 0)
        body_name = None
    for r, sea_nm in seanames.name_seas(pol, pcls, pairs, nm["states"], word_near, sea_rng, body_name).items():
        nm["regions"][r] = sea_nm
    nm["resources"] = resources.assign(config.sub_rng(s, "resources"), pol, prov["terrain"], det["anchors"] if det else None,
                                         float(s["resources"]))
    tags = names.make_tags(nm["countries"], vanilla_tags(game))
    renamed = scenario.rename(s.get("scenario"), nm, tags, azgaar.ascii_name)
    if renamed:
        step("scenario: %d countries and states renamed" % renamed)
    history.write(out, game, s, prov, pol, pos, nm, tags, write_text, write_bytes, config.sub_rng(s, "history"))
    world = {"states": pol["states"], "country_of": pol["country_of"], "capitals": pol["capitals"], "vp": pos["vp"], "near": near, "cent": cent,
             "year": s["start_date"].split(".")[0], "taken_tags": vanilla_tags(game), "file_name": azgaar.ascii_name}
    done = scenario.write(out, s.get("scenario"), nm, tags, write_text, write_bytes, game, world)
    if done:
        step("scenario: " + done)
    step("history and countries")

    write_tutorial(out, game, pol, coastal)
    write_vp_names(out, game)

    rp = ("history/states", "map/strategicregions", "common/bookmarks", "map/supplyareas")
    desc = 'version="1"\nname="%s"\nsupported_version="1.20.*"\n%s' % (name, "".join('replace_path="%s"\n' % p for p in rp))
    write_text(os.path.join(out, "descriptor.mod"), desc)
    write_text(out.rstrip("/\\") + ".mod", desc + 'path="%s"\n' % os.path.abspath(out).replace("\\", "/"))
    summary["tags"] = tags
    summary["out"] = out
    if keep_preview:
        summary["_political"] = political_image(cw, ch, lab, pcls, pol, nm["colours"])
    rep = validate.run(out, game, step)
    summary["validation"] = {"errors": rep.errors, "warnings": rep.warnings}
    summary["seconds"] = round(time.time() - t0, 1)
    step("done: %s" % out)
    return summary


def write_vp_names(out, game):
    """The game names a province after vanilla's VICTORY_POINTS_<id> when the map gives it no name of its
    own, so provinces of a new map showed vanilla's cities ("Chengdu"). A file of the same name replaces
    vanilla's whole victory_points_l_english.yml: its other keys are kept, its province names left out."""
    path = os.path.join(game, "localisation", "english", "victory_points_l_english.yml")
    if not os.path.isfile(path):
        return
    keep = [l for l in read_text(path).splitlines()[1:] if "VICTORY_POINTS_" not in l]
    write_text(os.path.join(out, "localisation", "english", "victory_points_l_english.yml"),
               "l_english:\n" + "\n".join(keep) + "\n", bom=True)


def big_lakes_to_sea(geo, min_cells):
    """Lakes of at least min_cells coarse cells become sea: navigable, with ports and sea regions of
    their own (regions are made per body of water). Returns how many."""
    if min_cells <= 0:
        return 0
    cls, cw = geo["cls"], geo["cw"]
    n = len(cls)
    seen = bytearray(n)
    made = 0
    for i in range(n):
        if cls[i] != LAKE or seen[i]:
            continue
        comp = [i]
        seen[i] = 1
        k = 0
        while k < len(comp):
            q = comp[k]
            k += 1
            x = q % cw
            for r in (q - 1 if x > 0 else q - 1 + cw, q + 1 if x < cw - 1 else q + 1 - cw, q - cw, q + cw):
                if 0 <= r < n and not seen[r] and cls[r] == LAKE:
                    seen[r] = 1
                    comp.append(r)
        if len(comp) >= min_cells:
            for q in comp:
                cls[q] = SEA
            made += 1
    return made


def political_image(cw, ch, lab, pcls, pol, colours, width=1600):
    """Countries in their colours, sea and lakes in blues, on the coarse grid (scaled to `width`)."""
    from PIL import Image
    col = [(0, 0, 0)] * len(pcls)
    for p in range(1, len(pcls)):
        if pcls[p] == SEA:
            col[p] = (38, 62, 104)
        elif pcls[p] == LAKE:
            col[p] = (70, 110, 160)
        else:
            col[p] = tuple(colours[pol["country_of"][pol["state_of"][p]]])
    im = Image.frombytes("RGB", (cw, ch), b"".join(bytes(col[v]) for v in lab))
    h = max(1, round(ch * width / cw))
    return im.resize((width, h), Image.Resampling.NEAREST)


def write_tutorial(out, game, pol, coastal):
    """Vanilla's tutorial/tutorial.txt with its states and provinces moved onto this map.

    The game sets the tutorial's hints up when a game starts, whether the tutorial runs or not, and
    crashes on a state that does not exist (vanilla points at state 550; NOTES.md Part W). States become
    the first coastal state (one tutorial step wants troops in its port), provinces that state's."""
    states = pol["states"]
    st = next((k for k in range(1, len(states)) if any(coastal[p] for p in states[k])), 1)
    provs = sorted(states[st], key=lambda p: not coastal[p])
    text = read_text(os.path.join(game, "tutorial", "tutorial.txt"))
    text = re.sub(r"(\bstate\s*=\s*)\d+", lambda m: m.group(1) + str(st), text)
    text = re.sub(r"(\b(?:target|direction_pointer)\s*=\s*)\d+", lambda m: m.group(1) + str(provs[0]), text)
    text = re.sub(r"(\bhighlight_states_trigger\s*=\s*\{)[^}]*\}", lambda m: m.group(1) + " %d }" % st, text)
    text = re.sub(r"(\bhighlight_provinces\s*=\s*\{)[^}]*\}",
                  lambda m: m.group(1) + " %s }" % " ".join(map(str, provs[:6])), text)
    write_text(os.path.join(out, "tutorial", "tutorial.txt"), text)


def vanilla_tags(game):
    tags = set()
    for path in glob.glob(os.path.join(game, "common", "country_tags", "*.txt")):
        tags |= set(re.findall(r"^\s*([A-Z][A-Z0-9]{2})\s*=", read_text(path), re.M))
    return tags


def weather_templates(game):
    """Vanilla regions' weather blocks with their latitude (from their weather position) and kind (sea/land)."""
    vmap = os.path.join(game, "map")
    z = {}
    for line in read_text(os.path.join(vmap, "weatherpositions.txt")).splitlines():
        f = line.split(";")
        if len(f) >= 4 and f[0].isdigit():
            z.setdefault(int(f[0]), float(f[3]))
    out = []
    for path in glob.glob(os.path.join(vmap, "strategicregions", "*.txt")):
        text = read_text(path)
        rid = int(re.search(r"\bid\s*=\s*(\d+)", text).group(1))
        i = text.find("weather")
        if i < 0 or rid not in z:
            continue
        j = text.index("{", i)
        depth, k = 0, j
        while True:
            if text[k] == "{":
                depth += 1
            elif text[k] == "}":
                depth -= 1
                if depth == 0:
                    break
            k += 1
        lat = -60.0 + 142.0 * z[rid] / 2048.0   # vanilla's map: 60 S to 82 N
        out.append((lat, "naval_terrain" in text, "\tweather=" + text[j:k + 1]))
    return out


def ambient_objects(text, w, h):
    """Vanilla's ambient_object.txt for a map of w x h: the frame with the game's logo sits above the
    map's top edge (vanilla's at z 2190 and 2130, 142 and 82 above its 2048 rows, logo at x 3000 of
    5632), so on a taller map it would cover the northern land. Those are moved by the size; the
    ambient water objects stand at vanilla's seas, which are land here, so they are left out."""
    out, i = [], 0
    blocks = re.findall(r"type=\{.*?\n\}", text, re.S)
    for blk in blocks:
        kind = re.search(r'type="([^"]+)"', blk).group(1)
        if not kind.startswith("frame_border"):
            continue
        def move(m):
            x, y, z = (float(v) for v in m.group(1).split())
            if z > 1024:                       # the top frame and logo: same distance above the top edge
                z += h - 2048
            x = x * w / 5632.0
            return "position={\n\t\t\t%g %g %g \n\t\t}" % (x, y, z)
        out.append(re.sub(r"position=\{\s*([-\d.\s]+?)\s*\}", move, blk))
    return "\n".join(out) + "\n"


def write_regions(omap, game, pol, inner, pcls, near, d):
    temps = weather_templates(game)
    h = d["h"]
    for r, reg in enumerate(pol["regions"]):
        rid = r + 1
        ps = reg["provinces"]
        y = sum(inner[p][1] for p in ps) / len(ps)
        lat = 70.0 - 140.0 * y / h                 # this map: 70 N to 70 S
        cand = [t for t in temps if t[1] == reg["sea"]] or temps
        wt = min(cand, key=lambda t: abs(t[0] - lat))[2]
        naval = ""
        if reg["sea"]:
            coast = sum(1 for p in ps if any(pcls[q] == LAND for q in near[p]))
            naval = "\tnaval_terrain = %s\n" % ("water_shallow_sea" if coast * 3 >= len(ps) else "water_deep_ocean")
        text = ("strategic_region={\n\tid=%d\n\tname=\"STRATEGICREGION_%d\"\n\tprovinces={\n\t\t%s\n\t}\n%s%s\n}\n"
                % (rid, rid, " ".join(str(p) for p in ps), naval, wt))
        write_text(os.path.join(omap, "strategicregions", "%d-Region %d.txt" % (rid, rid)), text)
