"""Settings: defaults, checks, the derived map size and the estimates shown before generating."""
import json
import math
import random
import re

# Vanilla 1.20.1 for comparison (measured, NOTES.md Part W): 5632 x 2048, 10,154 land provinces of about
# 400 px, 3,133 sea provinces of about 2,400 px, 126 lakes; 1,081 states (9.4 land provinces each),
# 304 strategic regions (63 of them sea); 5,495 sea nodes (sea + coastal land).
VANILLA_LAND_PX = 400
VANILLA_SEA_PX = 2400

DEFAULTS = {
    # Source: a map from Azgaar's Fantasy Map Generator (its full JSON export); empty: a generated world
    "azgaar": "",
    # World
    "seed": 1,
    "provinces": 15000,          # target number of provinces, land + sea + lakes (approximate)
    "land_share": 0.35,          # share of the map's pixels that are land
    "width": 0,                  # map pixels, a multiple of 256; 0: derived from provinces and aspect
    "height": 0,
    "aspect": 2.75,              # width / height when derived (vanilla 5632 / 2048)
    "land_province_px": VANILLA_LAND_PX,  # average land province size in pixels (when the size is derived)
    "sea_province_px": VANILLA_SEA_PX,    # average sea province size in pixels
    "size_variation": 0.35,      # 0: provinces all about the same size; 1: strongly varied
    "border_roughness": 0.5,     # 0..1: how far borders are bent from the province grid
    # Land
    "continents": 4,
    "continent_size_variation": 0.5,
    "islands": 0.3,              # 0..1
    "lakes": 0.2,                # 0..1
    "lake_seas": 3.0,            # lakes of at least this many sea provinces' area become seas; 0: none
    "edits": {},                 # hand edits by map position (edits.py): {"states": [...], "no_straits": [...]}
    "scenario": {},              # hand-written politics by name (scenario.py): factions, opinions, spirits, ...
    "polar_ocean": True,         # keep the top and bottom rows water
    "seam_ocean": True,          # keep water at the east-west seam (the map wraps there)
    # Climate and terrain (shares of land provinces; normalised)
    "terrain": {"plains": 30, "forest": 23, "hills": 13, "mountain": 12, "desert": 8, "jungle": 5,
                "marsh": 2, "urban": 3},
    "rivers": 0.5,               # 0..1: river density (0: none; true/false read as 0.5/0)
    "straits": 1.0,              # 0..3: straits between landmasses up to this many x 2.5 land province widths apart
    "impassable": 0.0,           # 0..1: share of the highest mountain borders made impassable
    # Politics
    "countries": 12,
    "country_size_variation": 0.5,
    "provinces_per_state": 9,
    "states_per_region": 5,
    "sea_provinces_per_region": 50,
    "resources": 0.35,           # strategic resources as a share of vanilla's per land province (1: vanilla)
    "start_date": "1936.1.1.12",
    # Output
    "mod_name": "",
    "out": "",
    "game": r"C:\Program Files (x86)\Steam\steamapps\common\Hearts of Iron IV",
}

