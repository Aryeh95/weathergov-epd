/* Keeps the display's location out of the serial log, for esp32-weather-epd.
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

#ifndef __LOG_PRIVACY_H__
#define __LOG_PRIVACY_H__

#include <string>

/* A request's address as the serial log may show it: with "{hidden}" where it
 * says where the display is. That is coordinates, weather.gov's grid square
 * and the number of an IMS location. People post their logs.
 *
 * Nothing here needs Arduino, so that it can be tested on a PC
 * (tools/log_privacy_test).
 */
inline std::string hideLocation(std::string url)
{
  static const char HIDDEN[] = "{hidden}";
  // what comes before a location, and what ends it (the end always does)
  static const struct { const char *before, *end; } PLACES[] = {
    {"latitude=", "&"},      {"longitude=", "&"},      {"point=", "&"},
    {"BBOX=", "&"},          {"/points/", "/?"},       {"/gridpoints/", "?"},
    {"/forecast_data/", "/?"}, {"/now_analysis/", "/?"},
  };
  for (const auto &place : PLACES)
  {
    const std::string before = place.before;
    size_t at = 0;
    while ((at = url.find(before, at)) != std::string::npos)
    {
      at += before.length();
      size_t end = url.find_first_of(place.end, at);
      if (end == std::string::npos) end = url.length();
      // a grid square has a slash in it: "LSX/95,74", then maybe "/forecast"
      if (before == "/gridpoints/")
      {
        const size_t forecast = url.find("/forecast", at);
        if (forecast < end) end = forecast;
      }
      url.replace(at, end - at, HIDDEN);
      at += sizeof(HIDDEN) - 1;
    }
  }
  return url;
}

#endif
