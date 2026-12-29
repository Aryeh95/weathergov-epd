/* Renderer for the XIAO ePaper EE05's 4.26in panel, for esp32-weather-epd.
 * Copyright (C) 2026
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

/* Seeed's 4.26in panel is Good Display's GDEQ0426T82 glass: 800x480 at
 * 219 ppi, black and white, with a waveform for four greys. The layout is
 * its own, in pages:
 *
 *   0  home      now, three tiles (chosen in the portal: HOME_TILES), the
 *                next 24 hours as a graph and five days -- in the four
 *                greys, drawn by each scheduled update (a full refresh,
 *                about 4 s)
 *   1  hours     the next 24 hours, every two: temperature, what it feels
 *                like, the chance of rain, the wind
 *   2  week      seven days: rain, wind, and each day's range against the
 *                week's
 *
 * Pages 1 and 2 are turned to with KEY3 and drawn from the weather the last
 * update kept (snapshot.h), without the network, in black and white: a
 * full refresh in about 1.6 s. main.cpp decides which page is drawn when.
 *
 * Greys on this glass: light grey reads well; dark grey comes out lighter
 * than its name, so it is kept for areas (the rain bars), and lines and
 * text stay black. In black and white anything not white is black, so the
 * black-and-white pages draw with outlines, not fills.
 */

#include "config.h"

#if defined(DISP_4G_426)

#include <algorithm>
#include <cmath>
#include <SPI.h>
#if defined(DISP_426_ON_E6)
#include <GxEPD2_7C.h>
#else
#include <GxEPD2_4G_4G.h>
#include <GxEPD2_4G_BW.h>
#if defined(ESP32)
#include "epd426.h"
#endif
#endif
#include <aqi.h>
#include "_locale.h"
#include "_strftime.h"
#include "renderer.h"
#include "units.h"
#include "api_response.h"
#include "conversions.h"
#include "display_utils.h"
#include "rtl.h"
#include "history.h"
#include "text426.h"
#include "sun.h"
#include "smooth.h"
#include "update_check.h"

#if FONT_INCLUDE_LodestarPlus
#include "font_choice.h"
#include "fonts/LodestarPlus.h"
constexpr bool smallFace(const char *size)
{
  return size[1] == 'p' || (size[0] == '1' && size[1] == '0');
}
#define LATIN_FACE(size) (usesLodestar(smallFace(#size) \
                            ? FONT_SMALL_FAMILY_INDEX : FONT_FAMILY_INDEX) \
                            ? &LodestarPlus_##size : &Bitter_##size)
#else
#define LATIN_FACE(size) (&Bitter_##size)
#endif

// Latin face, or in its place at every size the family whose high slots carry
// the language's letters: Heebo the Hebrew ones, Lato CE the Central
// European ones. FACE(10pt8b) is the 10 pt face of the one in use.
#if LANGUAGES_ALL || LOCALE_FONT_ENCODING == 0
#include "fonts/Bitter/Bitter_8pt8b.h"
#include "fonts/Bitter/Bitter_9pt8b.h"
#include "fonts/Bitter/Bitter_10pt8b.h"
#include "fonts/Bitter/Bitter_11pt8b.h"
#include "fonts/Bitter/Bitter_12pt8b.h"
#include "fonts/Bitter/Bitter_14pt8b.h"
#include "fonts/Bitter/Bitter_16pt8b.h"
#include "fonts/Bitter/Bitter_18pt8b.h"
#include "fonts/Bitter/Bitter_20pt8b.h"
#include "fonts/Bitter/Bitter_26pt8b.h"
#include "fonts/Bitter/Bitter_48pt8b_temperature.h"
#endif
#if LANGUAGES_ALL || LOCALE_FONT_ENCODING == 1
#include "fonts/Heebo/Heebo_8pt8b.h"
#include "fonts/Heebo/Heebo_9pt8b.h"
#include "fonts/Heebo/Heebo_10pt8b.h"
#include "fonts/Heebo/Heebo_11pt8b.h"
#include "fonts/Heebo/Heebo_12pt8b.h"
#include "fonts/Heebo/Heebo_14pt8b.h"
#include "fonts/Heebo/Heebo_16pt8b.h"
#include "fonts/Heebo/Heebo_18pt8b.h"
#include "fonts/Heebo/Heebo_20pt8b.h"
#include "fonts/Heebo/Heebo_26pt8b.h"
#include "fonts/Heebo/Heebo_48pt8b_temperature.h"
#endif
#if LANGUAGES_ALL || LOCALE_FONT_ENCODING == 2
#include "fonts/Lato_CE/Lato_CE_8pt8b.h"
#include "fonts/Lato_CE/Lato_CE_9pt8b.h"
#include "fonts/Lato_CE/Lato_CE_10pt8b.h"
#include "fonts/Lato_CE/Lato_CE_11pt8b.h"
#include "fonts/Lato_CE/Lato_CE_12pt8b.h"
#include "fonts/Lato_CE/Lato_CE_14pt8b.h"
#include "fonts/Lato_CE/Lato_CE_16pt8b.h"
#include "fonts/Lato_CE/Lato_CE_18pt8b.h"
#include "fonts/Lato_CE/Lato_CE_20pt8b.h"
#include "fonts/Lato_CE/Lato_CE_26pt8b.h"
#include "fonts/Lato_CE/Lato_CE_48pt8b_temperature.h"
#endif
#if LANGUAGES_ALL
static const GFXfont *face(const GFXfont *latin1, const GFXfont *hebrew,
                           const GFXfont *latin2)
{
  return LC_FONT_ENCODING == 1 ? hebrew : LC_FONT_ENCODING == 2 ? latin2 : latin1;
}
#define FACE(size) face(LATIN_FACE(size), &Heebo_##size, &Lato_CE_##size)
#elif LOCALE_FONT_ENCODING == 1
#define FACE(size) (&Heebo_##size)
#elif LOCALE_FONT_ENCODING == 2
#define FACE(size) (&Lato_CE_##size)
#else
#define FACE(size) LATIN_FACE(size)
#endif

#include "icons/icons_24x24.h"
#include "icons/icons_48x48.h"
#include "icons/icons_196x196.h"
#include "assets426/moon426.h"
#if defined(COLOR_426)
#include "assets426/icons426c.h"
#endif
#if defined(COLOR_426)
#include "assets709/bluenoise709.h"   // the 7.09's dot screen
#endif

#if defined(DISP_426_ON_E6)
// On the reTerminal E1002 (-e seeed_reterminal_e1002_426c): its 7.3in
// Spectra 6 (GDEP073E01), the same 800x480. Its full refresh (~28 s) outlasts GxEPD2's 20 s busy
// timeout, as in renderer.cpp, and waits in light sleep with control lines held.
class PanelE6 : public GxEPD2_730c_GDEP073E01
{
public:
  PanelE6(int16_t cs, int16_t dc, int16_t rst, int16_t busy)
      : GxEPD2_730c_GDEP073E01(cs, dc, rst, busy)
  {
    // 90 s: below about 19 C the panel's own set runs 2299 frames (46 s)
    _busy_timeout = 90000000; // us
  }
  void refresh(bool partial_update_mode = false) override
  {
    _canLightSleep = true;
    setBusyCallback(&busySleepCb, this);
    GxEPD2_730c_GDEP073E01::refresh(partial_update_mode);
    setBusyCallback(nullptr);
    _canLightSleep = false;
  }
  void refresh(int16_t x, int16_t y, int16_t w, int16_t h) override
  {
    _canLightSleep = true;
    setBusyCallback(&busySleepCb, this);
    GxEPD2_730c_GDEP073E01::refresh(x, y, w, h);
    setBusyCallback(nullptr);
    _canLightSleep = false;
  }

private:
  bool _canLightSleep = false;
  static void busySleepCb(const void *param)
  {
    auto *self = const_cast<PanelE6 *>(static_cast<const PanelE6 *>(param));
    if (!self || !self->_power_is_on || !self->_canLightSleep)
    {
      delay(1);
      return;
    }
    self->_canLightSleep = false;
    const int16_t holdPins[] = {
      static_cast<int16_t>(PIN_EPD_PWR),
      self->_cs,
      self->_dc,
      self->_rst,
      static_cast<int16_t>(PIN_SD_EN),
      static_cast<int16_t>(PIN_SD_CS),
    };
    waitBusyLightSleep(self->_busy, static_cast<uint8_t>(self->_busy_level),
                       self->_busy_timeout / 1000U, holdPins,
                       sizeof(holdPins) / sizeof(holdPins[0]));
  }
};
static GxEPD2_7C<CountedPanel<PanelE6>, PanelE6::HEIGHT / 4> e6(
  CountedPanel<PanelE6>(PIN_EPD_CS, PIN_EPD_DC, PIN_EPD_RST, PIN_EPD_BUSY));
#else
typedef CountedPanel<GxEPD2_426_GDEQ0426T82> Panel426;
// The greys in four bands of 120 rows: with a buffer for the whole page
// (96000 bytes) the library's fillScreen() never ends, as it counts with a
// uint16_t.
static GxEPD2_4G_4G<Panel426, Panel426::HEIGHT / 4> grey(
  Panel426(PIN_EPD_CS, PIN_EPD_DC, PIN_EPD_RST, PIN_EPD_BUSY));
// Black and white in two halves of 240 rows, on the same driver. Not the
// whole page at once: the driver indexes the buffer with an int16_t, so
// past byte 32767 (row 327 of a 48000-byte page) it sends what lies before
// the buffer instead -- the top of the page, as the board sits, was noise.
static GxEPD2_4G_BW_R<Panel426, Panel426::HEIGHT / 2> bw(grey.epd2);
#if defined(ESP32)
// FAST_REFRESH: every page in greys, without flashing. It compares each page
// with the last one, which it keeps in LittleFS while the board sleeps.
static Epd426 epd426(PIN_EPD_CS, PIN_EPD_DC, PIN_EPD_RST, PIN_EPD_BUSY);
#endif
#endif

Display426 display;

static bool s_wantGrey = true;   // what the next initDisplay() sets up
static bool s_grey = true;       // what the page being drawn is
static bool s_fast = false;      // whether it is drawn by epd426

static const uint16_t K  = GxEPD_BLACK;
static const uint16_t DG = GxEPD_DARKGREY;
static const uint16_t LG = GxEPD_LIGHTGREY;
static const uint16_t W  = GxEPD_WHITE;

/* More tones than the four levels: two levels dot by dot, a checker, which
 * at 219 ppi reads as a tone of its own. Measured (L*, black 16, dark grey
 * 69, light grey 81, white 100): black + dark grey 39, black + light grey
 * 47, dark + light grey 74, dark grey + white 89, light grey + white 93.
 * Drawn as these stand-in colours, which nothing else uses (black is 0).
 */
static const uint16_t T_KDG  = 0x0001;
static const uint16_t T_KLG  = 0x0002;
static const uint16_t T_DGLG = 0x0003;
static const uint16_t T_DGW  = 0x0004;
static const uint16_t T_LGW  = 0x0005;

#if defined(COLOR_426)
static const uint16_t T_PRECIP = 0x0006;   // a checker of blue and white
static const uint16_t C_HI   = GxEPD_RED;  // highs and the temperature line
static const uint16_t C_LO   = GxEPD_BLUE; // lows and the dew point
static const uint16_t C_RAIN = T_PRECIP;
// the mixed inks of the air quality levels, as checkers of two inks
static const uint16_t T_ORANGE = 0x0007;   // red and yellow
static const uint16_t T_PURPLE = 0x0008;   // red and blue
static const uint16_t T_MAROON = 0x0009;   // red and black
/* A tile in the colour of its level (air quality, pollen): a band of the
 * EPA's colour, Good .. Hazardous, behind the words under the value, in
 * the ink that reads on each.
 */
struct Level426 { uint16_t fill, ink; };
static const Level426 LEVELS_426[6] = {
  {GxEPD_GREEN, W}, {GxEPD_YELLOW, K}, {T_ORANGE, K},
  {GxEPD_RED, W},   {T_PURPLE, W},     {T_MAROON, W}};
#endif

/* Everything is drawn through this: it turns the stand-in colours into
 * their checkers and hands each dot to the display set up for the page.
 */
