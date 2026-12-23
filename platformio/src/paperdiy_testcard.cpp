/* Test card for the M5Stack PaperDIY's 4.7in panel (env m5_paperdiy_testcard).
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

// The first step of the PaperDIY port: the weather firmware's fonts drawn
// through PaperDisplay (Adafruit_GFX) and shown by M5GFX, with the panel's
// 16 greys, the 4.26in layout's four greys as they land here, and text and
// fine lines on several greys. No WiFi. G4 redraws (black, white, card);
// G3 logs the board.

#if defined(PAPERDIY_TEST_CARD)
#include <Arduino.h>
#include "paperdiy_display.h"
#include "paperdiy_panel.h"

#include "fonts/Bitter/Bitter_8pt8b.h"
#include "fonts/Bitter/Bitter_9pt8b.h"
#include "fonts/Bitter/Bitter_11pt8b.h"
#include "fonts/Bitter/Bitter_14pt8b.h"
#include "fonts/Bitter/Bitter_26pt8b.h"

#ifndef PAPERDIY_FLIP
#define PAPERDIY_FLIP 0
#endif

namespace
{
PaperDisplay display;

// the renderer's colours (GxEPD2's values)
const uint16_t K = 0x0000, W = 0xFFFF, DG = 0x7BEF, LG = 0xC618;

enum Align { LEFT, CENTER, RIGHT };

void text(int x, int y, const char *s, Align a, uint16_t c)
{
  int16_t x1, y1;
  uint16_t w, h;
  display.getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
  if (a == CENTER) x -= w / 2 + x1;
  else if (a == RIGHT) x -= w + x1;
  display.setTextColor(c);
  display.setCursor(x, y);
  display.print(s);
}

void drawCard()
{
  const int Wd = PaperDisplay::WIDTH, Ht = PaperDisplay::HEIGHT;
  char buf[48];
  display.fillScreen(W);

  display.setFont(&Bitter_9pt8b);
  text(6, 16, "top left", LEFT, K);
  text(Wd - 6, 16, "top right", RIGHT, K);
  text(6, Ht - 6, "bottom left", LEFT, K);
  text(Wd - 6, Ht - 6, "bottom right", RIGHT, K);
  display.setFont(&Bitter_11pt8b);
  text(Wd / 2, 20, "PaperDIY 4.7in: the 16 greys", CENTER, K);

  // the 16 levels, 56 x 100 each
  for (int i = 0; i < 16; ++i)
  {
    const int x = 16 + i * 58, y = 32;
    display.fillRect(x, y, 56, 100, PaperDisplay::grey(i));
    if (i == 15) display.drawRect(x - 1, y - 1, 58, 102, K);
    display.setFont(&Bitter_8pt8b);
    snprintf(buf, sizeof buf, "%d", i);
    text(x + 28, y + 116, buf, CENTER, K);
  }

  // the 4.26in layout's four greys, as they land here
  static const uint16_t G4[4] = {K, DG, LG, W};
  static const char *const G4N[4] = {"black", "dark grey", "light grey",
                                     "white"};
  for (int i = 0; i < 4; ++i)
  {
    const int x = 16 + i * 118, y = 166;
    display.fillRect(x, y, 110, 70, G4[i]);
    display.drawRect(x - 1, y - 1, 112, 72, K);
    display.setFont(&Bitter_8pt8b);
    snprintf(buf, sizeof buf, "%s = %d", G4N[i], PaperDisplay::level(G4[i]));
    text(x + 55, y + 86, buf, CENTER, K);
  }

  // a smooth ramp, then 1 px checkers and 1 / 2 px stripes
  for (int x = 0; x < 440; ++x)
  {
    display.drawFastVLine(494 + x, 166, 34, PaperDisplay::grey(x * 16 / 440));
  }
  display.drawRect(493, 165, 442, 36, K);
  for (int j = 0; j < 30; ++j)
  {
    for (int i = 0; i < 140; ++i)
    {
      display.drawPixel(494 + i, 206 + j, ((i + j) & 1) ? K : W);
      display.drawPixel(644 + i, 206 + j, (i & 1) ? K : W);
      display.drawPixel(794 + i, 206 + j, (i & 2) ? K : W);
    }
  }
  display.setFont(&Bitter_8pt8b);
  text(564, 252, "checkers", CENTER, K);
  text(714, 252, "1 px lines", CENTER, K);
  text(864, 252, "2 px lines", CENTER, K);

  // text and fine lines on four greys
  static const uint8_t BG[4] = {15, 10, 5, 0};
  for (int i = 0; i < 4; ++i)
  {
    const int x = 16 + i * 236, y = 270;
    display.fillRect(x, y, 226, 200, PaperDisplay::grey(BG[i]));
    display.drawRect(x - 1, y - 1, 228, 202, K);
    display.setFont(&Bitter_26pt8b);
    text(x + 10, y + 50, "72\260", LEFT, K);
    text(x + 120, y + 50, "72\260", LEFT, W);
    display.setFont(&Bitter_14pt8b);
    text(x + 10, y + 86, "Rain 72\260", LEFT, K);
    text(x + 10, y + 116, "Rain 72\260", LEFT, W);
    display.setFont(&Bitter_8pt8b);
    text(x + 10, y + 138, "small 8pt black", LEFT, K);
    text(x + 10, y + 156, "small 8pt white", LEFT, W);
    for (int k = 0; k < 5; ++k)
    {
      display.drawFastVLine(x + 170 + k * 4, y + 124, 60, K);
      display.drawFastVLine(x + 172 + k * 4, y + 124, 60, W);
    }
    display.drawFastHLine(x + 10, y + 172, 140, K);
    display.drawFastHLine(x + 10, y + 178, 140, W);
    snprintf(buf, sizeof buf, "on %d", BG[i]);
    text(x + 10, y + 194, buf, LEFT, BG[i] < 8 ? W : K);
  }

  display.setFont(&Bitter_8pt8b);
  snprintf(buf, sizeof buf, "battery %d mV, %d%%", paperBatteryMv(),
           paperBatteryPercent());
  text(Wd / 2, 500, buf, CENTER, K);
  text(Wd / 2, 518, "G4: redraw with a clean refresh    G3: log", CENTER, K);
}

void show(bool clean)
{
  const unsigned long t0 = millis();
  drawCard();
  const unsigned long drawn = millis() - t0;
  display.display(clean);
  Serial.printf("[paperdiy] card drawn in %lu ms, shown in %lu ms\n", drawn,
                millis() - t0 - drawn);
  paperPanelLog();
}
} // namespace

void setup()
{
  Serial.begin(115200);
  delay(1500);
  Serial.println("\n[paperdiy] test card");
  if (!display.begin(PAPERDIY_FLIP))
  {
    Serial.println("[paperdiy] display did not start");
    return;
  }
  show(true);
}

void loop()
{
  paperButtonsUpdate();
  if (paperButtonG4Pressed())
  {
    Serial.println("[paperdiy] G4: redraw");
    show(true);
  }
  if (paperButtonG3Pressed())
  {
    Serial.println("[paperdiy] G3");
    paperPanelLog();
  }
  delay(20);
}

#endif // PAPERDIY_TEST_CARD
