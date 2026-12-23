/* Renderer for the M5Stack PaperDIY's 4.7in panel, for esp32-weather-epd.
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

/* The PaperDIY's panel is 960x540 at 234 ppi in 16 greys, so this layout
 * draws in tone rather than in dots: everything goes into a frame of levels
 * (0 black .. 15 white) and is blended into it by coverage, so text, lines,
 * circles and icons have smooth edges, and areas can be any shade.
 *
 *   0  home   now and today, in type large enough to read across a room:
 *             the header (place, date, clock); now (a shaded icon, the
 *             temperature, feels like, today's high and low); four
 *             readings; the next 24 hours in eight columns of three hours,
 *             nights shaded, over one bold temperature curve
 *   1  week   seven days in columns
 *
 * The case's lip covers about 20 dots of each edge but the top
 * (SAFE_L/SAFE_R/SAFE_B): words and pictures stay inside it. With the
 * display turned around (DISPLAY_ROTATION) it is the top it covers, and
 * initDisplay() moves the page down.
 *
 * The panel's levels 0..4 look alike (nearly black); 5..15 step evenly
 * enough. Blending is done in an estimate of how light each level looks
 * (VIS), and only 0 and 5..15 are ever set.
 *
 * Pages turn with G4, as KEY3 turns the 4.26in layout's (main.cpp). On USB
 * power the board stays awake and main.cpp keeps the clock and the reading
 * now up to date with paperRedrawClock() and paperRedrawNow(), which redraw
 * and show only their own boxes.
 */

#include "config.h"

#if defined(PAPER_960)

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include "_locale.h"
#include "_strftime.h"
#include "renderer.h"
#include "units.h"
#include "api_response.h"
#include "conversions.h"
#include "display_utils.h"
#include "history.h"
#include "text426.h"
#include "sun.h"
#include <aqi.h>
#include "fonts/Paper4.h"
#include "icons/icons_196x196.h"
#include "assets426/moon426.h"
#include "assets960/icons960.h"
#if defined(BOARD_M5_PAPERDIY) && defined(ESP32)
#include "paperdiy_panel.h"
#define PAPER_HW 1
#endif

// this layout's own words (the PaperDIY builds in English)
#define TXT960_RAIN_TODAY "Rain today"
#define TXT960_TODAY "Today"

/* ------------------------------------------------------------ the frame */

namespace
{
const int W = 960, H = 540;
uint8_t *F = nullptr;

// how light each level looks, 0 black .. 1 white: L* measured on a scan of
// the greys card (env m5_paperdiy_card960), black L* 12.5 .. white 71.3.
// 1..4 are small steps up from black; 12..14 are all but white, with a
// gap below them from 11.
const float VIS[16] = {0.000f, 0.031f, 0.095f, 0.129f, 0.168f, 0.221f,
                       0.259f, 0.359f, 0.429f, 0.473f, 0.595f, 0.702f,
                       0.900f, 0.927f, 0.968f, 1.000f};
// the level that looks nearest each lightness (in 256ths)
uint8_t NEAR[256];
bool nearReady = false;

void prepare()
{
  if (!nearReady)
  {
    for (int i = 0; i < 256; ++i)
    {
      const float v = i / 255.0f;
      int best = 0;
      for (int l = 1; l < 16; ++l)
      {
        if (std::fabs(VIS[l] - v) < std::fabs(VIS[best] - v)) {best = l;}
      }
      NEAR[i] = static_cast<uint8_t>(best);
    }
    nearReady = true;
  }
  if (!F)
  {
    F = static_cast<uint8_t *>(malloc(W * H));
  }
}

inline uint8_t levelOf(float v)
{
  const int i = static_cast<int>(v * 255.0f + 0.5f);
  return NEAR[i < 0 ? 0 : i > 255 ? 255 : i];
}

inline bool inside(int x, int y)
{
  return static_cast<unsigned>(x) < static_cast<unsigned>(W)
         && static_cast<unsigned>(y) < static_cast<unsigned>(H);
}

inline void setPx(int x, int y, uint8_t l)
{
  if (inside(x, y)) {F[y * W + x] = l;}
}

// `ink` over what is there, by coverage a (0..1)
inline void blendPx(int x, int y, int ink, float a)
{
  if (!inside(x, y) || a <= 0.0f) {return;}
  uint8_t &p = F[y * W + x];
  if (a >= 0.97f) {p = static_cast<uint8_t>(ink); return;}
  p = levelOf(VIS[p] + (VIS[ink] - VIS[p]) * a);
}

// The ordered dither's thresholds, 4x4: for tones between two levels.
const uint8_t BAYER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};

// a lightness v (0..1) at a dot, dithered between the two levels around it
inline void toneVis(int x, int y, float v)
{
  if (!inside(x, y)) {return;}
  v = std::max(0.0f, std::min(1.0f, v));
  int lo = 0, hi = 15;
  for (int l = 15; l >= 0; --l)
  {
    if (l >= 1 && l <= 4) {continue;}
    if (VIS[l] <= v) {lo = l; break;}
  }
  for (int l = 0; l < 16; ++l)
  {
    if (l >= 1 && l <= 4) {continue;}
    if (VIS[l] >= v) {hi = l; break;}
  }
  if (lo == hi) {F[y * W + x] = static_cast<uint8_t>(lo); return;}
  const float t = (v - VIS[lo]) / (VIS[hi] - VIS[lo]);
  const float th = (BAYER[(y & 3) * 4 + (x & 3)] + 0.5f) / 16.0f;
  F[y * W + x] = static_cast<uint8_t>(t > th ? hi : lo);
}

// darkens what is there as a filter of lightness m would (multiply)
inline void mulPx(int x, int y, float m, bool dither = true)
{
  if (!inside(x, y)) {return;}
  const float v = VIS[F[y * W + x]] * m;
  if (dither) {toneVis(x, y, v);} else {F[y * W + x] = levelOf(v);}
}

void fillRect(int x, int y, int w, int h, int l)
{
  const int x0 = std::max(0, x), x1 = std::min(W, x + w);
  const int y0 = std::max(0, y), y1 = std::min(H, y + h);
  for (int j = y0; j < y1; ++j)
  {
    if (x1 > x0) {memset(F + j * W + x0, l, x1 - x0);}
  }
}


/* A filled circle with a smooth edge. */
void circle(float cx, float cy, float r, int ink)
{
  for (int y = static_cast<int>(cy - r - 1); y <= static_cast<int>(cy + r + 1); ++y)
  {
    for (int x = static_cast<int>(cx - r - 1); x <= static_cast<int>(cx + r + 1); ++x)
    {
      const float d = std::hypot(x + 0.5f - cx, y + 0.5f - cy);
      blendPx(x, y, ink, std::max(0.0f, std::min(1.0f, r + 0.5f - d)));
    }
  }
}

/* A rounded box with smooth corners; `ring` > 0 draws only an outline that
 * many dots thick. */
void roundRect(int x, int y, int w, int h, float r, int ink, float ring = 0)
{
  const float hx = w / 2.0f, hy = h / 2.0f, cx = x + hx, cy = y + hy;
  for (int j = y - 1; j <= y + h; ++j)
  {
    for (int i = x - 1; i <= x + w; ++i)
    {
      const float qx = std::fabs(i + 0.5f - cx) - (hx - r);
      const float qy = std::fabs(j + 0.5f - cy) - (hy - r);
      const float out = std::hypot(std::max(qx, 0.0f), std::max(qy, 0.0f))
                        + std::min(std::max(qx, qy), 0.0f) - r;
      float a = std::max(0.0f, std::min(1.0f, 0.5f - out));
      if (ring > 0)
      {
        a = std::min(a, std::max(0.0f, std::min(1.0f, out + ring + 0.5f)));
      }
      blendPx(i, j, ink, a);
    }
  }
}

