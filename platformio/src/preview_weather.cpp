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

#include <algorithm>
#include <cmath>
#include <memory>
#include <new>
#include <Arduino.h>
#include <Preferences.h>
#include <aqi.h>

#include "preview_weather.h"
#include "alert_times.h"
#include "_locale.h"
#include "config.h"
#include "conversions.h"
#include "diag.h"
#include "display_utils.h"
#include "history.h"
#include "renderer.h"
#include "snapshot.h"
#include "sun.h"
#include "text426.h"
#include "units.h"

namespace
{

// Chip colours, as the page's list has them (portal.html, RISK).
enum { PLAIN, GREEN, YELLOW, AMBER, RED, PURPLE, MAROON };

/* The locale tables and the degree sign may hold single-byte characters;
 * JSON has to be UTF-8. Valid sequences pass, any other byte above 127 is
 * read as Latin-1.
 */
String utf8(const String &s)
{
  String out;
  out.reserve(s.length() + 4);
  const size_t n = s.length();
  for (size_t i = 0; i < n; )
  {
    const uint8_t c = s[i];
    const size_t len = c < 0x80 ? 1 : (c >= 0xC2 && c < 0xE0) ? 2
                     : (c >= 0xE0 && c < 0xF0) ? 3
                     : (c >= 0xF0 && c < 0xF5) ? 4 : 0;
    bool valid = len > 0 && i + len <= n;
    for (size_t k = 1; valid && k < len; ++k)
    {
      valid = (static_cast<uint8_t>(s[i + k]) & 0xC0) == 0x80;
    }
    if (valid)
    {
      for (size_t k = 0; k < len; ++k) out += s[i + k];
      i += len;
      continue;
    }
    out += static_cast<char>(0xC0 | (c >> 6));
    out += static_cast<char>(0x80 | (c & 0x3F));
    ++i;
  }
  return out;
}

String tempText(float kelvin, int decimals = 0)
{
  if (std::isnan(kelvin)) return "--";
  const float t = tempInUnit(kelvin);
  return (decimals ? String(std::round(t * 10) / 10.0f, 1)
                   : String(static_cast<int>(std::lround(t)))) + "°";
}

String pressure(int hPa)
{
  if (hPa <= 0) return "--";
  switch (UNIT_PRESSURE)
  {
  case PRES_INHG:
    return String(pressureInUnit(hPa), 1) + " " + pressureUnitText();
  case PRES_MMHG:
  case PRES_MBAR:
    return String(static_cast<int>(std::lround(pressureInUnit(hPa)))) + " "
           + pressureUnitText();
  default: // (pascals, atmospheres and the rest: hectopascals here)
    return String(hPa) + " " + TXT_UNITS_PRES_HECTOPASCALS;
  }
}

String visibility(int metres)
{
  if (metres < 0) return "--";
  const float d = distanceInUnit(metres);
  const String n = d < 1.95f ? String(d, 1)
                             : String(static_cast<int>(std::lround(d)));
  return (d >= distanceFar() ? String(TXT_MORE_THAN) : String()) + n + " " + distanceUnitText();
}

#ifndef DISP_7C_709
// A day's amount as the forecast row writes it; empty on a dry day.
String amount(float mm)
{
  if (std::isnan(mm) || mm <= 0 || !dailyAmounts()) return "";
  const float v = precipInUnit(mm);
  const int decimals = precipDecimals();
  const float scale = decimals ? 10 : 1;
  const float r = std::round(v * scale) / scale;
  const String n = r <= 0 ? String(decimals ? "<0.1" : "<1")
                          : String(r, static_cast<unsigned int>(decimals));
  return n + " " + precipUnitText();
}

#endif

// The page draws a handful of simple pictures; the nearest one to what
// getColorConditionsIcon() (display_utils.cpp) picks.
const char *icon(int id, bool day)
{
  if (id == 511 || (id >= 600 && id < 700)) return "snow";
  if (id >= 200 && id < 600) return "rain";
  if (id == 800) return day ? "clear" : "night";
  if (id == 801 || id == 802) return day ? "partly" : "night";
  if (id == 803 && day) return "partly";
  return "cloud";
}

#ifndef DISP_7C_709
String condition(const owm_weather_t &w)
{
  if (!w.description.isEmpty() || LC_RTL) return w.description;
  const int id = w.id;
  if (id >= 200 && id < 300) return "Thunderstorms";
  if (id >= 300 && id < 400) return "Drizzle";
  if (id == 511) return "Freezing rain";
  if (id >= 500 && id < 600) return "Rain";
  if (id >= 600 && id < 700) return "Snow";
  if (id == 741) return "Fog";
  if (id == 800) return "Clear";
  if (id == 801) return "Few clouds";
  if (id == 802) return "Partly cloudy";
  if (id == 803) return "Mostly cloudy";
  if (id == 804) return "Overcast";
  return "";
}
#endif

tm localAt(int64_t t)
{
  const time_t when = static_cast<time_t>(t);
  tm local = {};
  localtime_r(&when, &local);
  return local;
}

int minutesOf(int64_t t)
{
  const tm local = localAt(t);
  return local.tm_hour * 60 + local.tm_min;
}

void setNumber(JsonArray a, float v, int decimals = 0)
{
  if (!std::isfinite(v)) { a.add(nullptr); return; }
  const float scale = decimals ? 10 : 1;
  const float r = std::round(v * scale) / scale;
  if (decimals) a.add(r);
  else a.add(static_cast<int>(r));
}

void chip(JsonObject chips, const char *key, const String &value,
          const String &text, int risk, const String &brief = "")
{
  JsonArray a = chips[key].to<JsonArray>();
  a.add(utf8(value));
  a.add(utf8(text));
  a.add(risk);
  if (!brief.isEmpty()) a.add(utf8(brief)); // for where the text is too long
}

int alertLevel(const owm_alerts_t &alert)
{
  const int known = alertColorSeverity(alert);
  if (known > 0) return known;
  String event = alert.event;
  event.toLowerCase();
  if (event.indexOf("warning") >= 0 || event.indexOf("emergency") >= 0
      || event.indexOf("evacuation") >= 0) return 3;
  return event.indexOf("watch") >= 0 ? 2 : 1;
}

// Everything the snapshot holds. Large for the stack, so on the heap.
struct Weather
{
  owm_current_t current = {};
  owm_hourly_t hourly[OWM_NUM_HOURLY] = {};
  owm_daily_t daily[OWM_NUM_DAILY] = {};
  std::vector<owm_alerts_t> alerts;
  owm_resp_air_pollution_t air = {};
  snapshot_meta_t meta = {};
};

void airQuality(const owm_resp_air_pollution_t &air, JsonObject chips)
{
  static const int BAND[6] = {GREEN, YELLOW, AMBER, RED, PURPLE, MAROON};
  if (air.us_aqi < 0 && air.il_valid)
  {
    static const int IL[4] = {GREEN, YELLOW, RED, MAROON};
    const int il = air.il_index;
    const int band = (il > 50) ? 0 : (il >= 0) ? 1 : (il >= -200) ? 2 : 3;
    chip(chips, "air_quality", String(il), TXT_IL_AQI[band], IL[band]);
    return;
  }
  if (air.us_aqi < 0 && !air.valid) return;
  const owm_components_t &c = air.components;
  const bool airNow = air.us_aqi >= 0;
  const int aqi = airNow ? air.us_aqi
                : calc_aqi(AQI_SCALE, c.co, c.nh3, c.no, c.no2, c.o3, NULL,
                           c.so2, c.pm10, c.pm2_5);
  const int most = airNow ? UNITED_STATES_AQI_MAX : aqi_scale_max(AQI_SCALE);
  const int band = aqi <= 50 ? 0 : aqi <= 100 ? 1 : aqi <= 150 ? 2
                 : aqi <= 200 ? 3 : aqi <= 300 ? 4 : 5;
  const bool us = airNow || AQI_SCALE == UNITED_STATES_AQI;
  chip(chips, "air_quality",
       aqi > most ? String(TXT_MORE_THAN) + String(most) : String(aqi),
       airNow ? united_states_aqi_desc(aqi) : aqi_desc(AQI_SCALE, aqi),
       us ? BAND[band] : static_cast<int>(PLAIN),
       us ? UNITED_STATES_AQI_SHORT_TXT[band] : "");
}

} // namespace

