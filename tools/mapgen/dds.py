"""DDS files with vanilla's exact headers (Pillow only compresses the DXT5 blocks).

Pillow's own DDS header differs from vanilla's (pitchOrLinearSize is a row's size, not the top level's;
the pixel format claims 32 bits; no mipmaps), and HoI4 fails on it ("Failed allocate data buffer", then a
crash entering the map; NOTES.md Part W)."""
import io
import os
import struct

from PIL import Image

DDSD_CAPS, DDSD_HEIGHT, DDSD_WIDTH, DDSD_PITCH, DDSD_PIXELFORMAT = 0x1, 0x2, 0x4, 0x8, 0x1000
DDSD_MIPMAPCOUNT, DDSD_LINEARSIZE = 0x20000, 0x80000
DDSCAPS_COMPLEX, DDSCAPS_TEXTURE, DDSCAPS_MIPMAP = 0x8, 0x1000, 0x400000


def _levels(img, mips):
    out = [img]
    if mips:
        w, h = img.size
        while w > 1 or h > 1:
            w, h = max(1, w // 2), max(1, h // 2)
            out.append(img.resize((w, h), Image.Resampling.BOX))
    return out


def _dxt5(img):
    buf = io.BytesIO()
    img.convert("RGBA").save(buf, "DDS", pixel_format="DXT5")
    data = buf.getvalue()
    off = 128 + (20 if data[84:88] == b"DX10" else 0)
    w, h = img.size
    need = max(1, (w + 3) // 4) * max(1, (h + 3) // 4) * 16
    body = data[off:off + need]
    if len(body) != need:
        raise ValueError("DXT5: %d bytes for %dx%d, expected %d" % (len(body), w, h, need))
    return body


def write(path, img, fmt="DXT5", mips=False):
    """fmt DXT5 (vanilla's colormap_water_*, fow_rgb_waterspec_a) or BGRA (colormap_rgb_cityemissivemask_a)."""
    img = img.convert("RGBA")
    w, h = img.size
    levels = _levels(img, mips)
    if fmt == "DXT5":
        bodies = [_dxt5(l) for l in levels]
        flags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT | DDSD_LINEARSIZE
        pitch = len(bodies[0])
        pf = struct.pack("<II4sIIIII", 32, 0x4, b"DXT5", 0, 0, 0, 0, 0)
        mipcount = len(levels) if mips else 0
    elif fmt == "BGRA":
        bodies = []
        for l in levels:
            r, g, b, a = l.split()
            bodies.append(Image.merge("RGBA", (b, g, r, a)).tobytes())
        flags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PITCH | DDSD_PIXELFORMAT
        pitch = w * 4
        pf = struct.pack("<II4sIIIII", 32, 0x41, b"\0\0\0\0", 32, 0xFF0000, 0xFF00, 0xFF, 0xFF000000)
        mipcount = len(levels)
    else:
        raise ValueError(fmt)
    caps = DDSCAPS_TEXTURE
    if mips:
        flags |= DDSD_MIPMAPCOUNT
        caps |= DDSCAPS_COMPLEX | DDSCAPS_MIPMAP
    depth = 1 if fmt == "BGRA" else 0  # as vanilla's files
    head = b"DDS " + struct.pack("<IIIIIII", 124, flags, h, w, pitch, depth, mipcount) + b"\0" * 44 + pf + \
        struct.pack("<IIIII", caps, 0, 0, 0, 0)
    assert len(head) == 128
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(head)
        for b in bodies:
            f.write(b)