# The settings as the browser interface shows them (group, label, kind, range, help). Kinds: int, float,
# bool, text, path, date; "terrain" is the terrain mix (one slider per terrain).
PARAMS = [
    ("Source", "azgaar", "Azgaar map (.json)", "path", None, None, None,
     "Empty: a generated world. Else the path of a full JSON export of Azgaar's Fantasy Map Generator "
     "(Export > JSON, Full): its land, heights, biomes, rivers, countries, provinces, towns and roads. Then the "
     "Land, Terrain and Countries settings are not used, and land share and aspect come from the export."),
    ("World", "seed", "Seed", "int", 0, 2 ** 31 - 1, 1, "Same seed and settings, same map. Each stage has its own random stream."),
    ("World", "provinces", "Provinces", "int", 100, 400000, 100, "Target number of provinces (land, sea and lakes). Vanilla: 13,413."),
    ("World", "land_share", "Land share", "float", 0.02, 0.95, 0.01, "Share of the map that is land. Vanilla: about 0.35."),
    ("World", "width", "Width (px)", "int", 0, 32768, 256, "0: derived from provinces and aspect. Else a multiple of 256 (vanilla 5632)."),
    ("World", "height", "Height (px)", "int", 0, 16384, 256, "0: derived. Else a multiple of 256 (vanilla 2048). Width and height: both or neither."),
    ("World", "aspect", "Aspect (w/h)", "float", 1.0, 6.0, 0.05, "Width / height when the size is derived. Vanilla: 2.75."),
    ("Provinces", "land_province_px", "Land province size (px)", "int", 40, 5000, 10, "Average land province in pixels when the size is derived. Vanilla: about 400."),
    ("Provinces", "sea_province_px", "Sea province size (px)", "int", 200, 40000, 100, "Average sea province in pixels. Vanilla: about 2,400. Fewer, larger sea provinces mean fewer sea nodes."),
    ("Provinces", "size_variation", "Size variation", "float", 0.0, 1.0, 0.05, "0: provinces about the same size; 1: strongly varied."),
    ("Provinces", "border_roughness", "Border roughness", "float", 0.0, 1.0, 0.05, "How far borders bend away from a regular grid."),
    ("Land", "continents", "Continents", "int", 1, 30, 1, "Main landmasses. The first seven use vanilla's continent keys."),
    ("Land", "continent_size_variation", "Continent size variation", "float", 0.0, 1.5, 0.05, "0: continents of similar size."),
    ("Land", "islands", "Islands", "float", 0.0, 1.0, 0.05, "How broken up coasts are, and how many islands."),
    ("Land", "lakes", "Lakes", "float", 0.0, 1.0, 0.05, "At 1 about one lake per 40 land provinces (plus small enclosed seas)."),
    ("Land", "lake_seas", "Big lakes as seas", "float", 0.0, 1000.0, 0.5, "Lakes of at least this many sea provinces' area become seas (ships, ports, sea regions of their own); 0: all stay lakes."),
    ("Land", "rivers", "Rivers", "float", 0.0, 1.0, 0.05, "River density; 0: no rivers."),
    ("Land", "straits", "Straits", "float", 0.0, 3.0, 0.1, "Straits join landmasses up to this many x 2.5 land province widths apart; 0: none."),
    ("Land", "impassable", "Impassable mountains", "float", 0.0, 1.0, 0.05, "Share of borders between mountain provinces made impassable (never cutting land apart)."),
    ("Land", "polar_ocean", "Polar ocean", "bool", None, None, None, "Water along the top and bottom edges."),
    ("Land", "seam_ocean", "Ocean at the seam", "bool", None, None, None, "Water at the east-west edge, where the map wraps."),
    ("Terrain", "terrain", "Terrain mix", "terrain", 0, 100, 1, "Shares of land; they are normalised."),
    ("Politics", "countries", "Countries", "int", 1, 400, 1, "Number of countries."),
    ("Politics", "country_size_variation", "Country size variation", "float", 0.0, 1.5, 0.05, "0: countries of similar size."),
    ("Politics", "provinces_per_state", "Provinces per state", "float", 1, 60, 0.5, "Vanilla: 9.4."),
    ("Politics", "states_per_region", "States per strategic region", "float", 1, 40, 0.5, "Land strategic regions. Vanilla: about 4.4."),
    ("Politics", "sea_provinces_per_region", "Sea provinces per sea region", "float", 2, 400, 1, "Vanilla: about 50."),
    ("Politics", "resources", "Resources", "float", 0.0, 2.0, 0.05, "Strategic resources as a share of vanilla's amount per land province; fewer states get them too. 1: vanilla."),
    ("Politics", "start_date", "Start date", "date", None, None, None, "The bookmark's date, as in history files (1936.1.1.12)."),
    ("Output", "mod_name", "Mod name", "text", None, None, None, "Shown in the launcher. Must differ from every other mod's name (HoI4 loads none if two match)."),
    ("Output", "out", "Mod folder", "path", None, None, None, "Where to write the mod; its .mod file goes next to it. Empty: <mod folder>/<name>."),
    ("Output", "game", "Game folder", "path", None, None, None, "Hearts of Iron IV's folder (read only)."),
]


