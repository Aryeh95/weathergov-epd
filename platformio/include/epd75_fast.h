/* Flashless 2-pass strict-0V custom-LUT 4-grey driver for the 7.5in GDEY075T7
 * (UC8179) panel on ESP32 (GREYS_75).
 *
 * Adapted from PaperAir's EE05 2-pass strict-0V LUT pipeline to UC8179:
 *   - Pass 1 (strict-0V B&W diff, ~715 ms): unchanged pixels (1,1) and the
 *     border (0x25) receive strict 0 V. Changed White pixels get 8F pre-shake
 *     + 22F VDL; changed Black/DG/LG pixels get 8F pre-shake + 22F VDH.
 *   - Pass 2 (strict-0V VDL greyscale overlay from Black, ~205 ms): unchanged
 *     pixels, K, and W receive strict 0 V; changed DG gets 3F VDL from Black,
 *     changed LG gets 5F VDL from Black (glass-smooth, zero grain).
 *   - Omits 0x01 POWER SETTING so the panel keeps its factory OTP voltages
 *     (per commit 092940d / ZinggJM/GxEPD2_4G#1).
 *   - Persists the previous 800x480 2-bit frame RLE-compressed in LittleFS
 *     (/g75_prev.rle) across deep sleep, with a clean full refresh on first
 *     boot, after errors/timeouts, and every 10th update to prevent DC drift.
 */

#ifndef __EPD75_FAST_H__
#define __EPD75_FAST_H__

#include "config.h"

#if defined(DISP_BW_V2) && defined(GREYS_75) && defined(ESP32) \
    && !defined(PANEL_GDEQ0426T82)

#include <stdint.h>
#include "refresh_count.h"

// True when FAST_REFRESH is enabled and the PSRAM/heap frame buffers are ready.
bool epd75FastEnabled();

// Clear the staging 2-bit frame buffer to pure White before paged drawing.
void epd75FastBeginFrame();

// Copy a 2-bit GxEPD2_4G band (0=K, 1=DG, 2=LG, 3=W; 4 px/byte MSB-first)
// into the staging buffer.
void epd75FastWriteBand(const uint8_t *buf2b, int16_t x, int16_t y,
                        int16_t w, int16_t h);

// Push the staged 2-bit frame to the GDEY075T7 via the 2-pass strict-0V LUT
// (or a clean OTP White wipe + 2-pass draw when forceClean or every 10th wake).
// Returns REFRESH_* (refresh_count.h) and leaves the UC8179 powered off and in
// deep sleep (0x07 0xA5) -- except on REFRESH_SKIPPED, when nothing was sent
// to the panel and the caller still has to put it to sleep.
uint8_t epd75FastRefresh(bool forceClean = false);

// Invalidate the persisted previous frame (e.g. after a stock GxEPD2 refresh).
void epd75FastInvalidate();

#endif // DISP_BW_V2 && GREYS_75 && ESP32 && !PANEL_GDEQ0426T82
#endif // __EPD75_FAST_H__