void previewWeatherToJson(JsonDocument &doc)
{
  Preferences store;
  store.begin(NVS_NAMESPACE, true);
  const int64_t shown = store.getLong64("screenTime", 0);
  store.end();
  std::unique_ptr<Weather> w(new (std::nothrow) Weather);
  // Only the weather that was on the screen: a file left from an earlier
  // page is not it (see loadDisplayedWeather() in main.cpp).
  if (!w || shown <= 0
      || !snapshotLoad(w->current, w->hourly, w->daily, w->alerts, w->air, w->meta)
      || w->meta.when != shown)
  {
    return;
  }
  const owm_current_t &now = w->current;
  const snapshot_meta_t &meta = w->meta;

  setenv("TZ", TIMEZONE, 1);
  tzset();
  setSunTimes(now.sunrise, now.sunset);

  doc["when"] = meta.when;
  doc["time"] = minutesOf(meta.when);
  doc["date"] = utf8(meta.date);

  // The battery as it is now: the reading of the wake that opened the page.
  const uint32_t mv = wakeDiag.batteryMv;
  if (mv >= 1000)
  {
    doc["battery"] = calcBatPercent(mv, MIN_BATTERY_VOLTAGE, MAX_BATTERY_VOLTAGE);
    store.begin(NVS_NAMESPACE, true);
    historyLoad(static_cast<time_t>(meta.when), mv, store);
    store.end();
    if (historyBatteryDaysLeft() >= 0) doc["days_left"] = historyBatteryDaysLeft();
  }

  JsonObject c = doc["now"].to<JsonObject>();
  c["t"] = static_cast<int>(std::lround(tempInUnit(now.temp)));
  c["unit"] = utf8(tempUnitText());
  c["feels"] = utf8(String(TXT_FEELS_LIKE) + " " + tempText(now.feels_like));
  c["hi"] = tempText(w->daily[0].temp.max);
  c["lo"] = tempText(w->daily[0].temp.min);
  const bool day = isDaytimeAt(meta.when, now.weather.icon.endsWith("d"));
#ifdef DISP_7C_709
  c["day"] = day;
  c["text"] = utf8(condition709(now, day));
  c["id"] = now.weather.id;
  const int span = std::min(std::max(HOURLY_GRAPH_MAX, 8), OWM_NUM_HOURLY);
  const char *about;
  doc["summary"] = utf8(outlook709(w->hourly, span, about));
  doc["summary_hours"] = span;
  doc["summary_icon"] = about;
#else
  c["text"] = utf8(condition(now.weather));
#endif
  c["icon"] = icon(now.weather.id, day);
  if (now.sunrise > 0) c["sunrise"] = minutesOf(now.sunrise);
  if (now.sunset > 0) c["sunset"] = minutesOf(now.sunset);

  // [temperature, dew point, chance of rain, wind, feels like, hour, icon]
  JsonArray hours = doc["hours"].to<JsonArray>();
  for (const owm_hourly_t &h : w->hourly)
  {
    if (h.dt <= 0 || std::isnan(h.temp)) break;
    JsonArray a = hours.add<JsonArray>();
    setNumber(a, tempInUnit(h.temp), 1);
    setNumber(a, tempInUnit(h.dew_point), 1);
    setNumber(a, h.pop * 100);
    setNumber(a, speedInUnit(h.wind_speed));
    // 0 kelvin: this source has none
    setNumber(a, h.feels_like > 0 ? tempInUnit(h.feels_like) : NAN, 1);
    a.add(localAt(h.dt).tm_hour);
    a.add(icon(h.weather.id, isDaytimeAt(h.dt, h.weather.icon.endsWith("d"))));
#ifdef DISP_7C_709
    // Extra columns used by the browser's hourly matrix, in display units.
    a.add(h.clouds);
    a.add(h.wind_deg);
    setNumber(a, h.wind_gust > 0 ? speedInUnit(h.wind_gust) : NAN);
    a.add(utf8(hourlyAmount709(h)));
    a.add(h.weather.id);
#endif
  }
  doc["wind_unit"] = utf8(speedUnitText());

  // [name, high, low, chance of rain, amount, icon, words (7.09in only)];
  // null: not forecast
  JsonArray days = doc["days"].to<JsonArray>();
  const int firstDay = localAt(meta.when).tm_wday;
  for (int i = 0; i < OWM_NUM_DAILY; ++i)
  {
    const owm_daily_t &d = w->daily[i];
    if (d.dt <= 0 || std::isnan(d.temp.max)) { days.add(nullptr); continue; }
    const int wday = (firstDay + i) % 7;
    String name = LC_RTL ? LC_DAY[wday] : LC_ABDAY[wday];
    if (LC_RTL && name.indexOf(' ') > 0) name = name.substring(name.indexOf(' ') + 1);
    JsonArray a = days.add<JsonArray>();
    a.add(utf8(name));
    setNumber(a, tempInUnit(d.temp.max));
    setNumber(a, tempInUnit(d.temp.min));
    setNumber(a, d.pop * 100);
#ifdef DISP_7C_709
    const day_look709_t look = dayLook709(d, w->hourly);
    a.add(utf8(look.amount));
    a.add(icon(look.id, true));
    a.add(utf8(look.words));
#else
    String fall = amount(dailyAmountMm(d));
    if (fall.isEmpty() && dailyPhase(d) != PrecipPhase::Unknown && dailyPhase(d) != PrecipPhase::Rain && d.pop > 0)
      fall = String(static_cast<int>(lroundf(d.pop * 100))) + "%";
    a.add(utf8(fall));
    a.add(icon(dailyIconId(d), true));
#endif
  }

  // [name, minutes it ends at (null: open), its weekday where needed, level],
  // and for one still to come the minutes it starts at and that weekday
  JsonArray alerts = doc["alerts"].to<JsonArray>();
#if DISPLAY_ALERTS
  if (meta.alertsUnavailable) doc["no_alert_data"] = true;
  int ignored[OWM_NUM_ALERTS] = {};
  filterAlerts(w->alerts, ignored, OWM_NUM_ALERTS);
  for (int level = 3; level >= 1; --level)
  {
    for (size_t i = 0; i < w->alerts.size() && i < OWM_NUM_ALERTS; ++i)
    {
      owm_alerts_t &x = w->alerts[i];
      if (ignored[i] || (x.end && x.end <= meta.when) || alertLevel(x) != level) continue;
      JsonArray a = alerts.add<JsonArray>();
      String name = x.event;
      toTitleCase(name);
      a.add(utf8(name));
      const AlertTimes when = alertTimes(x.start, x.end, meta.when);
      const auto add = [&](time_t t, bool day) {
        const tm at = localAt(t);
        a.add(at.tm_hour * 60 + at.tm_min);
        a.add(day ? utf8(LC_ABDAY[at.tm_wday]) : String());
      };
      if (x.end > 0)
      {
        add(x.end, when.endDay);
      }
      else
      {
        a.add(nullptr);
        a.add("");
      }
      a.add(level);
      if (when.ahead) add(x.start, when.startDay);
    }
  }
#endif

  const float inK = std::isnan(meta.inTemp) ? NAN : celsius_to_kelvin(meta.inTemp);
  const int decimals = UNIT_TEMP == TEMP_FAHRENHEIT ? 0 : 1;
  const String inHum = std::isnan(meta.inHumidity) ? String("--")
                     : String(static_cast<int>(std::lround(meta.inHumidity))) + "%";
  int lit = 0;
  const int phase = calcMoonPhase(meta.when, &lit);

  JsonObject v = doc["values"].to<JsonObject>();
  v["humidity"] = String(now.humidity) + "%";
  v["dewpoint"] = tempText(now.dew_point, decimals);
  v["wind"] = utf8(speedText(now.wind_speed));
  v["pressure"] = utf8(pressure(now.pressure));
  v["visibility"] = utf8(visibility(now.visibility));
  v["moon_phase"] = String(lit) + "%";
  v["intemp"] = tempText(inK, decimals);
  v["inhumidity"] = inHum;
  doc["moon"][0] = moonPhaseFraction(meta.when);
  doc["moon"][1] = utf8(getMoonPhaseDesc(phase));

  // The second line of the 4.26in layout's tiles.
  JsonObject sub = doc["subs"].to<JsonObject>();
  String wind = getCompassPointNotation(now.wind_deg);
  if (now.wind_gust > now.wind_speed + 0.5f)
  {
    wind += String(" · ") + TXT_GUSTS + " "
          + String(static_cast<int>(std::lround(speedInUnit(now.wind_gust))));
  }
  sub["wind"] = utf8(wind);
  sub["indoor"] = inHum + " " + utf8(TXT_HUMIDITY);

  JsonObject chips = doc["chips"].to<JsonObject>();
  if (!std::isnan(now.uvi))
  {
    const unsigned int uvi = static_cast<unsigned int>(
                             std::max(std::round(now.uvi), 0.0f));
    chip(chips, "uvi", String(uvi), getUVIdesc(uvi),
         uvi <= 2 ? GREEN : uvi <= 5 ? YELLOW : uvi <= 7 ? AMBER
                  : uvi <= 10 ? RED : PURPLE);
  }
  airQuality(w->air, chips);
  const int upi = meta.pollen.max_upi;
  if (upi >= 0)
  {
    chip(chips, "pollen", String(upi),
         upi <= 2 ? TXT_UV_LOW : upi == 3 ? TXT_UV_MODERATE
                  : upi == 4 ? TXT_UV_HIGH : TXT_UV_VERY_HIGH,
         upi <= 2 ? GREEN : upi == 3 ? AMBER : RED);
  }
  const bool given = now.heat_stress > 0 && now.heat_stress_level >= 0;
  const float index = given ? now.heat_stress
                    : heatStressIndex(kelvin_to_celsius(now.temp), now.humidity);
  const int level = given ? std::min(now.heat_stress_level, 5) : heatStressLevel(index);
  if (level >= 0)
  {
    static const int HEAT[6] = {GREEN, YELLOW, AMBER, RED, PURPLE, MAROON};
    chip(chips, "heat_stress", String(static_cast<int>(std::floor(index + 0.4999f))),
         TXT_HEAT_STRESS_LEVEL[level], HEAT[level]);
  }
} // end previewWeatherToJson
