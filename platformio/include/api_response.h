/* API response deserialization declarations for esp32-weather-epd.
 * Copyright (C) 2022-2025  Luke Marzen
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

#ifndef __API_RESPONSE_H__
#define __API_RESPONSE_H__

#include <cstdint>
#include <vector>
#include <Arduino.h>
#include <ArduinoJson.h>
#include "precip.h"
#include <HTTPClient.h>
#include <WiFi.h>

#define OWM_NUM_HOURLY        48 // number of hourly forecast periods retained
#define OWM_NUM_DAILY           7 // weather.gov's 12-hour period forecast covers 7 days
#define OWM_NUM_ALERTS          8 // weather.gov does not specify a limit, but if you need more alerts you are probably doomed.
#define OWM_NUM_AIR_POLLUTION 24 // hourly pollutant concentrations, used for rolling-average AQI calculations

typedef struct owm_weather
{
  int     id;               // Weather condition id (approximated from weather.gov's icon code)
  String  main;             // unused, reserved
  String  description;      // unused, reserved
  String  icon;             // "d" if daytime, "n" if nighttime
} owm_weather_t;

/*
 * Units – default: kelvin, metric: Celsius, imperial: Fahrenheit.
 */
typedef struct owm_temp
{
  float   morn;             // unused, reserved
  float   day;               // unused, reserved
  float   eve;               // unused, reserved
  float   night;             // unused, reserved
  float   min;              // Min daily temperature.
  float   max;              // Max daily temperature.
} owm_temp_t;

/*
 * This accounts for the human perception of weather. Units – default: kelvin, metric: Celsius, imperial: Fahrenheit.
 */
typedef struct owm_feels_like
{
  float   morn;             // unused, reserved
  float   day;               // unused, reserved
  float   eve;               // unused, reserved
  float   night;             // unused, reserved
} owm_owm_feels_like_t;

/*
 * Current weather conditions, assembled from the nearest NWS observation
 * station (falling back to the first hourly forecast period for any field
 * an automated station does not report).
 */
typedef struct owm_current
{
  int64_t dt;               // Current time, Unix, UTC
  int64_t sunrise;          // Sunrise time, Unix, UTC. Computed locally (see sun.h), weather.gov does not report it.
  int64_t sunset;           // Sunset time, Unix, UTC. Computed locally (see sun.h), weather.gov does not report it.
  float   temp;             // Temperature. Units - default: kelvin, metric: Celsius, imperial: Fahrenheit.
  float   feels_like;       // Apparent temperature (heat index or wind chill, when applicable). Units – default: kelvin, metric: Celsius, imperial: Fahrenheit.
  int     pressure;         // Atmospheric pressure on the sea level, hPa. 0 = not available
  int     humidity;         // Humidity, %
  float   dew_point;        // Atmospheric temperature (varying according to pressure and humidity) below which water droplets begin to condense and dew can form. Units – default: kelvin, metric: Celsius, imperial: Fahrenheit.
  int     clouds;           // Cloudiness, % (approximated from NWS sky cover category)
  float   uvi;              // Current UV index (from Open-Meteo). NAN = not available
  int     visibility;       // Average visibility, metres. -1 = not available
  float   wind_speed;       // Wind speed. Units – default: metre/sec, metric: metre/sec, imperial: miles/hour.
  float   wind_gust;        // (where available) Wind gust. Units – default: metre/sec, metric: metre/sec, imperial: miles/hour.
  int     wind_deg;         // Wind direction, degrees (meteorological)
  float   heat_stress;      // IMS discomfort index, when the source reports one (IMS); else 0 and computed on the device
  int     heat_stress_level;// IMS level 0-5 that goes with it; 0 when not reported
  owm_weather_t         weather;
} owm_current_t;

/*
 * Hourly forecast weather data, from weather.gov's gridpoint hourly forecast.
 */