class Mixer426 : public Adafruit_GFX
{
public:
  Mixer426() : Adafruit_GFX(DISP_WIDTH, DISP_HEIGHT) {}
#if defined(DISP_426_ON_E6)
  Adafruit_GFX *target = &e6;
#else
  Adafruit_GFX *target = &grey;
#endif
  void drawPixel(int16_t x, int16_t y, uint16_t color) override
  {
#if defined(COLOR_426)
    // in colour (the E1002) there are no greys, so each grey is a
    // screen of black dots as dark as it was, in the 7.09's blue noise
    // (Bayer's grid showed as crosses at 127 ppi too, 2026-10-28);
    // T_PRECIP and the other half-and-half mixes stay checkers
    float share = -1.0f;
    switch (color)
    {
    case GxEPD_DARKGREY:  share = 0.35f; break;
    case GxEPD_LIGHTGREY: share = 0.20f; break;
    case T_KDG:  share = 0.67f; break;
    case T_KLG:  share = 0.60f; break;
    case T_DGLG: share = 0.28f; break;
    case T_DGW:  share = 0.17f; break;
    case T_LGW:  share = 0.10f; break;
    case T_PRECIP:
      color = ((x + y) & 1) ? GxEPD_BLUE : W;
      break;
    case T_ORANGE:
      color = ((x + y) & 1) ? GxEPD_RED : GxEPD_YELLOW;
      break;
    case T_PURPLE:
      color = ((x + y) & 1) ? GxEPD_RED : GxEPD_BLUE;
      break;
    case T_MAROON:
      color = ((x + y) & 1) ? GxEPD_RED : K;
      break;
    default: break;
    }
    if (share >= 0.0f)
    {
      color = share * 256.0f > BLUE_NOISE709[y & 63][x & 63] + 0.5f ? K : W;
    }
    target->drawPixel(x, y, color);
    return;
#endif
    if (color >= T_KDG && color <= T_LGW)
    {
      static const uint16_t A[6] = {0, K, K, DG, DG, LG};
      static const uint16_t B[6] = {0, DG, LG, LG, W, W};
      color = ((x + y) & 1) ? A[color] : B[color];
    }
    target->drawPixel(x, y, color);
  }
};
static Mixer426 mixer;
static Adafruit_GFX *g = &mixer;  // what the page is drawn on

/* The home page's tones: the header band and its ink, the tiles, the rain
 * bars, every other forecast day, and the area under the temperature
 * (white: none). PALETTE_426 picks one.
 */
struct Palette426
{
  uint16_t header, headerInk, tile, rain, dayAlt, tempFill;
};
static const Palette426 PALETTES_426[] = {
  {K,     W, LG,    LG,    LG,    W},      // 0 as it was
  {T_KDG, W, LG,    DG,    LG,    W},      // 1 charcoal header
  {K,     W, T_LGW, T_KLG, T_LGW, W},      // 2 soft tiles, dark rain
  {LG,    K, T_LGW, DG,    T_LGW, W},      // 3 light header
  {K,     W, LG,    T_KLG, LG,    T_LGW},  // 4 filled temperature
  {K,     W, DG,    LG,    T_DGW, W},      // 5 bold tiles
};
int PALETTE_426 = 2;   // chosen on the panel 2026-10-18
int HOURS_LAYOUT_426 = 1;   // the tables, chosen 2026-10-18

/* The palette of the page being drawn: the black-and-white pages keep the
 * first, whose header is black.
 */
static const Palette426 &pal()
{
  const int n = sizeof(PALETTES_426) / sizeof(PALETTES_426[0]);
  return PALETTES_426[(s_grey && PALETTE_426 >= 0 && PALETTE_426 < n)
                      ? PALETTE_426 : 0];
}

static const int HEADER_H = 54;

bool Display426::nextPage()
{
#if defined(DISP_426_ON_E6)
  return e6.nextPage();
#else
#if defined(ESP32)
  if (s_fast)
  {
    return epd426.nextPage();
  }
#endif
  return s_grey ? grey.nextPage() : bw.nextPage();
#endif
}

void setGreyMode426(bool wantGrey)
{
  s_wantGrey = wantGrey;
}

void setCleanRefresh426(bool clean)
{
#if !defined(DISP_426_ON_E6) && defined(ESP32)
  epd426.forceCleanNext(clean);
#else
  (void)clean;
#endif
}

/* ------------------------------------------------------------------ text */

uint16_t getStringWidth(const String &text)
{
  int16_t x1, y1;
  uint16_t w, h;
  g->getTextBounds(shapeText(text), 0, 0, &x1, &y1, &w, &h);
  return w;
}

uint16_t getStringHeight(const String &text)
{
  int16_t x1, y1;
  uint16_t w, h;
  g->getTextBounds(shapeText(text), 0, 0, &x1, &y1, &w, &h);
  return h;
}

void drawString(int16_t x, int16_t y, const String &text, alignment_t alignment,
                uint16_t color)
{
  int16_t x1, y1;
  uint16_t w, h;
  g->setTextColor(color);
  const String shaped = shapeText(text);
  g->getTextBounds(shaped, x, y, &x1, &y1, &w, &h);
  // align the ink, not the cursor (see renderer.cpp)
  const int16_t bearing = x1 - x;
  if (alignment == RIGHT)
  {
    x = x - w - bearing;
  }
  if (alignment == CENTER)
  {
    x = x - w / 2 - bearing;
  }
  g->setCursor(x, y);
  g->print(shaped);
}

void drawMultiLnString(int16_t x, int16_t y, const String &text,
                       alignment_t alignment, uint16_t max_width,
                       uint16_t max_lines, int16_t line_spacing,
                       uint16_t color)
{
  String rest = text;
  rest.trim();
  for (uint16_t line = 0; line < max_lines && !rest.isEmpty(); ++line)
  {
    // the longest run of words that fits
    int end = rest.length();
    while (end > 0 && getStringWidth(rest.substring(0, end)) > max_width)
    {
      const int sp = rest.lastIndexOf(' ', end - 1);
      if (sp <= 0)
      {
        break;
      }
      end = sp;
    }
    String part = rest.substring(0, end);
    rest = rest.substring(end);
    rest.trim();
    if (line == max_lines - 1 && !rest.isEmpty())
    {
      part += "...";
    }
    drawString(x, y + line * line_spacing, part, alignment, color);
  }
}

/* The text cut short with ".." until it fits in `maxW`. */
static String fitted(const String &text, int maxW)
{
  if (text.isEmpty() || getStringWidth(text) <= maxW)
  {
    return text;
  }
  String s = text;
  while (s.length() > 1 && getStringWidth(s + "..") > maxW)
  {
    int end = static_cast<int>(s.length()) - 1;
    while (end > 0 && (static_cast<uint8_t>(s[end]) & 0xC0) == 0x80)
    {
      --end;
    }
    s.remove(end);
  }
  s.trim();
  return s + "..";
}

/* ---------------------------------------------------------------- shapes */

/* A 1-bit icon of the project's (a 0 bit is ink) in one colour. */
static void drawIcon(int16_t x, int16_t y, const uint8_t *bmp, int16_t w,
                     int16_t h, uint16_t color)
{
  if (!bmp)
  {
    return;
  }
  const int16_t stride = (w + 7) / 8;
  for (int16_t j = 0; j < h; ++j)
  {
    for (int16_t i = 0; i < w; ++i)
    {
      const uint8_t b = pgm_read_byte(&bmp[j * stride + i / 8]);
      if (!(b & (0x80 >> (i & 7))))
      {
        g->drawPixel(x + i, y + j, color);
      }
    }
  }
}

/* The moon as it is tonight: NASA's map of its near side (moon426.h), lit
 * for the phase and error-diffused into the panel's four levels by their
 * measured brightness, the way the 1600x1200 layout's moon is drawn in its
 * inks. The night side is black; a dark grey ring keeps the bright limb
 * apart from a light tile. `frac` is moonPhaseFraction(); `south` turns the
 * moon over, as it looks from the southern hemisphere.
 */
static void drawPhotoMoon(int16_t cx, int16_t cy, double frac, bool south)
{
  const int N = MOON426_PX;
  // the levels' brightness relative to white, measured on the test card, by
  // the panel's own refresh and by epd426
  static const float REFLS[2][4] = {{0.020f, 0.395f, 0.590f, 1.0f},
                                    {0.038f, 0.135f, 0.530f, 1.0f}};
  const float *REFL = REFLS[s_fast ? 1 : 0];
  static const uint16_t INK[4] = {K, DG, LG, W};
  static float tone[MOON426_PX * MOON426_PX];
  // outside the disc (diffused error can take a dark dot below 0)
  const float OUTSIDE = -1000.0f;
  const float e = static_cast<float>(2.0 * M_PI * frac);
  const float se = std::sin(e), ce = std::cos(e);
  for (int j = 0; j < N; ++j)
  {
    for (int i = 0; i < N; ++i)
    {
      const float x = (i + 0.5f) / N * 2 - 1, y = (j + 0.5f) / N * 2 - 1;
      const float r2 = x * x + y * y;
      if (r2 > 1.0f)
      {
        tone[j * N + i] = OUTSIDE;
        continue;
      }
      const float z = std::sqrt(1.0f - r2);
      const float ndl = x * se - z * ce;
      const float lit = std::max(0.0f, std::min(1.0f, ndl * 6))
                      * (0.72f + 0.28f * std::max(0.0f, ndl));
      const float alb = pgm_read_byte(&MOON426_ALBEDO[j * N + i]) / 255.0f;
      tone[j * N + i] = (0.30f + 0.70f * alb) * lit;
    }
  }
  // Floyd-Steinberg, in light (the panel's checkers come out a little
  // darker than their average, which keeps the craters' contrast)
  const float rr = (N / 2.0f) * (N / 2.0f), limb = (N / 2.0f - 1.0f) * (N / 2.0f - 1.0f);
  for (int j = 0; j < N; ++j)
  {
    for (int i = 0; i < N; ++i)
    {
      const float v = tone[j * N + i];
      if (v <= OUTSIDE)
      {
        continue;
      }
      int k = 0;
      for (int l = 1; l < 4; ++l)
      {
        if (std::fabs(REFL[l] - v) < std::fabs(REFL[k] - v)) {k = l;}
      }
      const float err = v - REFL[k];
      auto spread = [&](int ii, int jj, float w) {
        if (ii >= 0 && ii < N && jj < N && tone[jj * N + ii] > OUTSIDE)
        {
          tone[jj * N + ii] += err * w;
        }
      };
      spread(i + 1, j, 7 / 16.0f);
      spread(i - 1, j + 1, 3 / 16.0f);
      spread(i, j + 1, 5 / 16.0f);
      spread(i + 1, j + 1, 1 / 16.0f);
      const float dx = i + 0.5f - N / 2.0f, dy = j + 0.5f - N / 2.0f;
      const float d2 = dx * dx + dy * dy;
      uint16_t c = INK[k];
      if (d2 > limb && d2 <= rr && k > 1)
      {
        c = DG;                    // the ring, where the limb is lit
      }
      const int px = south ? N - 1 - i : i, py = south ? N - 1 - j : j;
      g->drawPixel(cx - N / 2 + px, cy - N / 2 + py, c);
    }
  }
}

#if defined(COLOR_426)
/* One of the E1002's colour icons (icons_color.h: 4 bits a dot, 0 nothing
 * drawn), from `src` dots square to `dst`, nearest dot. */
static void drawColorIcon426(int16_t x, int16_t y, const uint8_t *data,
                             int src, int dst)
{
  static const uint16_t INK[7] = {0, K, W, GxEPD_RED, GxEPD_YELLOW,
                                  GxEPD_GREEN, GxEPD_BLUE};
  for (int py = 0; py < dst; ++py)
  {
    for (int px = 0; px < dst; ++px)
    {
      const int32_t n = static_cast<int32_t>(py * src / dst) * src
                        + px * src / dst;
      const uint8_t b = pgm_read_byte(&data[n >> 1]);
      const uint8_t v = (n & 1) ? (b & 0x0F) : (b >> 4);
      if (v && v < 7)
      {
        g->drawPixel(x + px, y + py, INK[v]);
      }
      else if (v == 7)
      {
        g->drawPixel(x + px, y + py, ((x + px + y + py) & 1) ? GxEPD_RED : GxEPD_YELLOW);
      }
      else if (v == 8)
      {
        g->drawPixel(x + px, y + py, ((x + px + y + py) & 1) ? W : K);
      }
      else if (v == 9)
      {
        g->drawPixel(x + px, y + py, ((x + px + y + py) & 1) ? W : GxEPD_BLUE);
      }
    }
  }
}
#endif

#if defined(COLOR_426)
/* The colour condition icon for an OpenWeatherMap-style id, at 138 or 48
 * dots: the ids turned into pictures as on the 800x480 colour panels. */
static const uint8_t *conditionIcon426(int id, bool day, int size)
{
  const char *base;
  if      (id >= 200 && id < 300)  {base = "11";}
  else if (id >= 300 && id < 500)  {base = "09";}
  else if (id >= 500 && id < 511)  {base = "10";}
  else if (id == 511)              {base = "13";}
  else if (id > 511 && id < 600)   {base = "09";}
  else if (id >= 600 && id < 700)  {base = "13";}
  else if (id >= 700 && id < 800)  {base = "50";}
  else if (id == 800)              {base = "01";}
  else if (id == 801 || id == 802) {base = "022";}
  else if (id == 803)              {base = "02";}
  else                             {base = "04";}
  char want[8], wantDay[8];
  snprintf(want, sizeof(want), "%s%c", base, day ? 'd' : 'n');
  snprintf(wantDay, sizeof(wantDay), "%sd", base);
  const Icon426c *found = nullptr;
  for (const Icon426c &ic : ICONS426C)
  {
    if (strcmp(ic.code, want) == 0) {found = &ic; break;}
    if (strcmp(ic.code, wantDay) == 0) {found = &ic;}
  }
  if (!found) {return nullptr;}
  return size == 138 ? found->px138 : found->px48;
}
#endif

