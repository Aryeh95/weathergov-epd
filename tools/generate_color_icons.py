#!/usr/bin/env python3
"""Generate platformio/include/icons/icons_color.h from InkyPi's weather icons.

The multicolor e-paper panels (Spectra 6 / ACeP, see MULTICOLOR_DISPLAY in
config.h) can render full-color weather icons instead of single-color line
art. This script downloads the icon set from the InkyPi project
(https://github.com/fatihak/InkyPi, GPL-3.0, by Faith Akici), quantizes each
icon to the panel's six native inks (black, white, red, yellow, green, blue)
with Floyd-Steinberg dithering, and packs the result as 4-bit palette
indices (two pixels per byte, high nibble first; index 0 = transparent).

Three sizes are emitted per icon, matching the renderer's draw sites:
168x168 (current conditions, centered in the 196px slot), 64x64 and
48x48 (daily forecast, size depends on forecast_days), 32x32 (hourly graph).

Usage:  python tools/generate_color_icons.py [icon_dir]
        icon_dir: optional directory of source PNGs; defaults to the
        tools/inkypi_icons/ folder vendored in this repository (see its
        README). Any icon missing from the directory is fetched from the
        InkyPi GitHub repo as a fallback.

Requires: pip install pillow
"""
import colorsys
import os
import sys
import urllib.request

from PIL import Image, ImageDraw, ImageEnhance

ICONS = ["01d", "01n", "02d", "02n", "022d", "022n", "03d", "04d",
         "09d", "10d", "10n", "11d", "13d", "50d"]
# 168 (not the full 196 slot): the InkyPi artwork fills its canvas
# edge-to-edge, unlike the padded line art, so the current-conditions icon is
# rendered slightly smaller and drawn centered in the 196px slot.
SIZES = [168, 64, 48, 32]
# Left-panel widget icons, emitted at the 48px widget slot size. The last
# three have no InkyPi counterpart and are drawn by this script in the same
# flat style (see draw_custom_icons).
WIDGET_ICONS = ["sunrise", "sunset", "wind", "humidity", "pressure",
                "uvi", "visibility", "aqi",
                "dewpoint", "intemp", "inhumidity"]
# The moons are emitted into their own header (icons_moon.h): being pure
# black/white dither they render identically on every panel, so they are
# compiled into single-color builds too, unlike the color set.
#
# 16 steps, not the 8 named phases. tools/moon_preview measures what the
# 48px icon can actually resolve: at 16 every step still differs, at 24 a
# pair collapses and at 28 four pairs quantize identically. The names stay
# at 8 (getMoonPhaseDesc maps 2 icons to each) -- there is no accepted word
# for a sixteenth of a cycle, and the illuminated % beside the icon already
# carries the precision.
MOON_STEPS = 16
MOON_NAMES = ["moon%02d" % i for i in range(MOON_STEPS)]
CUSTOM_ICONS = ["dewpoint", "intemp", "inhumidity"]
# Moon phase icons are drawn by this script (draw_moons): a grayscale moon
# -- light lit side with subtle craters, dark shadow side, per-phase
# terminator -- quantized against black/white only, so the grays become
# clean B/W dither on the panel (the same treatment that makes the clouds
# read gray). Real-panel iterations ruled out InkyPi's yellow moon and a
# plain white-with-outline disk.
MOON_PALETTE = [0, 1]  # black, white
# Widget icons whose pale blues read too blue on real ink at the full boost
# (like the condition icons' clouds); they get CONDITION_SATURATION instead.
SOFT_WIDGET_ICONS = {"wind"}
# Saturation boost before quantization for widget icons (their colors are
# saturated flat fills).
SATURATION = 1.8
ALPHA_THRESHOLD = 128
# Quantization targets; palette indices are these positions + 1
# (index 0 is reserved for transparency):
#   1 Black, 2 White, 3 Red, 4 Yellow, 5 Green, 6 Blue,
#   7 Orange (E1002 slot 4; fallback R/Y dither),
#   8 Cool Grey / Cloud Slate (E1002 slot 7; fallback B/W dither),
#   9 Light Sky Blue (E1002 slot 7; fallback B/W-blue dither).
PALETTE = [(0, 0, 0), (255, 255, 255), (255, 0, 0),
           (255, 255, 0), (0, 128, 0), (0, 50, 180),
           (245, 130, 0), (165, 175, 188), (72, 140, 205)]