typedef struct owm_hourly
{
  int64_t dt;               // Time of the forecasted data, unix, UTC
  float   temp;             // Temperature. Units - default: kelvin, metric: Celsius, imperial: Fahrenheit.
  float   feels_like;       // unused, reserved
  int     pressure;         // unused, reserved
  int     humidity;         // unused, reserved
  float   dew_point;        // Dew point, kelvin (NAN when NWS reports none for the hour). Drawn on the outlook graph when GRAPH_DEWPOINT is set.
  int     clouds;           // Cloudiness, % (approximated from NWS sky cover category)
  float   uvi;              // unused, reserved
  int     visibility;       // unused, reserved
  float   wind_speed;       // Wind speed. Units – default: metre/sec, metric: metre/sec, imperial: miles/hour.
  float   wind_gust;        // Wind gust. Units – default: metre/sec, metric: metre/sec, imperial: miles/hour.
  int     wind_deg;         // Wind direction, degrees (meteorological)
  float   pop;             // Probability of precipitation. The values of the parameter vary between 0 and 1, where 0 is equal to 0%, 1 is equal to 100%
  float   newSnowMm;        // Estimated new snowfall, never liquid equivalent
  float   precip;           // Liquid-equivalent precipitation in the hour, mm; NAN when the source has no amount for it (weather.gov: its gridpoint buckets, spread over the hours)
  float   heat_stress;      // IMS discomfort index for the hour (IMS source only, else 0)
  int     heat_stress_level;// IMS level 0-5 (IMS source only, else 0)
  owm_weather_t         weather;
} owm_hourly_t;

// Shared by the device and simulator. Inspect every hour, including
// the ones between the chart's three- or six-hour samples.
inline void hourlyAmounts(owm_hourly_t *hours, const std::vector<qpf_bucket_t> &qpf,
                          const std::vector<qpf_bucket_t> &snow)
{
  int64_t start[OWM_NUM_HOURLY];
  float pop[OWM_NUM_HOURLY], mm[OWM_NUM_HOURLY];
  PrecipPhase phase[OWM_NUM_HOURLY];
  int n = 0;
  while (n < OWM_NUM_HOURLY && hours[n].dt > 0)
  {
    start[n] = hours[n].dt;
    pop[n] = hours[n].pop;
    phase[n] = wetType(hours[n].weather.id);
    ++n;
  }
  spreadQpf(qpf, start, pop, n, mm, phase, &snow);
  for (int i = 0; i < n; ++i) hours[i].precip = mm[i];
  spreadSnow(snow, start, pop, phase, n, mm);
  for (int i = 0; i < n; ++i) hours[i].newSnowMm = mm[i];
}

/*
 * Daily forecast weather data, merged from weather.gov's day/night 12-hour
 * forecast periods.
 */
typedef struct owm_daily
{
  int64_t dt;               // Time of the forecasted data (start of this day's first period), Unix, UTC
  owm_temp_t            temp;
  owm_owm_feels_like_t  feels_like; // unused, reserved
  int     pressure;         // unused, reserved
  int     humidity;         // unused, reserved
  float   dew_point;        // unused, reserved
  int     clouds;           // Cloudiness, % (approximated from NWS sky cover category)
  float   uvi;              // unused, reserved
  int     visibility;       // unused, reserved
  float   wind_speed;       // Wind speed. Units – default: metre/sec, metric: metre/sec, imperial: miles/hour.
  float   wind_gust;        // Wind gust. Units – default: metre/sec, metric: metre/sec, imperial: miles/hour.
  int     wind_deg;         // Wind direction, degrees (meteorological)
  float   pop;              // Probability of precipitation. The values of the parameter vary between 0 and 1, where 0 is equal to 0%, 1 is equal to 100%
  float   rain;             // Liquid-equivalent precipitation for the day, mm (NaN = no source covered it). weather.gov QPF where it reaches, Open-Meteo beyond -- see precip_src.
  float   snow;             // Forecast new snowfall in mm, never water equivalent
  PrecipPhase phase;            // time-ordered evidence, Unknown if unavailable
  uint8_t precip_src;       // PRECIP_SRC_NONE / PRECIP_SRC_NWS / PRECIP_SRC_OPEN_METEO
  owm_weather_t         weather;
} owm_daily_t;

inline PrecipPhase dailyPhase(const owm_daily_t &d)
{
  return d.phase == PrecipPhase::Unknown ? wetType(d.weather.id) : d.phase;
}

inline int dailyIconId(const owm_daily_t &d)
{
  const PrecipPhase w = dailyPhase(d);
  if (changesType(w) || w == PrecipPhase::Mix) return 616;
  if (wetType(d.weather.id) == w) return d.weather.id;
  if (w == PrecipPhase::Rain) return 500;
  if (w == PrecipPhase::Snow) return 601;
  if (w == PrecipPhase::Ice) return 511;
  return d.weather.id;
}

