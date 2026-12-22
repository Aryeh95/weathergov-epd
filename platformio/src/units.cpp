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

#include <cmath>
#include <cstring>

#include "units.h"
#include "_locale.h"
#include "config.h"
#include "conversions.h"

#if defined(UNITS_TEMP_KELVIN)
static const temp_unit_t BUILD_TEMP = TEMP_KELVIN;
#elif defined(UNITS_TEMP_CELSIUS)
static const temp_unit_t BUILD_TEMP = TEMP_CELSIUS;
#else
static const temp_unit_t BUILD_TEMP = TEMP_FAHRENHEIT;
#endif
temp_unit_t UNIT_TEMP = BUILD_TEMP;

#if defined(UNITS_SPEED_METERSPERSECOND)
static const speed_unit_t BUILD_SPEED = SPEED_MS;
#elif defined(UNITS_SPEED_FEETPERSECOND)
static const speed_unit_t BUILD_SPEED = SPEED_FTS;
#elif defined(UNITS_SPEED_KILOMETERSPERHOUR)
static const speed_unit_t BUILD_SPEED = SPEED_KMH;
#elif defined(UNITS_SPEED_KNOTS)
static const speed_unit_t BUILD_SPEED = SPEED_KNOTS;
#elif defined(UNITS_SPEED_BEAUFORT)
static const speed_unit_t BUILD_SPEED = SPEED_BEAUFORT;
#else
static const speed_unit_t BUILD_SPEED = SPEED_MPH;
#endif
speed_unit_t UNIT_SPEED = BUILD_SPEED;

#if defined(UNITS_PRES_HECTOPASCALS)
static const pressure_unit_t BUILD_PRESSURE = PRES_HPA;
#elif defined(UNITS_PRES_PASCALS)
static const pressure_unit_t BUILD_PRESSURE = PRES_PA;
#elif defined(UNITS_PRES_MILLIMETERSOFMERCURY)
static const pressure_unit_t BUILD_PRESSURE = PRES_MMHG;
#elif defined(UNITS_PRES_INCHESOFMERCURY)
static const pressure_unit_t BUILD_PRESSURE = PRES_INHG;
#elif defined(UNITS_PRES_ATMOSPHERES)
static const pressure_unit_t BUILD_PRESSURE = PRES_ATM;
#elif defined(UNITS_PRES_GRAMSPERSQUARECENTIMETER)
static const pressure_unit_t BUILD_PRESSURE = PRES_GCM2;
#elif defined(UNITS_PRES_POUNDSPERSQUAREINCH)
static const pressure_unit_t BUILD_PRESSURE = PRES_PSI;
#else
static const pressure_unit_t BUILD_PRESSURE = PRES_MBAR;
#endif
pressure_unit_t UNIT_PRESSURE = BUILD_PRESSURE;

#if defined(UNITS_DIST_KILOMETERS)
static const distance_unit_t BUILD_DISTANCE = DIST_KM;
#else
static const distance_unit_t BUILD_DISTANCE = DIST_MILES;
#endif
distance_unit_t UNIT_DISTANCE = BUILD_DISTANCE;

#if defined(UNITS_DAILY_PRECIP_POP)
static const precip_unit_t BUILD_PRECIP = PRECIP_CHANCE;
#elif defined(UNITS_DAILY_PRECIP_MILLIMETERS)
static const precip_unit_t BUILD_PRECIP = PRECIP_MM;
#elif defined(UNITS_DAILY_PRECIP_CENTIMETERS)
static const precip_unit_t BUILD_PRECIP = PRECIP_CM;
#else
static const precip_unit_t BUILD_PRECIP = PRECIP_IN;
#endif
precip_unit_t UNIT_PRECIP = BUILD_PRECIP;

float tempInUnit(float kelvin)
{
  switch (UNIT_TEMP)
  {
  case TEMP_KELVIN:  return kelvin;
  case TEMP_CELSIUS: return kelvin_to_celsius(kelvin);
  default:           return kelvin_to_fahrenheit(kelvin);
  }
}

const char *tempUnitText()
{
  switch (UNIT_TEMP)
  {
  case TEMP_KELVIN:  return TXT_UNITS_TEMP_KELVIN;
  case TEMP_CELSIUS: return TXT_UNITS_TEMP_CELSIUS;
  default:           return TXT_UNITS_TEMP_FAHRENHEIT;
  }
}

const char *tempDegree()
{
  return UNIT_TEMP == TEMP_KELVIN ? "" : "\260";
}

float speedInUnit(float ms)
{
  switch (UNIT_SPEED)
  {
  case SPEED_MS:       return ms;
  case SPEED_FTS:      return meterspersecond_to_feetpersecond(ms);
  case SPEED_KMH:      return meterspersecond_to_kilometersperhour(ms);
  case SPEED_KNOTS:    return meterspersecond_to_knots(ms);
  case SPEED_BEAUFORT: return meterspersecond_to_beaufort(ms);
  default:             return meterspersecond_to_milesperhour(ms);
  }
}

const char *speedUnitText()
{
  switch (UNIT_SPEED)
  {
  case SPEED_MS:       return TXT_UNITS_SPEED_METERSPERSECOND;
  case SPEED_FTS:      return TXT_UNITS_SPEED_FEETPERSECOND;
  case SPEED_KMH:      return TXT_UNITS_SPEED_KILOMETERSPERHOUR;
  case SPEED_KNOTS:    return TXT_UNITS_SPEED_KNOTS;
  case SPEED_BEAUFORT: return TXT_UNITS_SPEED_BEAUFORT;
  default:             return TXT_UNITS_SPEED_MILESPERHOUR;
  }
}

