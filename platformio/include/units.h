/* The units the display writes its readings in.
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

#ifndef __UNITS_H__
#define __UNITS_H__

#include <Arduino.h>

/* Every reading is kept in SI-like units (kelvin, m/s, hPa, metres, mm) and
 * converted as it is drawn. The units are settings (config.json "units",
 * the portal's Units); a device without the setting uses the ones config.h
 * chose for the build.
 */
enum temp_unit_t { TEMP_KELVIN, TEMP_CELSIUS, TEMP_FAHRENHEIT };
enum speed_unit_t { SPEED_MS, SPEED_FTS, SPEED_KMH, SPEED_MPH, SPEED_KNOTS,
                    SPEED_BEAUFORT };
enum pressure_unit_t { PRES_HPA, PRES_PA, PRES_MMHG, PRES_INHG, PRES_MBAR,
                       PRES_ATM, PRES_GCM2, PRES_PSI };
enum distance_unit_t { DIST_KM, DIST_MILES };
// a day's precipitation: the chance of it, or an amount
enum precip_unit_t { PRECIP_CHANCE, PRECIP_MM, PRECIP_CM, PRECIP_IN };

extern temp_unit_t     UNIT_TEMP;
extern speed_unit_t    UNIT_SPEED;
extern pressure_unit_t UNIT_PRESSURE;
extern distance_unit_t UNIT_DISTANCE;
extern precip_unit_t   UNIT_PRECIP;

float tempInUnit(float kelvin);
const char *tempUnitText();
const char *tempDegree();   // "\260"; nothing for kelvin

float speedInUnit(float ms);
const char *speedUnitText();
String speedText(float ms); // "12 mph"

float pressureInUnit(float hPa);
const char *pressureUnitText();

float distanceInUnit(float metres);
const char *distanceUnitText();
float distanceFar();        // from here on it is "more than"

bool  dailyAmounts();       // false: the days show the chance
float precipInUnit(float mm);
const char *precipUnitText();
int   precipDecimals();     // of a day's amount

/* The settings by name, as config.json's "units" has them: UNIT_KEYS are its
 * keys ("temperature", ...). unitName() is the one in use ("fahrenheit");
 * setUnit() changes it, or returns false for a name it does not know;
 * buildUnitName() is what the firmware was built with.
 */
constexpr int UNIT_KEY_COUNT = 5;
extern const char *const UNIT_KEYS[UNIT_KEY_COUNT];
const char *unitName(int key);
const char *buildUnitName(int key);
bool unitKnown(int key, const char *name);
bool setUnit(int key, const char *name);

#endif