ORANGE_WIDGET_ICONS = {"sunrise", "sunset", "uvi", "aqi"}
RAW_URL = ("https://raw.githubusercontent.com/fatihak/InkyPi/main/"
           "src/plugins/weather/icons/{}.png")
OUT_PATH = os.path.join(os.path.dirname(__file__), "..",
                        "platformio", "lib", "esp32-weather-epd-assets",
                        "icons", "icons_color.h")
MOON_OUT_PATH = os.path.join(os.path.dirname(__file__), "..",
                             "platformio", "lib", "esp32-weather-epd-assets",
                             "icons", "icons_moon.h")


def fetch_icons(icon_dir):
    os.makedirs(icon_dir, exist_ok=True)
    for name in ICONS + WIDGET_ICONS:
        if name in CUSTOM_ICONS:
            continue
        path = os.path.join(icon_dir, name + ".png")
        if not os.path.exists(path):
            print("downloading", name)
            urllib.request.urlretrieve(RAW_URL.format(name), path)


def _droplet(d, cx, cy, r, fill):
    d.polygon([(cx, cy - int(r * 1.55)), (cx - r, cy - int(r * 0.1)),
               (cx + r, cy - int(r * 0.1))], fill=fill)
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=fill)


def _thermometer(d, cx, top, bot, w, bulb_r, tube, mercury, lvl=0.55):
    d.rounded_rectangle([cx - w, top, cx + w, bot], radius=w, fill=tube)
    d.ellipse([cx - bulb_r, bot - bulb_r, cx + bulb_r, bot + bulb_r],
              fill=tube)
    iw = int(w * 0.45)
    ml = int(top + (bot - top) * (1 - lvl))
    d.rounded_rectangle([cx - iw, ml, cx + iw, bot], radius=iw, fill=mercury)
    ir = int(bulb_r * 0.62)
    d.ellipse([cx - ir, bot - ir, cx + ir, bot + ir], fill=mercury)