inline float dailyAmountMm(const owm_daily_t &d, bool labeled = false)
{
  return displayAmount(dailyPhase(d), d.rain, d.snow, labeled);
}

/*
 * weather.gov's forecast in words: its 12-hour periods ("Tonight",
 * "Saturday", ...), the first NWS_NUM_PERIODS of them. Filled by
 * deserializeNWSForecastDaily; empty with another forecast source.
 */
#define NWS_NUM_PERIODS 6
typedef struct nws_period
{
  String        name;       // "This Afternoon", "Saturday Night", ...
  bool          day;        // a daytime period: its temperature is a high
  float         temp;       // Kelvin
  int           clouds;     // estimated from the icon, as for the days
  String        text;       // detailedForecast
  owm_weather_t weather;    // from the icon, as for the days
} nws_period_t;
extern std::vector<nws_period_t> NWS_PERIODS;

/*
 * Active weather alerts, from weather.gov's CAP alert feed.
 */
typedef struct owm_alerts
{
  String  sender_name;      // unused, reserved
  String  event;            // Alert event name
  int64_t start;            // Date and time the alert became effective, Unix, UTC
  int64_t end;               // Date and time the alert expires, Unix, UTC
  String  description;      // unused, reserved
  String  tags;              // lowercased copy of event, used to deduplicate alerts of the same type
} owm_alerts_t;

/*
 * Coordinates from the specified location (latitude, longitude)
 */
typedef struct owm_coord
{
  float   lat;
  float   lon;
} owm_coord_t;

typedef struct owm_components
{
  float   co[OWM_NUM_AIR_POLLUTION];    // Concentration of CO (Carbon monoxide), μg/m^3
  float   no[OWM_NUM_AIR_POLLUTION];    // unused (not provided by Open-Meteo), always 0
  float   no2[OWM_NUM_AIR_POLLUTION];   // Concentration of NO2 (Nitrogen dioxide), μg/m^3
  float   o3[OWM_NUM_AIR_POLLUTION];    // Concentration of O3 (Ozone), μg/m^3
  float   so2[OWM_NUM_AIR_POLLUTION];   // Concentration of SO2 (Sulphur dioxide), μg/m^3
  float   pm2_5[OWM_NUM_AIR_POLLUTION]; // Concentration of PM2.5 (Fine particles matter), μg/m^3
  float   pm10[OWM_NUM_AIR_POLLUTION];  // Concentration of PM10 (Coarse particulate matter), μg/m^3
  float   nh3[OWM_NUM_AIR_POLLUTION];   // unused (not provided by Open-Meteo), always 0
} owm_components_t;

/*
 * Air quality data. us_aqi holds the official US EPA AQI from AirNow
 * (airnow.gov) when an API key is configured and a nearby monitor reported;
 * otherwise -1 and the AQI is computed from Open-Meteo's hourly pollutant
 * concentrations instead.
 */
typedef struct owm_resp_air_pollution
{
  owm_coord_t      coord;   // unused, reserved
  int              main_aqi[OWM_NUM_AIR_POLLUTION]; // unused, reserved
  owm_components_t components;
  int64_t          dt[OWM_NUM_AIR_POLLUTION];       // unused, reserved
  int              us_aqi;  // official US EPA AQI from AirNow, -1 if unavailable
  bool             valid;   // the concentrations above were fetched and enough of them are real readings
  bool             il_valid; // il_index holds the Israel Ministry of Environmental Protection's index for the nearest station
  int              il_index; // Israel's air quality index: 100 best; 51-100 good (green), 0-50 medium (yellow), -1..-200 low (red), below -200 very low (brown)
} owm_resp_air_pollution_t;

DeserializationError deserializeNWSPoints(WiFiClient &json, String &forecastUrl,
                                          String &forecastHourlyUrl);
DeserializationError deserializeNWSForecastDaily(WiFiClient &json,
                                                 owm_daily_t *daily);
DeserializationError deserializeNWSForecastHourly(WiFiClient &json,
                                                  owm_hourly_t *hourly, owm_daily_t *daily = nullptr);
