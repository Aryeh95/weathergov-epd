/* Display helper utility declarations for esp32-weather-epd.
 * Copyright (C) 2022-2026  Luke Marzen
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

#ifndef __DISPLAY_UTILS_H__
#define __DISPLAY_UTILS_H__

#include <vector>
#include <time.h>
#include "api_response.h"

enum alert_category {
  NOT_FOUND = -1,
  SMOG,
  SMOKE,
  FOG,
  METEOR,
  NUCLEAR,
  BIOHAZARD,
  EARTHQUAKE,
  FIRE,
  HEAT,
  WINTER,
  TSUNAMI,
  LIGHTNING,
  SANDSTORM,
  FLOOD,
  VOLCANO,
  AIR_QUALITY,
  TORNADO,
  SMALL_CRAFT_ADVISORY,
  GALE_WARNING,
  STORM_WARNING,
  HURRICANE_WARNING,
  HURRICANE,
  DUST,
  STRONG_WIND
};

uint32_t readBatteryVoltage();
uint32_t calcBatPercent(uint32_t v, uint32_t minv, uint32_t maxv);
const uint8_t *getBatBitmap24(uint32_t batPercent);
void getDateStr(String &s, tm *timeInfo);
void getRefreshTimeStr(String &s, bool timeSuccess, tm *timeInfo);
void toTitleCase(String &text);
void truncateExtraAlertInfo(String &text);
int alertColorSeverity(const String &event);
int alertColorSeverity(const owm_alerts_t &alert);
void filterAlerts(std::vector<owm_alerts_t> &resp, int *ignore_list,
                  int max_alerts = 2);
const char *getUVIdesc(unsigned int uvi);
/* Heat stress as the Israel Meteorological Service reports it: Zohar's
 * discomfort index (the mean of the dry- and wet-bulb temperatures) from the
 * temperature (C) and relative humidity (%), and its level 0-5 (none,
 * light, mild, moderate, heavy, extreme) on the IMS bands. NaN / -1 when the
 * inputs are unknown. Used when the source did not report its own.
 */
float heatStressIndex(float tempC, int humidity);
int heatStressLevel(float index);
float getAvgConc(const float pollutant[], int hours);
int getAQI(const owm_resp_air_pollution_t &p);
const char *getAQIdesc(int aqi);
const char *getWiFidesc(int rssi);
const uint8_t *getWiFiBitmap16(int rssi);
const uint8_t *getHourlyForecastBitmap32(const owm_hourly_t &hourly,
                                         const owm_daily_t  &today);
const uint8_t *getDailyForecastBitmap64(const owm_daily_t &daily);
const uint8_t *getDailyForecastBitmap48(const owm_daily_t &daily);
const uint8_t *getCurrentConditionsBitmap128(const owm_current_t &current);
const uint8_t *getHourlyForecastBitmap48(const owm_hourly_t &hourly);
const uint8_t *getPeriodBitmap48(const nws_period_t &p);
uint16_t getConditionsColor(int id, bool day, bool moon, bool cloudy,
                            bool windy);
#ifdef MULTICOLOR_DISPLAY
const uint8_t *getColorIcon168(const owm_current_t &current);
const uint8_t *getColorIconDaily(const owm_daily_t &daily, int size);
const uint8_t *getColorIcon32(const owm_hourly_t &hourly);
const uint8_t *getColorWidgetIcon(const char *name, int size);
#endif
uint16_t getHourlyForecastColor32(const owm_hourly_t &hourly);
uint16_t getDailyForecastColor64(const owm_daily_t &daily);
uint16_t getCurrentConditionsColor196(const owm_current_t &current);
const char *getMoonPhaseDesc(int phase);
const uint8_t *getMoonPhaseDithered(int phase, int size);
void setSunTimes(int64_t sunrise, int64_t sunset);
bool isCloudy(int clouds);
bool isWindy(float wind_speed, float wind_gust);
bool isDaytimeAt(int64_t t, bool fallback);
// A stretch of night on an hourly graph, in hours from its left edge.
struct night_span_t { float from, to; };
std::vector<night_span_t> nightSpans(const owm_hourly_t *hourly, int hours);
// The moment the page being drawn belongs to: now, unless the page is the
// last weather drawn again during an outage, which keeps its own time --
// its moon and its day or night icons included. 0 goes back to the clock.
void setPageTime(time_t when);
time_t pageTime();
uint16_t getUVIColor(unsigned int uvi);
uint16_t getAQIColor(int aqi, bool usScale);
const uint8_t *getCurrentConditionsBitmap196(const owm_current_t &current,
                                             const owm_daily_t   &today);
const uint8_t *getAlertBitmap32(const owm_alerts_t &alert);
const uint8_t *getAlertBitmap48(const owm_alerts_t &alert);
enum alert_category getAlertCategory(const owm_alerts_t &alert);
const uint8_t *getWindBitmap24(int windDeg);
const char *getCompassPointNotation(int windDeg);
const char *getHttpResponsePhrase(int code);
const char *getWifiStatusPhrase(wl_status_t status);
void printHeapUsage();
void disableBuiltinLED();
void idleSDCard();
bool waitBusyLightSleep(int16_t busyPin, uint8_t busyLevel, uint32_t timeoutMs,
                        const int16_t *holdPins, size_t holdCount);

#endif