/* A line through the points, `width` dots thick, with smooth edges; NAN
 * breaks it. `dash` > 0: dashes and gaps that long, along the line. */
void polyline(const float *xs, const float *ys, int n, float width, int ink,
              float dash = 0)
{
  float minx = 1e9f, maxx = -1e9f, miny = 1e9f, maxy = -1e9f;
  for (int i = 0; i < n; ++i)
  {
    if (std::isnan(ys[i])) {continue;}
    minx = std::min(minx, xs[i]); maxx = std::max(maxx, xs[i]);
    miny = std::min(miny, ys[i]); maxy = std::max(maxy, ys[i]);
  }
  if (minx > maxx) {return;}
  const int pad = static_cast<int>(width / 2 + 2);
  const int bx = std::max(0, static_cast<int>(minx) - pad);
  const int by = std::max(0, static_cast<int>(miny) - pad);
  const int bw = std::min(W, static_cast<int>(maxx) + pad + 1) - bx;
  const int bh = std::min(H, static_cast<int>(maxy) + pad + 1) - by;
  if (bw <= 0 || bh <= 0) {return;}
  uint8_t *cov = static_cast<uint8_t *>(calloc(bw * bh, 1));
  if (!cov) {return;}
  const float hw = width / 2.0f;
  float along = 0;
  for (int i = 0; i + 1 < n; ++i)
  {
    const float x0 = xs[i], y0 = ys[i], x1 = xs[i + 1], y1 = ys[i + 1];
    if (std::isnan(y0) || std::isnan(y1)) {continue;}
    const float dx = x1 - x0, dy = y1 - y0;
    const float len2 = dx * dx + dy * dy, len = std::sqrt(len2);
    const int sx0 = std::max(bx, static_cast<int>(std::min(x0, x1) - hw - 1));
    const int sx1 = std::min(bx + bw - 1, static_cast<int>(std::max(x0, x1) + hw + 1));
    const int sy0 = std::max(by, static_cast<int>(std::min(y0, y1) - hw - 1));
    const int sy1 = std::min(by + bh - 1, static_cast<int>(std::max(y0, y1) + hw + 1));
    for (int y = sy0; y <= sy1; ++y)
    {
      for (int x = sx0; x <= sx1; ++x)
      {
        const float px = x + 0.5f - x0, py = y + 0.5f - y0;
        float t = len2 > 0 ? (px * dx + py * dy) / len2 : 0;
        t = std::max(0.0f, std::min(1.0f, t));
        if (dash > 0 && std::fmod(along + t * len, 2 * dash) > dash) {continue;}
        const float d = std::hypot(px - t * dx, py - t * dy);
        const float a = std::max(0.0f, std::min(1.0f, hw + 0.5f - d));
        uint8_t &c = cov[(y - by) * bw + (x - bx)];
        c = std::max<uint8_t>(c, static_cast<uint8_t>(a * 255));
      }
    }
    along += len;
  }
  for (int y = 0; y < bh; ++y)
  {
    for (int x = 0; x < bw; ++x)
    {
      const uint8_t c = cov[y * bw + x];
      if (c) {blendPx(bx + x, by + y, ink, c / 255.0f);}
    }
  }
  free(cov);
}

void line(float x0, float y0, float x1, float y1, float w, int ink)
{
  const float xs[2] = {x0, x1}, ys[2] = {y0, y1};
  polyline(xs, ys, 2, w, ink);
}

/* ------------------------------------------------------------- text */

enum Align {LEFT_, CENTER_, RIGHT_};

// the next character of a string as Latin-1: UTF-8 up to U+00FF, else the
// byte itself (the firmware writes the degree sign as the byte 0xB0)
int nextChar(const char *&p)
{
  const uint8_t b = static_cast<uint8_t>(*p++);
  if (b < 0x80) {return b;}
  if ((b & 0xE0) == 0xC0 && (static_cast<uint8_t>(*p) & 0xC0) == 0x80)
  {
    const int cp = ((b & 0x1F) << 6) | (static_cast<uint8_t>(*p++) & 0x3F);
    return cp <= 0xFF ? cp : '?';
  }
  if ((b & 0xF0) == 0xE0 && (static_cast<uint8_t>(p[0]) & 0xC0) == 0x80
      && (static_cast<uint8_t>(p[1]) & 0xC0) == 0x80)
  {
    const int cp = ((b & 0x0F) << 12) | ((p[0] & 0x3F) << 6) | (p[1] & 0x3F);
    p += 2;
    if (cp == 0x2026) {return 0x85;}   // the ellipsis: drawn as "..."
    if (cp == 0x2013 || cp == 0x2014) {return '-';}
    if (cp == 0x2019 || cp == 0x2018) {return '\'';}
    return '?';
  }
  return b;
}

const Glyph4 *glyph(const Font4 &f, int c)
{
  if (c < f.first || c > f.last) {c = '?';}
  return &f.glyphs[c - f.first];
}

int textWidth(const Font4 &f, const String &s)
{
  int w = 0;
  for (const char *p = s.c_str(); *p;)
  {
    const int c = nextChar(p);
    if (c == 0x85) {w += 3 * glyph(f, '.')->adv; continue;}
    w += glyph(f, c)->adv;
  }
  return w;
}

void drawGlyph(const Font4 &f, int x, int y, int c, int ink)
{
  const Glyph4 *g = glyph(f, c);
  const int stride = (g->w + 1) / 2;
  for (int j = 0; j < g->h; ++j)
  {
    for (int i = 0; i < g->w; ++i)
    {
      const uint8_t b = pgm_read_byte(&f.bitmaps[g->off + j * stride + i / 2]);
      const uint8_t c4 = (i & 1) ? (b & 0x0F) : (b >> 4);
      if (c4) {blendPx(x + g->xo + i, y + g->yo + j, ink, c4 / 15.0f);}
    }
  }
}

/* `s` with its baseline at y; returns where it ends. */
int text(const Font4 &f, int x, int y, const String &s, int ink,
         Align a = LEFT_)
{
  if (a != LEFT_)
  {
    const int w = textWidth(f, s);
    x -= (a == CENTER_) ? w / 2 : w;
  }
  for (const char *p = s.c_str(); *p;)
  {
    const int c = nextChar(p);
    if (c == 0x85)
    {
      for (int k = 0; k < 3; ++k) {drawGlyph(f, x, y, '.', ink); x += glyph(f, '.')->adv;}
      continue;
    }
    drawGlyph(f, x, y, c, ink);
    x += glyph(f, c)->adv;
  }
  return x;
}

/* `s`, cut short with "..." to fit maxW. */
String fitted(const Font4 &f, const String &s, int maxW)
{
  if (textWidth(f, s) <= maxW) {return s;}
  String t = s;
  while (t.length() > 1 && textWidth(f, t + "...") > maxW)
  {
    t = t.substring(0, t.length() - 1);
  }
  t.trim();
  return t + "...";
}

/* The largest of the faces (largest first) that fits `s` in maxW. */
const Font4 &fitFace(std::initializer_list<const Font4 *> faces,
                     const String &s, int maxW)
{
  const Font4 *last = nullptr;
  for (const Font4 *f : faces)
  {
    last = f;
    if (textWidth(*f, s) <= maxW) {return *f;}
  }
  return *last;
}