/* Pressure, visibility and sky cover from Open-Meteo's `current` block, used
 * to fill fields a forecast provider's own current-conditions feed lacks (IMS
 * now_analysis has neither pressure nor visibility, and its weather_code is
 * copied from the forecast rather than observed). pressure 0 / visibility -1 /
 * clouds -1 / weather.id 0 mean "not available".
 */
typedef struct {
  int           pressure;    // hPa
  int           visibility;  // m
  int           clouds;      // % (-1 when unavailable)
  owm_weather_t weather;     // condition (id 0 when unavailable)
} om_gaps_t;

DeserializationError deserializeOpenMeteoCurrent(WiFiClient &json,
                                                 const owm_hourly_t &fallback,
                                                 owm_current_t &current,
                                                 om_daily_precip_t &omDaily,
                                                 bool wantCurrent = true,
                                                 om_gaps_t *gaps = nullptr);
/* Open-Meteo's forecast (/v1/forecast?hourly=...&daily=...), the
 * "open-meteo" FORECAST_SOURCE: 48 hours from the current hour and seven
 * local days, with WMO weather codes mapped to condition ids.
 */
DeserializationError deserializeOpenMeteoForecast(WiFiClient &json,
                                                  owm_hourly_t *hourly,
                                                  owm_daily_t *daily);
DeserializationError deserializeGoogleCurrent(WiFiClient &json,
                                              const owm_hourly_t &fallback,
                                              owm_current_t &current);
DeserializationError deserializeNWSGridpointQPF(WiFiClient &json,
                                                std::vector<qpf_bucket_t> &qpf,
                                                grid_series_t *series = nullptr,
                                                std::vector<qpf_bucket_t> *snow = nullptr);
void fillCurrentFromFallback(const owm_hourly_t &fallback, owm_current_t &current);

/* Israel Meteorological Service (ims.gov.il): the public JSON feeds behind
 * its site and app. Locations are picked by id (lid); each belongs to a
 * warning region (rid). All times in the replies are Israel local time.
 */
DeserializationError deserializeIMSLocations(WiFiClient &json, double lat,
                                             double lon, int wantLid,
                                             int &lid, int &rid, String &name);
DeserializationError deserializeIMSForecast(WiFiClient &json,
                                            owm_hourly_t *hourly,
                                            owm_daily_t *daily);
DeserializationError deserializeIMSCurrent(WiFiClient &json, int lid,
                                           const owm_hourly_t &fallback,
                                           owm_current_t &current);
DeserializationError deserializeIMSAlerts(WiFiClient &json, int rid,
                                          std::vector<owm_alerts_t> &alerts);
DeserializationError deserializeNWSAlerts(WiFiClient &json,
                                          std::vector<owm_alerts_t> &alerts);
DeserializationError deserializeAirQuality(WiFiClient &json,
                                           owm_resp_air_pollution_t &r,
                                           float &uvi);
DeserializationError deserializeAirNow(WiFiClient &json, int &aqi);

/* Israel Ministry of Environmental Protection (air.sviva.gov.il), the
 * national monitoring network. The regions list (~900 KB, every station
 * with its coordinates) picks the active stations around (lat, lon); the
 * latest-index list (~170 KB, one row per station) gives their current
 * Israeli index, of which the worst is shown -- one station rarely
 * measures everything (Netanya's nearest has no ozone monitor, and ozone
 * is what spoils a summer afternoon), so the area's reading is the lowest
 * index among its stations, as the Ministry's own regional forecast
 * speaks. Both are filtered down to a few fields while streaming.
 */
DeserializationError deserializeSvivaStations(WiFiClient &json, double lat,
                                              double lon,
                                              std::vector<int> &stationIds);
DeserializationError deserializeSvivaIndex(WiFiClient &json,
                                           const std::vector<int> &stationIds,
                                           bool &found, int &index);

/* Pollen forecast (Google Pollen API). Universal Pollen Index per type,
 * 0-5 (0 also covers out-of-season/no-data); max_upi is the highest of
 * the three, -1 when the fetch failed or no key is configured.
 */
typedef struct pollen_info
{
  int tree;
  int grass;
  int weed;
  int max_upi;
} pollen_info_t;
DeserializationError deserializePollen(WiFiClient &json,
                                       pollen_info_t &pollen);

#endif