/* A dotted horizontal rule. */
static void dottedLine(int16_t x0, int16_t x1, int16_t y, uint16_t color)
{
  for (int16_t x = x0; x <= x1; x += 6)
  {
    g->drawPixel(x, y, color);
  }
}

/* A rounded box: filled light grey on the grey page, outlined in black and
 * white.
 */
static void tile(int16_t x, int16_t y, int16_t w, int16_t h)
{
#if defined(COLOR_426)
  // in colour, outlined: the greys are screens of dots there, which break
  // up the small text written on them
  g->drawRoundRect(x, y, w, h, 12, K);
  g->drawRoundRect(x + 1, y + 1, w - 2, h - 2, 11, K);
  return;
#endif
  if (s_grey)
  {
    g->fillRoundRect(x, y, w, h, 12, pal().tile);
  }
  else
  {
    g->drawRoundRect(x, y, w, h, 12, K);
    g->drawRoundRect(x + 1, y + 1, w - 2, h - 2, 11, K);
  }
}

/* ----------------------------------------------------------------- units */

/* "40°", or "--" for no reading */
static String deg(float kelvin)
{
  if (std::isnan(kelvin))
  {
    return "--";
  }
  return String(static_cast<int>(std::lround(tempInUnit(kelvin)))) + "\260";
}

/* a wind speed (m/s) as "12 mph" */
static String speed(float ms)
{
  return speedText(ms);
}

/* sea-level pressure (hPa) as the number and its unit */
static void pressure(int hPa, String &value, String &unit)
{
  if (hPa <= 0)
  {
    value = "--";
    unit = "";
    return;
  }
  switch (UNIT_PRESSURE)
  {
  case PRES_INHG:
    value = String(pressureInUnit(hPa), 2);
    break;
  case PRES_MMHG:
  case PRES_MBAR:
    value = String(static_cast<int>(std::lround(pressureInUnit(hPa))));
    break;
  default: // (pascals, atmospheres and the rest: hectopascals here)
    value = String(hPa);
    unit = TXT_UNITS_PRES_HECTOPASCALS;
    return;
  }
  unit = pressureUnitText();
}

/* visibility (m) as the number and its unit */
static void distance(int metres, String &value, String &unit)
{
  if (metres < 0)
  {
    value = "--";
    unit = "";
    return;
  }
  const float d = distanceInUnit(metres);
  unit = distanceUnitText();
  value = (d >= 10.0f) ? String(static_cast<int>(std::lround(d)))
                       : String(d, 1);
}

/* a day's precipitation (mm) as "0.25 in"; empty for none known */
static String precip(float mm)
{
  if (std::isnan(mm))
  {
    return "";
  }
  const int decimals = (UNIT_PRECIP == PRECIP_MM) ? ((mm < 10.0f) ? 1 : 0)
                     : (UNIT_PRECIP == PRECIP_CM) ? 1 : 2;
  return String(precipInUnit(mm), static_cast<unsigned int>(decimals)) + " "
         + precipUnitText();
}

static String clockTime(int64_t t, const char *format)
{
  if (t <= 0)
  {
    return "--";
  }
  const time_t ts = static_cast<time_t>(t);
  tm when = {};
  localtime_r(&ts, &when);
  char buf[32] = {};
  _strftime(buf, sizeof(buf), format, &when);
  return String(buf);
}

/* the air quality index and its description; false if there is none */
static bool airQuality(const owm_resp_air_pollution_t &air, String &value,
                       String &desc)
{
  if (air.us_aqi >= 0)
  {
    value = String(air.us_aqi);
    desc = united_states_aqi_desc(air.us_aqi);
    return true;
  }
  if (air.il_valid)
  {
    const int il = air.il_index;
    value = String(il);
    desc = TXT_IL_AQI[(il > 50) ? 0 : (il >= 0) ? 1 : (il >= -200) ? 2 : 3];
    return true;
  }
  if (!air.valid)
  {
    value = "--";
    desc = "";
    return false;
  }
  const owm_components_t &c = air.components;
  const int aqi = calc_aqi(AQI_SCALE, c.co, c.nh3, c.no, c.no2, c.o3, NULL,
                           c.so2, c.pm10, c.pm2_5);
  const int aqiMax = aqi_scale_max(AQI_SCALE);
  value = (aqi > aqiMax) ? String(TXT_MORE_THAN) + String(aqiMax)
                         : String(aqi);
  desc = aqi_desc(AQI_SCALE, aqi);
  return true;
}

/* "Pollen 3 grass", or empty without a forecast */
static String pollenLine(const pollen_info_t &pollen)
{
  if (pollen.max_upi < 0)
  {
    return "";
  }
  String s = String(TXT_POLLEN) + " " + String(pollen.max_upi);
  if (pollen.max_upi > 0)
  {
    String types;
    if (pollen.tree == pollen.max_upi && pollen.grass == pollen.max_upi
        && pollen.weed == pollen.max_upi)
    {
      types = TXT_POLLEN_ALL;
    }
    else
    {
      if (pollen.tree == pollen.max_upi) {types += TXT_POLLEN_TREE;}
      if (pollen.grass == pollen.max_upi)
      {
        types += (types.isEmpty() ? "" : ", ") + String(TXT_POLLEN_GRASS);
      }
      if (pollen.weed == pollen.max_upi)
      {
        types += (types.isEmpty() ? "" : ", ") + String(TXT_POLLEN_WEED);
      }
    }
    s += " " + types;
  }
  return s;
}

/* ---------------------------------------------------------------- header */

/* The band at the top: the city, the page dots, the date. */
static void drawHeader(const String &city, const String &date, int page)
{
  const uint16_t ink = pal().headerInk;
  g->fillRect(0, 0, DISP_WIDTH, HEADER_H, pal().header);
  g->setFont(FACE(18pt8b));
  // right to left (LC_RTL) the page is mirrored: the city at the right
  if (LC_RTL)
  {
    drawString(DISP_WIDTH - 16, 38, fitted(city, 300), RIGHT, ink);
  }
  else
  {
    drawString(16, 38, fitted(city, 300), LEFT, ink);
  }
  // where this page is among the pages (in colour there is one page)
#if !defined(COLOR_426)
  const int r = 5, gap = 18;
  const int x0 = DISP_WIDTH / 2 - (PAGES_426 - 1) * gap / 2;
  for (int i = 0; i < PAGES_426; ++i)
  {
    if (i == page)
    {
      g->fillCircle(x0 + i * gap, HEADER_H / 2, r, ink);
    }
    else
    {
      g->drawCircle(x0 + i * gap, HEADER_H / 2, r, ink);
    }
  }
#else
  (void)page;
#endif
  g->setFont(FACE(11pt8b));
  if (LC_RTL)
  {
    drawString(14, 23, date, LEFT, ink);
  }
  else
  {
    drawString(DISP_WIDTH - 14, 23, date, RIGHT, ink);
  }
}

/* Under the date: the time of the update, the battery, a warning sign if
 * something could not be fetched. A white box round the time marks a page
 * whose weather is old.
 */
static void drawStatus(const String &statusStr, const String &refreshTime,
                       uint32_t batVoltage, bool stale)
{
  g->setFont(FACE(9pt8b));
  const uint16_t ink = pal().headerInk;
  const int y = 46;
  const int tw = getStringWidth(refreshTime);
  if (LC_RTL)
  { // mirrored: from the left edge, the time, the battery, the warning
    int xl = 14;
    if (stale)
    {
      g->fillRoundRect(xl - 4, y - 15, tw + 10, 20, 4, ink);
      drawString(xl + 1, y, refreshTime, LEFT, ink == W ? K : W);
      xl += tw + 6 + 12;
    }
    else
    {
      drawString(xl, y, refreshTime, LEFT, ink);
      xl += tw + 12;
    }
#if BATTERY_MONITORING
    if (batVoltage != UINT32_MAX)
    {
      const uint32_t pct = calcBatPercent(batVoltage, MIN_BATTERY_VOLTAGE,
                                          MAX_BATTERY_VOLTAGE);
      const String p = String(pct) + "%";
      drawString(xl, y, p, LEFT, ink);
      xl += getStringWidth(p) + 4;
      drawIcon(xl, y - 18, getBatBitmap24(pct), 24, 24, ink);
      xl += 24 + 10;
    }
#endif
    if (!statusStr.isEmpty())
    {
      drawIcon(xl, y - 18, warning_icon_24x24, 24, 24, ink);
    }
    else if (!stale && availableUpdate()[0] != '\0')
    {
      drawString(xl, y, TXT_NEW_VERSION, LEFT, ink);
    }
    return;
  }
  int x = DISP_WIDTH - 14;
  if (stale)
  {
    g->fillRoundRect(x - tw - 6, y - 15, tw + 10, 20, 4, ink);
    drawString(x - 2, y, refreshTime, RIGHT, ink == W ? K : W);
    x -= tw + 6 + 12;
  }
  else
  {
    drawString(x, y, refreshTime, RIGHT, ink);
    x -= tw + 12;
  }
#if BATTERY_MONITORING
  if (batVoltage != UINT32_MAX)
  {
    const uint32_t pct = calcBatPercent(batVoltage, MIN_BATTERY_VOLTAGE,
                                        MAX_BATTERY_VOLTAGE);
    const String p = String(pct) + "%";
    drawString(x, y, p, RIGHT, ink);
    x -= getStringWidth(p) + 4;
    drawIcon(x - 24, y - 18, getBatBitmap24(pct), 24, 24, ink);
    x -= 24 + 10;
  }
#else
  (void)batVoltage;
#endif
  if (!statusStr.isEmpty())
  {
    drawIcon(x - 24, y - 18, warning_icon_24x24, 24, 24, ink);
  }
  else if (!stale && availableUpdate()[0] != '\0')
  {
    drawString(x, y, TXT_NEW_VERSION, RIGHT, ink);
  }
}

/* ------------------------------------------------------- the home page */

void fillDisplayBackground()
{
  // white: firstPage() and nextPage() clear to it
}

void initDisplay()
{
  if (PIN_EPD_PWR != PIN_UNUSED)
  {
    pinMode(PIN_EPD_PWR, OUTPUT);
    digitalWrite(PIN_EPD_PWR, HIGH);
    delay(20);
  }
  SPI.end();
  SPI.begin(PIN_EPD_SCK, PIN_EPD_MISO, PIN_EPD_MOSI, PIN_EPD_CS);
  s_grey = s_wantGrey;
#if defined(DISP_426_ON_E6)
  // one colour panel for every page; the black-and-white pages draw on it
  // as they are
  e6.init(115200, false, 10, false, SPI,
          SPISettings(4000000, MSBFIRST, SPI_MODE0));
  e6.setRotation(0);
  g->setTextSize(1);
  g->setTextColor(K);
  g->setTextWrap(false);
  e6.setFullWindow();
  e6.firstPage();
#else
  // not "initial": a full refresh does not depend on what the panel showed
  // before, and the panel loses its power while the board sleeps anyway
#if defined(ESP32)
  s_fast = FAST_REFRESH;
  if (s_fast)
  {
    epd426.init();
    mixer.target = &epd426;
  }
  else
  {
    epd426.forgetPrevFrame();
  }
#endif
  if (s_fast)
  {
    // set up above
  }
  else if (s_grey)
  {
    grey.init(115200, false, 10, false, SPI,
              SPISettings(4000000, MSBFIRST, SPI_MODE0));
    mixer.target = &grey;
  }
  else
  {
    bw.init(115200, false, 10, false, SPI,
            SPISettings(4000000, MSBFIRST, SPI_MODE0));
    mixer.target = &bw;
  }
  // the EE05's connector puts the glass's first row at the bottom of the
  // page as the board sits
  mixer.target->setRotation(2);
  g->setTextSize(1);
  g->setTextColor(K);
  g->setTextWrap(false);
#if defined(ESP32)
  if (s_fast)
  {
    epd426.setFullWindow();
    epd426.firstPage();
    return;
  }
#endif
  if (s_grey)
  {
    grey.setFullWindow();
    grey.firstPage();
  }
  else
  {
    bw.setFullWindow();
    bw.firstPage();
  }
#endif
}

