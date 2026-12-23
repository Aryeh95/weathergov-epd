#!/usr/bin/env python3
"""4-bit (16-level, anti-aliased) fonts for the PaperDIY's 960x540 layout
(renderer960.cpp), whose panel shows 16 greys at 234 ppi.

Each glyph is rendered by FreeType with light hinting (stems placed on whole
pixels vertically only, so the curves keep their shape) and stored as its
coverage, 0 (none) .. 15 (full), two dots a byte, the first in the high
nibble, each glyph starting on a byte. The renderer blends each dot between
the background's level and the ink's by that coverage, so the same face
draws on white, on grey or in white on black.

Faces are sized in pixels (the em), not points: the panel's 234 ppi is the
only density they are drawn at. Bitter's variable font gives the weights:
400 for text, 600 for numbers and headings. The large sizes carry only the
characters numbers need.

    python tools/fontconvert4.py

Writes lib/esp32-weather-epd-assets/fonts/Paper4/<Face>.h for each face and
fonts/Paper4.h, which includes them all and declares font4.h's Font4.

    pip install freetype-py
"""
import os
import sys

import freetype

HERE = os.path.dirname(os.path.abspath(__file__))
TTF = os.path.join(HERE, "..", "fonts", "ttf", "Bitter-var.ttf")
FONT_DIR = os.path.join(HERE, "..", "platformio", "lib",
                        "esp32-weather-epd-assets", "fonts")
FIRST, LAST = 0x20, 0xFF
NUMBERS = "0123456789.,-+%:/ " + chr(0xB0)

# (name, weight, em in pixels, characters or None for all of Latin-1)
FACES = [("R14", 400, 14, None), ("R16", 400, 16, None),
         ("R18", 400, 18, None), ("R20", 400, 20, None),
         ("R22", 400, 22, None), ("R26", 400, 26, None),
         ("R30", 400, 30, None),
         ("S16", 600, 16, None), ("S18", 600, 18, None),
         ("S20", 600, 20, None), ("S22", 600, 22, None),
         ("S26", 600, 26, None), ("S30", 600, 30, None),
         ("S36", 600, 36, None), ("S44", 600, 44, None),
         ("S56", 600, 56, NUMBERS), ("S72", 600, 72, NUMBERS),
         ("S112", 500, 112, NUMBERS)]


def open_face(weight):
    face = freetype.Face(TTF)
    if face.has_multiple_masters:
        info = face.get_variation_info()
        coords = [a.default for a in info.axes]
        for i, a in enumerate(info.axes):
            if a.tag == b"wght" or a.name.lower() == "weight":
                coords[i] = float(weight)
        face.set_var_design_coords(coords)
    return face


def render(weight, px, only):
    face = open_face(weight)
    face.set_pixel_sizes(0, px)
    flags = freetype.FT_LOAD_TARGET_LIGHT
    bitmaps = bytearray()
    glyphs = []
    for code in range(FIRST, LAST + 1):
        char = bytes([code]).decode("latin-1")
        if (only is not None and char not in only) or code == 0x7F \
                or 0x80 <= code < 0xA0:
            glyphs.append((len(bitmaps), 0, 0, 0, 0, 0))
            continue
        face.load_char(char, flags)
        face.glyph.render(freetype.FT_RENDER_MODE_NORMAL)
        g = face.glyph
        bm = g.bitmap
        w, h, pitch, buf = bm.width, bm.rows, bm.pitch, bm.buffer
        off = len(bitmaps)
        for y in range(h):
            row = [buf[y * pitch + x] for x in range(w)]
            # coverage 0..255 -> 0..15, rounded; a faint fringe below 1/30
            # is dropped
            lv = [0 if c < 9 else min(15, (c * 15 + 127) // 255) for c in row]
            for x in range(0, w, 2):
                hi = lv[x]
                lo = lv[x + 1] if x + 1 < w else 0
                bitmaps.append((hi << 4) | lo)
        adv = (g.advance.x + 32) >> 6
        glyphs.append((off, w, h, adv, g.bitmap_left, -g.bitmap_top))
    asc = (face.size.ascender + 32) >> 6
    desc = (-face.size.descender + 32) >> 6
    y_adv = (face.size.height + 32) >> 6
    return bytes(bitmaps), glyphs, y_adv, asc, desc


def emit(name, bitmaps, glyphs, y_adv, asc, desc):
    out = ["// Bitter, %s, 4 bits a dot (tools/fontconvert4.py) -- do not edit" % name,
           "#pragma once", ""]
    out.append("static const uint8_t P4_%sBitmaps[] PROGMEM = {" % name)
    for i in range(0, len(bitmaps), 16):
        chunk = ",".join("0x%02X" % b for b in bitmaps[i:i + 16])
        out.append("  " + chunk + ",")
    if not bitmaps:
        out.append("  0,")
    out.append("};")
    out.append("static const Glyph4 P4_%sGlyphs[] PROGMEM = {" % name)
    for i, (off, w, h, adv, xo, yo) in enumerate(glyphs):
        out.append("  {%d,%d,%d,%d,%d,%d}," % (off, w, h, adv, xo, yo))
    out.append("};")
    out.append("static const Font4 P4_%s = {P4_%sBitmaps, P4_%sGlyphs, 0x%02X, 0x%02X, %d, %d, %d};"
               % (name, name, name, FIRST, LAST, y_adv, asc, desc))
    return "\n".join(out) + "\n"


def main():
    fam_dir = os.path.join(FONT_DIR, "Paper4")
    os.makedirs(fam_dir, exist_ok=True)
    total = 0
    names = []
    for name, weight, px, only in FACES:
        bm, gl, ya, asc, desc = render(weight, px, only)
        if max(o for o, *_ in gl) + 1 > 0xFFFFFFFF:
            sys.exit("too big")
        with open(os.path.join(fam_dir, "P4_%s.h" % name), "w",
                  encoding="utf-8", newline="\n") as f:
            f.write(emit(name, bm, gl, ya, asc, desc))
        size = len(bm) + len(gl) * 12
        total += size
        names.append(name)
        print("P4_%-6s %3d px  %7d bytes" % (name, px, size))
    with open(os.path.join(FONT_DIR, "Paper4.h"), "w", encoding="utf-8",
              newline="\n") as f:
        f.write("// Bitter in 4 bits for the 960x540 layout (tools/fontconvert4.py)\n"
                "#pragma once\n#include \"font4.h\"\n\n")
        for n in names:
            f.write('#include "Paper4/P4_%s.h"\n' % n)
    print("total %d bytes (%.0f KB of flash)" % (total, total / 1024))


if __name__ == "__main__":
    main()
