/* Waveforms of the 4.26in GDEQ0426T82's 2-pass greyscale driver (epd426.cpp),
 * and which of them each change of level gets. No Arduino in here, so that a PC
 * can test it (tools/epd426_frame_test).
 * Copyright (C) 2026
 *
 * kLutGrayscale and kLutPartialBW are adapted from open-x4-epaper/community-sdk,
 * which comes with this notice:
 *
 *   MIT License
 *
 *   Copyright (c) 2025 Open X4 E-Paper Contributors
 *
 *   Permission is hereby granted, free of charge, to any person obtaining a copy
 *   of this software and associated documentation files (the "Software"), to deal
 *   in the Software without restriction, including without limitation the rights
 *   to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 *   copies of the Software, and to permit persons to whom the Software is
 *   furnished to do so, subject to the following conditions:
 *
 *   The above copyright notice and this permission notice shall be included in all
 *   copies or substantial portions of the Software.
 *
 *   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 *   IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 *   FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 *   AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 *   LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 *   OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 *   SOFTWARE.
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

#ifndef __EPD426_WAVES_H__
#define __EPD426_WAVES_H__

#include <stdint.h>

#ifndef PROGMEM
#define PROGMEM
#endif

namespace Epd426Waves
{

// Custom SSD1677 greyscale LUT (12 fast frames, ~150 ms) for GDEQ0426T82.
// Measured via flatbed scan against panel white (rel L*):
//   0: K  (L0, base Black) : L* =  22.6
//   1: DG (L3, from Black) : L* =  43.3
//   2: LG (L1, from White) : L* =  77.8
//   3: W  (L0, base White) : L* = 100.0
const uint8_t kLutGrayscale[112] PROGMEM = {
  // L0 (0,0) untouched black/white -> strict 0 V
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  // L1 (0,1) Light Grey from White (01 = VSH1, 7 pulses)
  0x54, 0x54, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  // L2 (1,0) Mid Grey from Black (10 = VSL, 9 pulses)
  0xAA, 0xA0, 0xA8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  // L3 (1,1) Dark Grey from Black (10 = VSL, 6 pulses)
  0xA2, 0x22, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  // L4 (VCOM)
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,

  // TP/RP groups (12 fast frames total)
  0x01, 0x01, 0x01, 0x01, 0x00,
  0x01, 0x01, 0x01, 0x01, 0x00,
  0x01, 0x01, 0x01, 0x01, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,

  // Frame rate
  0x8F, 0x8F, 0x8F, 0x8F, 0x8F,

  // Voltages: VGH, VSH1, VSH2, VSL, VCOM
  0x17, 0x41, 0xA8, 0x32, 0x30,
  0x00, 0x00,
};

// Strict-0V full-saturation B&W partial LUT for Pass 1 (56 fast frames, ~550 ms).
// Unlike factory OTP Mode 2 (0x3C), L0 (0,0) and L3 (1,1) are strictly 0x00 (0 V), so unchanged
// pixels never drift. A pixel that changes sides goes all the way to full Black or
// full White before Pass 2 overlays DG/LG from a saturated rail.
const uint8_t kLutPartialBW[112] PROGMEM = {
  // L0 (0,0) untouched -> strict 0 V
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  // L1 (0,1) drive to full White (2 frames VSH1 pre-shake + 54 frames VSL)
  0x6A, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0x00, 0x00, 0x00,
  // L2 (1,0) drive to full Black (2 frames VSL pre-shake + 54 frames VSH1)
  0x95, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x00, 0x00, 0x00,
  // L3 (1,1) untouched -> strict 0 V
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  // L4 (VCOM)
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,

  // TP/RP groups (56 fast frames total)
  0x02, 0x02, 0x02, 0x02, 0x00,
  0x02, 0x02, 0x02, 0x02, 0x00,
  0x02, 0x02, 0x02, 0x02, 0x00,
  0x02, 0x02, 0x02, 0x02, 0x00,
  0x02, 0x02, 0x02, 0x02, 0x00,
  0x02, 0x02, 0x02, 0x02, 0x00,
  0x02, 0x02, 0x02, 0x02, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,

  // Frame rate
  0x8F, 0x8F, 0x8F, 0x8F, 0x8F,

  // Voltages: VGH, VSH1, VSH2, VSL, VCOM (identical rail to kLutGrayscale)
  0x17, 0x41, 0xA8, 0x32, 0x30,
  0x00, 0x00,
};

// A nudge for pixels that stay on their side of the middle (white <-> light grey,
// black <-> dark grey): away from the rail and back to it, before Pass 2.
//
// A grey only comes out even from a rail that was driven just before. Driving
// there from there does that too, but pushes the pixel the same way every time:
// about 97 frames left in the panel by each change and back, and grey specks in
// the white after ten of them. The way out makes up for the way back.
//
// The white side comes back within the nudge, the black side in Pass 1 along with
// the pixels that come from white. All rows end on a driven frame on purpose: with
// 0 V frames at the end the greys come out blotched. (The pixel goes on moving a
// little on the charge it holds then, which the frame counts leave out.)
const uint8_t kLutNudge[112] PROGMEM = {
  // L0 (0,0) not nudged -> strict 0 V
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  // L1 (0,1) White side: 28 frames VSH1, 31 frames VSL
  0x58, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  // L2 (1,0) Black side: 46 frames VSL (Pass 1 brings it back)
  0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  // L3 (1,1) To light grey from the white side: 46 frames VSH1 (Pass 1 likewise)
  0x14, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  // L4 (VCOM)
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,

  // TP/RP groups (59 frames)
  0x0D, 0x0F, 0x1F, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,

  // Frame rate
  0x8F, 0x8F, 0x8F, 0x8F, 0x8F,

  // Voltages: VGH, VSH1, VSH2, VSL, VCOM (identical rail to kLutGrayscale)
  0x17, 0x41, 0xA8, 0x32, 0x30,
  0x00, 0x00,
};

/* A light grey shows how it was reached: from white, from black and left alone came
 * out as three tones, so an area showed the page before it. So all of it is taken
 * to black, to white and then to grey, with the white pixels of its checker.
 *
 * A pixel that is driven also moves its neighbours a little, which shows once the
 * ink is gone. The marks a pixel can get for these (see Epd426::markPixels()):
 */
enum Mark : uint8_t
{
  MARK_NONE = 0,
  MARK_RIM = 1,  // black or white that stays, beside ink that goes: refreshed
  MARK_FULL = 2  // light grey, or white beside it: by way of black and white
};

/* The LUT row (0..3, bit 1 the 0x26 RAM and bit 0 the 0x24 RAM) a pixel gets in
 * each pass. Levels: 0 black, 1 dark grey, 2 light grey, 3 white.
 */
inline uint8_t nudgeRow(uint8_t from, uint8_t to, uint8_t mark)
{
  if ((from == to && mark == MARK_NONE) || (from >= 2) != (to >= 2))
  {
    return 0;
  }
  return to < 2 ? 2 : (mark & MARK_FULL) ? 3 : 1;
}

inline uint8_t passOneRow(uint8_t from, uint8_t to, uint8_t mark)
{
  if (to >= 2)
  {
    return from < 2 || (mark & MARK_FULL) ? 1 : 0;
  }
  return from != to || mark != MARK_NONE ? 2 : 0; // the black side too, see kLutNudge
}

inline uint8_t passTwoRow(uint8_t from, uint8_t to, uint8_t mark)
{
  return from == to && !(mark & MARK_FULL) ? 0 : to == 2 ? 1 : to == 1 ? 3 : 0;
}

} // namespace Epd426Waves

#endif