/* Words wrapped to maxW, at most maxLines lines `lh` apart. */
void wrapped(const Font4 &f, int x, int y, const String &s, int ink,
             int maxW, int maxLines, int lh, Align a = LEFT_)
{
  String rest = s;
  rest.trim();
  for (int line = 0; line < maxLines && rest.length() > 0; ++line)
  {
    int cut = rest.length();
    if (textWidth(f, rest) > maxW)
    {
      cut = 0;
      for (int i = 1; i <= static_cast<int>(rest.length()); ++i)
      {
        if (i == static_cast<int>(rest.length()) || rest[i] == ' ')
        {
          if (textWidth(f, rest.substring(0, i)) > maxW) {break;}
          cut = i;
        }
      }
      if (cut == 0) {cut = rest.length();}
    }
    String ln = rest.substring(0, cut);
    rest = rest.substring(cut);
    rest.trim();
    if (line == maxLines - 1 && rest.length() > 0) {ln = fitted(f, ln + " " + rest, maxW);}
    text(f, x, y + line * lh, ln, ink, a);
  }
}

/* ----------------------------------------------------------- pictures */

/* An icon of icons960.h: a byte a dot, level high, coverage low. */
void icon960(int x, int y, const uint8_t *px, int size)
{
  if (!px) {return;}
  for (int j = 0; j < size; ++j)
  {
    for (int i = 0; i < size; ++i)
    {
      const uint8_t b = pgm_read_byte(&px[j * size + i]);
      if (b & 0x0F) {blendPx(x + i, y + j, b >> 4, (b & 0x0F) / 15.0f);}
    }
  }
}

const uint8_t *conditionIcon(int id, bool day, int size)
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
  const Icon960 *found = nullptr;
  for (const Icon960 &ic : ICONS960)
  {
    if (strcmp(ic.code, want) == 0) {found = &ic; break;}
    if (strcmp(ic.code, wantDay) == 0) {found = &ic;}
  }
  if (!found) {return nullptr;}
  return size == 150 ? found->px150 : size == 64 ? found->px64 : found->px34;
}

/* A 1-bit picture (the firmware's 196-dot error and setup pictures): its
 * clear bits drawn in `ink`. */
void bitmap1(int x, int y, const uint8_t *bmp, int w, int h, int ink)
{
  const int stride = (w + 7) / 8;
  for (int j = 0; j < h; ++j)
  {
    for (int i = 0; i < w; ++i)
    {
      if (!(pgm_read_byte(&bmp[j * stride + i / 8]) & (0x80 >> (i & 7))))
      {
        setPx(x + i, y + j, static_cast<uint8_t>(ink));
      }
    }
  }
}

/* The moon as it is tonight, from NASA's map of its near side (moon426.h),
 * lit for the phase, in the panel's own greys: a disc `d` dots across. */
void photoMoon(int cx, int cy, int d, double frac, bool south)
{
  const int N = MOON426_PX;
  const float e = static_cast<float>(2.0 * M_PI * frac);
  const float se = std::sin(e), ce = std::cos(e);
  const float r = d / 2.0f;
  for (int j = 0; j < d; ++j)
  {
    for (int i = 0; i < d; ++i)
    {
      const float x = (i + 0.5f) / r - 1, y = (j + 0.5f) / r - 1;
      const float rr = std::sqrt(x * x + y * y);
      const float edge = std::max(0.0f, std::min(1.0f, (1.0f - rr) * r + 0.5f));
      if (edge <= 0) {continue;}
      const float z = std::sqrt(std::max(0.0f, 1.0f - x * x - y * y));
      const float ndl = x * se - z * ce;
      const float lit = std::max(0.0f, std::min(1.0f, ndl * 6))
                      * (0.72f + 0.28f * std::max(0.0f, ndl));
      const int si = std::min(N - 1, static_cast<int>((i + 0.5f) / d * N));
      const int sj = std::min(N - 1, static_cast<int>((j + 0.5f) / d * N));
      const float alb = pgm_read_byte(&MOON426_ALBEDO[sj * N + si]) / 255.0f;
      // the night side a dark grey, not black: the disc stays a disc
      const float v = 0.20f + (0.35f + 0.65f * alb) * lit * 0.80f;
      const int px = south ? cx + r - 1 - i : cx - r + i;
      const int py = south ? cy + r - 1 - j : cy - r + j;
      if (edge >= 1) {toneVis(px, py, v);}
      else {blendPx(px, py, levelOf(v), edge);}
    }
  }
}

/* A warning sign: a rounded triangle and its "!". */
void warningSign(int x, int y, int s, int ink, int paper)
{
  const float xs[4] = {x + s / 2.0f, x + s - 1.0f, x + 1.0f, x + s / 2.0f};
  const float ys[4] = {y + 1.0f, y + s - 2.0f, y + s - 2.0f, y + 1.0f};
  for (int j = 0; j < s; ++j)
  { // filled
    const float t = (j - 1.0f) / (s - 3.0f);
    if (t < 0 || t > 1) {continue;}
    const float half = t * (s - 2) / 2.0f;
    for (int i = 0; i < s; ++i)
    {
      const float dx = std::fabs(i + 0.5f - (x + s / 2.0f) + x);
      blendPx(x + i, y + j, ink, std::max(0.0f, std::min(1.0f, half - dx + 0.5f)));
    }
  }
  polyline(xs, ys, 4, 2.0f, ink);
  line(x + s / 2.0f, y + s * 0.35f, x + s / 2.0f, y + s * 0.62f, s / 9.0f + 1, paper);
  circle(x + s / 2.0f, y + s * 0.76f, s / 14.0f + 0.6f, paper);
}

/* An arrow for the wind, from where it blows: `deg` meteorological. */
void windArrow(float cx, float cy, float len, int deg, int ink)
{
  const float a = static_cast<float>((deg + 180) * M_PI / 180.0);
  const float dx = std::sin(a), dy = -std::cos(a);
  const float tx = cx + dx * len / 2, ty = cy + dy * len / 2;
  line(cx - dx * len / 2, cy - dy * len / 2, tx - dx * 3, ty - dy * 3, 2.0f, ink);
  const float px = -dy, py = dx, hl = len * 0.42f, hw = len * 0.28f;
  const float bxl = tx - dx * hl, byl = ty - dy * hl;
  // the head: filled by lines across it
  for (float s = 0; s <= 1.0f; s += 0.08f)
  {
    line(tx, ty, bxl + px * hw * (2 * s - 1), byl + py * hw * (2 * s - 1), 1.4f, ink);
  }
}

/* -------------------------------------------------------- the weather */

String deg(float kelvin)
{
  if (std::isnan(kelvin)) {return "--";}
  return String(static_cast<int>(std::lround(tempInUnit(kelvin)))) + "\260";
}

String speedNumStr(float ms)
{
  if (std::isnan(ms)) {return "--";}
  return String(static_cast<int>(std::lround(speedInUnit(ms))));
}

String clockTime(int64_t t, const char *format)
{
  if (t <= 0) {return "--";}
  const time_t ts = static_cast<time_t>(t);
  tm when = {};
  localtime_r(&ts, &when);
  char buf[40] = {};
  _strftime(buf, sizeof(buf), format, &when);
  String r(buf);
  r.trim();   // "%l" pads one-digit hours with a space
  return r;
}

/* "6 PM" from an "%I:%M %p"-style clock: the hour alone, for axes. */
String hourLabel(int64_t t)
{
  String s = clockTime(t, HOUR_FORMAT);
  s.trim();
  return s;
}

/* local midnight of the day `days` after the one t is in */
int64_t midnight(int64_t t, int days)
{
  const time_t ts = static_cast<time_t>(t);
  tm d = {};
  localtime_r(&ts, &d);
  d.tm_mday += days;
  d.tm_hour = d.tm_min = d.tm_sec = 0;
  d.tm_isdst = -1;
  return static_cast<int64_t>(mktime(&d));
}

