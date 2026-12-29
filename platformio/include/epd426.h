/* Custom 2-pass strict-0V 4-level greyscale SSD1677 driver for the Seeed XIAO
 * EE05's 4.26in GDEQ0426T82 panel (800x480).
 * Copyright (C) 2026
 *
 * Custom LUTs adapted from open-x4-epaper/community-sdk for GDEQ0426T82
 * (MIT, see epd426_waves.h).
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

#ifndef __EPD426_H__
#define __EPD426_H__

#include <stdint.h>
#include <Adafruit_GFX.h>

class Epd426 : public Adafruit_GFX
{
public:
  static const uint16_t WIDTH  = 800;
  static const uint16_t HEIGHT = 480;
  // Run a full black->white clean scrub automatically after this many fast
  // partial updates (persisted in LittleFS across deep sleep).
  static const uint8_t CLEAN_EVERY = 10;

  Epd426(uint8_t cs, uint8_t dc, uint8_t rst, uint8_t busy);

  void init();
  void setRotation(uint8_t r) override;
  void setFullWindow() {}
  void firstPage();
  bool nextPage();
  void hibernate();
  // The panel no longer shows what was saved: the next page starts clean.
  void forgetPrevFrame();

  void drawPixel(int16_t x, int16_t y, uint16_t color) override;
  void fillScreen(uint16_t color) override;
  void drawInvertedBitmap(int16_t x, int16_t y, const uint8_t *bitmap,
                          int16_t w, int16_t h, uint16_t color);

  // Force the next refresh to run a full black->white clean scrub before
  // drawing (cleared automatically after that refresh).
  void forceCleanNext(bool clean = true) { _forceClean = clean; }

  // Map a GxEPD 16-bit color to a 2-bit level (0=K, 1=DG, 2=LG, 3=W).
  static uint8_t levelOf(uint16_t color);

private:
  bool ensureBuffers();
  bool waitBusy(uint32_t timeoutMs = 4000, bool allowLightSleep = true);
  void cmd(uint8_t c);
  void data(uint8_t d);
  void writeRam(uint8_t ramCmd, const uint8_t *buf, size_t len);
  void setFullRamArea();
  void loadCustomLut(const uint8_t *lut);
  bool wakeAndInit(uint8_t borderVal);
  bool cleanWipe();
  bool runPass(uint8_t sequence, uint32_t minMs, uint32_t timeoutMs);
  void markPixels();
  void buildPlanes(uint8_t (*rowOf)(uint8_t from, uint8_t to, uint8_t mark));
  bool powerOffAndSleep();
  bool loadPrevFrame(uint8_t &fastCount);
  void savePrevFrame(uint8_t fastCount);

  uint8_t _cs, _dc, _rst, _busy;
  uint8_t _rot = 2;
  bool _forceClean = false;
  bool _noStart = false;       // a pass was over before it can have run
  uint8_t *_frame = nullptr;   // 800x480 new logical frame (0=K, 1=DG, 2=LG, 3=W)
  uint8_t *_prev  = nullptr;   // 800x480 previous logical frame on glass
  uint8_t *_planeA = nullptr;  // 48 KB scratch (SSD1677 0x26 RED/OLD RAM)
  uint8_t *_planeB = nullptr;  // 48 KB scratch (SSD1677 0x24 BW/NEW RAM)
};

#endif
