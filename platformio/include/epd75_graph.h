#pragma once
#include <stddef.h>
#include <stdint.h>

namespace g75 {
// Match drawOutlookGraph on the unrotated 800x480 panel. Include both
// axes so changes in their widths don't leave an unrefreshed sliver.
constexpr int left = 350, top = 216, bottom = 434;
constexpr size_t maxDiff = 32000, maxDrive = 64000;

// A graph scroll has most of its changes inside the plot. Force *all*
// target grey samples in that plot through the same two passes, including
// the old parts of a growing bar. Only edit the disposable old-frame copy.
// False means the caller must do a full clean using curr alone.
inline bool prepareGraph(uint8_t *prev, const uint8_t *curr, size_t diff,
                         bool pageTrial = false)
{
  // Only the two explicit bench flips can expand to the whole panel.
  // Equal white and black pixels still receive the neutral slot.
  if (!diff || (!pageTrial && diff > maxDiff)) return false;
  size_t inside = 0, extra = 0;
  for (int y = pageTrial ? 0 : top; y < (pageTrial ? 480 : bottom); ++y)
  {
    for (int x = pageTrial ? 0 : left; x < 800; ++x)
    {
      const int i = y * 200 + x / 4;
      const unsigned shift = 6 - 2*(x % 4);
      const unsigned from = (prev[i] >> shift) & 3;
      const unsigned to = (curr[i] >> shift) & 3;
      if (from != to) ++inside;
      else if (to == 1 || to == 2)
      {
        // The existing driver uses the same saturation pulse for all
        // sources going to grey. Mark these as W in the comparison only.
        prev[i] |= 3u << shift;
        ++extra;
      }
    }
  }
  return pageTrial || (inside * 5 >= diff * 3 && diff + extra <= maxDrive);
}

// UC8179 VCOM, WW, KW, WK, KK, border. 43 frames each.
// KW: white first, brief reversal, white again for K/DG curve trails.
// WK: delay 9 frames so saturation ends immediately before pass 2.
// KK: retain measured LG erase duration. Never pre-darken LG going white.
constexpr uint8_t graphLut[6][6] = {
  {0x00, 43, 0, 0, 0, 1},
  {0x00, 43, 0, 0, 0, 1},
  {0x98, 16, 3, 24, 0, 1},
  {0x24, 9, 6, 28, 0, 1},
  {0x80, 19, 24, 0, 0, 1},
  {0x00, 43, 0, 0, 0, 1},
};
} // namespace g75