void powerOffDisplay()
{
#if defined(ESP32)
  refreshSave();
#endif
#if defined(DISP_426_ON_E6)
  e6.hibernate();
#else
#if defined(ESP32)
  if (s_fast)
  {
    epd426.hibernate();
  }
  else
#endif
  {
    grey.hibernate();
  }
#endif
  if (PIN_EPD_PWR != PIN_UNUSED)
  {
    SPI.end();
    pinMode(PIN_EPD_CS, INPUT);
    pinMode(PIN_EPD_DC, INPUT);
    pinMode(PIN_EPD_RST, INPUT);
    pinMode(PIN_EPD_SCK, INPUT);
    pinMode(PIN_EPD_MOSI, INPUT);
    digitalWrite(PIN_EPD_PWR, LOW);
  }
}

void drawLocationDate(const String &city, const String &date)
{
  drawHeader(city, date, 0);
}

void drawStatusBar(const String &statusStr, const String &refreshTimeStr,
                   int rssi, uint32_t batVoltage, int batDaysLeft,
                   bool stale)
{
  (void)rssi;
  (void)batDaysLeft;
  drawStatus(statusStr, refreshTimeStr, batVoltage, stale);
}

/* An arrow 20 dots long from (x, y): up and right for a rising trend, right
 * for a steady one, down and right for a falling one.
 */
static void drawTrendArrow(int16_t x, int16_t y, int trend)
{
  const float a = (trend == TREND_RISING) ? -0.785f
                : (trend == TREND_FALLING) ? 0.785f : 0.0f;
  const float c = std::cos(a), sn = std::sin(a);
  auto at = [&](float u, float v, int16_t &px, int16_t &py) {
    px = static_cast<int16_t>(std::lround(x + 10 * (1 - c) + u * c - v * sn));
    py = static_cast<int16_t>(std::lround(y + u * sn + v * c));
  };
  int16_t x0, y0, x1, y1, x2, y2;
  for (int t = -1; t <= 1; ++t)
  {   // the shaft, three dots thick
    at(0, t, x0, y0);
    at(12, t, x1, y1);
    g->drawLine(x0, y0, x1, y1, K);
  }
  at(20, 0, x0, y0);
  at(10, -7, x1, y1);
  at(10, 7, x2, y2);
  g->fillTriangle(x0, y0, x1, y1, x2, y2, K);
}

/* A tile's value with its left end at x, on the baseline y, at most maxW
 * wide; returns its width, and draws it only when `draw` is set. A value
 * with a unit after a space ("12 mph", "> 15 mi") keeps its number at 20 pt
 * and sets the unit at 12 pt, as the big temperature does its degree sign:
 * the tile then reads the same at 8 mph and at 18. One that is still too
 * wide drops to 16 pt, and only then is it cut short.
 */
static int tileValue(int16_t x, int16_t y, const String &value, int maxW,
                     bool draw, uint16_t ink = K)
{
  // right to left the unit comes first, and a lone 7 or 1 has no side
  // bearing to keep it off the unit: a wider gap there
  const int gap = LC_RTL ? 10 : 4, sp = value.lastIndexOf(' ');
  if (sp > 0)
  {
    const String num = value.substring(0, sp), unit = value.substring(sp + 1);
    g->setFont(FACE(20pt8b));
    const int nw = getStringWidth(num);
    g->setFont(FACE(12pt8b));
    const int uw = getStringWidth(unit);
    if (nw + gap + uw <= maxW)
    {
      if (draw && LC_RTL)
      { // read from the right: the number, then its unit to its left
        g->setFont(FACE(12pt8b));
        drawString(x + uw, y, unit, RIGHT, ink);   // by its ink: no overhang
        g->setFont(FACE(20pt8b));
        drawString(x + uw + gap, y, num, LEFT, ink);
      }
      else if (draw)
      {
        g->setFont(FACE(20pt8b));
        drawString(x, y, num, LEFT, ink);
        g->setFont(FACE(12pt8b));
        drawString(x + nw + gap, y, unit, LEFT, ink);
      }
      return nw + gap + uw;
    }
  }
  g->setFont(FACE(20pt8b));
  if (getStringWidth(value) > maxW)
  {
    g->setFont(FACE(16pt8b));
  }
  const String v = fitted(value, maxW);
  if (draw)
  {
    drawString(x, y, v, LEFT, ink);
  }
  return getStringWidth(v);
}

/* One of the home page's three tiles: a title, a value (with an arrow for
 * its trend, if one is given), and two lines under it.
 */
static void homeTile(int16_t x, int16_t y, const String &title,
                     const String &value, const String &sub1,
                     const String &sub2 = "", int trend = TREND_UNKNOWN,
                     int level = -1)
{
  const int w = 124, h = 128, cx = x + w / 2;
  const uint16_t ink = K;   // the title and value
  uint16_t subInk = K;      // the lines under them
  int subY0 = 97;
  tile(x, y, w, h);
#if defined(COLOR_426)
  if (level >= 0 && level < 6)
  {
    // a band across the bottom, inside the outline
    const Level426 &lv = LEVELS_426[level];
    g->fillRoundRect(x + 2, y + 84, w - 4, h - 86, 10, lv.fill);
    g->fillRect(x + 2, y + 84, w - 4, 12, lv.fill);
    subInk = lv.ink;
    if (sub2.isEmpty())
    {
      subY0 = 112;   // one line: in the band's middle
    }
  }
#else
  (void)level;
#endif
  // the title at 10 pt, or smaller where a language's is too wide
  g->setFont(FACE(10pt8b));
  if (getStringWidth(title) > w - 10) g->setFont(FACE(9pt8b));
  if (getStringWidth(title) > w - 10) g->setFont(FACE(8pt8b));
  drawString(cx, y + 25, fitted(title, w - 10), CENTER, ink);
  const bool arrow = trend == TREND_RISING || trend == TREND_STEADY
                     || trend == TREND_FALLING;
  const int maxW = arrow ? w - 36 : w - 10;
  const int vw = tileValue(0, 0, value, maxW, false);
  const int x0 = arrow ? cx - (vw + 26) / 2 : cx - vw / 2;
  tileValue(x0, y + 72, value, maxW, true, ink);
  if (arrow)
  {
    drawTrendArrow(x0 + vw + 6, y + 58, trend);
  }
  // the lines under it at 9 pt, or 8 pt where that is too wide
  for (int k = 0; k < 2; ++k)
  {
    const String &t = k ? sub2 : sub1;
    g->setFont(FACE(9pt8b));
    if (getStringWidth(t) > w - 10)
    {
      g->setFont(FACE(8pt8b));
    }
    drawString(cx, y + (k ? 117 : subY0), fitted(t, w - 10), CENTER, subInk);
  }
}

#if defined(COLOR_426)
/* The level of an air quality index (0 Good .. 5 Hazardous), -1 where it is
 * not the US index: the colours are the EPA's.
 */
static int aqLevel426(const owm_resp_air_pollution_t &air)
{
  int a = air.us_aqi;
  if (a < 0 && air.il_valid)
  { // Israel's Ministry index, high is clean: good green, medium yellow,
    // low red, very low maroon (matching renderer.cpp IL_BAND_RISK)
    const int il = air.il_index;
    return il > 50 ? 0 : il >= 0 ? 1 : il >= -200 ? 3 : 5;
  }
  if (a < 0 && air.valid && AQI_SCALE == UNITED_STATES_AQI)
  {
    const owm_components_t &c = air.components;
    a = calc_aqi(UNITED_STATES_AQI, c.co, c.nh3, c.no, c.no2, c.o3, NULL,
                 c.so2, c.pm10, c.pm2_5);
  }
  if (a < 0)
  {
    return -1;
  }
  return a <= 50 ? 0 : a <= 100 ? 1 : a <= 150 ? 2 : a <= 200 ? 3
       : a <= 300 ? 4 : 5;
}

/* Google's Universal Pollen Index (0-5) on the same colours: none to low
 * green, moderate yellow, high orange, very high red.
 */
static int pollenLevel426(int upi)
{
  return upi < 0 ? -1 : upi <= 2 ? 0 : upi - 2;
}
#endif

int INDOOR_TREND_426 = TREND_UNKNOWN;
bool ALERT_426 = false;

/* With an alert its band runs under the header, and what is between the
 * header and the graph moves down by its height (the graph gets shorter).
 * In greys it used to sit in the graph legend's place, where it covered
 * the scale's top labels ("50°", "100%").
 */
static const int ALERT_H = 26;
static int topShift()
{
  return ALERT_426 ? ALERT_H : 0;
}

/* The home page tile in place `slot` (0 to 2, left to right), showing the
 * widget `key` (config.json "home_tiles"). The keys are the other layouts'
 * widgets; "indoor" (the temperature, its trend and the humidity) and "sun"
 * (sunrise over sunset) put more than one reading in a tile. No icons: a
 * title says what the tile is, and the room goes to the reading.
 */
static void drawHomeTile(int slot, const String &key,
                         const owm_current_t &current,
                         const owm_resp_air_pollution_t &air,
                         const pollen_info_t &pollen, float inTemp,
                         float inHumidity)
{
  if (key.isEmpty())
  {
    return;
  }
  // right to left the tiles are at the left, the first of them nearest the
  // middle
  const int16_t x = LC_RTL ? 8 + (2 - slot) * 132 : 404 + slot * 132;
  const int16_t y = HEADER_H + 8 + topShift();
  auto pct = [](float v) { return String(static_cast<int>(std::lround(v))) + "%"; };
  String title, value = "--", sub1, sub2;
  int trend = TREND_UNKNOWN, level = -1;
  if (key == "wind")
  {
    title = TXT_WIND;
    value = speed(current.wind_speed);
    sub1 = getCompassPointNotation(current.wind_deg);
    if (current.wind_gust > current.wind_speed + 0.5f)
    {
      sub2 = String(TXT_GUSTS) + " " + speed(current.wind_gust);
    }
  }
  else if (key == "air_quality")
  {
    title = TXT_AIR_QUALITY;
    airQuality(air, value, sub1);
#if defined(COLOR_426)
    level = aqLevel426(air);
#endif
  }
  else if (key == "indoor" && std::isnan(inTemp) && HOME_TILES[0] != "humidity"
           && HOME_TILES[1] != "humidity" && HOME_TILES[2] != "humidity")
  { // no sensor: the humidity outside, unless it has a tile of its own
    title = TXT_HUMIDITY;
    value = String(current.humidity) + "%";
    sub1 = String(TXT_DEWPOINT) + " " + deg(current.dew_point);
  }
  else if (key == "indoor")
  {
    title = TXT_INDOOR;
    if (!std::isnan(inTemp))
    {
      value = deg(celsius_to_kelvin(inTemp));
      trend = INDOOR_TREND_426;
    }
    if (!std::isnan(inHumidity))
    {
      sub1 = pct(inHumidity) + " " + TXT_HUMIDITY;
    }
  }
  else if (key == "intemp")
  {
    title = TXT_INDOOR;
    if (!std::isnan(inTemp))
    {
      value = deg(celsius_to_kelvin(inTemp));
      trend = INDOOR_TREND_426;
    }
    sub1 = TXT_INDOOR_TEMPERATURE;
  }
  else if (key == "inhumidity")
  {
    title = TXT_INDOOR;
    if (!std::isnan(inHumidity))
    {
      value = pct(inHumidity);
    }
    sub1 = TXT_INDOOR_HUMIDITY;
  }
  else if (key == "humidity")
  {
    title = TXT_HUMIDITY;
    value = String(current.humidity) + "%";
    sub1 = String(TXT_DEWPOINT) + " " + deg(current.dew_point);
  }
  else if (key == "dewpoint")
  {
    title = TXT_DEWPOINT;
    value = deg(current.dew_point);
  }
  else if (key == "heat_stress")
  {
    title = TXT_HEAT_STRESS;
    float index;
    int hsLevel;
    if (current.heat_stress > 0.f && current.heat_stress_level >= 0)
    { // reported by the source (IMS)
      index = current.heat_stress;
      hsLevel = std::min(current.heat_stress_level, 5);
    }
    else
    {
      index = heatStressIndex(kelvin_to_celsius(current.temp),
                              current.humidity);
      hsLevel = heatStressLevel(index);
    }
    if (hsLevel >= 0)
    {
      value = String(static_cast<int>(std::floor(index + 0.4999f)));
      sub1 = TXT_HEAT_STRESS_LEVEL[hsLevel];
#if defined(COLOR_426)
      level = hsLevel;
#endif
    }
  }
  else if (key == "pressure")
  {
    title = TXT_PRESSURE;
    pressure(current.pressure, value, sub1);
  }
  else if (key == "uvi")
  {
    title = TXT_UV_INDEX;
    if (!std::isnan(current.uvi))
    {
      const unsigned int uvi = static_cast<unsigned int>(
                               std::max(0.0f, std::round(current.uvi)));
      value = String(uvi);
      sub1 = getUVIdesc(uvi);
    }
  }
  else if (key == "pollen")
  {
    title = TXT_POLLEN;
    if (pollen.max_upi >= 0)
    {
      value = String(pollen.max_upi);
      sub1 = pollenLine(pollen);
#if defined(COLOR_426)
      level = pollenLevel426(pollen.max_upi);
#endif
    }
  }
  else if (key == "visibility")
  {
    title = TXT_VISIBILITY;
    String unit;
    distance(current.visibility, value, unit);
    if (!unit.isEmpty())
    {
      value += " " + unit;
    }
  }
  else if (key == "sun")
  {
    title = TXT_SUNRISE;
    value = clockTime(current.sunrise, TIME_FORMAT);
    sub1 = String(TXT_SUNSET) + " " + clockTime(current.sunset, TIME_FORMAT);
  }
  else if (key == "moon_phase")
  {
    int illum = 0;
    const int phase = calcMoonPhase(static_cast<int64_t>(pageTime()), &illum);
    value = String(illum) + "%";
    if (s_grey)
    { // the moon itself, filling the tile, and how much of it is lit
      tile(x, y, 124, 128);
      drawPhotoMoon(x + 62, y + 50, moonPhaseFraction(
                    static_cast<int64_t>(pageTime())), LAT.toFloat() < 0);
      g->setFont(FACE(16pt8b));
      drawString(x + 62, y + 121, value, CENTER, K);
      return;
    }
    title = TXT_MOONPHASE;
    sub1 = getMoonPhaseDesc(phase);
  }
  else
  { // a key this layout does not know
    return;
  }
  homeTile(x, y, title, value, sub1, sub2, trend, level);
}