def draw_custom_icons(icon_dir):
    """Draws the widget icons the InkyPi set lacks, in its flat style."""
    BLUE, RED = (30, 110, 220, 255), (230, 40, 40, 255)
    BLACK, WHITE = (0, 0, 0, 255), (255, 255, 255, 255)

    im = Image.new("RGBA", (512, 512), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    _droplet(d, 256, 300, 190, BLUE)
    _thermometer(d, 256, 190, 380, 34, 62, WHITE, RED)
    im.save(os.path.join(icon_dir, "dewpoint.png"))

    for name, inner in [("intemp", "temp"), ("inhumidity", "hum")]:
        im = Image.new("RGBA", (512, 512), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        d.polygon([(256, 40), (30, 235), (95, 235), (95, 470), (417, 470),
                   (417, 235), (482, 235)], fill=BLACK)
        if inner == "temp":
            _thermometer(d, 256, 240, 400, 30, 56, WHITE, RED)
        else:
            _droplet(d, 256, 330, 100, WHITE)
            _droplet(d, 256, 330, 74, BLUE)
        im.save(os.path.join(icon_dir, name + ".png"))


def draw_moons(icon_dir):
    """Draws the MOON_STEPS grayscale moon-phase icons. Phase geometry: the
    terminator is the ellipse x = cos(theta)*sqrt(r^2-y^2) for phase angle
    theta; waxing phases are lit from the right, waning from the left.

    The shadow and the limb are pure black (0), not a gray that dithers:
    a dithered shadow speckles, and at this size the speckle reads as
    texture on the dark side rather than as darkness. Only the lit side
    dithers, which is what puts the craters there."""
    import math
    S, R = 512, 220
    CX = CY = 256
    LIT, SHADOW, EDGE = 208, 0, 0
    CRATERS = [(-70, -60, 46), (60, 30, 34), (-20, 90, 28), (95, -95, 24),
               (-115, 55, 20)]
    for pidx, name in enumerate(MOON_NAMES):
        theta = math.pi * 2 * pidx / MOON_STEPS  # 0 = new, pi = full
        new_moon = (pidx == 0)
        full_moon = (pidx * 2 == MOON_STEPS)
        waxing = pidx * 2 < MOON_STEPS
        im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        px = im.load()
        for y in range(S):
            for x in range(S):
                dx, dy = x - CX, y - CY
                d2 = dx * dx + dy * dy
                if d2 > R * R:
                    continue
                half = math.sqrt(R * R - dy * dy)
                xt = math.cos(theta) * half
                if new_moon:
                    lit = False
                elif full_moon:
                    lit = True
                elif waxing:  # lit from the right
                    lit = dx >= xt
                else:         # lit from the left
                    lit = dx <= -xt
                g = LIT if lit else SHADOW
                if lit:
                    for cx2, cy2, cr in CRATERS:
                        if (dx - cx2) ** 2 + (dy - cy2) ** 2 <= cr * cr:
                            g = LIT - 40
                            break
                if d2 > (R - 7) * (R - 7):
                    g = EDGE  # outline ring keeps the shape on white
                px[x, y] = (g, g, g, 255)
        im.save(os.path.join(icon_dir, name + ".png"))


def condition_recolor(rgb, night=False):
    """Per-pixel recolor for condition icons, tuned on the real panel.
    The InkyPi raindrops share their exact blue with the clouds' shading,
    so color alone cannot separate them -- geometry can: drops, snowflakes
    and fog strokes are small disconnected blobs, cloud bodies are large
    regions. Blue-family pixels are grouped into connected components;
    small components keep a saturated blue ink, large ones (clouds) turn
    neutral gray so they dither gray on the panel. Warm colors (sun,
    lightning) get a saturation boost so the yellows stay strong."""
    px = rgb.load()
    w, h = rgb.size
    blue = [[False] * w for _ in range(h)]
    for y in range(h):
        for x in range(w):
            r, g, b = px[x, y]
            hh, ss, vv = colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)
            if 170 <= hh * 360 <= 260 and ss >= 0.08:
                blue[y][x] = True
            elif ss >= 0.08:  # warm detail (sun, moon, lightning)
                if night:
                    # the moon is not yellow: night icons render their moon
                    # as a denser gray than the clouds, so it stays distinct
                    lum = int(255 * vv * 0.72)
                    px[x, y] = (lum, lum, lum)
                else:
                    r2, g2, b2 = colorsys.hsv_to_rgb(hh, min(1.0, ss * 1.8),
                                                     vv)
                    px[x, y] = (int(r2 * 255), int(g2 * 255), int(b2 * 255))
    # label 4-connected blue components with BFS
    seen = [[False] * w for _ in range(h)]
    small_cutoff = (w * h) // 60  # blobs under ~1.7% of the icon are "drops"
    for y0 in range(h):
        for x0 in range(w):
            if not blue[y0][x0] or seen[y0][x0]:
                continue
            comp = [(x0, y0)]
            seen[y0][x0] = True
            head = 0
            while head < len(comp):
                cx, cy = comp[head]
                head += 1
                for nx, ny in ((cx-1,cy),(cx+1,cy),(cx,cy-1),(cx,cy+1)):
                    if 0 <= nx < w and 0 <= ny < h and blue[ny][nx]                        and not seen[ny][nx]:
                        seen[ny][nx] = True
                        comp.append((nx, ny))
            drop = len(comp) <= small_cutoff
            for cx, cy in comp:
                if drop:
                    px[cx, cy] = (0, 0, 255)
                else:
                    r, g, b = px[cx, cy]
                    _, ss, vv = colorsys.rgb_to_hsv(r/255, g/255, b/255)
                    lum = int(255 * vv * (1 - 0.35 * ss))
                    px[cx, cy] = (lum, lum, lum)
    return rgb


def quantize(path, size, dither=True, allowed=None, saturation=SATURATION):
    """Returns a list of 4-bit palette indices, row-major. `allowed` limits
    quantization to a subset of PALETTE (list of PALETTE indices)."""
    im = Image.open(path).convert("RGBA").resize((size, size), Image.LANCZOS)
    alpha = im.getchannel("A")
    rgb = Image.new("RGB", im.size, (255, 255, 255))
    rgb.paste(im, mask=alpha)
    if saturation is None:  # condition icons: classify, don't boost
        rgb = condition_recolor(rgb)
    else:
        rgb = ImageEnhance.Color(rgb).enhance(saturation)
    subset = allowed if allowed is not None else list(range(len(PALETTE)))
    pal_img = Image.new("P", (1, 1))
    flat = sum([list(PALETTE[i]) for i in subset], [])
    pal_img.putpalette(flat + [0] * (768 - len(flat)))
    q = rgb.quantize(palette=pal_img,
                     dither=Image.FLOYDSTEINBERG if dither else Image.NONE)
    qp, ap = q.load(), alpha.load()
    out = []
    for y in range(size):
        for x in range(size):
            out.append(subset[qp[x, y]] + 1
                       if ap[x, y] >= ALPHA_THRESHOLD else 0)
    return out


def quantize_condition(path, size):
    """Condition-icon quantization: recolor (see condition_recolor), then
    dither the neutral cloud regions against black/white ONLY -- diffusing
    their error through the full palette speckles the gray with colored
    inks -- and the colored regions (rain, sun) against the full palette.
    Returns 4-bit palette indices like quantize()."""
    im = Image.open(path).convert("RGBA").resize((size, size), Image.LANCZOS)
    alpha = im.getchannel("A")
    rgb = Image.new("RGB", im.size, (255, 255, 255))
    rgb.paste(im, mask=alpha)
    night = os.path.basename(path).split(".")[0].endswith("n")
    rgb = condition_recolor(rgb, night)
    # neutral mask: pixels the recolor left gray
    px = rgb.load()
    ap = alpha.load()
    neutral = [[px[x, y][0] == px[x, y][1] == px[x, y][2]
                for x in range(size)] for y in range(size)]
    # layer A: ordered 4x4 Bayer B+W halftone for neutral cloud/moon regions
    # (renders far smoother matte neutral grey on e-paper than FS worms)
    bayer4 = (
        ( 0,  8,  2, 10),
        (12,  4, 14,  6),
        ( 3, 11,  1,  9),
        (15,  7, 13,  5),
    )
    # layer B: subtle top-left Yellow -> bottom-right native Orange glow
    # on warm sun/lightning regions (S3), replacing Red/Yellow speckle
    warm_pts = []
    for y in range(size):
        for x in range(size):
            if ap[x, y] < ALPHA_THRESHOLD or neutral[y][x]:
                continue
            r, g, b = px[x, y]
            if r > 180 and g > 100 and b < 120:
                warm_pts.append((x, y))
    if warm_pts:
        ys = [y for _, y in warm_pts]
        xs = [x for x, _ in warm_pts]
        y0, y1 = min(ys), max(ys)
        x0, x1 = min(xs), max(xs)
        dy = max(1.0, float(y1 - y0))
        dx = max(1.0, float(x1 - x0))
        for x, y in warm_pts:
            t = 0.65 * ((y - y0) / dy) + 0.35 * ((x - x0) / dx)
            g_val = int(255 - 95 * (t ** 1.15))
            px[x, y] = (252, max(125, g_val), 0)
    col_subset = [0, 1, 2, 3, 4, 5, 6]
    pal_img = Image.new("P", (1, 1))
    flat = sum([list(PALETTE[i]) for i in col_subset], [])
    pal_img.putpalette(flat + [0] * (768 - len(flat)))
    q = rgb.quantize(palette=pal_img, dither=Image.FLOYDSTEINBERG)
    qp = q.load()
    out = []
    for y in range(size):
        for x in range(size):
            if ap[x, y] < ALPHA_THRESHOLD:
                out.append(0)
            elif neutral[y][x]:
                thr = (bayer4[y & 3][x & 3] + 0.5) * (255.0 / 16.0)
                out.append(2 if px[x, y][0] >= thr else 1)  # ordered Bayer neutral grey
            else:
                out.append(col_subset[qp[x, y]] + 1)
    return out


def _quantize_custom_pal(path, size, pal_entries, dither=True, saturation=1.0):
    """Quantize RGBA icon against explicit (palette_index, (r,g,b)) entries."""
    im = Image.open(path).convert("RGBA").resize((size, size), Image.LANCZOS)
    alpha = im.getchannel("A")
    rgb = Image.new("RGB", im.size, (255, 255, 255))
    rgb.paste(im, mask=alpha)
    if saturation is not None and saturation != 1.0:
        rgb = ImageEnhance.Color(rgb).enhance(saturation)
    pal_img = Image.new("P", (1, 1))
    flat = sum([list(c) for _, c in pal_entries], [])
    pal_img.putpalette(flat + [0] * (768 - len(flat)))
    q = rgb.quantize(palette=pal_img,
                     dither=Image.FLOYDSTEINBERG if dither else Image.NONE)
    qp, ap = q.load(), alpha.load()
    out = []
    for y in range(size):
        for x in range(size):
            out.append(0 if ap[x, y] < ALPHA_THRESHOLD
                       else pal_entries[qp[x, y]][0])
    return out


def quantize_widget_e6(path, size, name):
    """8-color-aware widget quantization for E1002 (and clean fallback on stock)."""
    if name == "humidity":
        # H2: smooth Blue (6) + native Slate-Blue (9) + White (2) 3D droplet gradient
        return _quantize_custom_pal(
            path, size,
            [(2, (255, 255, 255)), (6, (20, 85, 165)), (9, (92, 162, 218))],
            dither=True, saturation=1.0)
    if name in ("wind", "visibility"):
        # W2 / V2: smooth Blue (6) + native Slate-Blue (9) + White (2) shaded gradient
        return _quantize_custom_pal(
            path, size,
            [(2, (255, 255, 255)), (6, (28, 96, 172)), (9, (92, 162, 218))],
            dither=True, saturation=1.0)
    if name in ORANGE_WIDGET_ICONS:
        # Sunrise / sunset use a smooth native-Orange + Yellow dithered gradient
        # (avoids both flat-orange blockiness and harsh Red/Yellow speckle).
        if name in ("sunrise", "sunset"):
            return quantize(path, size, dither=True,
                            allowed=[0, 1, 3, 6], saturation=1.0)
        if name == "aqi":
            return quantize(path, size, dither=False,
                            allowed=[0, 1, 2, 3, 4, 6, 7], saturation=1.2)
        return quantize(path, size, dither=False,
                        allowed=[0, 1, 2, 3, 6], saturation=1.15)
    if name == "pressure":
        return quantize(path, size, dither=True,
                        allowed=[0, 1, 2, 3, 4, 5, 7], saturation=SATURATION)
    return quantize(path, size, dither=True,
                    allowed=[0, 1, 2, 3, 4, 5], saturation=SATURATION)


def moon_outline(indices, size):
    """White-on-white is invisible: trace a black outline around every lit
    (white) moon pixel that borders transparency."""
    def at(x, y):
        return indices[y * size + x] if 0 <= x < size and 0 <= y < size else 0
    out = list(indices)
    for y in range(size):
        for x in range(size):
            if at(x, y) == 2:  # white
                for dx in (-1, 0, 1):
                    for dy in (-1, 0, 1):
                        if at(x + dx, y + dy) == 0:
                            out[y * size + x] = 1  # black
    # thicken to 2px: repeat once against the new outline
    out2 = list(out)
    for y in range(size):
        for x in range(size):
            if out[y * size + x] == 2:
                for dx in (-1, 0, 1):
                    for dy in (-1, 0, 1):
                        xx, yy = x + dx, y + dy
                        if 0 <= xx < size and 0 <= yy < size                            and out[yy * size + xx] == 1                            and any(at(xx + ex, yy + ey) == 0
                                   for ex in (-1, 0, 1) for ey in (-1, 0, 1)):
                            out2[y * size + x] = out2[y * size + x]
    return out


def pack(indices):
    data = bytearray()
    for i in range(0, len(indices), 2):
        hi = indices[i]
        lo = indices[i + 1] if i + 1 < len(indices) else 0
        data.append((hi << 4) | lo)
    return data


def emit(f, name, data):
    f.write("static const uint8_t %s[%d] PROGMEM = {\n" % (name, len(data)))
    for i in range(0, len(data), 20):
        row = ",".join("0x%02x" % b for b in data[i:i + 20])
        f.write("  " + row + ",\n")
    f.write("};\n\n")


def write_moon_header(icon_dir):
    """Emits icons_moon.h from the PNGs draw_moons left in icon_dir."""
    total = 0
    with open(MOON_OUT_PATH, 'w', newline='\n') as f:
        f.write('/* Moon-phase widget icons, drawn by\n'
                ' * tools/generate_color_icons.py (see draw_moons). Pure\n'
                ' * black/white, so unlike icons_color.h these are compiled\n'
                ' * into EVERY panel build. Same 4-bit index format:\n'
                ' * 0 transparent, 1 black, 2 white.\n'
                ' *\n'
                ' * %d steps around the synodic cycle, index 0 = new. The\n'
                ' * shadow and the limb are solid black; only the lit side\n'
                ' * is dithered, which is what puts the craters there.\n'
                ' *\n'
                ' * GENERATED FILE -- do not edit by hand.\n'
                ' */\n\n'
                '#ifndef __ICONS_MOON_H__\n'
                '#define __ICONS_MOON_H__\n\n'
                '#include <Arduino.h>\n\n' % MOON_STEPS)
        for name in MOON_NAMES:
            path = os.path.join(icon_dir, name + '.png')
            for wsize in (48, 40):
                data = pack(quantize(path, wsize, dither=True,
                                     allowed=MOON_PALETTE))
                total += len(data)
                emit(f, '%s_%d' % (name, wsize), data)
        f.write('static const uint8_t * const MOON_DITHER_48[%d] = {\n'
                % MOON_STEPS)
        for name in MOON_NAMES:
            f.write('  %s_48,\n' % name)
        f.write('};\nstatic const uint8_t * const MOON_DITHER_40[%d] = {\n'
                % MOON_STEPS)
        for name in MOON_NAMES:
            f.write('  %s_40,\n' % name)
        f.write('};\n\n#endif\n')
    print("wrote %s (%d bytes of icon data)" % (MOON_OUT_PATH, total))


def main():
    """Regenerates icons_moon.h only.

    This script used to emit icons_color.h as well, but that header is
    produced by generate_final_icons.py now -- it carries a dark-background
    variant of every icon that this script knows nothing about, so letting
    the old writer run here silently deleted half the file. The rest of the
    module is still the shared toolbox (fetch_icons, quantize, pack, emit);
    generate_final_icons.py imports it.
    """
    icon_dir = sys.argv[1] if len(sys.argv) > 1 else os.path.join(
        os.path.dirname(__file__), "inkypi_icons")
    os.makedirs(icon_dir, exist_ok=True)
    draw_moons(icon_dir)
    write_moon_header(icon_dir)


if __name__ == "__main__":
    main()