// the hours the hourly forecast holds (dt > 0), up to max
int hoursHeld(const owm_hourly_t *hourly, int max)
{
  int n = 0;
  while (n < std::min(max, OWM_NUM_HOURLY) && hourly[n].dt > 0) {++n;}
  return n;
}

/* --------------------------------------------------------- the page */

/* What the case leaves in view: its lip covers about this much of each
 * edge (measured from photos of the PaperDIY in its case). Words and
 * pictures stay inside; only fills run to the edges. */
const int LIP = 20;
const int SAFE_L = 22, SAFE_R = W - 22, SAFE_B = H - LIP;

// an alert in the header: its name and " until 6pm", if it says when it ends
struct AlertLine
{
  String name, until;
};

// what the live redraws need, kept from the last whole page
struct Kept
{
  owm_current_t current;
  float hi = NAN, lo = NAN, pop = NAN, rain = NAN;
  owm_resp_air_pollution_t air;
  pollen_info_t pollen;
  float inTemp = NAN, inHumidity = NAN;
  String refreshTime;
  uint32_t batVoltage = 0;
  bool stale = false;
  String status;
  String city, date;
  std::vector<AlertLine> alerts;   // the most serious first
  bool valid = false;
} kept;

int s_page = 0;          // the page being drawn (drawPage426 sets it)
bool s_clean = true;     // the next show flashes black and white first

const int HEADER_H = 54;
bool liveNow()
{
#if defined(PAPER_HW)
  return PAPER_LIVE;
#else
  return getenv("SIM960_LIVE") != nullptr;
#endif
}

bool onBattery()
{
#if defined(PAPER_HW)
  return !paperUsbPowered();
#else
  return getenv("SIM960_BATTERY") != nullptr;
#endif
}

/* The left edge of the header's right-hand box, which every minute's clock
 * clears and draws again: as wide as the widest time of the day, so that
 * nothing beside it moves or is cut as the time changes. */
int clockX()
{
  static int x = 0;
  if (x == 0)
  {
    int widest = 0;
    tm t = {};
    t.tm_year = 126;
    t.tm_mday = 1;
    t.tm_min = 44;
    for (t.tm_hour = 0; t.tm_hour < 24; ++t.tm_hour)
    {
      char buf[24] = {};
      _strftime(buf, sizeof(buf), TIME_FORMAT, &t);
      String c(buf);
      c.trim();
      widest = std::max(widest, textWidth(P4_S36, c));
    }
    x = SAFE_R - widest - 4;
  }
  return x;
}

/* The clock box: the clock when live, else the time of the update, boxed
 * in white when the weather is old. Returns its left edge. */
int drawClockBox(const tm *now)
{
  if (now && liveNow())
  {
    char buf[24] = {};
    _strftime(buf, sizeof(buf), TIME_FORMAT, now);
    String c(buf);
    c.trim();
    fillRect(clockX(), 0, W - clockX(), HEADER_H, 0);
    text(P4_S36, SAFE_R, 42, c, 15, RIGHT_);
    return clockX();
  }
  const String t = clockTime(static_cast<int64_t>(pageTime()), TIME_FORMAT);
  const int tw = textWidth(P4_S30, t);
  if (kept.stale)
  {
    roundRect(SAFE_R - tw - 10, 8, tw + 20, 38, 8, 15);
    text(P4_S30, SAFE_R, 40, t, 0, RIGHT_);
    return SAFE_R - tw - 10;
  }
  text(P4_S30, SAFE_R, 40, t, 11, RIGHT_);
  return SAFE_R - tw;
}

/* The alerts in a white pill, x0 to x1. On one row if they fit, else on two
 * smaller ones, side by side where there is room. Every name comes before
 * any end time: the times go in where they still fit, the most serious
 * alert's first. "+2" at the end counts any there was no room for. */
void drawAlertPill(int x0, int x1)
{
  const std::vector<AlertLine> &list = kept.alerts;
  const int n = static_cast<int>(list.size());
  const int left = x0 + 48, GAP = 25;
  struct Spot {int row; bool until;};
  std::vector<Spot> spots;
  int used[2] = {0, 0};
  int right = x1 - 16;
  const Font4 *nf = &P4_S22, *uf = &P4_R20;

  // places the names in order, the row's width at most `room`; how many fit
  auto place = [&](int rows, bool until, int room) {
    spots.clear();
    used[0] = used[1] = 0;
    int row = 0;
    for (const AlertLine &a : list)
    {
      const int w = textWidth(*nf, a.name) + (until ? textWidth(*uf, a.until) : 0);
      while (row < rows && used[row] > 0 && used[row] + GAP + w > room) {++row;}
      if (row >= rows || (w > room && (until || n > rows))) {break;}
      used[row] += (used[row] ? GAP : 0) + std::min(w, room);
      spots.push_back({row, until});
    }
    return static_cast<int>(spots.size());
  };

  int rows = 1;
  if (place(1, true, right - left) < n && (n > 1 || place(1, false, right - left) < n))
  {
    rows = 2;
    nf = &P4_S20;
    uf = &P4_R18;
    if (n == 1) {rows = 1;}
    if (place(rows, true, right - left) < n && place(rows, false, right - left) < n)
    { // not all of them: room for the count
      right -= 40;
      if (place(rows, false, right - left) == 0)
      { // one name longer than the pill: cut short below
        spots.push_back({0, false});
        used[0] = right - left;
      }
    }
    for (size_t i = 0; i < spots.size(); ++i)
    {
      const int w = textWidth(*uf, list[i].until);
      if (!spots[i].until && used[spots[i].row] + w <= right - left)
      {
        spots[i].until = true;
        used[spots[i].row] += w;
      }
    }
  }

  const bool two = !spots.empty() && spots.back().row == 1;
  const int y = two ? 4 : 8, h = two ? 46 : 38;
  roundRect(x0, y, x1 - x0, h, 19, 15);
  warningSign(x0 + 12, 13, 28, 0, 15);
  int x = left, row = 0;
  for (size_t i = 0; i < spots.size(); ++i)
  {
    if (spots[i].row != row)
    {
      row = spots[i].row;
      x = left;
    }
    const int base = !two ? 35 : row ? 44 : 23;
    if (x > left)
    {
      fillRect(x + GAP / 2, base - 15, 2, 17, 9);
      x += GAP;
    }
    x = text(*nf, x, base, fitted(*nf, list[i].name, right - x), 0);
    if (spots[i].until) {x = text(*uf, x, base, list[i].until, 4);}
  }
  const int more = n - static_cast<int>(spots.size());
  if (more > 0) {text(P4_S22, x1 - 16, 35, "+" + String(more), 0, RIGHT_);}
}

/* The header: where and when, the clock; an alert, a warning that
 * something could not be fetched and, on battery, how much is left. */
void drawHeader(const String &city, const String &date, const tm *now)
{
  fillRect(0, 0, W, HEADER_H, 0);
  // from the right: the clock, the battery, the warning
  int xr = drawClockBox(now) - 20;
  if (onBattery())
  {
    const uint32_t pct = calcBatPercent(kept.batVoltage, MIN_BATTERY_VOLTAGE,
                                        MAX_BATTERY_VOLTAGE);
    const String p = String(pct) + "%";
    text(P4_S26, xr, 38, p, pct < 20 ? 15 : 11, RIGHT_);
    xr -= textWidth(P4_S26, p) + 18;
  }
  if (!kept.status.isEmpty())
  {
    warningSign(xr - 32, 11, 32, 15, 0);
    xr -= 32 + 18;
  }
  const int x = text(P4_S30, SAFE_L, 40, fitted(P4_S30, city, 330), 15);
  const int x0 = x + 18;
  if (kept.alerts.empty())
  {
    text(P4_R26, x0, 40, fitted(P4_R26, date, xr - x0), 12);
  }
  else if (xr - x0 > 140)
  { // the alerts in the date's place
    drawAlertPill(x0, xr);
  }
}

