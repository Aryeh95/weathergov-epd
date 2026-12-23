/* The M5Stack PaperDIY's 4.7in 960x540 panel as an Adafruit_GFX display.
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

#ifndef __PAPERDIY_DISPLAY_H__
#define __PAPERDIY_DISPLAY_H__

#include <Adafruit_GFX.h>

// The renderer draws into a frame of 16 grey levels held in PSRAM, one byte
// per pixel; display() hands the finished frame to the panel through M5GFX
// (paperdiy_panel.cpp, which keeps M5GFX's own GFX names out of this file).
//
// Colours are the renderer's RGB565 values (GxEPD_BLACK, GxEPD_DARKGREY ...):
// each becomes the nearest of the 16 levels by its luminance. grey(n) gives
// the colour for level n exactly, 0 black .. 15 white.
class PaperDisplay : public Adafruit_GFX
{
public:
  static const int16_t WIDTH = 960;
  static const int16_t HEIGHT = 540;

  PaperDisplay();
  // Starts the board and the panel, and finds the frame's memory. False if
  // the frame could not be had.
  bool begin(bool flip);
  void drawPixel(int16_t x, int16_t y, uint16_t color) override;
  // one dot at a level, 0 black .. 15 white
  void setLevel(int16_t x, int16_t y, uint8_t level);
  void fillScreen(uint16_t color) override;
  void writeFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) override;
  void writeFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) override;
  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h,
                uint16_t color) override;
  // Shows the frame. clean: black, then white first, to clear any ghost of
  // the last page.
  void display(bool clean = false);
  // Puts the panel's power off, ready for deep sleep.
  void powerOff();

  static uint16_t grey(uint8_t level);
  static uint8_t level(uint16_t color);

private:
  uint8_t *_frame = nullptr; // WIDTH * HEIGHT levels, 0..15
};

#endif