String speedText(float ms)
{
  return String(static_cast<int>(std::lround(speedInUnit(ms)))) + " "
         + speedUnitText();
}

float pressureInUnit(float hPa)
{
  switch (UNIT_PRESSURE)
  {
  case PRES_HPA:  return hPa;
  case PRES_PA:   return hectopascals_to_pascals(hPa);
  case PRES_MMHG: return hectopascals_to_millimetersofmercury(hPa);
  case PRES_INHG: return hectopascals_to_inchesofmercury(hPa);
  case PRES_ATM:  return hectopascals_to_atmospheres(hPa);
  case PRES_GCM2: return hectopascals_to_gramspersquarecentimeter(hPa);
  case PRES_PSI:  return hectopascals_to_poundspersquareinch(hPa);
  default:        return hectopascals_to_millibars(hPa);
  }
}

const char *pressureUnitText()
{
  switch (UNIT_PRESSURE)
  {
  case PRES_HPA:  return TXT_UNITS_PRES_HECTOPASCALS;
  case PRES_PA:   return TXT_UNITS_PRES_PASCALS;
  case PRES_MMHG: return TXT_UNITS_PRES_MILLIMETERSOFMERCURY;
  case PRES_INHG: return TXT_UNITS_PRES_INCHESOFMERCURY;
  case PRES_ATM:  return TXT_UNITS_PRES_ATMOSPHERES;
  case PRES_GCM2: return TXT_UNITS_PRES_GRAMSPERSQUARECENTIMETER;
  case PRES_PSI:  return TXT_UNITS_PRES_POUNDSPERSQUAREINCH;
  default:        return TXT_UNITS_PRES_MILLIBARS;
  }
}

float distanceInUnit(float metres)
{
  return UNIT_DISTANCE == DIST_KM ? meters_to_kilometers(metres)
                                  : meters_to_miles(metres);
}

const char *distanceUnitText()
{
  return UNIT_DISTANCE == DIST_KM ? TXT_UNITS_DIST_KILOMETERS
                                  : TXT_UNITS_DIST_MILES;
}

float distanceFar()
{
  return UNIT_DISTANCE == DIST_KM ? 10.0f : 6.0f;
}

bool dailyAmounts()
{
  return UNIT_PRECIP != PRECIP_CHANCE;
}

// The hours of a build that shows the days' chance still have amounts: in
// inches beside fahrenheit, millimetres otherwise.
static precip_unit_t amountUnit()
{
  if (UNIT_PRECIP != PRECIP_CHANCE) return UNIT_PRECIP;
  return UNIT_TEMP == TEMP_FAHRENHEIT ? PRECIP_IN : PRECIP_MM;
}

float precipInUnit(float mm)
{
  switch (amountUnit())
  {
  case PRECIP_CM: return millimeters_to_centimeters(mm);
  case PRECIP_IN: return millimeters_to_inches(mm);
  default:        return mm;
  }
}

const char *precipUnitText()
{
  switch (amountUnit())
  {
  case PRECIP_CM: return TXT_UNITS_PRECIP_CENTIMETERS;
  case PRECIP_IN: return TXT_UNITS_PRECIP_INCHES;
  default:        return TXT_UNITS_PRECIP_MILLIMETERS;
  }
}

int precipDecimals()
{
  return amountUnit() == PRECIP_MM ? 0 : 1;
}

const char *const UNIT_KEYS[UNIT_KEY_COUNT] = {
  "temperature", "wind", "pressure", "distance", "precipitation"};

// The names of each key's units, in the order of its enum.
static const char *const NAMES[UNIT_KEY_COUNT][9] = {
  {"kelvin", "celsius", "fahrenheit", nullptr},
  {"m/s", "ft/s", "km/h", "mph", "knots", "beaufort", nullptr},
  {"hPa", "Pa", "mmHg", "inHg", "mbar", "atm", "g/cm2", "psi", nullptr},
  {"km", "miles", nullptr},
  {"chance", "mm", "cm", "in", nullptr},
};

static int nameIndex(int key, const char *name)
{
  for (int i = 0; name && NAMES[key][i]; ++i)
  {
    if (strcmp(name, NAMES[key][i]) == 0) return i;
  }
  return -1;
}

const char *unitName(int key)
{
  const int used[UNIT_KEY_COUNT] = {UNIT_TEMP, UNIT_SPEED, UNIT_PRESSURE,
                                    UNIT_DISTANCE, UNIT_PRECIP};
  return NAMES[key][used[key]];
}

const char *buildUnitName(int key)
{
  const int built[UNIT_KEY_COUNT] = {BUILD_TEMP, BUILD_SPEED, BUILD_PRESSURE,
                                     BUILD_DISTANCE, BUILD_PRECIP};
  return NAMES[key][built[key]];
}

bool unitKnown(int key, const char *name)
{
  return nameIndex(key, name) >= 0;
}

bool setUnit(int key, const char *name)
{
  const int i = nameIndex(key, name);
  if (i < 0) return false;
  switch (key)
  {
  case 0: UNIT_TEMP     = static_cast<temp_unit_t>(i);     break;
  case 1: UNIT_SPEED    = static_cast<speed_unit_t>(i);    break;
  case 2: UNIT_PRESSURE = static_cast<pressure_unit_t>(i); break;
  case 3: UNIT_DISTANCE = static_cast<distance_unit_t>(i); break;
  case 4: UNIT_PRECIP   = static_cast<precip_unit_t>(i);   break;
  }
  return true;
}