/* ------------------------------------------------------------- now */

const int HERO_Y0 = HEADER_H + 2, HERO_Y1 = 262;
const int TILE_X0 = 384;   // the tiles; now is left of them

void drawHero(const owm_current_t &c)
{
  fillRect(0, HERO_Y0, TILE_X0 - 4, HERO_Y1 - HERO_Y0, 15);
  const int64_t now = static_cast<int64_t>(pageTime());
  // the sun times kept from the last whole update (setSunTimes): the live
  // updates' readings carry none
  const bool day = isDaytimeAt(now, c.weather.icon != "n");
  icon960(SAFE_L - 6, HERO_Y0 + 8, conditionIcon(c.weather.id, day, 150), 150);
  const String t = std::isnan(c.temp) ? String("--")
                 : String(static_cast<int>(std::lround(tempInUnit(c.temp))));
  int x = text(P4_S112, 172, 168, t, 0);
  text(P4_S36, x + 4, 100, tempUnitText(), 0);
  text(P4_R26, 178, 208, String(TXT_FEELS_LIKE) + " " + deg(c.feels_like), 5);
  if (!std::isnan(kept.hi))
  {
    x = text(P4_R26, 178, 248, String(TXT426_HIGH) + " ", 6);
    x = text(P4_S30, x, 248, deg(kept.hi), 0);
    x = text(P4_R26, x + 26, 248, String(TXT426_LOW) + " ", 6);
    text(P4_S30, x, 248, deg(kept.lo), 0);
  }
}

/* Six readings, three by two, each in a grey box: a word, a large value
 * and, after it, its unit or a word on it. */
const int TILE_COLS = 3, TILE_GAP = 10;
const int TILE_W = (SAFE_R - TILE_X0 - (TILE_COLS - 1) * TILE_GAP) / TILE_COLS;
const int TILE_Y0 = HERO_Y0 + 6, TILE_H = 96;

void tile(int slot, const String &title, const String &value,
          const String &unit)
{
  const int x = TILE_X0 + (slot % TILE_COLS) * (TILE_W + TILE_GAP);
  const int y = TILE_Y0 + (slot / TILE_COLS) * (TILE_H + TILE_GAP);
  roundRect(x, y, TILE_W, TILE_H, 12, 14);
  text(P4_R20, x + 14, y + 28, title, 6);
  const int inner = TILE_W - 28;
  const int uw = unit.isEmpty() ? 0 : std::min(textWidth(P4_R22, unit) + 6, 70);
  const Font4 &vf = fitFace({&P4_S44, &P4_S36, &P4_S30}, value, inner - uw);
  const int xe = text(vf, x + 14, y + 80, value, 0);
  if (!unit.isEmpty())
  {
    const int room = x + 14 + inner - xe - 6;
    const Font4 &uf = fitFace({&P4_R22, &P4_R20, &P4_R18}, unit, room);
    text(uf, xe + 6, y + 80, fitted(uf, unit, room), 5);
  }
}

/* the air quality index and its description; false if there is none */
bool airQuality(const owm_resp_air_pollution_t &air, String &value, String &desc)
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
  value = "--";
  desc = "";
  if (!air.valid) {return false;}
  const owm_components_t &c = air.components;
  const int aqi = calc_aqi(AQI_SCALE, c.co, c.nh3, c.no, c.no2, c.o3, NULL,
                           c.so2, c.pm10, c.pm2_5);
  const int aqiMax = aqi_scale_max(AQI_SCALE);
  value = (aqi > aqiMax) ? String(TXT_MORE_THAN) + String(aqiMax) : String(aqi);
  desc = aqi_desc(AQI_SCALE, aqi);
  return true;
}

/* The next sunrise or sunset after `now`: today's sunrise before dawn,
 * today's sunset during the day, tomorrow's sunrise after dark. Worked
 * out here rather than taken from the reading, which the live updates
 * fetch without sun times. `when` is 0 where the sun does not rise or
 * set (polar day or night). */
void nextSun(int64_t now, int64_t &when, bool &isSet)
{
  when = 0;
  isSet = false;
  const double lat = LAT.toDouble(), lon = LON.toDouble();
  for (int d = 0; d < 2; ++d)
  {
    const time_t t = static_cast<time_t>(now + d * 86400);
    tm day = {};
    localtime_r(&t, &day);
    int64_t rise = 0, set = 0;
    if (!calcSunriseSunset(day.tm_year + 1900, day.tm_mon + 1, day.tm_mday,
                           lat, lon, rise, set))
    {
      continue;
    }
    if (now < rise) {when = rise; return;}
    if (now < set) {when = set; isSet = true; return;}
  }
}

