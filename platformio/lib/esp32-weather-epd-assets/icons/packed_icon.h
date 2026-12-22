/* The 196 px icons, packed (tools/pack_icons196.py): uncompressed they took
 * 270 KB of a 4 MB board's 1.9 MB, packed they take 40 KB.
 *
 * Each row is XORed with the one above it, which leaves little but zeros, and
 * the bits are then written as run lengths: zeros, ones, zeros, ... in one
 * byte each, 255 meaning that the same run goes on in the next byte.
 */
#ifndef __PACKED_ICON_H__
#define __PACKED_ICON_H__

#include <cstddef>
#include <cstdint>
#include <cstring>

/* Fills `out` (`bytes` long, `stride` a row) from `runs`. `above` is what the
 * row over the first one counts as: 0xFF for the 1-bit icons, whose
 * background is ones, 0 for the 2-bit ones.
 */
inline void unpackIcon(uint8_t *out, const uint8_t *runs, size_t bytes,
                       size_t stride, uint8_t above)
{
  memset(out, 0, bytes);
  const size_t bits = bytes * 8;
  bool ones = false;
  for (size_t at = 0; at < bits;)
  {
    const uint8_t code = *runs++;
    if (ones)
    {
      for (size_t i = at; i < at + code && i < bits; ++i)
      {
        out[i >> 3] |= 0x80 >> (i & 7);
      }
    }
    at += code;
    if (code != 255) ones = !ones;
  }
  for (size_t i = 0; i < bytes; ++i)
  {
    out[i] ^= i < stride ? above : out[i - stride];
  }
}

/* A 1-bit 196 px icon. It becomes an ordinary bitmap where one is asked for,
 * in a buffer that holds one icon: the pointer is good until the next one.
 */
struct PackedIcon196
{
  const uint8_t *runs;
  operator const uint8_t *() const { return unpacked(runs); }

private:
  static const uint8_t *unpacked(const uint8_t *runs)
  {
    static uint8_t bitmap[196 * 25];
    static const uint8_t *held = nullptr;
    if (held != runs)
    {
      unpackIcon(bitmap, runs, sizeof(bitmap), 25, 0xFF);
      held = runs;
    }
    return bitmap;
  }
};

#endif
