/* The PaperDIY's board and panel, through M5Unified / M5GFX.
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

// No Adafruit_GFX in this file: see paperdiy_panel.h.
#if defined(BOARD_M5_PAPERDIY)
#include <algorithm>
#include <M5Unified.h>
#include "paperdiy_panel.h"

namespace
{
M5Canvas canvas(&M5.Display);
unsigned long lastShowMs = 0;
int shift = 0;        // the frame's first row on the panel
bool begun = false;   // M5.begin() is called once per wake

void beginBoard()
{
  if (begun)
  {
    return;
  }
  begun = true;
  auto cfg = M5.config();
  cfg.clear_display = false; // the last page stays until the new one is ready
  cfg.serial_baudrate = 0;   // main.cpp starts Serial itself
  M5.begin(cfg);
}

const char *boardName(m5::board_t b)
{
  switch (b)
  {
  case m5::board_t::board_M5PaperDIY: return "M5PaperDIY";
  case m5::board_t::board_M5PaperS3:  return "M5PaperS3";
  case m5::board_t::board_unknown:    return "unknown";
  default:                            return "other";
  }
}
} // namespace

bool paperPanelBegin(bool flip, int down)
{
  beginBoard();
  shift = down;
  if (canvas.getBuffer())
  {
    return true;   // started already this wake
  }

  // landscape, 960 wide
  int rotation = M5.Display.getRotation();
  if (M5.Display.width() < M5.Display.height())
  {
    rotation = (rotation + 1) & 3;
  }
  if (flip)
  {
    rotation = (rotation + 2) & 3;
  }
  M5.Display.setRotation(rotation);
  M5.Display.setEpdMode(epd_mode_t::epd_quality);

  if (M5.Display.width() != 960 || M5.Display.height() != 540)
  {
    Serial.printf("[paperdiy] panel is %dx%d, not 960x540\n",
                  (int)M5.Display.width(), (int)M5.Display.height());
    return false;
  }
  canvas.setColorDepth(lgfx::color_depth_t::grayscale_8bit);
  canvas.setPsram(true);
  if (!canvas.createSprite(960, 540))
  {
    Serial.println("[paperdiy] no PSRAM for the canvas");
    return false;
  }
  return true;
}

/* The panel's high voltages off once a refresh is done. M5GFX turns them
 * on at start-up and off only when put to sleep, and live mode, awake on
 * USB for hours, would otherwise hold them on all that time, which
 * e-paper should not be left under. epdiy keeps what is shown in RAM, so
 * the partial refreshes work as well after it. */
static void panelOff()
{
  M5.Display.waitDisplay();
  M5.Display.sleep();
}

void paperPanelShow(const uint8_t *levels, int width, int height, bool clean)
{
  const unsigned long t0 = millis();
  // through drawPixel rather than the canvas's buffer, so the canvas's own
  // byte layout does not matter
  for (int y = 0; y < height; ++y)
  {
    const uint8_t *row = levels + std::max(0, y - shift) * width;
    for (int x = 0; x < width; ++x)
    {
      const uint8_t v = row[x] * 17;
      canvas.drawPixel(x, y, canvas.color888(v, v, v));
    }
  }
  // the panel's supply on for the refresh only (see panelOff)
  M5.Display.wakeup();
  if (clean)
  {
    M5.Display.setEpdMode(epd_mode_t::epd_fast);
    M5.Display.fillScreen(TFT_BLACK);
    M5.Display.waitDisplay();
    M5.Display.fillScreen(TFT_WHITE);
    M5.Display.waitDisplay();
    M5.Display.setEpdMode(epd_mode_t::epd_quality);
  }
  canvas.pushSprite(0, 0);
  M5.Display.display();
  M5.Display.waitDisplay();
  panelOff();
  lastShowMs = millis() - t0;
}

void paperPanelShowArea(const uint8_t *levels, int width, int height,
                        int x, int y, int w, int h)
{
  const unsigned long t0 = millis();
  x = std::max(0, x);
  // where the area is on the panel, with the rows above a frame moved down
  h = std::min(h + std::min(0, y), height - std::max(0, y));
  y = std::max(0, y);
  if (y > 0) {y += shift;}
  else {h += shift;}
  w = std::min(w, width - x);
  h = std::min(h, height - y);
  if (w <= 0 || h <= 0)
  {
    return;
  }
  for (int j = y; j < y + h; ++j)
  {
    const uint8_t *row = levels + std::max(0, j - shift) * width;
    for (int i = x; i < x + w; ++i)
    {
      const uint8_t v = row[i] * 17;
      canvas.drawPixel(i, j, canvas.color888(v, v, v));
    }
  }
  M5.Display.wakeup();
  M5.Display.setEpdMode(epd_mode_t::epd_text);
  M5.Display.setClipRect(x, y, w, h);
  canvas.pushSprite(0, 0);
  M5.Display.clearClipRect();
  M5.Display.display(x, y, w, h);
  M5.Display.waitDisplay();
  M5.Display.setEpdMode(epd_mode_t::epd_quality);
  panelOff();
  lastShowMs = millis() - t0;
}

void paperPanelPowerOff()
{
  M5.Display.waitDisplay();
  M5.Display.sleep();
}

int paperBatteryMv()
{
  beginBoard();
  const int mv = M5.Power.getBatteryVoltage();
  return mv > 0 ? mv : 0;
}

int paperBatteryPercent()
{
  beginBoard();
  return M5.Power.getBatteryLevel();
}

bool paperUsbPowered()
{
  beginBoard();
  return M5.Power.getVBUSVoltage() > 4000;
}

void paperPanelLog()
{
  Serial.printf("[paperdiy] board %s, panel %dx%d, EPD %d, battery %d mV "
                "(%d%%), charging %d, VBUS %d mV, last show %lu ms\n",
                boardName(M5.getBoard()), (int)M5.Display.width(),
                (int)M5.Display.height(), (int)M5.Display.isEPD(),
                paperBatteryMv(), paperBatteryPercent(),
                (int)M5.Power.isCharging(), (int)M5.Power.getVBUSVoltage(),
                lastShowMs);
}

void paperButtonsUpdate() { M5.update(); }
bool paperButtonG4Pressed() { return M5.BtnA.wasPressed(); }
bool paperButtonG3Pressed() { return M5.BtnB.wasPressed(); }

#endif // BOARD_M5_PAPERDIY