void pressure(int hPa, String &value, String &unit)
{
  value = "--";
  unit = "";
  if (hPa <= 0) {return;}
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

void distance(int metres, String &value, String &unit)
{
  value = "--";
  unit = "";
  if (metres < 0) {return;}
  const float d = distanceInUnit(metres);
  unit = distanceUnitText();
  value = (d >= 10.0f) ? String(static_cast<int>(std::lround(d))) : String(d, 1);
}

/* An amount of rain (mm) as "0.25 in"; empty for none, for less than the
 * unit's last decimal, and where the portal's precipitation unit is the
 * chance alone. */
String amount(float mm)
{
  if (std::isnan(mm) || !dailyAmounts()) {return "";}
  const float v = precipInUnit(mm);
  const int decimals = (UNIT_PRECIP == PRECIP_MM) ? ((mm < 10.0f) ? 1 : 0)
                     : (UNIT_PRECIP == PRECIP_CM) ? 1 : 2;
  if (std::lround(v * std::pow(10.0f, decimals)) <= 0) {return "";}
  return String(v, static_cast<unsigned int>(decimals)) + " " + precipUnitText();
}

String pct(float v) {return String(static_cast<int>(std::lround(v))) + "%";}

/* One tile, by its widget key (the portal's "home_tiles"). */
void drawTileKey(int slot, const String &key, const owm_current_t &c)
{
  if (key.isEmpty()) {return;}
  const int x = TILE_X0 + (slot % TILE_COLS) * (TILE_W + TILE_GAP);
  const int y = TILE_Y0 + (slot / TILE_COLS) * (TILE_H + TILE_GAP);
  String title, value = "--", unit;
  if (key == "wind")
  {
    tile(slot, TXT_WIND, speedNumStr(c.wind_speed),
         String(speedUnitText()) + " " + getCompassPointNotation(c.wind_deg));
    windArrow(x + TILE_W - 24, y + 26, 28, c.wind_deg, 0);
    return;
  }
  if (key == "moon_phase")
  { // the moon itself, and how much of it is lit
    int illum = 0;
    const int64_t now = static_cast<int64_t>(pageTime());
    calcMoonPhase(now, &illum);
    tile(slot, TXT_MOONPHASE, String(illum) + "%", "");
    photoMoon(x + TILE_W - 32, y + 64, 48, moonPhaseFraction(now), LAT.toFloat() < 0);
    return;
  }
  if (key == "air_quality")
  {
    title = TXT_AIR_QUALITY;
    airQuality(kept.air, value, unit);
  }
  else if (key == "rain_today")
  {
    title = TXT960_RAIN_TODAY;
    if (!std::isnan(kept.pop)) {value = pct(kept.pop * 100);}
    unit = amount(kept.rain);
  }
  else if (key == "sun")
  { // the next of sunrise and sunset
    int64_t when = 0;
    bool isSet = false;
    nextSun(static_cast<int64_t>(pageTime()), when, isSet);
    title = isSet ? TXT_SUNSET : TXT_SUNRISE;
    value = clockTime(when, TIME_FORMAT);
  }
  else if (key == "humidity" || (key == "indoor" && std::isnan(kept.inTemp)))
  { // (no indoor sensor: the humidity outside)
    title = TXT_HUMIDITY;
    value = String(c.humidity) + "%";
  }
  else if (key == "indoor" || key == "intemp")
  {
    title = TXT_INDOOR;
    if (!std::isnan(kept.inTemp)) {value = deg(celsius_to_kelvin(kept.inTemp));}
    if (key == "indoor" && !std::isnan(kept.inHumidity)) {unit = pct(kept.inHumidity);}
  }
  else if (key == "inhumidity")
  {
    title = TXT_INDOOR_HUMIDITY;
    if (!std::isnan(kept.inHumidity)) {value = pct(kept.inHumidity);}
  }
  else if (key == "dewpoint")
  {
    title = TXT_DEWPOINT;
    value = deg(c.dew_point);
  }
  else if (key == "heat_stress")
  {
    title = TXT_HEAT_STRESS;
    float index;
    int level;
    if (c.heat_stress > 0.f && c.heat_stress_level >= 0)
    { // reported by the source (IMS)
      index = c.heat_stress;
      level = std::min(c.heat_stress_level, 5);
    }
    else
    {
      index = heatStressIndex(kelvin_to_celsius(c.temp), c.humidity);
      level = heatStressLevel(index);
    }
    if (level >= 0)
    {
      value = String(static_cast<int>(std::floor(index + 0.4999f)));
      unit = TXT_HEAT_STRESS_LEVEL[level];
    }
  }
  else if (key == "pressure")
  {
    title = TXT_PRESSURE;
    pressure(c.pressure, value, unit);
  }
  else if (key == "uvi")
  {
    title = TXT_UV_INDEX;
    if (!std::isnan(c.uvi))
    {
      const unsigned int uvi = static_cast<unsigned int>(
                               std::max(0.0f, std::round(c.uvi)));
      value = String(uvi);
      unit = getUVIdesc(uvi);
    }
  }
  else if (key == "pollen")
  {
    title = TXT_POLLEN;
    if (kept.pollen.max_upi >= 0) {value = String(kept.pollen.max_upi);}
  }
  else if (key == "visibility")
  {
    title = TXT_VISIBILITY;
    distance(c.visibility, value, unit);
  }
  else
  { // a key this layout does not know
    return;
  }
  tile(slot, title, value, unit);
}

void drawTiles(const owm_current_t &c)
{
  fillRect(TILE_X0 - 4, HERO_Y0, W - TILE_X0 + 4, HERO_Y1 - HERO_Y0, 15);
  for (int i = 0; i < 6; ++i) {drawTileKey(i, PAPER_TILES[i], c);}
}

/* ------------------------------------------------------------- today */

/* The next 24 hours in eight columns of three hours: the hour, the sky,
 * the temperature, the chance of rain when there is one and how much falls
 * in the three hours; nights shaded;
 * under them the temperature as one bold curve. */
const int TD_Y0 = HERO_Y1 + 8, TD_Y1 = SAFE_B;
const int CURVE_Y1 = SAFE_B - 4;

void drawToday(const owm_hourly_t *hourly)
{
  // weather.gov's list can begin with an hour that is over: leave it out
  int held = hoursHeld(hourly, OWM_NUM_HOURLY);
  while (held > 24 && hourly->dt + 3600 <= static_cast<int64_t>(pageTime()))
  {
    ++hourly;
    --held;
  }
  const int n = std::min(24, held);
  if (n < 6) {return;}
  const int cols = n / 3;
  const float cw = static_cast<float>(SAFE_R - SAFE_L) / cols;
  const float hw = cw / 3;   // an hour
  // nights, behind it all, to the page's edges
  for (int i = 0; i < n; ++i)
  {
    const bool day = isDaytimeAt(hourly[i].dt + 1800, hourly[i].weather.icon != "n");
    if (day) {continue;}
    int x0 = static_cast<int>(std::lround(SAFE_L + i * hw));
    int x1 = static_cast<int>(std::lround(SAFE_L + (i + 1) * hw));
    if (i == 0) {x0 = 0;}
    if (i == n - 1) {x1 = W;}
    fillRect(x0, TD_Y0, x1 - x0, H - TD_Y0, 13);
  }
  // the amounts have a line of their own, off the curve's height, when
  // there are any
  String fall[8];
  bool anyFall = false;
  for (int k = 0; k < cols; ++k)
  {
    float mm = NAN;
    for (int j = 0; j < 3; ++j)
    {
      const float p = hourly[k * 3 + j].precip;
      if (!std::isnan(p)) {mm = std::isnan(mm) ? p : mm + p;}
    }
    float pop = 0;
    for (int j = 0; j < 3; ++j) {pop = std::max(pop, hourly[k * 3 + j].pop);}
    if (pop >= 0.1f) {fall[k] = amount(mm);}   // beside its chance, or not at all
    if (!fall[k].isEmpty()) {anyFall = true;}
  }
  const int CURVE_Y0 = anyFall ? 468 : 448;
  for (int k = 0; k < cols; ++k)
  {
    const owm_hourly_t &h = hourly[k * 3];
    const int cx = static_cast<int>(SAFE_L + (k + 0.5f) * cw);
    text(P4_S22, cx, TD_Y0 + 30, hourLabel(h.dt), 3, CENTER_);
    const bool day = isDaytimeAt(h.dt + 1800, h.weather.icon != "n");
    icon960(cx - 32, TD_Y0 + 38, conditionIcon(h.weather.id, day, 64), 64);
    text(P4_S36, cx, TD_Y0 + 142, deg(h.temp), 0, CENTER_);
    // the chance of rain over the three hours, as a drop and a number
    float pop = 0;
    for (int j = 0; j < 3; ++j) {pop = std::max(pop, hourly[k * 3 + j].pop);}
    if (pop >= 0.1f)
    {
      const String p = String(static_cast<int>(std::lround(pop * 100))) + "%";
      const int pw = textWidth(P4_S22, p);
      const int dx = cx - (pw + 18) / 2;
      const int ink = std::min(7, 13 - static_cast<int>(std::lround(pop * 13)));
      circle(dx + 6, TD_Y0 + 167, 6.0f, ink < 5 ? 0 : ink);
      const float xs[3] = {dx + 0.6f, dx + 6.0f, dx + 11.4f};
      const float ys[3] = {TD_Y0 + 165.0f, TD_Y0 + 153.0f, TD_Y0 + 165.0f};
      polyline(xs, ys, 3, 2.6f, ink < 5 ? 0 : ink);
      text(P4_S22, dx + 18, TD_Y0 + 173, p, 0);
    }
    if (!fall[k].isEmpty()) {text(P4_R20, cx, TD_Y0 + 194, fall[k], 3, CENTER_);}
  }
  // the curve: its own scale, the numbers are above it
  float lo = 1e9f, hi = -1e9f, tv[48];
  for (int i = 0; i < n; ++i)
  {
    tv[i] = tempInUnit(hourly[i].temp);
    lo = std::min(lo, tv[i]);
    hi = std::max(hi, tv[i]);
  }
  if (hi - lo < 4) {const float m = (hi + lo) / 2; lo = m - 2; hi = m + 2;}
  float xs[48], ys[48];
  for (int i = 0; i < n; ++i)
  {
    xs[i] = SAFE_L + (i + 0.5f) * hw;
    ys[i] = CURVE_Y1 - 4 - (tv[i] - lo) / (hi - lo) * (CURVE_Y1 - CURVE_Y0 - 8);
  }
  // under it, a fill that darkens with warmth
  for (int x = static_cast<int>(xs[0]); x < static_cast<int>(xs[n - 1]); ++x)
  {
    const float fx = (x + 0.5f - xs[0]) / hw;
    const int i = std::max(0, std::min(n - 2, static_cast<int>(fx)));
    const float yc = ys[i] + (ys[i + 1] - ys[i]) * (fx - i);
    for (int y = static_cast<int>(std::ceil(yc)); y < CURVE_Y1; ++y)
    {
      const float w = (CURVE_Y1 - y) / static_cast<float>(CURVE_Y1 - CURVE_Y0);
      mulPx(x, y, 0.92f - 0.40f * w);
    }
  }
  polyline(xs, ys, n, 4.0f, 0);
  // a dot where each column's number is
  for (int k = 0; k < cols; ++k) {circle(xs[k * 3], ys[k * 3], 5.5f, 0);}
}

/* ---------------------------------------------- the week, on G4 */

void drawWeekPage(const owm_daily_t *daily)
{
  int nd = 0;
  while (nd < OWM_NUM_DAILY && daily[nd].dt > 0) {++nd;}
  if (nd == 0) {return;}
  const float cw = static_cast<float>(SAFE_R - SAFE_L) / nd;
  for (int k = 0; k < nd; ++k)
  {
    const owm_daily_t &d = daily[k];
    const int x0 = static_cast<int>(SAFE_L + k * cw);
    const int x1 = static_cast<int>(SAFE_L + (k + 1) * cw);
    const int cx = (x0 + x1) / 2;
    if (k % 2 == 1)
    {
      fillRect(x0, HEADER_H, x1 - x0, H - HEADER_H, 14);
    }
    const String name = k == 0 ? String(TXT960_TODAY) : clockTime(d.dt, "%a");
    text(P4_S30, cx, HEADER_H + 46, name, 0, CENTER_);
    icon960(cx - 32, HEADER_H + 64, conditionIcon(d.weather.id, true, 64), 64);
    text(P4_S44, cx, HEADER_H + 196, deg(d.temp.max), 0, CENTER_);
    text(P4_S30, cx, HEADER_H + 244, deg(d.temp.min), 6, CENTER_);
    const int pop = static_cast<int>(std::lround(d.pop * 100));
    if (pop >= 10)
    {
      const String p = String(pop) + "%";
      const int pw = textWidth(P4_S26, p);
      const int dx = cx - (pw + 20) / 2, y = HEADER_H + 310;
      const int ink = std::min(7, 13 - static_cast<int>(std::lround(d.pop * 13)));
      circle(dx + 7, y - 8, 7.0f, ink < 5 ? 0 : ink);
      const float xs[3] = {dx + 0.7f, dx + 7.0f, dx + 13.3f};
      const float ys[3] = {y - 10.0f, y - 24.0f, y - 10.0f};
      polyline(xs, ys, 3, 3.0f, ink < 5 ? 0 : ink);
      text(P4_S26, dx + 20, y, p, 0);
    }
    const String fall = amount(d.rain + d.snow);
    if (pop >= 10 && !fall.isEmpty()) {text(P4_R20, cx, HEADER_H + 336, fall, 3, CENTER_);}
    windArrow(cx, HEADER_H + 362, 34, d.wind_deg, 3);
    text(P4_S26, cx, HEADER_H + 420, speedNumStr(d.wind_speed), 0, CENTER_);
    text(P4_R20, cx, HEADER_H + 446, speedUnitText(), 6, CENTER_);
  }
}

/* ------------------------------------------------------- showing it */

void show(bool clean)
{
#if defined(PAPER_HW)
  paperPanelShow(F, W, H, clean);
#else
  (void)clean;
#endif
}

void showArea(int x, int y, int w, int h)
{
#if defined(PAPER_HW)
  paperPanelShowArea(F, W, H, x, y, w, h);
#else
  (void)x; (void)y; (void)w; (void)h;
#endif
}

} // namespace

