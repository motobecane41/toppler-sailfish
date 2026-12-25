#!/usr/bin/env python3
"""Regenerate the Sailfish launcher icons from the game's standard icon.

The artwork comes from the original toppler distribution
(toppler/dist/toppler40.xpm, the higher-resolution variant of the
standard game icon). The mascot is scaled up with nearest-neighbour so
the pixel art stays crisp, on a dark blue background gradient evoking
the game screen.

Run on the host (requires PIL):  python3 make-icons.py
"""

import re
from PIL import Image

SRC = "toppler/dist/toppler40.xpm"
SIZES = (86, 108, 128, 172)

# background gradient (top -> bottom), like the game's night sky
BG_TOP = (13, 27, 62)
BG_BOTTOM = (36, 72, 140)


def xpm_to_image(path):
    """Minimal XPM3 reader (single-line colour definitions)."""
    lines = open(path).read().splitlines()
    for i, ln in enumerate(lines):
        m = re.match(r'\s*"(\d+)\s+(\d+)\s+(\d+)\s+(\d+)"', ln)
        if m:
            w, h, ncolors, _ = map(int, m.groups())
            break
    colors = {}
    for ln in lines[i + 1:i + 1 + ncolors]:
        s = ln[ln.index('"') + 1:ln.rindex('"')]
        key, val = s.split("\tc")
        v = val.strip()
        colors[key] = (0, 0, 0, 0) if v == "None" else (
            tuple(int(v[j:j + 2], 16) for j in (1, 3, 5)) + (255,))
    klen = max(len(k) for k in colors)
    img = Image.new("RGBA", (w, h))
    for y in range(h):
        s = lines[i + 1 + ncolors + y]
        s = s[s.index('"') + 1:s.rindex('"')]
        for x in range(w):
            img.putpixel((x, y), colors[s[x * klen:(x + 1) * klen]])
    return img


def gradient(size):
    img = Image.new("RGBA", (1, size))
    for y in range(size):
        t = y / (size - 1)
        col = tuple(int(a + (b - a) * t)
                    for a, b in zip(BG_TOP, BG_BOTTOM)) + (255,)
        img.putpixel((0, y), col)
    return img.resize((size, size))


def make_icon(size):
    icon = gradient(size)
    art = xpm_to_image(SRC)
    # mascot occupies ~75% of the icon, centred
    target = round(size * 0.75)
    art = art.resize((target, target), Image.NEAREST)
    icon.alpha_composite(art, ((size - target) // 2, (size - target) // 2))
    return icon


if __name__ == "__main__":
    for s in SIZES:
        out = f"icons/{s}x{s}/toppler.png"
        make_icon(s).save(out)
        print("wrote", out)