def documents_dir():
    """The user's Documents folder (also when OneDrive moved it)."""
    try:
        import ctypes
        import uuid
        from ctypes import wintypes
        fid = uuid.UUID("{FDD39AD0-238F-46AF-ADB4-6C85480369C7}")  # FOLDERID_Documents
        buf = ctypes.c_wchar_p()
        guid = (ctypes.c_byte * 16).from_buffer_copy(fid.bytes_le)
        if ctypes.windll.shell32.SHGetKnownFolderPath(ctypes.byref(guid), 0, None, ctypes.byref(buf)) == 0:
            path = buf.value
            ctypes.windll.ole32.CoTaskMemFree(buf)
            return path
    except (AttributeError, OSError, ImportError):
        pass
    import os
    return os.path.join(os.path.expanduser("~"), "Documents")


def default_mod_dir():
    import os
    return os.path.join(documents_dir(), "Paradox Interactive", "Hearts of Iron IV", "mod")


# Vanilla's continent keys: the generated continents take these first, so vanilla files that name continents
# (portraits) still parse; their localisation is replaced with the generated names. More continents than
# these get keys of their own. continent.txt always lists all of vanilla's (the portrait files fail on a
# continent that is not there, even an unused one; NOTES.md Part W).
VANILLA_CONTINENTS = ("europe", "north_america", "south_america", "australia", "africa", "asia", "middle_east")


def continent_key(c):
    """Key of continent c (1-based)."""
    return VANILLA_CONTINENTS[c - 1] if c <= len(VANILLA_CONTINENTS) else "mapgen_continent_%d" % c


SEA_NODE_LIMIT = 65534           # the loader's naval distances (NOTES.md V14): node numbers uint16, 0xffff = none
PROVINCE_LIMIT_VANILLA = 65535   # above this the loader's province_limit is needed (NOTES.md Part V)
MAP_SCRATCH_VANILLA = 50 * 1024 * 1024  # the engine's map scratch buffer: 4 bytes a pixel (NOTES.md T8)
# A map must stay below it: exactly 50 MiB (5120 x 2560) crashes at start with a division by zero (NOTES.md W8).


class SettingsError(ValueError):
    pass


def load(path):
    with open(path, encoding="utf-8") as f:
        return merge(json.load(f))


def save(settings, path):
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(settings, f, indent=2, sort_keys=True)
        f.write("\n")


def merge(user):
    """DEFAULTS with the user's values (unknown keys refused)."""
    s = json.loads(json.dumps(DEFAULTS))
    for k, v in (user or {}).items():
        if k not in s:
            raise SettingsError("unknown setting: %s" % k)
        if k == "terrain":
            s[k].update(v)
        else:
            s[k] = v
    return s


def sub_rng(settings, stage):
    """A random generator of its own per stage: changing one stage's settings leaves the others alone."""
    return random.Random("%s:%s" % (settings["seed"], stage))


def slug(name):
    return re.sub(r"[^a-z0-9]+", "_", name.lower()).strip("_") or "map"


def round256(v):
    return max(256, int(round(v / 256.0)) * 256)


def source(s):
    """The imported map (azgaar.AzMap), or None for a generated world."""
    path = (s.get("azgaar") or "").strip().strip('"').strip()
    if not path:
        return None
    from . import azgaar
    return azgaar.load(path)


def land_share(s):
    az = source(s)
    return az.land_share() if az else float(s["land_share"])


