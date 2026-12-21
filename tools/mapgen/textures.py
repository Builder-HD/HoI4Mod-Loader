"""The map's bitmaps and textures (heightmap, terrain, rivers, trees, cities, normals, colour maps)."""
import os

from PIL import Image, ImageFilter, ImageMath, ImageStat

from . import dds, noise, rivers
from .geography import LAKE, LAND, SEA, TERRAINS

SEA_HEIGHT = 89          # vanilla: every sea pixel is 89
LAND_MIN = 96            # vanilla land: 5th percentile 97, median 107
LAND_SPAN = 130
LAND_FLOOR = 99          # below it the land's hollows are flattened (soft floor at about LAND_MIN)

# terrain.bmp palette indices (vanilla common/terrain/00_terrain.txt): one per generator terrain.
TERRAIN_INDEX = {"plains": 0, "forest": 1, "hills": 17, "mountain": 6, "desert": 3, "jungle": 21, "marsh": 9,
                 "urban": 13}
WATER_INDEX = 15         # ocean_15; vanilla paints lakes with it too
RIVER_LAND, RIVER_WATER = 255, 254
CITY_WESTERN = 15        # cities.bmp: vanilla's city group for most of the map
TREES_SCALE = 600.0 / 2048.0  # trees.bmp: 1650 x 600 for 5632 x 2048
TREE_INDEX = {"forest": 6, "jungle": 28}
# Height detail per terrain (0..255: how much of BUMP_AMP and RIDGE_AMP a terrain gets).
ROUGHNESS = {"plains": 100, "forest": 105, "desert": 100, "jungle": 100, "marsh": 45, "urban": 55, "hills": 175,
             "mountain": 255}
BUMP_AMP = 150.0
RIDGE_AMP = 65.0
NORMAL_STRENGTH = 11.0   # slope -> normal map: vanilla's world_normal varies by about 17 (std) on land
# trees.bmp (vanilla's indices; vanilla forest: 6 64%, 5 16%, 28 and 29 7% each, none 6%; open land has
# a few clumps of 2, 3 and 5).
FOREST_TREES = ((0.10, 0), (0.30, 5), (1.01, 6))
JUNGLE_TREES = ((0.08, 0), (0.55, 28), (1.01, 29))
CLUMPS = {"plains": 0.035, "hills": 0.03, "marsh": 0.06, "desert": 0.004, "mountain": 0.01, "urban": 0.0}


def vanilla_palette(game, name):
    im = Image.open(os.path.join(game, "map", name))
    if im.mode != "P":
        raise ValueError("%s: not a palette bitmap" % name)
    return im.getpalette()


