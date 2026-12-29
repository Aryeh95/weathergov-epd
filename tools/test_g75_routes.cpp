#include "../platformio/include/epd75_routes.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

using namespace g75r;
static uint8_t a[96000], b[96000], r[W * H], want[W * H];

static void put(uint8_t *f, int x, int y, uint8_t v)
{
  const int s = 6 - 2 * (x & 3);
  uint8_t &c = f[y * (W / 4) + x / 4];
  c = static_cast<uint8_t>((c & ~(3 << s)) | (v << s));
}

static int push(uint8_t from, uint8_t to)
{
  const uint8_t route = routeOf(from);
  int sum = 0;
  for (int p = 0; p < PASSES; ++p) sum += net(p, slot(p, route, to));
  return sum;
}

// plan() as its comments say it, pixel by pixel
static size_t slowPlan()
{
  size_t moved = 0, driven = 0;
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x)
      if (level(a, x, y) != level(b, x, y))
        moved += x >= GX0 - GX0 % 4 && y >= GY0 && y < GY1;
  const bool graph = moved >= GRAPH_MOVED;
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x)
    {
      const uint8_t from = level(a, x, y), to = level(b, x, y);
      bool take = from != to || (graph && x >= GX0 && y >= GY0 && y < GY1);
      for (int ny = y - 1; ny <= y + 1; ++ny)
        for (int nx = x - 1; nx <= x + 1; ++nx)
          if (!take && nx >= 0 && ny >= 0 && nx < W && ny < H)
            take = level(a, nx, ny) != level(b, nx, ny)
                && (to == 1 || to == 2 || level(b, nx, ny) == 3);
      want[y * W + x] = take ? routeOf(from) : static_cast<uint8_t>(STAY);
    }
  auto g = [](int x, int y)
  {
    if (x < 0 || y < 0 || x >= W || y >= H) return 0;
    const uint8_t to = level(b, x, y);
    return (to == 1 || to == 2) && want[y * W + x] != STAY ? 1 : 0;
  };
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x)
    {
      const uint8_t to = level(b, x, y);
      if (want[y * W + x] == STAY && (to == 0 || to == 3)
          && g(x - 1, y) + g(x + 1, y) + g(x, y - 1) + g(x, y + 1) >= 2)
        want[y * W + x] = routeOf(to);
      driven += want[y * W + x] != STAY;
    }
  return driven;
}

static void check()
{
  const size_t n = slowPlan();
  assert(plan(a, b, r) == n && memcmp(r, want, sizeof r) == 0);
}

int main()
{
  setvbuf(stdout, nullptr, _IONBF, 0);
  static const char *const N[] = {"K", "DG", "LG", "W"};
  for (int i = 0; i < 4; ++i)
  {
    printf("%s again %+d\n", N[i], push(i, i));
    assert(abs(push(i, i)) <= 8);
    for (int j = i + 1; j < 4; ++j)
    {
      const int there = push(i, j), back = push(j, i);
      printf("%s <-> %s: %+d and %+d, left over %+d\n", N[i], N[j], there, back, there + back);
      assert(abs(there + back) <= 10);
    }
  }
  // every pass: rows as long as each other, pushes ending with the pass
  for (const auto &pass : LUTS)
    for (const auto &row : pass)
    {
      int sum = 0, last = 0;
      for (int k = 0; k < 4; ++k)
      {
        sum += row[1 + k];
        if (row[1 + k]) last = (row[0] >> (6 - 2 * k)) & 3;
      }
      assert(sum == pass[0][1] && (row[0] == 0 || last != 0));
    }
  // white and the greys end alike wherever they come from
  for (uint8_t from = 0; from < 4; ++from)
  {
    const uint8_t route = routeOf(from);
    assert(slot(1, route, 0) == WK);
    for (uint8_t to = 1; to < 4; ++to) assert(slot(1, route, to) == KK);
    assert(slot(2, route, 1) == KK && slot(2, route, 2) == KW && slot(2, route, 3) == NONE);
  }
  for (int pass = 0; pass < PASSES; ++pass) assert(slot(pass, STAY, 1) == NONE);
  // nothing changes, nothing is driven
  memset(a, 0xff, sizeof a);
  for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) if ((x + y) % 2) put(a, x, y, 2);
  memcpy(b, a, sizeof b);
  check();
  assert(plan(a, b, r) == 0);
  // a letter erased from the dots: the dots beside it are redone, not the rest
  put(a, 100, 100, 0);
  check();
  assert(r[100 * W + 100] == WAS_BLACK && r[100 * W + 101] == WAS_GREY);
  assert(r[101 * W + 101] == WAS_WHITE && r[100 * W + 110] == STAY);
  // a scrolled graph: all of it
  for (int y = 300; y < 340; ++y) for (int x = 400; x < 500; ++x) put(a, x, y, 0);
  check();
  assert(r[400 * W + 701] == WAS_GREY && r[400 * W + 700] == WAS_WHITE);
  assert(r[50 * W + 701] == STAY);
  // another icon is noticed; the ribbon, the temperature and the graph are not one
  memcpy(b, a, sizeof b);
  assert(!iconChanged(a, b));
  put(b, 97, 60, 0); put(b, 200, 100, 0); put(b, 97, 180, 0); put(b, 500, 300, 2);
  assert(!iconChanged(a, b));
  put(b, 97, 100, 0);
  assert(iconChanged(a, b));
  // black that stays beside something erased
  memset(a, 0xff, sizeof a); memset(b, 0xff, sizeof b);
  put(a, 10, 10, 0); put(a, 11, 10, 0); put(b, 10, 10, 0);
  check();
  assert(r[10 * W + 10] == WAS_BLACK && r[10 * W + 11] == WAS_BLACK && r[10 * W + 13] == STAY);
  // anything: few changes, a moved graph, another page; the corners too
  srand(7);
  for (int count : {1, 40, 900, 20000, 90000})
    for (int round = 0; round < 4; ++round)
    {
      for (size_t i = 0; i < sizeof a; ++i) a[i] = static_cast<uint8_t>(rand() & 1 ? 0xff : rand());
      memcpy(b, a, sizeof b);
      for (int i = 0; i < count; ++i) put(b, rand() % W, rand() % H, rand() & 3);
      put(b, 0, 0, round); put(b, W - 1, H - 1, round); put(b, W - 1, 0, round); put(b, 0, H - 1, round);
      check();
    }
  puts("test_g75_routes: all checks passed");
}
