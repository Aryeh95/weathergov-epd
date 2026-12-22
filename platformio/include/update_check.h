/* The daily look for a newer release, for esp32-weather-epd.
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

#ifndef __UPDATE_CHECK_H__
#define __UPDATE_CHECK_H__

#include <WiFi.h>

/* Once a day, on a wake that has the network up anyway, a released firmware
 * reads which versions are published for this device (a file of a few dozen
 * bytes). If one is newer, the status bar says so, and the portal names it.
 * Nothing is downloaded or installed until it is asked for in the portal.
 *
 * config.json "update_check": false turns it off. Firmware compiled by hand
 * has no version to compare and never looks.
 */
void checkForUpdate(WiFiClient &client);

/* The newer release last found, ex. "v1.2.0"; "" if there is none, or it is
 * the one installed by now.
 */
const char *availableUpdate();

#endif
