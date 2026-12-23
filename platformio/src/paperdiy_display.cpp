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

#if defined(BOARD_M5_PAPERDIY)
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <string.h>
#include "paperdiy_display.h"
#include "paperdiy_panel.h"

PaperDisplay::PaperDisplay() : Adafruit_GFX(WIDTH, HEIGHT) {}

bool PaperDisplay::begin(bool flip)
{
  if (!paperPanelBegin(flip))
  {
    return false;
  }
  if (!_frame)
  {
    _frame = static_cast<uint8_t *>(
        heap_caps_malloc(WIDTH * HEIGHT, MALLOC_CAP_SPIRAM));
  }
  if (!_frame)
  {
    Serial.println("[paperdiy] no PSRAM for the frame");
    return false;
  }
  memset(_frame, 15, WIDTH * HEIGHT);
  return true;
}

uint16_t PaperDisplay::grey(uint8_t level)
{
  if (level > 15)
  {
    level = 15;
  }
  const uint8_t v = level * 17;
  return ((v & 0xF8) << 8) | ((v & 0xFC) << 3) | (v >> 3);
}

uint8_t PaperDisplay::level(uint16_t color)
{
  // luminance of the RGB565 colour, 0..255 (Rec. 601 weights)
  const uint32_t r = ((color >> 11) & 0x1F) * 255 / 31;
  const uint32_t g = ((color >> 5) & 0x3F) * 255 / 63;
  const uint32_t b = (color & 0x1F) * 255 / 31;
  const uint32_t y = (r * 299 + g * 587 + b * 114) / 1000;
  return (y * 15 + 127) / 255;
}

void PaperDisplay::setLevel(int16_t x, int16_t y, uint8_t lvl)
{
  if (_frame && x >= 0 && y >= 0 && x < WIDTH && y < HEIGHT)
  {
    _frame[y * WIDTH + x] = lvl > 15 ? 15 : lvl;
  }
}

void PaperDisplay::drawPixel(int16_t x, int16_t y, uint16_t color)
{
  // Adafruit_GFX's rotation is not used: the panel is turned in M5GFX
  if (!_frame || x < 0 || y < 0 || x >= WIDTH || y >= HEIGHT)
  {
    return;
  }
  _frame[y * WIDTH + x] = level(color);
}

void PaperDisplay::fillScreen(uint16_t color)
{
  if (_frame)
  {
    memset(_frame, level(color), WIDTH * HEIGHT);
  }
}

void PaperDisplay::fillRect(int16_t x, int16_t y, int16_t w, int16_t h,
                            uint16_t color)
{
  if (!_frame)
  {
    return;
  }
  int16_t x1 = x + w, y1 = y + h;
  if (x < 0) x = 0;
  if (y < 0) y = 0;
  if (x1 > WIDTH) x1 = WIDTH;
  if (y1 > HEIGHT) y1 = HEIGHT;
  if (x >= x1 || y >= y1)
  {
    return;
  }
  const uint8_t v = level(color);
  for (int16_t j = y; j < y1; ++j)
  {
    memset(_frame + j * WIDTH + x, v, x1 - x);
  }
}

void PaperDisplay::writeFastHLine(int16_t x, int16_t y, int16_t w,
                                  uint16_t color)
{
  fillRect(x, y, w, 1, color);
}

void PaperDisplay::writeFastVLine(int16_t x, int16_t y, int16_t h,
                                  uint16_t color)
{
  fillRect(x, y, 1, h, color);
}

void PaperDisplay::display(bool clean)
{
  if (_frame)
  {
    paperPanelShow(_frame, WIDTH, HEIGHT, clean);
  }
}

void PaperDisplay::powerOff()
{
  paperPanelPowerOff();
}

#endif // BOARD_M5_PAPERDIY
