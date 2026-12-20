"""Smooth random fields with Pillow (C speed): value noise, octaves, all tileable east-west."""
from array import array

from PIL import Image, ImageMath

PAD = 3


def value_noise(rng, w, h, cells_x, cells_y, wrap_x=True):
    """A smooth field in about 0..1 (a PIL 'F' image, w x h) from cells_x x cells_y random values.

    With wrap_x the field's left and right edges join (the map wraps east-west)."""
    cx, cy = max(1, int(cells_x)), max(1, int(cells_y))
    rows = [[rng.random() for _ in range(cx)] for _ in range(cy + 2 * PAD)]
    data = []
    for row in rows:
        if wrap_x:
            data.extend(row[-PAD:] + row + row[:PAD])
        else:
            data.extend([row[0]] * PAD + row + [row[-1]] * PAD)
    small = Image.new("F", (cx + 2 * PAD, cy + 2 * PAD))
    small.putdata(data)
    return small.resize((w, h), Image.Resampling.BICUBIC, box=(PAD, PAD, PAD + cx, PAD + cy))


def fbm(rng, w, h, base_cells_x, octaves=5, persistence=0.5, wrap_x=True):
    """Octaves of value noise, normalised to about 0..1."""
    total, amp, norm = None, 1.0, 0.0
    cells = float(base_cells_x)
    for _ in range(octaves):
        cy = max(1, int(round(cells * h / float(w))))
        layer = value_noise(rng, w, h, cells, cy, wrap_x)
        total = layer if total is None else ImageMath.lambda_eval(lambda a: a["t"] + a["l"] * a["k"], t=total, l=layer, k=amp)
        norm += amp
        amp *= persistence
        cells *= 2
        if cells > w / 2:
            break
    return ImageMath.lambda_eval(lambda a: a["t"] / a["n"], t=total, n=norm)


def ridged(rng, w, h, base_cells_x, octaves=5, persistence=0.5, wrap_x=True):
    """Ridged octaves: 1 along the lines where value noise crosses its middle, falling off to 0 on both
    sides (sharp crests, as mountain ranges). About 0..1."""
    total, amp, norm = None, 1.0, 0.0
    cells = float(base_cells_x)
    for _ in range(octaves):
        cy = max(1, int(round(cells * h / float(w))))
        layer = value_noise(rng, w, h, cells, cy, wrap_x)
        r = ImageMath.lambda_eval(lambda a: (1 - abs(a["l"] * 2 - 1)) * (1 - abs(a["l"] * 2 - 1)), l=layer)
        total = ImageMath.lambda_eval(lambda a: a["r"] * a["k"], r=r, k=amp) if total is None else \
            ImageMath.lambda_eval(lambda a: a["t"] + a["r"] * a["k"], t=total, r=r, k=amp)
        norm += amp
        amp *= persistence
        cells *= 2
        if cells > w / 2:
            break
    return ImageMath.lambda_eval(lambda a: a["t"] / a["n"], t=total, n=norm)


def to_array(im):
    """A PIL 'F' image as a flat array('f'), row by row from the top."""
    a = array("f")
    a.frombytes(im.tobytes("raw", "F;32F"))
    return a


def from_array(a, w, h):
    return Image.frombytes("F", (w, h), a.tobytes(), "raw", "F;32F")


def quantile(values, q, rng, samples=200000):
    """About the q-quantile of a flat array (a sample of it)."""
    n = len(values)
    if n <= samples:
        s = sorted(values)
    else:
        s = sorted(values[rng.randrange(n)] for _ in range(samples))
    return s[min(len(s) - 1, max(0, int(q * len(s))))]