/* ======================================================== the interface */

bool PAPER_LIVE = false;
Display426 display;
int PALETTE_426 = 0;
int HOURS_LAYOUT_426 = 0;
int INDOOR_TREND_426 = TREND_UNKNOWN;
bool ALERT_426 = false;

const uint8_t *paper960Frame() { return F; }

bool Display426::nextPage()
{
  show(s_clean);
  return false;
}

void setGreyMode426(bool grey)
{
  // every page is in greys here; a page turned to by hand skips the flash
  s_clean = grey;
}

uint16_t getStringWidth(const String &t) { return textWidth(P4_R20, t); }
uint16_t getStringHeight(const String &) { return P4_R20.ascent + P4_R20.descent; }

void drawString(int16_t x, int16_t y, const String &t, alignment_t a, uint16_t)
{
  text(P4_R20, x, y, t, 0, a == CENTER ? CENTER_ : a == RIGHT ? RIGHT_ : LEFT_);
}

void drawMultiLnString(int16_t x, int16_t y, const String &t, alignment_t a,
                       uint16_t maxW, uint16_t maxLines, int16_t lh, uint16_t)
{
  wrapped(P4_R20, x, y, t, 0, maxW, maxLines, lh,
          a == CENTER ? CENTER_ : a == RIGHT ? RIGHT_ : LEFT_);
}

void fillDisplayBackground() { fillRect(0, 0, W, H, 15); }

void initDisplay()
{
  prepare();
#if defined(PAPER_HW)
  // Turned around, the edge with the wider lip is at the top: the page moves
  // down enough to clear it, and no more, as the lip at the bottom hides the
  // last few rows (measured on a photo: about 12 rows and 6).
  paperPanelBegin(PAPER_FLIPPED, PAPER_FLIPPED ? 0 : 12);
#endif
  fillRect(0, 0, W, H, 15);
  s_page = 0;
}

void powerOffDisplay()
{
#if defined(PAPER_HW)
  if (!PAPER_LIVE) {paperPanelPowerOff();}
#endif
}

void drawCurrentConditions(const owm_current_t &current, const owm_daily_t &today,
                           const owm_resp_air_pollution_t &air,
                           const pollen_info_t &pollen, float inTemp,
                           float inHumidity)
{
  kept.air = air;
  kept.pollen = pollen;
  kept.inTemp = inTemp;
  kept.inHumidity = inHumidity;
  kept.current = current;
  kept.hi = today.temp.max;
  kept.lo = today.temp.min;
  kept.pop = today.pop;
  kept.rain = today.rain + today.snow;
  kept.valid = true;
  drawHero(current);
  drawTiles(current);
}

void drawOutlookGraph(const owm_hourly_t *hourly, const owm_daily_t *daily, tm)
{
  (void)daily;
  drawToday(hourly);
}

void drawForecast(const owm_daily_t *, tm) {}

/* 3: a warning, 2: a watch, 1: an advisory or anything else */
static int alertLevel(const owm_alerts_t &alert)
{
  const int colour = alertColorSeverity(alert);
  if (colour > 0) {return colour;}
  String e = alert.event;
  e.toLowerCase();
  if (e.indexOf("warning") >= 0 || e.indexOf("emergency") >= 0
      || e.indexOf("evacuation") >= 0)
  {
    return 3;
  }
  return e.indexOf("watch") >= 0 ? 2 : 1;
}

