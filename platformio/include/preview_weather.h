/* The last weather, for the settings page's preview.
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

#ifndef __PREVIEW_WEATHER_H__
#define __PREVIEW_WEATHER_H__

#include <ArduinoJson.h>

/* Fills doc with the weather the screen last showed (snapshot.h), in the
 * units and language of this build. Clock times are minutes after midnight,
 * so that the page can write them either way. Leaves doc empty if there is
 * no such weather; the page then draws its sample.
 */
void previewWeatherToJson(JsonDocument &doc);

#endif