void drawCurrentConditions(const owm_current_t &current,
                           const owm_daily_t &today,
                           const owm_resp_air_pollution_t &air,
                           const pollen_info_t &pollen,
                           float inTemp, float inHumidity)
{
  // the sky, the temperature, what it feels like, today's high and low;
  // right to left, mirrored: the sky at the right, the words to its left
  const bool rtl = LC_RTL;
  const int dy = topShift();
  auto mx = [rtl](int x, int w) { return rtl ? DISP_WIDTH - x - w : x; };
#if defined(COLOR_426)
  const int64_t now = static_cast<int64_t>(pageTime());
  const bool daytime = (current.sunrise > 0 && current.sunset > current.sunrise)
                     ? (now >= current.sunrise && now < current.sunset)
                     : (current.weather.icon != "n");
  if (const uint8_t *ci = conditionIcon426(current.weather.id, daytime, 138))
  {
    drawColorIcon426(mx(2, 138), HEADER_H + 2 + dy, ci, 138, 138);
  }
  else
#endif
  drawIcon(mx(8, 128), HEADER_H + 6 + dy, getCurrentConditionsBitmap128(current),
           128, 128, K);
  const String t = std::isnan(current.temp)
                 ? String("--")
                 : String(static_cast<int>(std::lround(
                          tempInUnit(current.temp))));
  g->setFont(FACE(14pt8b));
  const int uw = getStringWidth(tempUnitText());
  g->setFont(FACE(48pt8b_temperature));
  const int xt = rtl ? DISP_WIDTH - 146 - getStringWidth(t) - 4 - uw : 146;
  drawString(xt, 140 + dy, t, LEFT, K);
  g->setFont(FACE(14pt8b));
  drawString(g->getCursorX() + 2, 92 + dy, tempUnitText(), LEFT, K);
  g->setFont(FACE(11pt8b));
  const String feels = String(TXT_FEELS_LIKE) + " " + deg(current.feels_like);
#if defined(COLOR_426)
  const int fy = 166;   // with the high/low at 192: clear of an alert band
#else
  const int fy = 170;
#endif
  drawString(rtl ? DISP_WIDTH - 150 : 150, fy + dy, feels, rtl ? RIGHT : LEFT,
             K);
#if defined(COLOR_426)
  // "H 50° L 47°" in English, elsewhere the two figures alone, as in Hebrew
  const bool en = localeIsEnglish();
  const String hs = (en ? TXT426_HIGH " " : "") + deg(today.temp.max);
  const String ls = (en ? TXT426_LOW " " : "") + deg(today.temp.min);
  const String hu = String(current.humidity) + "%";
  int hx;   // the drop's middle
  if (rtl)
  { // from the right: "high / low" with no words (Hebrew forecasts write
    // the two figures alone), the drop, the humidity
    const String hi = deg(today.temp.max), sep = " / ", lo = deg(today.temp.min);
    const int xl = DISP_WIDTH - 150 - getStringWidth(hi) - getStringWidth(sep)
                   - getStringWidth(lo);
    drawString(xl, 192 + dy, lo, LEFT, C_LO);
    drawString(g->getCursorX(), 192 + dy, sep, LEFT, K);
    drawString(g->getCursorX(), 192 + dy, hi, LEFT, C_HI);
    hx = xl - 18;
    drawString(hx - 11, 192 + dy, hu, RIGHT, K);
  }
  else
  {
    drawString(150, 192 + dy, hs, LEFT, C_HI);
    if (!en) drawString(g->getCursorX(), 192 + dy, " / ", LEFT, K);
    drawString(g->getCursorX() + (en ? 18 : 0), 192 + dy, ls, LEFT, C_LO);
    // and the humidity outside, after a drop
    hx = g->getCursorX() + 24;
    drawString(hx + 11, 192 + dy, hu, LEFT, K);
  }
  // the drop's foot on the text's baseline (row 192)
  g->fillCircle(hx, 186 + dy, 6, GxEPD_BLUE);
  g->fillTriangle(hx - 6, 185 + dy, hx + 6, 185 + dy, hx, 172 + dy, GxEPD_BLUE);
#else
  drawString(rtl ? DISP_WIDTH - 150 : 150, 196 + dy, localeIsEnglish()
                 ? "H " + deg(today.temp.max) + "   L " + deg(today.temp.min)
                 : deg(today.temp.max) + " / " + deg(today.temp.min),
             rtl ? RIGHT : LEFT, K);
#endif

  // the three tiles chosen in the portal
  for (int i = 0; i < 3; ++i)
  {
    drawHomeTile(i, HOME_TILES[i], current, air, pollen, inTemp, inHumidity);
  }
}

// the graph's box; right of it, the rain chance's 0-100 % scale
static const int GX0 = 58, GX1 = 746, GY1 = 370;
// the graph's top: lower by the alert band's height when there is one
static int gy0() { return 232 + topShift(); }

/* Draws a line `width` dots thick through the samples, column by column:
 * each column fills from the previous sample's height to its own, so steep
 * stretches stay unbroken. `dash` > 0 leaves gaps of that many columns.
 */
static void plot(const int16_t *ys, int n, int width, uint16_t color,
                 int dash = 0, int16_t x0 = -1)
{
  for (int i = 0; i < n; ++i)
  {
    if (ys[i] == INT16_MIN)
    {
      continue;
    }
    if (dash > 0 && (i / dash) % 2 == 1)
    {
      continue;
    }
    const int16_t prev = (i > 0 && ys[i - 1] != INT16_MIN) ? ys[i - 1] : ys[i];
    const int16_t top = std::min(prev, ys[i]) - width / 2;
    const int16_t bot = std::max(prev, ys[i]) + (width - 1) / 2;
    g->drawFastVLine((x0 < 0 ? GX0 : x0) + i, top, bot - top + 1, color);
  }
}

void drawOutlookGraph(const owm_hourly_t *hourly, const owm_daily_t *daily,
                      tm timeInfo)
{
  (void)daily;
  (void)timeInfo;
  int hours = std::min(HOURLY_GRAPH_MAX, OWM_NUM_HOURLY - 1);
  while (hours > 1 && hourly[hours - 1].dt <= 0)
  {
    --hours;
  }
  // the range, in the display's unit, in steps of 10
  float lo = INFINITY, hi = -INFINITY;
  for (int i = 0; i < hours; ++i)
  {
    const float t = tempInUnit(hourly[i].temp);
    if (!std::isnan(t))
    {
      lo = std::min(lo, t);
      hi = std::max(hi, t);
    }
    if (GRAPH_DEWPOINT && !std::isnan(hourly[i].dew_point))
    {
      lo = std::min(lo, tempInUnit(hourly[i].dew_point));
    }
  }
  if (!std::isfinite(lo) || !std::isfinite(hi))
  {
    return;
  }
  int yLo = static_cast<int>(std::floor(lo / 10.0f)) * 10;
  int yHi = static_cast<int>(std::ceil(hi / 10.0f)) * 10;
  if (yHi - yLo < 20)
  {
    yHi = yLo + 20;
  }
  const int step = (yHi - yLo > 40) ? 20 : 10;
  auto Y = [&](float t) {
    return static_cast<int16_t>(std::lround(
      GY1 - (GY1 - gy0()) * (t - yLo) / static_cast<float>(yHi - yLo)));
  };
  const int n = GX1 - GX0 + 1;
  const float perHour = (GX1 - GX0) / static_cast<float>(hours);
  // the day's highest and lowest
  int iHi = 0, iLo = 0;
  for (int i = 1; i < hours; ++i)
  {
    if (!std::isnan(hourly[i].temp)
        && (std::isnan(hourly[iHi].temp) || hourly[i].temp > hourly[iHi].temp))
    {
      iHi = i;
    }
    if (!std::isnan(hourly[i].temp)
        && (std::isnan(hourly[iLo].temp) || hourly[i].temp < hourly[iLo].temp))
    {
      iLo = i;
    }
  }
  // The legend sits above the graph's top left, and the high's label above
  // its dot, which is never far below the top. Where the two would meet the
  // legend goes to the top right instead, and where the high is in the way
  // there too, the scale gains a step at the top to bring the dot down.
  g->setFont(FACE(9pt8b));
  // the dew point's line and its entry only where the portal shows it
  // (graph_dewpoint)
  const int legendW = 34 + getStringWidth(TXT_TEMPERATURE) + 22 + 40
                    + (GRAPH_DEWPOINT
                       ? 34 + getStringWidth(TXT_DEWPOINT) + 22 : 0);
  g->setFont(FACE(11pt8b));
  const int hiW = getStringWidth(deg(hourly[iHi].temp));
  const int hiX = std::max(GX0 + 22, std::min(GX1 - 22,
                  GX0 + static_cast<int>((iHi + 0.5f) * perHour)));
  auto clash = [&](int x0) {
    const int top = Y(tempInUnit(hourly[iHi].temp)) - 12 - 18;
    return top < gy0() - 2 && hiX + hiW / 2 + 8 > x0
           && hiX - hiW / 2 - 8 < x0 + legendW;
  };
  int legendX = GX0;
  for (int tries = 0; tries < 3; ++tries)
  {
    if (!clash(GX0))
    {
      legendX = GX0;
      break;
    }
    if (!clash(GX1 - legendW))
    {
      legendX = GX1 - legendW;
      break;
    }
    yHi += step;
  }
  // the samples sit mid-hour; between them a smooth curve (smooth.h)
  float tU[OWM_NUM_HOURLY], dU[OWM_NUM_HOURLY];
  for (int i = 0; i < hours; ++i)
  {
    tU[i] = std::isnan(hourly[i].temp) ? NAN : tempInUnit(hourly[i].temp);
    dU[i] = std::isnan(hourly[i].dew_point) ? NAN : tempInUnit(hourly[i].dew_point);
  }
  auto sample = [&](int col, bool dew) -> float {
    return smoothGapsAt(dew ? dU : tU, hours, col / perHour - 0.5f);
  };
  static int16_t temp[GX1 - GX0 + 1];
  static int16_t dew[GX1 - GX0 + 1];
  for (int c = 0; c < n; ++c)
  {
    const float t = sample(c, false);
    temp[c] = std::isnan(t) ? INT16_MIN : Y(t);
    const float d = sample(c, true);
    dew[c] = std::isnan(d) ? INT16_MIN : Y(d);
  }

#if !defined(COLOR_426)
  // the nights, sunset to sunrise, behind everything (in colour a grey is a
  // screen of black dots, too busy behind a graph)
  if (s_grey)
  {
    for (const night_span_t &night : nightSpans(hourly, hours))
    {
      const int x0 = GX0 + static_cast<int>(std::lround(night.from * perHour));
      const int x1 = GX0 + static_cast<int>(std::lround(night.to * perHour));
      g->fillRect(x0, gy0(), x1 - x0, GY1 - gy0(), T_LGW);
    }
  }
#endif
  // under the temperature, if the palette fills it
  if (s_grey && pal().tempFill != W)
  {
    for (int c = 0; c < n; ++c)
    {
      if (temp[c] != INT16_MIN)
      {
        g->drawFastVLine(GX0 + c, temp[c], GY1 - temp[c], pal().tempFill);
      }
    }
  }
  // the chance of rain, behind everything, on its own scale: a full bar is
  // 100 %. Light grey, the grey this panel draws best; so the temperature
  // goes without the fill under it.
  for (int i = 0; i < hours; ++i)
  {
    const int pop = static_cast<int>(std::lround(hourly[i].pop * 100));
    if (pop < 5)
    {
      continue;
    }
    const int bh = pop * (GY1 - gy0()) / 100;
    const int x0 = GX0 + static_cast<int>(i * perHour) + 2;
    const int x1 = GX0 + static_cast<int>((i + 1) * perHour) - 2;
    if (s_grey)
    {
#if defined(COLOR_426)
      g->fillRect(x0, GY1 - bh, x1 - x0, bh, C_RAIN);
#else
      g->fillRect(x0, GY1 - bh, x1 - x0, bh, pal().rain);
#endif
    }
    else
    {
      g->drawRect(x0, GY1 - bh, x1 - x0, bh, K);
    }
  }
  g->setFont(FACE(8pt8b));
  for (int v = 0; v <= 100; v += 50)
  {
    drawString(GX1 + 6, GY1 - (GY1 - gy0()) * v / 100 + 5, String(v) + "%",
               LEFT, K);
  }
  // the scale
  g->setFont(FACE(9pt8b));
  for (int t = yLo; t <= yHi; t += step)
  {
    const int y = Y(t);
    dottedLine(GX0, GX1, y, K);
    drawString(GX0 - 8, y + 6, String(t) + "\260", RIGHT, K);
  }
#if defined(COLOR_426)
  if (GRAPH_DEWPOINT)
  {
    plot(dew, n, 2, C_LO, 7);
  }
  plot(temp, n, 4, C_HI);
#else
  if (GRAPH_DEWPOINT)
  {
    plot(dew, n, 2, K, 7);
  }
  plot(temp, n, 4, K);
#endif
  g->drawFastHLine(GX0, GY1, n, K);
  g->drawFastHLine(GX0, GY1 + 1, n, K);
  // the day's highest and lowest
  g->setFont(FACE(11pt8b));
  for (int k = 0; k < 2; ++k)
  {
    const int i = k ? iLo : iHi;
    const int x = GX0 + static_cast<int>((i + 0.5f) * perHour);
    const int y = Y(tempInUnit(hourly[i].temp));
#if defined(COLOR_426)
    const uint16_t ink = k ? C_LO : C_HI;
#else
    const uint16_t ink = K;
#endif
    g->fillCircle(x, y, 6, ink);
    const int lx = std::max(GX0 + 22, std::min(GX1 - 22, x));
    const bool below = k && (y + 32 < GY1 - 10);
    const int ly = below ? y + 30 : y - 12;
    const String label = deg(hourly[i].temp);
    // on paper of its own, so that neither the other line nor a rain bar
    // runs through it
    const int lw = getStringWidth(label);
    g->fillRect(lx - lw / 2 - 3, ly - 17, lw + 6, 21, W);
    drawString(lx, ly, label, CENTER, ink);
  }
  // the hours: a tick each, a time every three (or six on wider spans)
  const int labelStep = (hours > 30) ? 6 : 3;
  g->setFont(FACE(9pt8b));
  for (int i = 0; i <= hours; ++i)
  {
    const int x = GX0 + static_cast<int>(i * perHour);
    if (i % labelStep)
    {
      g->drawFastVLine(x, GY1, 3, K);
      continue;
    }
    g->drawFastVLine(x, GY1, 6, K);
    drawString(std::max(GX0 + 16, std::min(GX1 - 16, x)), GY1 + 24,
               clockTime(hourly[0].dt + i * 3600LL, HOUR_FORMAT), CENTER, K);
  }
  // what the lines are (on the grey page an alert is drawn over this; in
  // colour it has its own place under the header)
  g->setFont(FACE(9pt8b));
  int lx = legendX;
#if defined(COLOR_426)
  g->fillRect(lx, gy0() - 18, 28, 4, C_HI);
#else
  g->fillRect(lx, gy0() - 18, 28, 4, K);
#endif
  drawString(lx + 34, gy0() - 10, TXT_TEMPERATURE, LEFT, K);
  lx = g->getCursorX() + 22;
  if (GRAPH_DEWPOINT)
  {
    for (int d = 0; d < 28; d += 14)
    {
#if defined(COLOR_426)
      g->fillRect(lx + d, gy0() - 17, 7, 2, C_LO);
#else
      g->fillRect(lx + d, gy0() - 17, 7, 2, K);
#endif
    }
    drawString(lx + 34, gy0() - 10, TXT_DEWPOINT, LEFT, K);
    lx = g->getCursorX() + 22;
  }
  // and the bars: a swatch and an umbrella
  if (s_grey)
  {
#if defined(COLOR_426)
    g->fillRect(lx, gy0() - 22, 14, 13, C_RAIN);
#else
    g->fillRect(lx, gy0() - 22, 14, 13, pal().rain);
#endif
  }
#if defined(COLOR_426)
  g->drawRect(lx, gy0() - 22, 14, 13, GxEPD_BLUE);
#else
  g->drawRect(lx, gy0() - 22, 14, 13, K);
#endif
  drawIcon(lx + 16, gy0() - 28, wi_umbrella_24x24, 24, 24, K);
}