void drawAlerts(std::vector<owm_alerts_t> &alerts, const String &, const String &)
{
  kept.alerts.clear();
  int ignored[OWM_NUM_ALERTS] = {};
  filterAlerts(alerts, ignored, OWM_NUM_ALERTS);   // each kind once
  const int64_t now = static_cast<int64_t>(pageTime());
  for (int level = 3; level >= 1; --level)
  {
    for (size_t i = 0; i < alerts.size() && i < OWM_NUM_ALERTS; ++i)
    {
      const owm_alerts_t &a = alerts[i];
      if (ignored[i] || (a.end > 0 && a.end <= now) || alertLevel(a) != level)
      {
        continue;
      }
      AlertLine line;
      line.name = a.event;
      toTitleCase(line.name);
      if (a.end > 0)
      {
        String at = clockTime(a.end, TIME_FORMAT);
        if (at.endsWith("m")) {at.replace(":00", "");}   // 6pm
        const bool today = clockTime(a.end, "%F") == clockTime(now, "%F");
        line.until = String(" until ")
                   + (today ? String() : clockTime(a.end, "%a") + " ") + at;
      }
      kept.alerts.push_back(line);
    }
  }
}

void drawLocationDate(const String &city, const String &date)
{
  kept.city = city;
  kept.date = date;
}

void drawStatusBar(const String &statusStr, const String &refreshTimeStr,
                   int rssi, uint32_t batVoltage, int, bool stale)
{
  kept.status = statusStr;
  kept.refreshTime = refreshTimeStr;
  (void)rssi;
  kept.batVoltage = batVoltage;
  kept.stale = stale;
  // the header last: the alert, the status and the date are all known now
  const time_t t = time(nullptr);
  tm now = {};
  localtime_r(&t, &now);
  drawHeader(kept.city, kept.date, &now);
}

void drawPage426(int page, const owm_current_t &current, const owm_hourly_t *hourly,
                 const owm_daily_t *daily, const owm_resp_air_pollution_t &air,
                 const pollen_info_t &pollen, float, float, const String &city,
                 const String &date, const String &refreshTime, uint32_t batVoltage,
                 bool stale, const String &status)
{
  (void)air;
  (void)pollen;
  (void)current;
  s_page = page;
  kept.refreshTime = refreshTime;
  kept.batVoltage = batVoltage;
  kept.stale = stale;
  kept.status = status;
  const time_t t = time(nullptr);
  tm now = {};
  localtime_r(&t, &now);
  drawHeader(city, date, &now);
  (void)hourly;
  drawWeekPage(daily);
}

void paperRedrawClock(const tm &now)
{
  if (!F) {return;}
  drawClockBox(&now);
  showArea(clockX(), 0, W - clockX(), HEADER_H);
}

void paperRedrawNow(const owm_current_t &current, const tm &now)
{
  if (!F || !kept.valid || s_page != 0) {return;}
  kept.current = current;
  drawHero(current);
  drawTiles(current);
  showArea(0, HERO_Y0, W, HERO_Y1 - HERO_Y0);
  paperRedrawClock(now);
}

void drawConfigPortalScreen(const String &line1, const String &line2,
                            const String &line3)
{
  bitmap1((W - 196) / 2, 30, wifi_196x196, 196, 196, 0);
  text(P4_S36, W / 2, 290, TXT_SETUP_MODE, 0, CENTER_);
  const String lines[3] = {line1, line2, line3};
  int y = 340;
  for (const String &l : lines)
  {
    if (l.isEmpty()) {continue;}
    text(fitFace({&P4_R26, &P4_R22, &P4_R18}, l, W - 20), W / 2, y, l, 0, CENTER_);
    y += 44;
  }
}

void drawError(const uint8_t *bitmap_196x196, const String &l1, const String &l2,
               bool)
{
  bitmap1(W / 2 - 98, 50, bitmap_196x196, 196, 196, 0);
  if (!l2.isEmpty())
  {
    text(P4_S30, W / 2, 310, l1, 0, CENTER_);
    text(P4_R26, W / 2, 356, l2, 0, CENTER_);
  }
  else
  {
    wrapped(P4_S30, W / 2, 310, l1, 0, W - 160, 2, 46, CENTER_);
  }
}

/* The greys card (env m5_paperdiy_card960), to photograph or scan and
 * match the simulator's VIS table to the panel: the 16 levels; the dithered
 * tones the layout uses between them; and the layout's own parts (icons on
 * white and on night shading, the tile grey, rain drops), all inside the
 * case's lip. */
void drawTestCard426()
{
  fillRect(0, 0, W, H, 15);
  const int X0 = 32, PW = 56;   // 16 patches across 896 dots
  text(P4_S20, X0, 18, "Levels 0..15", 0);
  for (int l = 0; l < 16; ++l)
  {
    fillRect(X0 + l * PW, 26, PW, 96, l);
    text(P4_S20, X0 + l * PW + PW / 2, 146, String(l), 0, CENTER_);
  }
  text(P4_S20, X0, 176, "Dithered, % of white", 0);
  for (int k = 0; k < 16; ++k)
  {
    const float v = k / 15.0f;
    for (int y = 184; y < 280; ++y)
    {
      for (int x = X0 + k * PW; x < X0 + (k + 1) * PW; ++x) {toneVis(x, y, v);}
    }
    text(P4_S20, X0 + k * PW + PW / 2, 304,
         String(static_cast<int>(std::lround(v * 100))), 0, CENTER_);
  }
  // the icons: clear, partly cloudy night, cloudy, rain, showers night,
  // thunder, snow, fog -- on white, then on the night shading
  static const int IDS[8] = {800, 802, 804, 500, 521, 211, 601, 741};
  static const bool DAY[8] = {true, false, true, true, false, true, true, true};
  fillRect(X0 + 4 * 72 + 8, 316, 4 * 72 + 8, 160, 13);
  text(P4_R16, X0 + 4 * 72 + 16, 470, "night (13)", 3);
  for (int k = 0; k < 8; ++k)
  { // four on white, four on night, then all eight again the other way
    const int x = X0 + 8 + (k % 4) * 72 + (k >= 4 ? 4 * 72 + 8 : 0);
    icon960(x, 320, conditionIcon(IDS[k], DAY[k], 64), 64);
    icon960(x, 392, conditionIcon(IDS[(k + 4) % 8], DAY[(k + 4) % 8], 64), 64);
  }
  // the tile grey with text, and the rain drops by chance
  roundRect(640, 316, 288, 96, 12, 14);
  text(P4_R20, 654, 344, "Tile (14)", 6);
  text(P4_S44, 654, 396, "72%", 0);
  text(P4_R22, 760, 396, "unit (5)", 5);
  const float pops[3] = {0.14f, 0.48f, 0.81f};
  for (int k = 0; k < 3; ++k)
  {
    const int dx = 650 + k * 96, y = 466;
    const int ink = std::min(7, 13 - static_cast<int>(std::lround(pops[k] * 13)));
    circle(dx + 6, y - 6, 6.0f, ink < 5 ? 0 : ink);
    const float xs[3] = {dx + 0.6f, dx + 6.0f, dx + 11.4f};
    const float ys[3] = {y - 8.0f, y - 20.0f, y - 8.0f};
    polyline(xs, ys, 3, 2.6f, ink < 5 ? 0 : ink);
    text(P4_S22, dx + 18, y, String(static_cast<int>(pops[k] * 100)) + "%", 0);
  }
  text(P4_R16, X0, 512, "PaperDIY greys card -- scan flat, with even light", 6);
}

#endif // PAPER_960