def derive(s):
    """The map's size and the province sizes in pixels: {w, h, land_px, sea_px}."""
    n = float(s["provinces"])
    az = source(s)
    land = min(0.95, max(0.02, az.land_share() if az else float(s["land_share"])))
    lpx, spx = float(s["land_province_px"]), float(s["sea_province_px"])
    need = n / (land / lpx + (1 - land) / spx)          # pixels for n provinces at these sizes
    w, h = int(s["width"]), int(s["height"])
    if w and h:
        f = (w * h) / need                              # a given size: the province sizes follow
        lpx, spx = lpx * f, spx * f
    else:
        aspect = az.aspect() if az else float(s["aspect"])
        h = round256(math.sqrt(need / aspect))
        w = round256(need / h)
        # Rounding to 256 can push a map that would fit the game's map buffer just past it (then it needs the
        # loader's large_map): take the largest size near the aspect that still fits.
        if w * h * 4 >= MAP_SCRATCH_VANILLA and need * 4 <= MAP_SCRATCH_VANILLA * 1.3:
            best = None
            for hh in range(max(512, h - 512), h + 257, 256):
                ww = min(round256(need / hh), ((MAP_SCRATCH_VANILLA - 1) // (4 * hh)) // 256 * 256)
                if ww < 512:
                    continue
                score = (abs(math.log(ww / float(hh) / aspect)) > 0.25, -ww * hh)
                if best is None or score < best[0]:
                    best = (score, ww, hh)
            if best:
                w, h = best[1], best[2]
        f = (w * h) / need
        lpx, spx = lpx * f, spx * f
    return {"w": w, "h": h, "land_px": lpx, "sea_px": spx}


def check(s):
    """Refuse settings the generator or the game cannot take; returns derive(s)."""
    errs = []
    if not isinstance(s["seed"], int):
        errs.append("seed: a whole number")
    if not 100 <= int(s["provinces"]) <= 400000:
        errs.append("provinces: 100 to 400,000")
    if not 0.02 <= float(s["land_share"]) <= 0.95:
        errs.append("land_share: 0.02 to 0.95")
    for k in ("width", "height"):
        v = int(s[k])
        if v and (v % 256 or v < 512):
            errs.append("%s: 0 (derived) or a multiple of 256, at least 512" % k)
    if bool(int(s["width"])) != bool(int(s["height"])):
        errs.append("width and height: both given or both 0")
    if not re.fullmatch(r"\d{4}\.\d{1,2}\.\d{1,2}(\.\d{1,2})?", str(s["start_date"])) or \
            not 1800 <= int(str(s["start_date"]).split(".")[0]) <= 1948:
        errs.append("start_date: a date as in history files, 1800 to 1948 (1936.1.1.12)")
    if not isinstance(s.get("scenario"), dict):
        errs.append("scenario: a dict (see scenario.py)")
    if int(s["countries"]) < 1:
        errs.append("countries: at least 1")
    if errs:
        raise SettingsError("; ".join(errs))
    d = derive(s)
    if d["land_px"] < 40:
        raise SettingsError("land provinces would be %d px: give a bigger map or fewer provinces" % d["land_px"])
    return d


def estimate(s):
    """What the settings will roughly give (before generating): sizes, counts, memory, loader features."""
    d = derive(s)
    area = d["w"] * d["h"]
    land = area * land_share(s)
    land_n = land / d["land_px"]
    sea_n = (area - land) / d["sea_px"]
    coastal = 0.23 * land_n                             # vanilla: 2,362 of 10,154 land provinces
    nodes = sea_n + coastal
    out = {
        "width": d["w"], "height": d["h"], "land_province_px": round(d["land_px"]),
        "sea_province_px": round(d["sea_px"]),
        "land_provinces": round(land_n), "sea_provinces": round(sea_n),
        "sea_nodes": round(nodes), "naval_table_bytes": int(nodes * (nodes + 1)),
        "map_scratch_bytes": area * 4,
        "warnings": [], "loader": [],
    }
    out.update(sea_node_notes(nodes, land_n + sea_n, area))
    az = source(s)
    if az:
        out["source"] = "%s (Azgaar): %d countries, %d provinces, %d towns, %d rivers" % (
            az.name, len(az.states), len(az.provinces), len(az.burgs), len(az.rivers))
    return out


def sea_node_notes(nodes, provinces, area):
    """Warnings and the loader features a map of this size needs."""
    warn, need = [], []
    if nodes > SEA_NODE_LIMIT:
        warn.append("%d sea nodes: more than the loader's %d; fewer sea provinces or coasts needed" % (nodes, SEA_NODE_LIMIT))
    elif nodes > 20000:
        warn.append("%d sea nodes: the naval distance table takes %.1f GB" % (nodes, nodes * (nodes + 1) / 1e9))
    if provinces > PROVINCE_LIMIT_VANILLA:
        need.append("province_limit (more than 65,535 provinces)")
    elif provinces > 21000:
        need.append("province_limit (borders: more than about 21,000 provinces)")
    if area * 4 >= MAP_SCRATCH_VANILLA:
        need.append("large_map (map of 50 MiB or more at 4 bytes a pixel)")
    if nodes > 46340 or nodes > 32767:
        need.append("province_limit (naval distances: more than 32,767 sea nodes)")
    return {"warnings": warn, "loader": need}