#if defined(COLOR_426)
/* A forecast day's full name ("Wednesday", "יום שלישי"), at 12 pt or the
 * largest size under it that fits the cell.
 */
static void dayName(int16_t x, int16_t y, int64_t dt, alignment_t align,
                    int maxW)
{
  const String name = clockTime(dt, "%A");
  const GFXfont *const SIZES[4] = {FACE(12pt8b), FACE(11pt8b),
                                          FACE(10pt8b), FACE(9pt8b)};
  for (const GFXfont *f : SIZES)
  {
    g->setFont(f);
    if (getStringWidth(name) <= maxW)
    {
      break;
    }
  }
  drawString(x, y, fitted(name, maxW), align, K);
  g->setFont(FACE(12pt8b));
}
#endif

void drawForecast(const owm_daily_t *daily, tm timeInfo)
{
  (void)timeInfo;
  const int y0 = 404, cw = DISP_WIDTH / 5;
  for (int k = 0; k < 5; ++k)
  {
    const owm_daily_t &d = daily[k + 1];
    if (d.dt <= 0)
    {
      continue;
    }
#if defined(COLOR_426)
    // right to left, tomorrow is at the right
    const int x0 = (LC_RTL ? 4 - k : k) * cw;
    // the days apart by thin rules: no shading under the coloured figures
    if (k > 0)
    {
      g->drawFastVLine(k * cw, y0 + 10, DISP_HEIGHT - y0 - 20, K);
    }
    /* the day's full name across the top of its cell, the picture under
     * it at the cell's outer side, the high and low beside the picture and
     * the chance of rain under them; right to left all of it mirrored, the
     * high read first. The words keep 12 dots from the picture's box:
     * right-aligned text ends on its ink, and the clouds reach to within
     * two dots of their box.
     */
    const int iy = y0 + 26, ty = y0 + 54, py = y0 + 72;
    const uint8_t *ci = conditionIcon426(dailyIconId(d), true, 48);
    const String hi = deg(d.temp.max), lo = deg(d.temp.min);
    String sep = " / ";
    if (LC_RTL)
    {
      dayName(x0 + cw - 10, y0 + 20, d.dt, RIGHT, cw - 20);
      if (ci)
      {
        drawColorIcon426(x0 + cw - 56, iy, ci, 48, 48);
      }
      const int xr = x0 + cw - 68;
      g->setFont(FACE(12pt8b));
      const int xl = xr - getStringWidth(hi) - getStringWidth(sep)
                     - getStringWidth(lo);
      drawString(xl, ty, lo, LEFT, C_LO);
      drawString(g->getCursorX(), ty, sep, LEFT, K);
      drawString(g->getCursorX(), ty, hi, LEFT, C_HI);
      const int pop = static_cast<int>(std::lround(d.pop * 100));
      if (pop >= 10)
      {
        g->setFont(FACE(8pt8b));
        drawString(xr, py, String(pop) + "%", RIGHT, K);
      }
      continue;
    }
    dayName(x0 + 10, y0 + 20, d.dt, LEFT, cw - 20);
    if (ci)
    {
      drawColorIcon426(x0 + 8, iy, ci, 48, 48);
    }
    g->setFont(FACE(12pt8b));
    if (getStringWidth(hi + sep + lo) > cw - 66) sep = "/";
    drawString(x0 + 64, ty, hi, LEFT, C_HI);
    drawString(g->getCursorX(), ty, sep, LEFT, K);
    drawString(g->getCursorX(), ty, lo, LEFT, C_LO);
    const int pop = static_cast<int>(std::lround(d.pop * 100));
    if (pop >= 10)
    {
      g->setFont(FACE(8pt8b));
      drawString(x0 + 64, py, String(pop) + "%", LEFT, K);
    }
    continue;
#else
    const int x0 = k * cw;
    if (k % 2 == 0 && s_grey)
    {
      g->fillRect(x0, y0, cw, DISP_HEIGHT - y0, pal().dayAlt);
    }
    drawIcon(x0 + 8, y0 + 10, getDailyForecastBitmap48(d), 48, 48, K);
    g->setFont(FACE(12pt8b));
    drawString(x0 + 64, y0 + 24, clockTime(d.dt, "%a"), LEFT, K);
    String hl = deg(d.temp.max) + " / " + deg(d.temp.min);
    if (getStringWidth(hl) > cw - 66) hl.replace(" / ", "/");
    drawString(x0 + 64, y0 + 52, hl, LEFT, K);
    const int pop = static_cast<int>(std::lround(d.pop * 100));
    if (pop >= 10)
    {
      g->setFont(FACE(8pt8b));
      drawString(x0 + 64, y0 + 70, String(pop) + "%", LEFT, K);
    }
#endif
  }
}

#if defined(COLOR_426)
/* The band's colour and its words' ink: the warning's own colour where
 * its name gives one (IMS: "Yellow Warning of ...", "אזהרה צהובה"),
 * red otherwise.
 */
static void alertColours(const owm_alerts_t &alert, uint16_t &fill,
                         uint16_t &ink)
{
  const int color = alertColorSeverity(alert);
  if (color == 1)
  {
    fill = GxEPD_YELLOW;
    ink = K;
  }
  else if (color == 2)
  {
    fill = T_ORANGE;
    ink = K;
  }
  else
  {
    fill = GxEPD_RED;
    ink = W;
  }
}
#endif

void drawAlerts(std::vector<owm_alerts_t> &alerts, const String &city,
                const String &date)
{
  (void)city;
  (void)date;
  if (alerts.empty())
  {
    return;
  }
  // under the header, where the page has made room for it (topShift); the
  // words a little high, as Hebrew letters hang below the line
  const int y = HEADER_H, h = ALERT_H, tb = y + 18;
#if defined(COLOR_426)
  uint16_t fill, ink;
  alertColours(alerts[0], fill, ink);
#else
  const uint16_t fill = K, ink = W;
#endif
  g->fillRect(0, y, DISP_WIDTH, h, fill);
  drawIcon(LC_RTL ? DISP_WIDTH - 36 : 12, y + 1, warning_icon_24x24, 24, 24,
           ink);
  String title = alerts[0].event;
  toTitleCase(title);
  truncateExtraAlertInfo(title);
  int extra = 0;
  for (size_t i = 1; i < alerts.size(); ++i)
  {
    bool dup = false;
    for (size_t j = 0; j < i; ++j)
    {
      if (!alerts[i].tags.isEmpty()
          && alerts[i].tags.equalsIgnoreCase(alerts[j].tags))
      {
        dup = true;
        break;
      }
    }
    if (!dup)
    {
      ++extra;
    }
  }
  if (extra > 0)
  {
    title += "  (+" + String(extra) + ")";
  }
  g->setFont(FACE(11pt8b));
  if (LC_RTL)
  {
    drawString(DISP_WIDTH - 46, tb, fitted(title, DISP_WIDTH - 60), RIGHT,
               ink);
  }
  else
  {
    drawString(46, tb, fitted(title, DISP_WIDTH - 60), LEFT, ink);
  }
}

/* ------------------------------------------- the black-and-white pages */

/* Page 1: the next 24 hours, every two, in two rows of six: the sky, the
 * temperature, what it feels like, the chance of rain and the wind.
 */
