/* S6 register LUT decoder, fast-full builder, and safety lint for GDEB0709E01.
 *
 * Implements the S6 800-byte waveform table format, DC-charge balance gate
 * (|q_sf| <= 1 S-frame), hang-pattern checks, and the fast709 F3c / G13
 * recipes documented in Jonas Niesner's "E-paper LUT research"
 * (https://github.com/jonasniesner/epaper-lut-research; code MIT, docs CC BY 4.0).
 *
 * Everything else in this file is part of esp32-weather-epd and is free
 * software under the GNU General Public License, version 3 or later.
 */

#ifndef __EPD709_LUT_H__
#define __EPD709_LUT_H__

#include <stddef.h>
#include <stdint.h>

namespace Epd709Lut
{

static const size_t TABLE_LEN = 800;

struct BuildInfo
{
  uint16_t stockFrames;
  uint16_t fastFrames;
  float maxAbsQ;
  bool extraColors; // true when E6 slots 4 (orange) & 7 (pale slate) are live
  uint8_t extraErr; // 0 if ok or skipped, else diagnostic code
};

/* Map a panel temperature sensor reading (0x40, in deg C) to the stock OTP
 * set index the fast table is built from, or -1.
 * - Set 3 from 17.0 to 21.0 C: at 18.5 C the stock refresh took 49.2 s
 *   (the cold sets, 2444-2462 frames), and G13 from set 3 scanned within
 *   1-4 dE of it in 14.5 s while G13 from set 2 was 6-8 dE off in red,
 *   blue and green (2026-11-26): set 3 is what the chip runs there. Below
 *   17 C, stock: the 2|3 edge is not known and timing cannot tell the two
 *   apart (0.7 %). Outside Jonas Niesner's tested window (20.5-30.5 C).
 * - Set 4 from 21.0 C (not Jonas Niesner's 20.5): on our GDEB0709E01 the
 *   stock refresh took 49.4 s (the cold set) at 20.5 C and 49 s at 20.0 C,
 *   but 30.5 s (set 4) at 21 C, so the edge lies between 20.5 and 21.
 * - Set 4 up to 25.5 C (his measured 4|5 edge, 25.5-26 C).
 * - The warm set (25.5..30.0 C) only with allowWarm: his G13 recipe is
 *   documented for set 4, and whether the warm set is number 5 or 6 is an
 *   open question in his notes. Sets 5-8 all run 34.4-35.2 s, so timing
 *   cannot name the warm set; G13 from 5 and from 6 look alike, but their
 *   red is about 7.5 dE off a copy of set 6 (2026-11-26). */
int8_t setForTempC(float tempC, bool allowWarm = false);

/* Does a stock set of `frames` frames match a stock refresh that took
 * `stockMs` ms at PLL 08? Stock sets run at rate code 2, 20.35 ms a frame
 * (his frame-time table; our set 4 replica: 1512 frames, 30.53 s). Within
 * 3 %: then the set we read is the one the chip runs at this temperature. */
bool framesMatchStock(uint16_t frames, uint32_t stockMs);

/* Verify that an 800-byte OTP set image decodes with consistent non-zero block
 * lengths across LUTC and active colour slots 0, 1, 2, 3, 5, 6. */
bool validateStockSet(const uint8_t in[TABLE_LEN],
                      uint16_t *framesOut = nullptr);

/* Build an 800-byte fast709 register table (g13 = true -> G13, false -> F3c)
 * and its 6-byte PWR command data from a stock set read back via 0x93. Runs
 * lintCustom() before returning true. */
bool buildFast709(const uint8_t in[TABLE_LEN], uint8_t out[TABLE_LEN],
                  uint8_t pwrOut[6], bool g13 = true,
                  BuildInfo *info = nullptr);

/* The reTerminal E1002's 7.3in GDEP073E01 (one chip): from the stock set
 * the chip loaded at reset (read back with 0xA1), drop row 1 (a balanced
 * S/K shake with a VCOM swing) and the balanced part of row 2 (a second
 * shake), in the LUTC and every slot; the lead pulse and the colour-forming
 * rows stay as they are. Every slot keeps its exact charge. pwrOut gets the
 * PWR data (3F 00 + the set's weak-rail codes) and *vcomOut the set's VCOM
 * code for VDCS (0x82): custom mode takes both from those registers.
 * Measured on an E1002 (2026-12-04/05): stock 1400 frames (28.3 s) -> 878
 * (17.8 s) at about 21 C; below about 19 C the chip loads a longer set,
 * 2299 frames (46.5 s) -> 1821 (36.8 s). False for any other structure,
 * and on any lint failure. */
bool buildFastE6(const uint8_t in[TABLE_LEN], uint8_t out[TABLE_LEN],
                 uint8_t pwrOut[6], uint8_t *vcomOut,
                 BuildInfo *info = nullptr, bool withExtraColors = true);

/* Stock full-shake E1002 waveform plus the two extra native colour slots
 * (slot 4 = orange, slot 7 = pale slate/sky-blue). Keeps LUTC (including the
 * stock row-1 VCOM shake) and slots 0, 1, 2, 3, 5, 6 in exact frame lockstep,
 * appending 6 frames (+0.12 s) at the tail for the extra colours. */
bool buildStockE6Extra(const uint8_t in[TABLE_LEN], uint8_t out[TABLE_LEN],
                       uint8_t pwrOut[6], uint8_t *vcomOut,
                       BuildInfo *info = nullptr);

/* Safety gate: rejects hang patterns (8 consecutive 0x00 bytes or all-zero
 * header), LUTC VCOM swing bits (unless matching stockLutcRef verbatim),
 * unequal active block lengths, or any active slot exceeding |q_sf| <= 1.0
 * S-frame at nominal rails. */
bool lintCustom(const uint8_t lut[TABLE_LEN], const uint8_t pwr[6],
                float *maxAbsQOut = nullptr,
                const uint8_t *stockLutcRef = nullptr);

} // namespace Epd709Lut

#endif
