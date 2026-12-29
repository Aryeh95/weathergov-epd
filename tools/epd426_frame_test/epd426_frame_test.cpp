#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
#include "epd426_frame.h"

int main()
{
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