static void drawHoursPage(const owm_hourly_t *hourly)
{
  const int cw = DISP_WIDTH / 6;
  const int top = HEADER_H + 4, rh = (DISP_HEIGHT - top) / 2;
  for (int k = 0; k < 12; ++k)
  {
    const owm_hourly_t &h = hourly[std::min(k * 2, OWM_NUM_HOURLY - 1)];
    const int x0 = (k % 6) * cw, y0 = top + (k / 6) * rh, cx = x0 + cw / 2;
    if (k % 6)
    {
      g->drawFastVLine(x0, y0 + 10, rh - 20, K);
    }
    g->setFont(FACE(11pt8b));
    drawString(cx, y0 + 26, clockTime(h.dt, HOUR_FORMAT), CENTER, K);
    drawIcon(cx - 24, y0 + 32, getHourlyForecastBitmap48(h), 48, 48, K);
    g->setFont(FACE(20pt8b));
    drawString(cx, y0 + 114, deg(h.temp), CENTER, K);
    g->setFont(FACE(9pt8b));
    drawString(cx, y0 + 138, fitted(String(TXT_FEELS_LIKE) + " "
               + deg(h.feels_like), cw - 8), CENTER, K);
    // the chance of rain, 0 % included
    const String p = String(static_cast<int>(std::lround(h.pop * 100))) + "%";
    g->setFont(FACE(10pt8b));
    const int pw = getStringWidth(p) + 26;
    drawIcon(cx - pw / 2, y0 + 147, wi_umbrella_24x24, 24, 24, K);
    drawString(cx - pw / 2 + 26, y0 + 166, p, LEFT, K);
    g->setFont(FACE(9pt8b));
    drawString(cx, y0 + 194, fitted(speed(h.wind_speed) + " "
               + getCompassPointNotation(h.wind_deg), cw - 8), CENTER, K);
  }
  g->drawFastHLine(10, top + rh, DISP_WIDTH - 20, K);
}

/* Page 2: seven days: the chance of rain, the wind, the rain expected, and
 * each day's range drawn against the week's.
 */
static void drawWeekPage(const owm_daily_t *daily)
{
  const int top = HEADER_H + 4, rh = (DISP_HEIGHT - top) / OWM_NUM_DAILY;
  float wLo = INFINITY, wHi = -INFINITY;
  for (int i = 0; i < OWM_NUM_DAILY; ++i)
  {
    if (!std::isnan(daily[i].temp.min)) {wLo = std::min(wLo, daily[i].temp.min);}
    if (!std::isnan(daily[i].temp.max)) {wHi = std::max(wHi, daily[i].temp.max);}
  }
  const int bx0 = 540, bx1 = 716;
  for (int i = 0; i < OWM_NUM_DAILY; ++i)
  {
    const owm_daily_t &d = daily[i];
    if (d.dt <= 0)
    {
      continue;
    }
    const int y0 = top + i * rh, base = y0 + rh / 2 + 9;
    if (i)
    {
      g->drawFastHLine(10, y0, DISP_WIDTH - 20, K);
    }
    g->setFont(FACE(14pt8b));
    drawString(16, base + 2, clockTime(d.dt, "%a"), LEFT, K);
    drawIcon(96, y0 + (rh - 48) / 2, getDailyForecastBitmap48(d), 48, 48, K);
    g->setFont(FACE(11pt8b));
    const int pop = static_cast<int>(std::lround(d.pop * 100));
    if (pop >= 5)
    {
      drawIcon(160, y0 + (rh - 24) / 2, wi_umbrella_24x24, 24, 24, K);
      drawString(188, base, String(pop) + "%", LEFT, K);
    }
    drawIcon(244, y0 + (rh - 24) / 2, wi_strong_wind_24x24, 24, 24, K);
    drawString(274, base, fitted(speed(d.wind_speed) + " "
               + getCompassPointNotation(d.wind_deg), 110), LEFT, K);
    g->setFont(FACE(14pt8b));
    const String lo = deg(d.temp.min);
    drawString(bx0 - 14, base + 2, lo, RIGHT, K);
    if (dailyAmounts() && dailyAmountMm(d) > 0.0f)
    { // ends a little before the low, however wide the low is
      const int amountRight = bx0 - 14 - getStringWidth(lo) - 14;
      g->setFont(FACE(11pt8b));
      drawString(amountRight, base, precip(dailyAmountMm(d)), RIGHT, K);
      g->setFont(FACE(14pt8b));
    }
    drawString(bx1 + 14, base + 2, deg(d.temp.max), LEFT, K);
    // the week's range as a rule, the day's as a bar along it
    const int yb = y0 + rh / 2;
    g->drawFastHLine(bx0, yb, bx1 - bx0, K);
    if (std::isfinite(wLo) && wHi > wLo && !std::isnan(d.temp.min)
        && !std::isnan(d.temp.max))
    {
      const int a = bx0 + static_cast<int>((d.temp.min - wLo) / (wHi - wLo)
                                           * (bx1 - bx0));
      const int b = bx0 + static_cast<int>((d.temp.max - wLo) / (wHi - wLo)
                                           * (bx1 - bx0));
      g->fillRoundRect(a, yb - 6, std::max(12, b - a), 12, 6, K);
    }
  }
}


/* ------------------------------------------------ hours page, other layouts */

/* `n` values, one an hour, sampled at every column of a box `w` dots wide
 * (the values sit mid-hour, straight between), as rows by Y().
 */
template <typename F>
static void columns(const float *v, int n, int w, int16_t *out, F Y)
{
  const float per = w / static_cast<float>(n);
  for (int c = 0; c < w; ++c)
  { // a smooth curve through the mid-hour samples (smooth.h)
    const float y = smoothGapsAt(v, n, c / per - 0.5f);
    out[c] = std::isnan(y) ? INT16_MIN : Y(y);
  }
}

/* A scale from `lo` to `hi` in steps of `step`, rounded out to them. */
static void niceRange(float lo, float hi, int step, int &a, int &b, int span)
{
  a = static_cast<int>(std::floor(lo / step)) * step;
  b = static_cast<int>(std::ceil(hi / step)) * step;
  if (b - a < span)
  {
    b = a + span;
  }
}

// the hours drawn: 24, one an hour
static const int HN = 24;
// (the 32px hourly icon asks for today, and does not use it)
static const owm_daily_t NO_DAY = {};

static void hourSeries(const owm_hourly_t *hourly, float *temp, float *feel,
                       float *pop, float *wind)
{
  for (int i = 0; i < HN; ++i)
  {
    if (hourly[i].dt <= 0)
    {
      temp[i] = NAN;
      feel[i] = NAN;
      pop[i]  = 0.0f;
      wind[i] = 0.0f;
      continue;
    }
    temp[i] = tempInUnit(hourly[i].temp);
    feel[i] = std::isnan(hourly[i].feels_like) ? temp[i]
                                                : tempInUnit(hourly[i].feels_like);
    pop[i] = hourly[i].pop * 100.0f;
    wind[i] = speedInUnit(hourly[i].wind_speed);
  }
}

/* The x axis shared by the graphs: a time every three hours. */
static void hourAxis(const owm_hourly_t *hourly, int x0, int x1, int y,
                     int labelY)
{
  const float per = (x1 - x0) / static_cast<float>(HN);
  g->setFont(FACE(9pt8b));
  for (int i = 0; i <= HN; ++i)
  {
    const int x = x0 + static_cast<int>(i * per);
    g->drawFastVLine(x, y, (i % 3) ? 3 : 6, K);
    if (i % 3 == 0)
    {
      drawString(std::max(x0 + 16, std::min(x1 - 16, x)), labelY,
                 clockTime(hourly[0].dt + i * 3600LL, HOUR_FORMAT), CENTER, K);
    }
  }
}

/* Layout 1: two tables of twelve hours, every hour: the time, the sky, the
 * temperature, what it feels like, the chance of rain, the wind.
 */
static void drawHoursTable(const owm_hourly_t *hourly)
{
  const int top = HEADER_H + 4, headH = 30, rh = 32;
  for (int t = 0; t < 2; ++t)
  {
    const int x = t * 400 + 8;
    // the column heads: icons and a word where there is room
    drawIcon(x + 92 + 15, top + 3, wi_thermometer_24x24, 24, 24, K);
    g->setFont(FACE(8pt8b));
    drawString(x + 186, top + 20, TXT_FEELS_LIKE, CENTER, K);
    drawIcon(x + 240, top + 3, wi_umbrella_24x24, 24, 24, K);
    drawIcon(x + 316, top + 3, wi_strong_wind_24x24, 24, 24, K);
    g->drawFastHLine(x, top + headH - 2, 384, K);
    for (int r = 0; r < 12; ++r)
    {
      const owm_hourly_t &h = hourly[t * 12 + r];
      const int y = top + headH + r * rh, base = y + 22;
      g->setFont(FACE(11pt8b));
      drawString(x + 52, base, clockTime(h.dt, HOUR_FORMAT), RIGHT, K);
      drawIcon(x + 60, y, getHourlyForecastBitmap32(h, NO_DAY), 32, 32, K);
      g->setFont(FACE(12pt8b));
      drawString(x + 146, base + 1, deg(h.temp), RIGHT, K);
      g->setFont(FACE(11pt8b));
      drawString(x + 210, base, deg(h.feels_like), RIGHT, K);
      drawString(x + 276, base, String(static_cast<int>(std::lround(h.pop * 100))) + "%",
                 RIGHT, K);
      drawIcon(x + 290, y + 4, getWindBitmap24(h.wind_deg), 24, 24, K);
      g->setFont(FACE(10pt8b));
      drawString(x + 318, base, speed(h.wind_speed), LEFT, K);
      if (r < 11)
      {
        dottedLine(x, x + 384, y + rh - 1, K);
      }
    }
  }
  g->drawFastVLine(400, top + 4, DISP_HEIGHT - top - 10, K);
}

/* Layout 2: three graphs over the same 24 hours: the temperature and what it
 * feels like, the chance of rain, the wind with its direction.
 */
static void drawHoursGraphs(const owm_hourly_t *hourly)
{
  float temp[HN], feel[HN], pop[HN], wind[HN];
  hourSeries(hourly, temp, feel, pop, wind);
  const int x0 = 58, x1 = 746, w = x1 - x0;
  static int16_t ys[800], ys2[800];
  const float per = w / static_cast<float>(HN);

  // the temperature and the feel of it
  float lo = INFINITY, hi = -INFINITY;
  for (int i = 0; i < HN; ++i)
  {
    lo = std::min(lo, std::min(temp[i], feel[i]));
    hi = std::max(hi, std::max(temp[i], feel[i]));
  }
  int a, b;
  niceRange(lo, hi, 10, a, b, 20);
  const int t0 = 88, t1 = 206;
  auto YT = [&](float v) { return static_cast<int16_t>(std::lround(t1 - (t1 - t0) * (v - a) / float(b - a))); };
  g->setFont(FACE(9pt8b));
  for (int v = a; v <= b; v += 10)
  {
    dottedLine(x0, x1, YT(v), K);
    drawString(x0 - 8, YT(v) + 6, String(v) + "\260", RIGHT, K);
  }
  columns(feel, HN, w, ys2, YT);
  plot(ys2, w, 2, K, 7, x0);
  columns(temp, HN, w, ys, YT);
  plot(ys, w, 4, K, 0, x0);
  int iHi = 0, iLo = 0;
  for (int i = 1; i < HN; ++i)
  {
    if (temp[i] > temp[iHi]) {iHi = i;}
    if (temp[i] < temp[iLo]) {iLo = i;}
  }
  g->setFont(FACE(10pt8b));
  for (int k = 0; k < 2; ++k)
  {
    const int i = k ? iLo : iHi;
    const int x = x0 + static_cast<int>((i + 0.5f) * per), y = YT(temp[i]);
    g->fillCircle(x, y, 5, K);
    drawString(std::max(x0 + 20, std::min(x1 - 20, x)),
               k && y + 26 < t1 ? y + 24 : y - 10, deg(hourly[i].temp), CENTER, K);
  }
  g->setFont(FACE(9pt8b));
  g->fillRect(x0, 70, 28, 4, K);
  drawString(x0 + 34, 78, TXT_TEMPERATURE, LEFT, K);
  int lx = g->getCursorX() + 22;
  for (int d = 0; d < 28; d += 14)
  {
    g->fillRect(lx + d, 71, 7, 2, K);
  }
  drawString(lx + 34, 78, TXT_FEELS_LIKE, LEFT, K);

  // the chance of rain: bars in the grey a black/white checker makes
  const int r0 = 238, r1 = 298;
  drawIcon(x0 - 46, r0 + 6, wi_umbrella_24x24, 24, 24, K);
  for (int i = 0; i < HN; ++i)
  {
    const int bh = static_cast<int>(pop[i] * (r1 - r0) / 100.0f);
    if (bh < 2)
    {
      continue;
    }
    const int bx0 = x0 + static_cast<int>(i * per) + 2;
    const int bx1 = x0 + static_cast<int>((i + 1) * per) - 2;
    g->fillRect(bx0, r1 - bh, bx1 - bx0, bh, T_LGW);
    g->drawRect(bx0, r1 - bh, bx1 - bx0, bh, K);
  }
  g->drawFastHLine(x0, r1, w, K);
  dottedLine(x0, x1, r0, K);
  g->setFont(FACE(8pt8b));
  drawString(x1 + 6, r0 + 5, "100%", LEFT, K);
  drawString(x1 + 6, r1 + 3, "0%", LEFT, K);
  int iPop = 0;
  for (int i = 1; i < HN; ++i)
  {
    if (pop[i] > pop[iPop]) {iPop = i;}
  }
  if (pop[iPop] >= 10)
  {
    g->setFont(FACE(9pt8b));
    drawString(x0 + static_cast<int>((iPop + 0.5f) * per),
               r1 - static_cast<int>(pop[iPop] * (r1 - r0) / 100.0f) - 5,
               String(static_cast<int>(std::lround(pop[iPop]))) + "%", CENTER, K);
  }

  // the wind: its speed as a line, its direction as arrows
  const int w0 = 330, w1 = 396;
  float wHi = 0;
  for (int i = 0; i < HN; ++i)
  {
    wHi = std::max(wHi, wind[i]);
  }
  const int wTop = std::max(10, static_cast<int>(std::ceil(wHi / 5.0f)) * 5);
  auto YW = [&](float v) { return static_cast<int16_t>(std::lround(w1 - (w1 - w0) * v / float(wTop))); };
  drawIcon(x0 - 46, w0 + 18, wi_strong_wind_24x24, 24, 24, K);
  dottedLine(x0, x1, w0, K);
  g->setFont(FACE(8pt8b));
  drawString(x1 + 6, w0 + 5, String(wTop), LEFT, K);
  drawString(x1 + 6, w1 + 3, "0", LEFT, K);
  columns(wind, HN, w, ys, YW);
  plot(ys, w, 3, K, 0, x0);
  g->drawFastHLine(x0, w1, w, K);
  for (int i = 1; i < HN; i += 3)
  {
    const int x = x0 + static_cast<int>((i + 0.5f) * per);
    drawIcon(x - 12, w1 + 4, getWindBitmap24(hourly[i].wind_deg), 24, 24, K);
  }
  hourAxis(hourly, x0, x1, w1 + 30, w1 + 54);
}

