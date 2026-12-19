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
    "start_date": "1936.1.1.12",
    # Output
    "mod_name": "",
    "out": "",
    "game": r"C:\Program Files (x86)\Steam\steamapps\common\Hearts of Iron IV",
}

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


def derive(s):
    """The map's size and the province sizes in pixels: {w, h, land_px, sea_px}."""
    n = float(s["provinces"])
    land = min(0.95, max(0.02, float(s["land_share"])))
    lpx, spx = float(s["land_province_px"]), float(s["sea_province_px"])
    need = n / (land / lpx + (1 - land) / spx)          # pixels for n provinces at these sizes
    w, h = int(s["width"]), int(s["height"])
    if w and h:
        f = (w * h) / need                              # a given size: the province sizes follow
        lpx, spx = lpx * f, spx * f
    else:
        aspect = float(s["aspect"])
        h = round256(math.sqrt(need / aspect))
        w = round256(need / h)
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
    land = area * float(s["land_share"])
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
    if area * 4 > MAP_SCRATCH_VANILLA:
        need.append("large_map (map larger than 50 MB at 4 bytes a pixel)")
    if nodes > 46340 or nodes > 32767:
        need.append("province_limit (naval distances: more than 32,767 sea nodes)")
    return {"warnings": warn, "loader": need}
