#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Which push each pixel of the 7.5in four-grey panel gets in an update without
 * flashing (epd75_fast.cpp), so that nothing of the last page is left. No
 * Arduino in here: tools/test_g75_routes.cpp runs it on a PC.
 *
 * Levels: 0 black, 1 dark grey, 2 light grey, 3 white. Three passes:
 *   0  what is ink now goes to white
 *   1  black goes to black; white and the greys dip briefly towards black and
 *      back, so that they all end with the same push
 *   2  the greys are darkened from that white, as the clean refresh does it
 * Pixels that end with pushes of different lengths show the old picture as a
 * lighter ghost, however long the pushes are. Greys lightened from black make
 * the edges of smooth letters too heavy. The dip is two frames: the area hardly
 * blinks, five are seen as a flash.
 */
namespace g75r
{
constexpr int W = 800, H = 480;
// the hourly graph with its axes
constexpr int GX0 = 350, GY0 = 216, GY1 = 434;
constexpr size_t GRAPH_MOVED = 3000; // changed pixels in it: it has scrolled
// inside the big weather icon, clear of the alert ribbon and the temperature
constexpr int IX0 = 15, IX1 = 165, IY0 = 66, IY1 = 164;

enum Route : uint8_t
{
  STAY = 0, // 0 V throughout
  WAS_BLACK,
  WAS_GREY,
  WAS_WHITE,
  ROUTES
};

inline uint8_t level(const uint8_t *f, int x, int y)
{
  return (f[y * (W / 4) + x / 4] >> (6 - 2 * (x & 3))) & 3;
}

inline uint8_t routeOf(uint8_t from)
{
  return from == 0 ? WAS_BLACK : from == 3 ? WAS_WHITE : WAS_GREY;
}

// Another icon: the outline of the old one stays visible after an update without
// flashing, however strong the push, so this one needs the clean refresh.
inline bool iconChanged(const uint8_t *prev, const uint8_t *curr)
{
  for (int y = IY0; y < IY1; ++y)
    for (int x = IX0; x < IX1; ++x)
      if (level(prev, x, y) != level(curr, x, y)) return true;
  return false;
}

// Fills routes (W x H bytes). Returns how many pixels are driven. Row buffers:
// the frames are in slow memory. Not reentrant.
inline size_t plan(const uint8_t *prev, const uint8_t *curr, uint8_t *routes)
{
  size_t all = 0, inGraph = 0;
  for (int y = 0; y < H; ++y)
  {
    for (int i = 0; i < W / 4; ++i)
    {
      const uint8_t d = prev[y * (W / 4) + i] ^ curr[y * (W / 4) + i];
      if (d)
      {
        const int n = !!(d & 0xc0) + !!(d & 0x30) + !!(d & 0x0c) + !!(d & 0x03);
        all += n;
        inGraph += i * 4 + 3 >= GX0 && y >= GY0 && y < GY1 ? n : 0;
      }
    }
  }
  if (all == 0)
  {
    memset(routes, STAY, static_cast<size_t>(W) * H);
    return 0;
  }
  // the graph takes part as a whole when it has scrolled
  const int ax = inGraph >= GRAPH_MOVED ? GX0 : W;

  // Beside a change (1) or beside something erased (2), one pixel of margin
  static uint8_t near3[3][W + 2], to3[3][W], route3[3][W];
  memset(near3, 0, sizeof near3);
  auto load = [&](int y)
  {
    uint8_t *n = near3[y % 3], *t = to3[y % 3], *r = route3[y % 3];
    if (y >= H)
    {
      memset(n, 0, W + 2);
      return;
    }
    for (int x = 0; x < W; ++x)
    {
      const uint8_t from = level(prev, x, y), to = level(curr, x, y);
      t[x] = to;
      r[x] = from == to ? static_cast<uint8_t>(STAY) : routeOf(from);
      n[x + 1] = from == to ? 0 : to == 3 ? 3 : 1;
    }
  };
  load(0);
  for (int y = 0; y < H; ++y)
  {
    load(y + 1);
    const uint8_t *t = to3[y % 3], *r = route3[y % 3];
    uint8_t *out = routes + static_cast<size_t>(y) * W;
    const int from = y >= GY0 && y < GY1 ? ax : W;
    for (int x = 0; x < W; ++x)
    {
      uint8_t v = r[x];
      if (v == STAY)
      {
        const uint8_t beside = near3[0][x] | near3[0][x + 1] | near3[0][x + 2]
                             | near3[1][x] | near3[1][x + 1] | near3[1][x + 2]
                             | near3[2][x] | near3[2][x + 1] | near3[2][x + 2];
        if (x >= from || (beside & (t[x] == 1 || t[x] == 2 ? 1 : 2)))
        {
          v = routeOf(t[x]);
        }
      }
      out[x] = v;
    }
  }

  // black and white among greys that are driven (a dotted area, text on grey)
  static uint8_t grey3[3][W + 2];
  memset(grey3, 0, sizeof grey3);
  auto greys = [&](int y)
  {
    uint8_t *g = grey3[y % 3];
    if (y >= H)
    {
      memset(g, 0, W + 2);
      return;
    }
    const uint8_t *r = routes + static_cast<size_t>(y) * W;
    for (int x = 0; x < W; ++x)
    {
      const uint8_t to = level(curr, x, y);
      to3[y % 3][x] = to;
      g[x + 1] = (to == 1 || to == 2) && r[x] != STAY;
    }
  };
  size_t driven = 0;
  greys(0);
  for (int y = 0; y < H; ++y)
  {
    greys(y + 1);
    const uint8_t *g = grey3[y % 3], *above = grey3[(y + 2) % 3], *below = grey3[(y + 1) % 3];
    const uint8_t *t = to3[y % 3];
    uint8_t *r = routes + static_cast<size_t>(y) * W;
    for (int x = 0; x < W; ++x)
    {
      if (r[x] == STAY && (t[x] == 0 || t[x] == 3)
          && g[x] + g[x + 2] + above[x + 1] + below[x + 1] >= 2)
      {
        r[x] = routeOf(t[x]);
      }
      driven += r[x] != STAY;
    }
  }
  return driven;
}

// The controller picks a pixel's waveform by two bits, (old << 1) | new:
// 3 nothing, 1 KW, 2 WK, 0 KK.
constexpr uint8_t NONE = 3, KW = 1, WK = 2, KK = 0;

inline uint8_t slot(int pass, uint8_t route, uint8_t to)
{
  if (route == STAY)
  {
    return NONE;
  }
  switch (pass)
  {
  case 0:
    return route == WAS_BLACK ? KW : route == WAS_GREY ? KK : NONE;
  case 1:
    return to == 0 ? WK : KK;
  default:
    return to == 2 ? KW : to == 1 ? KK : NONE;
  }
}

// One row per register 0x20..0x25: VCOM, WW, KW, WK, KK, border. A row: two
// bits per phase (1 VDH to black, 2 VDL to white), four lengths in frames, 1.
// All pushes of a pass end together.
constexpr int PASSES = 3;
constexpr uint8_t LUTS[PASSES][6][6] = {
  {{0x00, 34, 0, 0, 0, 1},
   {0x00, 34, 0, 0, 0, 1},
   {0x20, 1, 33, 0, 0, 1},   // KW black to white
   {0x00, 34, 0, 0, 0, 1},
   {0x20, 30, 4, 0, 0, 1},   // KK grey to white
   {0x00, 34, 0, 0, 0, 1}},
  {{0x00, 34, 0, 0, 0, 1},
   {0x00, 34, 0, 0, 0, 1},
   {0x00, 34, 0, 0, 0, 1},
   {0x10, 3, 31, 0, 0, 1},   // WK to black
   {0x18, 27, 2, 5, 0, 1},   // KK the dip
   {0x00, 34, 0, 0, 0, 1}},
  {{0x00, 5, 0, 0, 0, 1},
   {0x00, 5, 0, 0, 0, 1},
   {0x10, 3, 2, 0, 0, 1},    // KW white to light grey
   {0x00, 5, 0, 0, 0, 1},
   {0x40, 5, 0, 0, 0, 1},    // KK white to dark grey
   {0x00, 5, 0, 0, 0, 1}}};

// Frames towards black less those towards white.
inline int net(int pass, uint8_t s)
{
  const uint8_t *row = LUTS[pass][s == NONE ? 1 : s == KW ? 2 : s == WK ? 3 : 4];
  int sum = 0;
  for (int k = 0; k < 4; ++k)
  {
    const int v = (row[0] >> (6 - 2 * k)) & 3;
    sum += v == 1 ? row[1 + k] : v == 2 ? -row[1 + k] : 0;
  }
  return sum;
}
} // namespace g75r
