/* 2-bit packed PackBits RLE codec for persisting the EE05 4.26in panel's
 * 4-level framebuffer across ESP32 deep sleep.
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

#ifndef __EPD426_FRAME_H__
#define __EPD426_FRAME_H__

#include <stddef.h>
#include <stdint.h>
#include <vector>

namespace Epd426Frame
{

static const uint32_t MAGIC = 0x36323445u; // "E426"
static const uint16_t VERSION = 1;
static const size_t WIDTH = 800;
static const size_t HEIGHT = 480;
static const size_t PIXELS = WIDTH * HEIGHT;       // 384,000
static const size_t PACKED_BYTES = PIXELS / 4;     // 96,000 (4 pixels/byte, 2 bits/px)

struct Header
{
  uint32_t magic;
  uint16_t version;
  uint8_t  rotation;
  uint8_t  fastCount; // fast updates completed since the last clean scrub
  uint32_t rleSize;   // bytes following this header
  uint32_t crc;       // CRC-32 of the RLE payload
};

inline uint32_t crc32(const uint8_t *p, size_t n)
{
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; ++i)
  {
    c ^= p[i];
    for (int k = 0; k < 8; ++k)
    {
      c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
  }
  return ~c;
}

/* Packs 4 pixels (each 0..3) into one byte, then applies PackBits RLE:
 *   control 0x00..0x7F : copy (control + 1) literal bytes
 *   control 0x80..0xFF : repeat the next byte (control - 126) times (2..129)
 */
inline void encode(const uint8_t *levels, uint8_t rotation, uint8_t fastCount,
                   std::vector<uint8_t> &out)
{
  out.clear();
  out.reserve(sizeof(Header) + 24576);
  Header hdr{};
  out.resize(sizeof(Header));

  auto packedAt = [levels](size_t byteIdx) -> uint8_t {
    const size_t p = byteIdx * 4;
    return static_cast<uint8_t>(
        ((levels[p]     & 3u) << 6)
      | ((levels[p + 1] & 3u) << 4)
      | ((levels[p + 2] & 3u) << 2)
      |  (levels[p + 3] & 3u));
  };

  size_t i = 0;
  while (i < PACKED_BYTES)
  {
    const uint8_t v = packedAt(i);
    size_t run = 1;
    while (i + run < PACKED_BYTES && run < 129 && packedAt(i + run) == v)
    {
      ++run;
    }
    if (run >= 3)
    {
      out.push_back(static_cast<uint8_t>(126 + run)); // 129..255 => 3..129
      out.push_back(v);
      i += run;
      continue;
    }
    const size_t litStart = i;
    size_t litLen = 0;
    while (i < PACKED_BYTES && litLen < 128)
    {
      const uint8_t cur = packedAt(i);
      if (i + 2 < PACKED_BYTES && packedAt(i + 1) == cur && packedAt(i + 2) == cur)
      {
        break;
      }
      ++i;
      ++litLen;
    }
    out.push_back(static_cast<uint8_t>(litLen - 1));
    for (size_t k = 0; k < litLen; ++k)
    {
      out.push_back(packedAt(litStart + k));
    }
  }

  const size_t rleSize = out.size() - sizeof(Header);
  hdr.magic = MAGIC;
  hdr.version = VERSION;
  hdr.rotation = rotation;
  hdr.fastCount = fastCount;
  hdr.rleSize = static_cast<uint32_t>(rleSize);
  hdr.crc = crc32(out.data() + sizeof(Header), rleSize);
  const uint8_t *hp = reinterpret_cast<const uint8_t *>(&hdr);
  for (size_t k = 0; k < sizeof(Header); ++k)
  {
    out[k] = hp[k];
  }
}

/* Decodes a persisted frame into `levels` (must hold PIXELS bytes).
 * Returns false on any header, rotation, length, or CRC mismatch.
 */
inline bool decode(const uint8_t *data, size_t len, uint8_t expectedRotation,
                   uint8_t *levels, uint8_t &outFastCount)
{
  if (!data || !levels || len < sizeof(Header))
  {
    return false;
  }
  Header hdr{};
  uint8_t *hp = reinterpret_cast<uint8_t *>(&hdr);
  for (size_t k = 0; k < sizeof(Header); ++k)
  {
    hp[k] = data[k];
  }
  if (hdr.magic != MAGIC || hdr.version != VERSION
      || hdr.rotation != expectedRotation
      || sizeof(Header) + hdr.rleSize != len)
  {
    return false;
  }
  const uint8_t *rle = data + sizeof(Header);
  if (crc32(rle, hdr.rleSize) != hdr.crc)
  {
    return false;
  }

  size_t r = 0;
  size_t outByte = 0;
  auto emit = [levels, &outByte](uint8_t b) {
    const size_t p = outByte * 4;
    levels[p]     = (b >> 6) & 3u;
    levels[p + 1] = (b >> 4) & 3u;
    levels[p + 2] = (b >> 2) & 3u;
    levels[p + 3] =  b       & 3u;
    ++outByte;
  };

  while (r < hdr.rleSize && outByte < PACKED_BYTES)
  {
    const uint8_t ctrl = rle[r++];
    if (ctrl < 128)
    {
      const size_t count = static_cast<size_t>(ctrl) + 1;
      if (r + count > hdr.rleSize || outByte + count > PACKED_BYTES)
      {
        return false;
      }
      for (size_t k = 0; k < count; ++k)
      {
        emit(rle[r++]);
      }
    }
    else
    {
      const size_t count = static_cast<size_t>(ctrl) - 126;
      if (r >= hdr.rleSize || outByte + count > PACKED_BYTES)
      {
        return false;
      }
      const uint8_t b = rle[r++];
      for (size_t k = 0; k < count; ++k)
      {
        emit(b);
      }
    }
  }
  if (r != hdr.rleSize || outByte != PACKED_BYTES)
  {
    return false;
  }
  outFastCount = hdr.fastCount;
  return true;
}

} // namespace Epd426Frame

#endif
