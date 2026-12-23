#!/usr/bin/env python3
"""Shaded grey condition icons for the PaperDIY's 960x540 layout
(renderer960.cpp): assets960/icons960.h, at 150, 64 and 34 dots.

The artwork is tools/google_icons/ (never committed; generate_final_icons.py
downloads it). Its pale colours are drawn for screens, and as plain grey
they all but vanish on paper, so each part is given a grey by what it is:

    neutral (clouds, fog, snow)  its own lightness, stretched to levels 6..13;
                                 1 darker for rain and snow, 5 for thunder
    yellow (the sun)             level 10, its rim darker
    blue (the moon)              level 8
    cyan (rain)                  level 5
    orange (lightning)           black

and every shape gets a soft dark rim (level 3), so white clouds stand off
white paper. Each dot is a byte: the level (0 black .. 15 white) in the high
nibble, the coverage (0 none .. 15 full) in the low one, which the renderer
blends with whatever is under the icon (a night-shaded graph, a grey tile).

    python tools/gen_icons960.py [--preview out.png]
"""
import colorsys
import os
import sys

import numpy as np
from PIL import Image, ImageFilter

TOOLS = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(TOOLS)
sys.path.insert(0, TOOLS)
import generate_google_preview as gpre  # noqa: E402

SIZES = [150, 64, 34]
OUT = os.path.join(REPO, "platformio", "lib", "esp32-weather-epd-assets",
                   "assets960", "icons960.h")
SRC = os.path.join(TOOLS, "google_icons")

# how many levels darker the clouds are, by the weather: none for a dry
# sky, more for rain and snow, most for thunder
DARKER = {"09": 1, "10": 1, "13": 1, "11": 5}