def save_bmp(im, path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    im.save(path, "BMP")


def class_image(geo, warp, w, h, scale):
    from .provinces import render
    return render(geo["cw"], geo["ch"], geo["cls"], w, h, warp, scale, mode="L")


def write_all(out, game, s, d, geo, warp, scale, cls_full, progress=None):
    """Every bitmap and texture of map/ that depends on the land (not provinces.bmp)."""
    from .provinces import render
    w, h = d["w"], d["h"]
    omap = os.path.join(out, "map")
    cw, ch = geo["cw"], geo["ch"]
    water = cls_full.point(lambda v: 255 if v != LAND else 0)  # 255 where water

    # Heightmap: the coarse heights, smooth, plus detail by terrain (vanilla's land is far from flat: its
    # height varies about 1.8 within 16 px on plains, 3 on hills, 3.7 in mountains, NOTES.md W9): rolling
    # bumps everywhere, ridges in hills and mountains. Water flat at SEA_HEIGHT.
    elev = noise.from_array(geo["elev"], cw, ch).transform((w, h), Image.Transform.MESH, warp.mesh(scale),
                                                          resample=Image.Resampling.BILINEAR)
    rng = __import__("random").Random("%s:textures" % s["seed"])
    rough_small = bytes(ROUGHNESS.get(TERRAINS[t], 90) if c == LAND else 0 for t, c in zip(geo["terr"], geo["cls"]))
    rough = render(cw, ch, rough_small, w, h, warp, scale, mode="L").filter(ImageFilter.BoxBlur(max(2, w // 700)))
    bumps = noise.fbm(rng, w, h, max(16, w // 40), octaves=6, persistence=0.6)
    ridges = noise.ridged(rng, w, h, max(16, w // 90), octaves=5, persistence=0.55)
    hf = ImageMath.lambda_eval(
        lambda a: a["e"] * LAND_SPAN + LAND_MIN + (a["r"] / 255.0) * ((a["b"] - 0.5) * BUMP_AMP)
        + (a["r"] / 255.0) * (a["r"] / 255.0) * (a["g"] - 0.3) * RIDGE_AMP,
        e=elev, r=rough.convert("F"), b=bumps, g=ridges)
    # A soft floor: hollows below LAND_FLOOR are flattened to a quarter, so land stays above the sea's
    # level (a hard cut leaves flat patches that look like lakes).
    hf = ImageMath.lambda_eval(lambda a: a["max"](a["h"], LAND_FLOOR + (a["h"] - LAND_FLOOR) * 0.25), h=hf)
    height = hf.convert("L").point(lambda v: max(LAND_MIN, min(250, v)))
    height.paste(SEA_HEIGHT, mask=water)
    del bumps, ridges
    save_bmp(height, os.path.join(omap, "heightmap.bmp"))
    if progress:
        progress("textures: heightmap")

    # terrain.bmp: the terrains through the same bend, water 15; vanilla's palette.
    codes = bytes(TERRAIN_INDEX[TERRAINS[t]] for t in range(len(TERRAINS)))
    tsmall = bytes(codes[t] if c == LAND else WATER_INDEX for t, c in zip(geo["terr"], geo["cls"]))
    terr = render(cw, ch, tsmall, w, h, warp, scale, mode="L")
    tp = Image.frombytes("P", (w, h), terr.tobytes())
    tp.putpalette(vanilla_palette(game, "terrain.bmp"))
    save_bmp(tp, os.path.join(omap, "terrain.bmp"))

    # rivers.bmp: rivers down the heights to the sea or a lake.
    dens = s["rivers"]
    dens = (0.5 if dens else 0.0) if isinstance(dens, bool) else float(dens)
    data, count = rivers.draw(water, elev, d["land_px"], dens, bool(s["seam_ocean"]), s["seed"])
    rv = Image.frombytes("P", (w, h), data)
    rv.putpalette(vanilla_palette(game, "rivers.bmp"))
    save_bmp(rv, os.path.join(omap, "rivers.bmp"))

    # cities.bmp: one city group everywhere.
    ci = Image.new("P", (w, h), CITY_WESTERN)
    ci.putpalette(vanilla_palette(game, "cities.bmp"))
    save_bmp(ci, os.path.join(omap, "cities.bmp"))

    # trees.bmp (smaller): forests and jungles thick with a few gaps, open land with scattered clumps.
    tw, th = int(round(w * TREES_SCALE)), int(round(h * TREES_SCALE))
    tsm = terr.resize((tw, th), Image.Resampling.NEAREST).tobytes()
    gaps = noise.to_array(noise.fbm(rng, tw, th, max(8, tw // 30), octaves=4, persistence=0.6))
    clump = noise.to_array(noise.fbm(rng, tw, th, max(8, tw // 18), octaves=4, persistence=0.65))
    thr = {TERRAIN_INDEX[k]: noise.quantile(clump, 1.0 - v, rng) for k, v in CLUMPS.items() if v > 0}
    fidx, jidx = TERRAIN_INDEX["forest"], TERRAIN_INDEX["jungle"]
    tb = bytearray(tw * th)
    for i, t in enumerate(tsm):
        if t == fidx or t == jidx:
            g = gaps[i]
            g = min(1.0, max(0.0, (g - 0.3) * 2.5))
            for lim, idx in (FOREST_TREES if t == fidx else JUNGLE_TREES):
                if g < lim:
                    tb[i] = idx
                    break
        elif t in thr and clump[i] > thr[t]:
            tb[i] = 5 if gaps[i] > 0.5 else 3
    tr = Image.frombytes("P", (tw, th), bytes(tb))
    tr.putpalette(vanilla_palette(game, "trees.bmp"))
    save_bmp(tr, os.path.join(omap, "trees.bmp"))
    if progress:
        progress("textures: terrain, %d rivers, cities, trees" % count)

    # world_normal.bmp (half size) from the heightmap's slopes.
    hw, hh = w // 2, h // 2
    hs = height.resize((hw, hh), Image.Resampling.BILINEAR)
    k = 8.0 / NORMAL_STRENGTH
    gx = hs.filter(ImageFilter.Kernel((3, 3), [-1, 0, 1, -2, 0, 2, -1, 0, 1], scale=k, offset=128))
    gy = hs.filter(ImageFilter.Kernel((3, 3), [-1, -2, -1, 0, 0, 0, 1, 2, 1], scale=k, offset=128))
    nz = Image.new("L", (hw, hh), 250)
    wn = Image.merge("RGB", (gx.point(lambda v: 255 - v), gy, nz))
    save_bmp(wn, os.path.join(omap, "world_normal.bmp"))

    # Colour maps (half size): each terrain's mean colour in vanilla's colour map.
    vt = os.path.join(game, "map", "terrain")
    vcol = Image.open(os.path.join(vt, "colormap_rgb_cityemissivemask_a.dds")).convert("RGBA")
    vterr = Image.open(os.path.join(game, "map", "terrain.bmp"))
    vterr = Image.frombytes("L", vterr.size, vterr.tobytes()).resize(vcol.size, Image.Resampling.NEAREST)
    vrgb = vcol.convert("RGB")
    present = {i for _, i in vterr.getcolors(256)}
    pal = []
    for idx in range(256):
        if idx not in present:
            pal.extend((90, 100, 70))
            continue
        m = vterr.point(lambda v, idx=idx: 255 if v == idx else 0)
        st = ImageStat.Stat(vrgb, mask=m)
        pal.extend(int(round(c)) for c in st.mean)
    th2 = terr.resize((hw, hh), Image.Resampling.NEAREST)
    cm = Image.frombytes("P", (hw, hh), th2.tobytes())
    cm.putpalette(pal)
    cm = cm.convert("RGB").filter(ImageFilter.GaussianBlur(1.5))
    shade = noise.fbm(rng, hw, hh, max(16, hw // 48), octaves=4).point(lambda v: (v - 0.5) * 120 + 128).convert("L")
    cm = Image.blend(cm, Image.merge("RGB", (shade, shade, shade)), 0.12)
    cm.putalpha(0)
    os.makedirs(os.path.join(omap, "terrain"), exist_ok=True)
    dds.write(os.path.join(omap, "terrain", "colormap_rgb_cityemissivemask_a.dds"), cm, "BGRA")

    # Water colour maps (half, quarter, eighth): lighter near the coast.
    vw = Image.open(os.path.join(vt, "colormap_water_0.dds")).convert("RGBA")
    near = water.resize((hw, hh), Image.Resampling.BILINEAR).point(lambda v: 255 - v).filter(ImageFilter.GaussianBlur(hw / 300.0))
    near = near.point(lambda v: min(255, v * 3))
    deep = Image.new("RGBA", (hw, hh), (28, 70, 130, 255))
    shallow = Image.new("RGBA", (hw, hh), (50, 112, 150, 255))
    wc = Image.composite(shallow, deep, near)
    for k in range(3):
        f = 2 ** k
        dds.write(os.path.join(omap, "terrain", "colormap_water_%d.dds" % k),
                  wc.resize((hw // f, hh // f), Image.Resampling.BILINEAR), "DXT5")
    # Fog of war / water specular: vanilla's mean everywhere.
    vf = Image.open(os.path.join(vt, "fow_rgb_waterspec_a.dds")).convert("RGBA")
    mean = tuple(int(round(c)) for c in ImageStat.Stat(vf).mean)
    dds.write(os.path.join(omap, "terrain", "fow_rgb_waterspec_a.dds"), Image.new("RGBA", (hw, hh), mean), "DXT5",
              mips=True)
    if progress:
        progress("textures: normals, colour maps")
