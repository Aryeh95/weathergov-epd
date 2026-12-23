// The 4-bit (16-level) font format of tools/fontconvert4.py, for the
// PaperDIY's 960x540 layout (renderer960.cpp).
#pragma once
#include <stdint.h>

struct Glyph4
{
  uint32_t off;   // into the face's bitmaps: rows of (w + 1) / 2 bytes
  uint8_t w, h;   // the bitmap's size
  uint8_t adv;    // to the next glyph's origin
  int8_t xo, yo;  // the bitmap's top left from the origin on the baseline
};

struct Font4
{
  const uint8_t *bitmaps;  // coverage 0..15, two dots a byte, high first
  const Glyph4 *glyphs;
  uint8_t first, last;
  uint8_t yAdvance;        // line to line
  uint8_t ascent, descent;
};
