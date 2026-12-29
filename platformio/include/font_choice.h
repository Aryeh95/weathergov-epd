#pragma once

#include "config.h"
#include "fonts/font_names.h"

// The fixed-size layouts use separate glyph tables but share the portal's
// family indices and settings.cpp's locale validation.
static inline bool usesLodestar(int index)
{
  return strcmp(FONT_FAMILY_NAMES[index], "LodestarPlus") == 0;
}
