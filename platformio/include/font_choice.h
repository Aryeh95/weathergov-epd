#pragma once

#include "config.h"
#ifdef DISP_7C_709
// The 709 renderer uses fixed pixel sizes, independent of the GFX font table.
#include "fonts/font_encoding.h"
enum FontFamily709 {
  FONT709_Bitter,
  FONT709_FreeSans,
  FONT709_NV_Jost,
  FONT709_NV_Legible_Next,
  FONT709_NV_NinePoint,
#if FONT_INCLUDE_LodestarPlus
  FONT709_LodestarPlus,
#endif
  FONT_FAMILY_NAME_COUNT
};
static const char *const FONT_FAMILY_NAMES[] = {
  "Bitter", "FreeSans", "NVJost", "NVLegibleNext", "NVNinePoint",
#if FONT_INCLUDE_LodestarPlus
  "LodestarPlus",
#endif
};
static_assert(sizeof(FONT_FAMILY_NAMES) / sizeof(*FONT_FAMILY_NAMES) == FONT_FAMILY_NAME_COUNT,
              "709 font names must follow FontFamily709");
static const uint8_t FONT_FAMILY_ENCODING[FONT_FAMILY_NAME_COUNT] = {}; // all Latin-1
#else
#include "fonts/font_names.h"
#endif

// The fixed-size layouts use separate glyph tables but share the portal's
// family indices and settings.cpp's locale validation.
static inline bool usesLodestar(int index)
{
  return strcmp(FONT_FAMILY_NAMES[index], "LodestarPlus") == 0;
}
