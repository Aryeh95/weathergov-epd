#include <cassert>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <vector>
#include "epd426_frame.h"
#include "epd426_waves.h"

// Frames towards black (VSH1) less frames towards white (VSL) that a LUT row
// gives a pixel.
static int push(const uint8_t *lut, int row)
{
  int sum = 0;
  for (int group = 0; group < 10; ++group)
  {
    const uint8_t *t = lut + 50 + group * 5;
    for (int phase = 0; phase < 4; ++phase)
    {
      const int level = (lut[row * 10 + group] >> (6 - 2 * phase)) & 3;
      assert(level != 3);
      sum += (level == 1 ? 1 : level == 2 ? -1 : 0) * t[phase] * (t[4] + 1);
    }
  }
  return sum;
}

static int change(int from, int to, uint8_t mark = 0)
{
  using namespace Epd426Waves;
  return push(kLutNudge, nudgeRow(from, to, mark))
       + push(kLutPartialBW, passOneRow(from, to, mark))
       + push(kLutGrayscale, passTwoRow(from, to, mark));
}

static void testBalance()
{
  static const char *const NAME[4] = {"K", "DG", "LG", "W"};
  for (int a = 0; a < 4; ++a)
  {
    assert(change(a, a) == 0);
    for (int b = a + 1; b < 4; ++b)
    {
      const int left = change(a, b) + change(b, a);
      printf("%s <-> %s: %+d and %+d, left over %+d\n", NAME[a], NAME[b],
             change(a, b), change(b, a), left);
      assert(left >= -8 && left <= 8);
    }
  }
  assert(change(3, 0) + change(0, 3) == 0);
  // the marked pixels
  const uint8_t rim = Epd426Waves::MARK_RIM, full = Epd426Waves::MARK_FULL;
  printf("marked: W stays %+d and %+d, K stays %+d, LG stays %+d, W to LG and back %+d\n",
         change(3, 3, rim), change(3, 3, full), change(0, 0, rim), change(2, 2, full),
         change(3, 2, full) + change(2, 3));
  assert(change(3, 3, rim) >= -8 && change(3, 3, full) >= -8);
  assert(change(0, 0, rim) <= 8 && abs(change(2, 2, full)) <= 8);
  assert(abs(change(3, 2, full) + change(2, 3)) <= 8);
  // light grey gets the same last two pushes wherever it comes from
  for (int from : {0, 1, 2, 3})
  {
    assert(Epd426Waves::passOneRow(from, 2, full) == 1);
    assert(Epd426Waves::passTwoRow(from, 2, full) == 1);
  }
}

int main()
{
  testBalance();

  using namespace Epd426Frame;
  std::vector<uint8_t> src(PIXELS, 3);
  std::vector<uint8_t> dst(PIXELS, 0);
  std::vector<uint8_t> enc;
  uint8_t fc = 0;

  // 1. All-white screen: compresses dramatically
  encode(src.data(), 2, 0, enc);
  assert(enc.size() < 2000);
  assert(decode(enc.data(), enc.size(), 2, dst.data(), fc));
  assert(fc == 0);
  assert(memcmp(src.data(), dst.data(), PIXELS) == 0);

  // 2. Typical weather-like frame: black header, LG+W tiles, K+LG rain bars, text noise
  for (size_t y = 0; y < HEIGHT; ++y)
  {
    for (size_t x = 0; x < WIDTH; ++x)
    {
      uint8_t v = 3;
      if (y < 54) v = 0;
      else if (y >= 80 && y < 210 && x >= 20 && x < 780) v = ((x + y) & 1) ? 2 : 3;
      else if (y >= 260 && y < 380 && (x % 32) < 12) v = ((x + y) & 1) ? 0 : 2;
      else if ((x * 31 + y * 17) % 97 == 0) v = 1;
      src[y * WIDTH + x] = v;
    }
  }
  encode(src.data(), 2, 13, enc);
  const size_t weatherBytes = enc.size();
  assert(weatherBytes < 25000);
  assert(decode(enc.data(), enc.size(), 2, dst.data(), fc));
  assert(fc == 13);
  assert(memcmp(src.data(), dst.data(), PIXELS) == 0);

  // 3. Pseudorandom incompressible frame (worst-case literal overhead)
  uint32_t rng = 0x12345678u;
  for (size_t i = 0; i < PIXELS; ++i)
  {
    rng = rng * 1664525u + 1013904223u;
    src[i] = static_cast<uint8_t>((rng >> 24) & 3u);
  }
  encode(src.data(), 0, 24, enc);
  assert(enc.size() <= sizeof(Header) + PACKED_BYTES + (PACKED_BYTES / 128) + 2);
  assert(decode(enc.data(), enc.size(), 0, dst.data(), fc));
  assert(fc == 24);
  assert(memcmp(src.data(), dst.data(), PIXELS) == 0);

  // 4. Rotation mismatch rejected
  assert(!decode(enc.data(), enc.size(), 2, dst.data(), fc));

  // 5. Bit flip in payload rejected by CRC-32
  std::vector<uint8_t> corrupt = enc;
  corrupt[sizeof(Header) + 42] ^= 0x01;
  assert(!decode(corrupt.data(), corrupt.size(), 0, dst.data(), fc));

  // 6. Truncated payload rejected
  assert(!decode(enc.data(), enc.size() - 1, 0, dst.data(), fc));
  assert(!decode(enc.data(), sizeof(Header) - 1, 0, dst.data(), fc));

  printf("epd426_frame_test: all checks passed (weather-like=%zu B, worst=%zu B)\n",
         weatherBytes, enc.size());
  return 0;
}