def grey_parts(path, size, darker=0):
    """(level 0..15 float, alpha 0..1) arrays for the icon at `size` dots;
    `darker` levels off its clouds (heavier weather, darker cloud)."""
    big = 4 * size
    im = Image.open(path).convert("RGBA").resize((big, big), Image.LANCZOS)
    # a picture that is mostly sun is drawn smaller, to make room for rays
    hsv = np.asarray(im.convert("RGB").convert("HSV"), dtype=np.float64)
    al = np.asarray(im, dtype=np.float64)[..., 3] / 255.0
    yellow = (al > 0.5) & (hsv[..., 1] > 26) & (hsv[..., 0] >= 28) & (hsv[..., 0] < 50)
    if yellow.mean() > 0.15:
        small = im.resize((round(big * 0.72), round(big * 0.72)), Image.LANCZOS)
        im = Image.new("RGBA", (big, big), (0, 0, 0, 0))
        im.paste(small, ((big - small.width) // 2, (big - small.height) // 2))
    a = np.asarray(im, dtype=np.float64) / 255.0
    rgb, alpha = a[..., :3], a[..., 3]
    lvl = np.zeros(alpha.shape)
    h, w = alpha.shape
    for y in range(h):
        for x in range(w):
            if alpha[y, x] < 0.02:
                lvl[y, x] = 15
                continue
            r, g, b = rgb[y, x]
            hh, ss, vv = colorsys.rgb_to_hsv(r, g, b)
            deg = hh * 360
            if ss < 0.10:                       # neutral
                lvl[y, x] = np.clip(6 + (vv - 0.55) / 0.40 * 7, 6, 13) - darker
            elif 40 <= deg < 70:                # sun
                lvl[y, x] = 10
            elif 15 <= deg < 40:                # lightning
                lvl[y, x] = 0
            elif 170 <= deg < 200:              # rain
                lvl[y, x] = 5
            else:                               # moon, the rest
                lvl[y, x] = 8
    # the sun gets rays, where nothing else is drawn: a grey disc alone
    # reads as the moon
    sun = np.zeros(alpha.shape, dtype=bool)
    for y in range(h):
        for x in range(w):
            if alpha[y, x] > 0.5:
                r, g, b = rgb[y, x]
                hh, ss, vv = colorsys.rgb_to_hsv(r, g, b)
                sun[y, x] = ss >= 0.10 and 40 <= hh * 360 < 70
    if sun.sum() > 50:
        ys_, xs_ = np.nonzero(sun)
        # the disc: its centre and radius from its extent (clouds may cover
        # part of it, so from the widest span, not the area)
        cy, cx = (ys_.min() + ys_.max()) / 2, (xs_.min() + xs_.max()) / 2
        rad = max(ys_.max() - ys_.min(), xs_.max() - xs_.min()) / 2
        yy, xx = np.mgrid[0:h, 0:w]
        ray = np.zeros(alpha.shape, dtype=bool)
        for k in range(8):
            ang = k * np.pi / 4
            dx, dy = np.cos(ang), np.sin(ang)
            px, py = xx - cx, yy - cy
            t = px * dx + py * dy
            d = np.abs(px * dy - py * dx)
            ray |= (t > rad * 1.16) & (t < rad * 1.36) & (d < rad * 0.07)
        ray &= alpha < 0.05
        lvl = np.where(ray, 7, lvl)
        alpha = np.where(ray, 1.0, alpha)
    # the rim: where the shape meets nothing, a band about size/70 dots wide
    mask = Image.fromarray((alpha > 0.5).astype(np.uint8) * 255)
    rim_w = max(1, round(big / 70))
    inner = np.asarray(mask.filter(ImageFilter.MinFilter(2 * rim_w + 1))) > 127
    rim = (alpha > 0.5) & ~inner
    lvl = np.where(rim, np.minimum(lvl, 3), lvl)
    # and the clouds' own edge, where they lie over the sun or the moon
    hsv2 = np.asarray(im.convert("RGB").convert("HSV"))
    cloud = (alpha > 0.5) & (hsv2[..., 1] < 26)
    cm = Image.fromarray(cloud.astype(np.uint8) * 255)
    c_in = np.asarray(cm.filter(ImageFilter.MinFilter(2 * rim_w + 1))) > 127
    lvl = np.where(cloud & ~c_in, np.minimum(lvl, 3), lvl)
    # the lightning: a light band where it crosses the (dark) cloud
    bolt = (lvl == 0) & (alpha > 0.5)
    if bolt.mean() > 0.01:   # a bolt, not a stray dark dot
        bm = Image.fromarray(bolt.astype(np.uint8) * 255)
        near = np.asarray(bm.filter(ImageFilter.MaxFilter(2 * rim_w + 1))) > 127
        lvl = np.where(near & ~bolt & (alpha > 0.5), 14, lvl)
    # down to size, averaging the levels by coverage
    def down(arr):
        return np.asarray(Image.fromarray(arr.astype(np.float32), mode="F")
                          .resize((size, size), Image.BOX), dtype=np.float64)
    cov = down(alpha)
    lv = down(lvl * alpha) / np.maximum(cov, 1e-6)
    lv = np.where(cov > 1e-3, lv, 15)
    return lv, cov


def pack(lv, cov):
    L = np.clip(np.rint(lv), 0, 15).astype(np.uint8)
    A = np.clip(np.rint(cov * 15), 0, 15).astype(np.uint8)
    return ((L << 4) | A).flatten()


def emit(f, name, data):
    f.write("static const uint8_t %s[%d] PROGMEM = {\n" % (name, len(data)))
    for i in range(0, len(data), 24):
        f.write("  " + ",".join("0x%02X" % v for v in data[i:i + 24]) + ",\n")
    f.write("};\n")


def preview(path, results):
    """A sheet of the icons as the panel's levels, on white and on grey."""
    cols = len(results)
    sheet = np.full((2 * 160, cols * 160), 255.0)
    for i, (code, lv, cov) in enumerate(results):
        for row, bg in enumerate((15, 12)):
            out = bg + (lv - bg) * cov
            sheet[row * 160 + 5:row * 160 + 155, i * 160 + 5:i * 160 + 155] = out * 17
    Image.fromarray(np.clip(sheet, 0, 255).astype(np.uint8)).save(path)


def main():
    pv = None
    if "--preview" in sys.argv:
        pv = sys.argv[sys.argv.index("--preview") + 1]
    codes = sorted(gpre.GOOGLE_MAP)
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    shown = []
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("// Generated by tools/gen_icons960.py -- do not edit.\n"
                "// Condition icons for the 960x540 layout: a byte a dot, the grey\n"
                "// level (0 black .. 15 white) high, the coverage (0 .. 15) low.\n"
                "#pragma once\n#include <Arduino.h>\n\n")
        for code in codes:
            path = os.path.join(SRC, gpre.GOOGLE_MAP[code] + ".png")
            if not os.path.exists(path):
                sys.exit("missing %s -- run tools/generate_final_icons.py first" % path)
            for size in SIZES:
                lv, cov = grey_parts(path, size, DARKER.get(code[:2], 0))
                if size == 150:
                    shown.append((code, lv, cov))
                emit(f, "ic960_%s_%d" % (code, size), pack(lv, cov))
        f.write("\nstruct Icon960 { const char *code; const uint8_t *px150, *px64, *px34; };\n")
        f.write("static const Icon960 ICONS960[] = {\n")
        for code in codes:
            f.write('  {"%s", ic960_%s_150, ic960_%s_64, ic960_%s_34},\n'
                    % (code, code, code, code))
        f.write("};\n")
    if pv:
        preview(pv, shown)
    print("wrote", OUT)


if __name__ == "__main__":
    main()
