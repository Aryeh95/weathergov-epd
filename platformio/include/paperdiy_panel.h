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

#ifndef __PAPERDIY_PANEL_H__
#define __PAPERDIY_PANEL_H__

#include <stdint.h>

// Plain functions, so that files drawing with Adafruit_GFX never include
// M5GFX: both libraries define GFXfont and friends.

// Starts M5Unified (the power chip, the panel) and turns the panel to
// landscape, 960 wide; flip turns it upside down. The frames shown are drawn
// `down` rows lower, their first row repeated above them and their last rows
// left out. False if the panel is not 960x540 after that.
bool paperPanelBegin(bool flip, int down = 0);
// Shows a frame of width x height levels (0 black .. 15 white), one byte
// each. clean: black, then white first.
void paperPanelShow(const uint8_t *levels, int width, int height, bool clean);
// Shows only the part x, y, w, h of such a frame, in the panel's quick
// grey mode (GL16: no flash, only the dots that change are driven). The
// panel must have shown a whole frame since this wake began, so that it
// knows what is there.
void paperPanelShowArea(const uint8_t *levels, int width, int height,
                        int x, int y, int w, int h);
void paperPanelPowerOff();
// What M5Unified found, the battery and the time of the last show, for the
// log.
void paperPanelLog();
// Battery, from the power chip: millivolts (0 if unknown) and percent.
int paperBatteryMv();
int paperBatteryPercent();
// USB power at the board's port (the power chip's VBUS reading), charger
// or computer alike.
bool paperUsbPowered();
// The two side buttons, read through M5Unified: G4 (BtnA) and G3 (BtnB).
void paperButtonsUpdate();
bool paperButtonG4Pressed();
bool paperButtonG3Pressed();

#endif