/* Layout 3: the temperature and its feel as a graph, then eight three-hour
 * cells: the sky, the chance of rain, the wind.
 */
static void drawHoursCombo(const owm_hourly_t *hourly)
{
  float temp[HN], feel[HN], pop[HN], wind[HN];
  hourSeries(hourly, temp, feel, pop, wind);
  const int x0 = 58, x1 = 782, w = x1 - x0;
  static int16_t ys[800];
  const float per = w / static_cast<float>(HN);
  float lo = INFINITY, hi = -INFINITY;
  for (int i = 0; i < HN; ++i)
  {
    lo = std::min(lo, std::min(temp[i], feel[i]));
    hi = std::max(hi, std::max(temp[i], feel[i]));
  }
  int a, b;
  niceRange(lo, hi, 10, a, b, 20);
  const int t0 = 88, t1 = 230;
  auto YT = [&](float v) { return static_cast<int16_t>(std::lround(t1 - (t1 - t0) * (v - a) / float(b - a))); };
  g->setFont(FACE(9pt8b));
  for (int v = a; v <= b; v += 10)
  {
    dottedLine(x0, x1, YT(v), K);
    drawString(x0 - 8, YT(v) + 6, String(v) + "\260", RIGHT, K);
  }
  columns(feel, HN, w, ys, YT);
  plot(ys, w, 2, K, 7, x0);
  columns(temp, HN, w, ys, YT);
  plot(ys, w, 4, K, 0, x0);
  g->drawFastHLine(x0, t1, w, K);
  int iHi = 0, iLo = 0;
  for (int i = 1; i < HN; ++i)
  {
    if (temp[i] > temp[iHi]) {iHi = i;}
    if (temp[i] < temp[iLo]) {iLo = i;}
  }
  g->setFont(FACE(10pt8b));
  for (int k = 0; k < 2; ++k)
  {
    const int i = k ? iLo : iHi;
    const int x = x0 + static_cast<int>((i + 0.5f) * per), y = YT(temp[i]);
    g->fillCircle(x, y, 5, K);
    drawString(std::max(x0 + 20, std::min(x1 - 20, x)),
               k && y + 26 < t1 ? y + 24 : y - 10, deg(hourly[i].temp), CENTER, K);
  }
  g->setFont(FACE(9pt8b));
  g->fillRect(x0, 70, 28, 4, K);
  drawString(x0 + 34, 78, TXT_TEMPERATURE, LEFT, K);
  int lx = g->getCursorX() + 22;
  for (int d = 0; d < 28; d += 14)
  {
    g->fillRect(lx + d, 71, 7, 2, K);
  }
  drawString(lx + 34, 78, TXT_FEELS_LIKE, LEFT, K);

  // eight cells of three hours, each under its stretch of the graph
  const int cy = 238, cw = w / 8;
  for (int k = 0; k < 8; ++k)
  {
    const owm_hourly_t &h = hourly[k * 3 + 1];
    const int cx0 = x0 + k * cw, cx = cx0 + cw / 2;
    if (k)
    {
      g->drawFastVLine(cx0, cy + 6, DISP_HEIGHT - cy - 12, K);
    }
    g->setFont(FACE(10pt8b));
    drawString(cx, cy + 22, clockTime(hourly[k * 3].dt, HOUR_FORMAT), CENTER, K);
    drawIcon(cx - 24, cy + 30, getHourlyForecastBitmap48(h), 48, 48, K);
    int p = 0;
    for (int i = k * 3; i < k * 3 + 3; ++i)
    {
      p = std::max(p, static_cast<int>(std::lround(hourly[i].pop * 100)));
    }
    const String ps = String(p) + "%";
    g->setFont(FACE(12pt8b));
    const int pw = getStringWidth(ps) + 26;
    drawIcon(cx - pw / 2, cy + 92, wi_umbrella_24x24, 24, 24, K);
    drawString(cx - pw / 2 + 26, cy + 112, ps, LEFT, K);
    // the rain chance as a bar too, in the checker grey
    const int bw = cw - 24;
    g->drawRect(cx - bw / 2, cy + 122, bw, 10, K);
    g->fillRect(cx - bw / 2 + 1, cy + 123, (bw - 2) * p / 100, 8, T_LGW);
    drawIcon(cx - 12, cy + 142, getWindBitmap24(h.wind_deg), 24, 24, K);
    g->setFont(FACE(10pt8b));
    drawString(cx, cy + 190, speed(h.wind_speed), CENTER, K);
  }
  g->drawFastVLine(x0 - 1, cy + 6, DISP_HEIGHT - cy - 12, K);
}

void drawPage426(int page, const owm_current_t &current,
                 const owm_hourly_t *hourly, const owm_daily_t *daily,
                 const owm_resp_air_pollution_t &air,
                 const pollen_info_t &pollen, float inTemp,
                 float inHumidity, const String &city,
                 const String &date, const String &refreshTime,
                 uint32_t batVoltage, bool stale, const String &status)
{
  drawHeader(city, date, page);
  drawStatus(status, refreshTime, batVoltage, stale);
  (void)current;
  (void)air;
  (void)pollen;
  (void)inTemp;
  (void)inHumidity;
  if (page == 2)
  {
    drawWeekPage(daily);
  }
  else if (HOURS_LAYOUT_426 == 1)
  {
    drawHoursTable(hourly);
  }
  else if (HOURS_LAYOUT_426 == 2)
  {
    drawHoursGraphs(hourly);
  }
  else if (HOURS_LAYOUT_426 == 3)
  {
    drawHoursCombo(hourly);
  }
  else
  {
    drawHoursPage(hourly);
  }
}

/* ------------------------------------------------- portal and errors */

void drawConfigPortalScreen(const String &line1, const String &line2,
                            const String &line3)
{
  drawIcon((DISP_WIDTH - 196) / 2, 10, wifi_196x196, 196, 196, K);
  g->setFont(FACE(26pt8b));
  drawString(DISP_WIDTH / 2, 262, TXT_SETUP_MODE, CENTER, K);
  const String lines[3] = {line1, line2, line3};
  int y = 318;
  for (int i = 0; i < 3; ++i)
  {
    if (lines[i].isEmpty())
    {
      continue;
    }
    g->setFont(FACE(16pt8b));
    if (getStringWidth(lines[i]) > DISP_WIDTH - 16)
    {
      g->setFont(FACE(12pt8b));
    }
    drawString(DISP_WIDTH / 2, y, lines[i], CENTER, K);
    y += 46;
  }
}

void drawError(const uint8_t *bitmap_196x196, const String &errMsgLn1,
               const String &errMsgLn2, bool mono)
{
  (void)mono;
  g->setFont(FACE(26pt8b));
  if (!errMsgLn2.isEmpty())
  {
    drawString(DISP_WIDTH / 2, DISP_HEIGHT / 2 + 196 / 2 + 21, errMsgLn1,
               CENTER, K);
    drawString(DISP_WIDTH / 2, DISP_HEIGHT / 2 + 196 / 2 + 21 + 55,
               errMsgLn2, CENTER, K);
  }
  else
  {
    drawMultiLnString(DISP_WIDTH / 2, DISP_HEIGHT / 2 + 196 / 2 + 21,
                      errMsgLn1, CENTER, DISP_WIDTH - 200, 2, 55, K);
  }
  drawIcon(DISP_WIDTH / 2 - 196 / 2, DISP_HEIGHT / 2 - 196 / 2 - 21,
           bitmap_196x196, 196, 196, K);
}

/* ------------------------------------------------------------ test card */

/* The panel's greys, to measure and to judge by eye (the
 * seeed_xiao_ee05_testcard build; the simulator draws it too):
 *   top     the four levels, large, for a scan or photo to measure
 *   middle  each pair of levels as a 50 % checker, dot by dot: a mix may
 *           land between two levels
 *   bottom  black and white text and 1-dot lines on each level
 * Corner marks say which way up the card is.
 */
void drawTestCard426()
{
  static const uint16_t LEVEL[4] = {K, DG, LG, W};
  static const char *const NAME[4] = {"black", "dark grey", "light grey",
                                      "white"};
  g->setFont(FACE(9pt8b));
  drawString(8, 18, "top left", LEFT, K);
  drawString(DISP_WIDTH - 8, 18, "top right", RIGHT, K);
  drawString(8, DISP_HEIGHT - 6, "bottom left", LEFT, K);
  drawString(DISP_WIDTH - 8, DISP_HEIGHT - 6, "bottom right", RIGHT, K);
  g->setFont(FACE(11pt8b));
  drawString(DISP_WIDTH / 2, 20, "EE05 4.26in: the four greys", CENTER, K);

  // the levels: 4 patches 180 x 130, white with an outline
  for (int i = 0; i < 4; ++i)
  {
    const int x = 20 + i * 192, y = 30;
    g->fillRect(x, y, 180, 130, LEVEL[i]);
    if (LEVEL[i] == W)
    {
      g->drawRect(x - 1, y - 1, 182, 132, K);
    }
    g->setFont(FACE(9pt8b));
    drawString(x + 90, y + 148, String(i) + "  " + NAME[i], CENTER, K);
  }

  // the checkers: every pair of levels, 6 patches 116 x 90
  static const int PAIR[6][2] = {{0, 1}, {0, 2}, {0, 3}, {1, 2}, {1, 3},
                                 {2, 3}};
  for (int p = 0; p < 6; ++p)
  {
    const int x = 20 + p * 128, y = 200;
    for (int j = 0; j < 90; ++j)
    {
      for (int i = 0; i < 116; ++i)
      {
        g->drawPixel(x + i, y + j, LEVEL[PAIR[p][(i + j) & 1]]);
      }
    }
    g->setFont(FACE(8pt8b));
    drawString(x + 58, y + 106, String(PAIR[p][0]) + " + " + String(PAIR[p][1]),
               CENTER, K);
  }

  // text and lines on each level
  for (int i = 0; i < 4; ++i)
  {
    const int x = 20 + i * 192, y = 322;
    g->fillRect(x, y, 180, 128, LEVEL[i]);
    g->drawRect(x - 1, y - 1, 182, 130, K);
    g->setFont(FACE(14pt8b));
    drawString(x + 8, y + 30, "Rain 72\260", LEFT, K);
    drawString(x + 8, y + 62, "Rain 72\260", LEFT, W);
    g->setFont(FACE(8pt8b));
    drawString(x + 8, y + 84, "small 8pt black", LEFT, K);
    drawString(x + 8, y + 102, "small 8pt white", LEFT, W);
    for (int k = 0; k < 4; ++k)
    {
      g->drawFastVLine(x + 140 + k * 4, y + 72, 46, K);
      g->drawFastVLine(x + 142 + k * 4, y + 72, 46, W);
    }
    g->drawFastHLine(x + 8, y + 116, 120, K);
    g->drawFastHLine(x + 8, y + 120, 120, W);
  }
}

#endif // DISP_4G_426
