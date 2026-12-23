/* Runtime settings loader for esp32-weather-epd.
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

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include "config.h"
#include "coverage.h"
#include "settings.h"
#include "units.h"
#include "api_response.h" // OWM_NUM_HOURLY
#include "fonts/font_names.h"

#if defined(PAPER_960)
// the PaperDIY's six home page tiles (config.h); the portal's default too
String PAPER_TILES[6] = {"wind", "humidity", "dewpoint",
                         "rain_today", "air_quality", "sun"};
#endif
#if defined(BOARD_M5_PAPERDIY)
int DISPLAY_ROTATION = 0;
#endif
#include "_locale.h" // LC_RTL

// Look for a newer release once a day (update_check.h, config.json
// "update_check").
bool UPDATE_CHECK = true;

/* Copies a JSON string field into a fixed-size char buffer, truncating
 * safely. Leaves dst untouched if the field is absent/null.
 */
static void loadStrToCharArray(char *dst, size_t dstSize, JsonVariantConst v)
{
  if (v.isNull())
  {
    return;
  }
  const char *s = v.as<const char *>();
  if (s)
  {
    strlcpy(dst, s, dstSize);
  }
} // end loadStrToCharArray

/* Reads and parses one configuration file. False if it is not there, is
 * empty, or is not JSON.
 */
static bool readConfig(const char *path, JsonDocument &doc)
{
  if (!LittleFS.exists(path))
  {
    return false;
  }
  File f = LittleFS.open(path, "r");
  if (!f)
  {
    return false;
  }
  const size_t size = f.size();
  DeserializationError error = deserializeJson(doc, f);
  f.close();
  if (error || size == 0 || !doc.is<JsonObject>())
  {
    Serial.println("[settings] cannot use " + String(path) + " ("
                   + String(error ? error.c_str() : "not a settings file")
                   + ")");
    return false;
  }
  return true;
} // end readConfig

// one number of a configuration: absent is fine, anything else has to be a
// number within [lo, hi]
/* A coordinate is kept as text, since that is what the APIs are sent, so
 * the text itself is checked: the whole of it must read as one finite
 * number no further than `limit` from zero. (String::toDouble() would read
 * "12abc" as 12 and "abc" as 0.)
 */
static bool coordinateOk(const String &text, double limit)
{
  String s = text;
  s.trim();
  if (s.isEmpty())
  {
    return false;
  }
  char *end = nullptr;
  const double d = strtod(s.c_str(), &end);
  return end != s.c_str() && *end == '\0' && std::isfinite(d)
      && fabs(d) <= limit;
}

static String numberProblem(const char *name, JsonVariantConst v, long lo,
                            long hi)
{
  if (v.isNull())
  {
    return "";
  }
  if (!v.is<long>() && !v.is<double>())
  {
    return String(name) + " must be a number";
  }
  const double n = v.as<double>();
  if (n < lo || n > hi)
  {
    return String(name) + " must be between " + String(lo) + " and "
           + String(hi);
  }
  return "";
}

// one text of a configuration: absent is fine, otherwise it has to fit
static String textProblem(const char *name, JsonVariantConst v, size_t most)
{
  if (v.isNull())
  {
    return "";
  }
  const char *t = v.as<const char *>();
  if (!t)
  {
    return String(name) + " must be text";
  }
  if (strlen(t) > most)
  {
    return String(name) + " is longer than " + String(most)
           + " characters";
  }
  return "";
}

static bool ipv4Ok(const char *s)
{
  if (!s || *s == '\0')
  {
    return false;
  }
  const char *p = s;
  for (int part = 0; part < 4; ++part)
  {
    if (*p < '0' || *p > '9')
    {
      return false;
    }
    long val = 0;
    while (*p >= '0' && *p <= '9')
    {
      val = val * 10 + (*p - '0');
      if (val > 255)
      {
        return false;
      }
      ++p;
    }
    if (part < 3)
    {
      if (*p != '.')
      {
        return false;
      }
      ++p;
    }
  }
  return *p == '\0';
}

static String relayProblem(JsonVariantConst v)
{
  if (v.isNull())
  {
    return "";
  }
  const char *raw = v.as<const char *>();
  if (!raw)
  {
    return "api.local_relay must be text";
  }
  String s(raw);
  s.trim();
  if (s.isEmpty())
  {
    return "";
  }
  if (s.startsWith("https://"))
  {
    return "api.local_relay uses plain HTTP on the LAN (remove https://)";
  }
  if (s.startsWith("http://"))
  {
    s = s.substring(7);
  }
  if (s.endsWith("/"))
  {
    s.remove(s.length() - 1);
  }
  if (s.indexOf('/') >= 0)
  {
    return "api.local_relay must be host or host:port (no path)";
  }
  const int colon = s.indexOf(':');
  const String host = (colon < 0) ? s : s.substring(0, colon);
  if (host.isEmpty())
  {
    return "api.local_relay has no host";
  }
  if (colon >= 0)
  {
    const String portStr = s.substring(colon + 1);
    if (portStr.isEmpty())
    {
      return "api.local_relay port is empty";
    }
    char *end = nullptr;
    const long port = strtol(portStr.c_str(), &end, 10);
    if (*end != '\0' || port < 1 || port > 65535)
    {
      return "api.local_relay port must be between 1 and 65535";
    }
  }
  return "";
}

static String unitsProblem(JsonVariantConst units)
{
  for (int i = 0; i < UNIT_KEY_COUNT; ++i)
  {
    JsonVariantConst v = units[UNIT_KEYS[i]];
    if (!v.isNull() && !unitKnown(i, v.as<const char *>()))
    {
      return String("units.") + UNIT_KEYS[i]
             + " is not a unit this firmware knows";
    }
  }
  return "";
}

static String rotationProblem(JsonVariantConst v)
{
  if (v.isNull() || (v.is<int>() && (v.as<int>() == 0 || v.as<int>() == 180)))
  {
    return "";
  }
  return "display_rotation must be 0 or 180";
}

static String languageProblem(JsonVariantConst v)
{
  if (v.isNull()) return "";
  const char *code = v.as<const char *>();
  if (!code) return "language must be text";
#if LANGUAGES_ALL
  for (int i = 0; i < localeCount(); ++i)
  {
    if (strcmp(code, localeCodeAt(i)) == 0) return "";
  }
  return "language is not one this firmware has";
#else // the setting of another board's backup, without effect here
  return "";
#endif
}

String settingsProblem(JsonVariantConst doc)
{
  if (!doc.is<JsonObjectConst>())
  {
    return "not a settings file";
  }
  JsonVariantConst wifi = doc["wifi"], loc = doc["location"],
                   t = doc["time"], sleep = doc["sleep"],
                   battery = doc["battery"], portal = doc["portal"],
                   api = doc["api"];
  const String problems[] = {
    textProblem("wifi.ssid", wifi["ssid"], sizeof(WIFI_SSID) - 1),
    textProblem("wifi.password", wifi["password"],
                sizeof(WIFI_PASSWORD) - 1),
    textProblem("wifi.static_ip", wifi["static_ip"], sizeof(STATIC_IP) - 1),
    textProblem("wifi.gateway", wifi["gateway"], sizeof(STATIC_GATEWAY) - 1),
    textProblem("wifi.subnet", wifi["subnet"], sizeof(STATIC_SUBNET) - 1),
    textProblem("wifi.dns", wifi["dns"], sizeof(STATIC_DNS) - 1),
    numberProblem("wifi.timeout_ms", wifi["timeout_ms"], 1000, 300000),
    textProblem("time.timezone", t["timezone"], sizeof(TIMEZONE) - 1),
    textProblem("time.time_format", t["time_format"],
                sizeof(TIME_FORMAT) - 1),
    textProblem("time.hour_format", t["hour_format"],
                sizeof(HOUR_FORMAT) - 1),
    textProblem("time.date_format", t["date_format"],
                sizeof(DATE_FORMAT) - 1),
    textProblem("time.refresh_time_format", t["refresh_time_format"],
                sizeof(REFRESH_TIME_FORMAT) - 1),
    numberProblem("time.ntp_timeout_ms", t["ntp_timeout_ms"], 1000,
                  120000),
    numberProblem("sleep.sleep_duration_minutes",
                  sleep["sleep_duration_minutes"], 2, 1440),
    numberProblem("sleep.wifi_retry_interval_minutes",
                  sleep["wifi_retry_interval_minutes"], 1, 1440),
    numberProblem("sleep.outage_grace_minutes",
                  sleep["outage_grace_minutes"], -1, 1440),
    numberProblem("sleep.bed_time_hour", sleep["bed_time_hour"], 0, 23),
    numberProblem("sleep.wake_time_hour", sleep["wake_time_hour"], 0, 23),
    numberProblem("sleep.hourly_graph_max", sleep["hourly_graph_max"], 8,
                  OWM_NUM_HOURLY),
    numberProblem("forecast_days", doc["forecast_days"], 5, 7),
    numberProblem("widget_rows", doc["widget_rows"], 5, 6),
    numberProblem("battery.warn_voltage_mv", battery["warn_voltage_mv"],
                  2000, 5500),
    numberProblem("battery.low_voltage_mv", battery["low_voltage_mv"],
                  2000, 5500),
    numberProblem("battery.very_low_voltage_mv", battery["very_low_voltage_mv"],
                  2000, 5500),
    numberProblem("battery.crit_low_voltage_mv", battery["crit_low_voltage_mv"],
                  2000, 5500),
    numberProblem("battery.low_sleep_interval_minutes",
                  battery["low_sleep_interval_minutes"], 1, 10080),
    numberProblem("battery.very_low_sleep_interval_minutes",
                  battery["very_low_sleep_interval_minutes"], 1, 10080),
    numberProblem("battery.max_voltage_mv", battery["max_voltage_mv"],
                  2500, 5500),
    numberProblem("battery.min_voltage_mv", battery["min_voltage_mv"],
                  2500, 5500),
    numberProblem("portal.timeout_minutes", portal["timeout_minutes"], 1,
                  240),
    relayProblem(api["local_relay"]),
    unitsProblem(doc["units"]),
    languageProblem(doc["language"]),
    rotationProblem(doc["display_rotation"]),
  };
  for (const String &p : problems)
  {
    if (!p.isEmpty())
    {
      return p;
    }
  }
  const char *sip = wifi["static_ip"] | "";
  const char *sgw = wifi["gateway"]   | "";
  const char *ssn = wifi["subnet"]    | "";
  const char *sdn = wifi["dns"]       | "";
  if (*sip || *sgw || *ssn || *sdn)
  {
    if (!*sip || !*sgw || !*ssn || !*sdn)
    {
      return "Static IP requires IP address, gateway, subnet mask, and DNS server";
    }
    if (!ipv4Ok(sip)) { return "wifi.static_ip is not a valid IPv4 address"; }
    if (!ipv4Ok(sgw)) { return "wifi.gateway is not a valid IPv4 address"; }
    if (!ipv4Ok(ssn)) { return "wifi.subnet is not a valid IPv4 address"; }
    if (!ipv4Ok(sdn)) { return "wifi.dns is not a valid IPv4 address"; }
  }
  // the keys the loader reads: lat and lon (an earlier version of this check
  // looked for "latitude" and "longitude", which nothing writes, so it
  // never ran)
  if (!loc["lat"].isNull() && !coordinateOk(loc["lat"].as<String>(), 90.0))
  {
    return "location.lat must be a number between -90 and 90";
  }
  if (!loc["lon"].isNull() && !coordinateOk(loc["lon"].as<String>(), 180.0))
  {
    return "location.lon must be a number between -180 and 180";
  }
  if (!battery["max_voltage_mv"].isNull()
      && !battery["min_voltage_mv"].isNull()
      && battery["max_voltage_mv"].as<long>()
           <= battery["min_voltage_mv"].as<long>())
  {
    return "battery.max_voltage_mv must be above battery.min_voltage_mv";
  }
  // WPA2 will not start a hotspot with a shorter password
  const char *ap = portal["ap_password"].as<const char *>();
  if (ap && strlen(ap) > 0 && (strlen(ap) < 8 || strlen(ap) > 63))
  {
    return "portal.ap_password must be 8 to 63 characters, or empty";
  }
  return "";
} // end settingsProblem

bool loadSettings()
{
  // `true` formats the filesystem if it cannot be mounted (ex. first boot on
  // a fresh device); this only happens once, since a successful format also
  // mounts it.
  if (!LittleFS.begin(true))
  {
    Serial.println("[settings] Failed to mount LittleFS, using compiled-in "
                   "defaults from config.cpp");
    return false;
  }

  // The portal keeps the previous configuration as /config.bak. If the
  // current one is missing or cannot be read -- a save cut short by a flat
  // battery, say -- the previous one is a far better fallback than the
  // compiled-in defaults, which know no WiFi network at all.
  JsonDocument doc;
  if (!readConfig("/config.json", doc))
  {
    if (readConfig("/config.bak", doc))
    {
      Serial.println("[settings] /config.json missing or unreadable, using "
                     "the previous configuration (/config.bak)");
    }
    else
    {
      Serial.println("[settings] no usable /config.json, using compiled-in "
                     "defaults from config.cpp. Run "
                     "`pio run --target uploadfs` after creating "
                     "data/config.json to apply your own settings.");
      return false;
    }
  }

  // The language comes first: what it starts with (units, time zone,
  // forecast source) gives way to the settings read below.
  String language = doc["language"] | "";
#if LANGUAGES_ALL
  if (language.isEmpty())
  { // saved by a firmware with one language: stay in that one
    language = previousLanguage();
  }
#endif
  if (!language.isEmpty() && language != localeCode())
  {
    if (setLocale(language.c_str()))
    {
      strlcpy(TIMEZONE, LC_TIMEZONE, sizeof(TIMEZONE));
      FORECAST_SOURCE = LC_FORECAST_SOURCE;
    }
    else
    {
      Serial.println("[settings] language " + language
                     + " is not in this firmware, keeping " + localeCode());
    }
  }

  JsonObjectConst wifi = doc["wifi"];
  loadStrToCharArray(WIFI_SSID, sizeof(WIFI_SSID), wifi["ssid"]);
  loadStrToCharArray(WIFI_PASSWORD, sizeof(WIFI_PASSWORD), wifi["password"]);
  WIFI_TIMEOUT = wifi["timeout_ms"] | WIFI_TIMEOUT;
  loadStrToCharArray(STATIC_IP, sizeof(STATIC_IP), wifi["static_ip"]);
  loadStrToCharArray(STATIC_GATEWAY, sizeof(STATIC_GATEWAY), wifi["gateway"]);
  loadStrToCharArray(STATIC_SUBNET, sizeof(STATIC_SUBNET), wifi["subnet"]);
  loadStrToCharArray(STATIC_DNS, sizeof(STATIC_DNS), wifi["dns"]);
  loadStrToCharArray(STATIC_SSID, sizeof(STATIC_SSID), wifi["static_ssid"]);
  if (STATIC_SSID[0] == '\0' && STATIC_IP[0] != '\0')
  { // saved before the key existed: the static IP was set for this network
    strlcpy(STATIC_SSID, WIFI_SSID, sizeof(STATIC_SSID));
  }

  JsonObjectConst location = doc["location"];
  {
    // A file copied in by hand skips the portal's checks, so the same test
    // runs here: a coordinate that is not one finite number in range leaves
    // the built-in pair in place rather than going out in every request.
    const String lat = location["lat"] | LAT;
    const String lon = location["lon"] | LON;
    if (coordinateOk(lat, 90.0) && coordinateOk(lon, 180.0))
    {
      LAT = lat;
      LON = lon;
    }
    else
    {
      Serial.println("[settings] location.lat/lon unusable; keeping the "
                     "built-in coordinates");
    }
  }
  CITY_STRING = location["city"] | CITY_STRING;

  JsonObjectConst t = doc["time"];
  loadStrToCharArray(TIMEZONE, sizeof(TIMEZONE), t["timezone"]);
  loadStrToCharArray(TIME_FORMAT, sizeof(TIME_FORMAT), t["time_format"]);
  loadStrToCharArray(HOUR_FORMAT, sizeof(HOUR_FORMAT), t["hour_format"]);
  loadStrToCharArray(DATE_FORMAT, sizeof(DATE_FORMAT), t["date_format"]);
  loadStrToCharArray(REFRESH_TIME_FORMAT, sizeof(REFRESH_TIME_FORMAT),
                     t["refresh_time_format"]);
  loadStrToCharArray(NTP_SERVER_1, sizeof(NTP_SERVER_1), t["ntp_server_1"]);
  loadStrToCharArray(NTP_SERVER_2, sizeof(NTP_SERVER_2), t["ntp_server_2"]);
  NTP_TIMEOUT = t["ntp_timeout_ms"] | NTP_TIMEOUT;

  JsonObjectConst sleep = doc["sleep"];
  SLEEP_DURATION   = sleep["sleep_duration_minutes"] | SLEEP_DURATION;
  WIFI_RETRY_INTERVAL = sleep["wifi_retry_interval_minutes"] | WIFI_RETRY_INTERVAL;
  BED_TIME         = sleep["bed_time_hour"]          | BED_TIME;
  WAKE_TIME        = sleep["wake_time_hour"]         | WAKE_TIME;
  HOURLY_GRAPH_MAX = sleep["hourly_graph_max"]       | HOURLY_GRAPH_MAX;
  // A device has to boot with whatever file it holds, so numbers that are
  // out of range are brought into it rather than refused. Each of these
  // crashes or reads out of bounds otherwise: the interval is a divisor,
  // the graph length an array index.
  SLEEP_DURATION      = constrain(SLEEP_DURATION, 2, 1440);
  WIFI_RETRY_INTERVAL = constrain(WIFI_RETRY_INTERVAL, 1, 1440);
  BED_TIME            = constrain(BED_TIME, 0, 23);
  WAKE_TIME           = constrain(WAKE_TIME, 0, 23);
  HOURLY_GRAPH_MAX    = constrain(HOURLY_GRAPH_MAX, 8, OWM_NUM_HOURLY);
  OUTAGE_GRACE = sleep["outage_grace_minutes"] | OUTAGE_GRACE;
  OUTAGE_GRACE = constrain(OUTAGE_GRACE, -1, 1440);

  GRAPH_DEWPOINT = doc["graph_dewpoint"] | GRAPH_DEWPOINT;
  UPDATE_CHECK = doc["update_check"] | UPDATE_CHECK;

  for (int i = 0; i < UNIT_KEY_COUNT; ++i)
  { // absent or unknown: what the language starts with
    setUnit(i, doc["units"][UNIT_KEYS[i]].as<const char *>());
  }

  FORECAST_DAYS = doc["forecast_days"] | FORECAST_DAYS;
  FORECAST_DAYS = constrain(FORECAST_DAYS, 5, 7);

  WIDGET_ROWS = doc["widget_rows"] | WIDGET_ROWS;
  WIDGET_ROWS = constrain(WIDGET_ROWS, 5, 6);

#if defined(MULTICOLOR_DISPLAY) && !defined(DISP_4G_426)
  DARK_MODE = doc["dark_mode"] | DARK_MODE;
#else
  // Dark mode is a color-panel feature (and the 4.26in layout has no dark
  // version): ignored elsewhere.
  DARK_MODE = false;
#endif

  // Font families by name. Only the families compiled in (config.h
  // FONT_INCLUDE_<Family>) are known. "font" is the main family (11 pt and
  // up: header, forecast, widget values, the big temperature) and falls
  // back to the first; "font_small" draws the labels, axis text and tags
  // below that and follows "font" when empty or unknown.
  auto fontIndex = [](const char *name, int fallback) {
    for (int i = 0; i < FONT_FAMILY_NAME_COUNT; ++i)
    {
      if (String(name).equalsIgnoreCase(FONT_FAMILY_NAMES[i]))
      {
        return i;
      }
    }
    return fallback;
  };
#if defined(GREYS_75)
  const int defaultFont   = fontIndex("Bitter", 0);
#else
  const int defaultFont   = 0;
#endif
  FONT_FAMILY_INDEX       = fontIndex(doc["font"] | "", defaultFont);
  FONT_SMALL_FAMILY_INDEX = fontIndex(doc["font_small"] | "",
                                      FONT_FAMILY_INDEX);
  // The language's text is transcoded to its code page (rtl.cpp,
  // shapeText), so both families must carry that page in their high slots:
  // a Latin-1 family would draw accented Western letters for every Hebrew
  // or Polish word. Fall back to the default if it does, or else to the
  // first family compiled in that does.
  auto carries = [](int i) { return FONT_FAMILY_ENCODING[i] == LC_FONT_ENCODING; };
  int fit = carries(defaultFont) ? defaultFont : -1;
  for (int i = 0; fit < 0 && i < FONT_FAMILY_NAME_COUNT; ++i)
  {
    if (carries(i)) { fit = i; }
  }
  if (fit < 0)
  {
    Serial.println("[font] WARNING: the language needs a font family with "
                   "code page " + String(LC_FONT_ENCODING)
                   + " (fonts/font_encoding.h) and none is compiled in");
  }
  else
  {
    if (!carries(FONT_FAMILY_INDEX))
    {
      Serial.println("[font] " + String(FONT_FAMILY_NAMES[FONT_FAMILY_INDEX])
                     + " lacks the language's letters, using "
                     + FONT_FAMILY_NAMES[fit]);
      FONT_FAMILY_INDEX = fit;
    }
    if (!carries(FONT_SMALL_FAMILY_INDEX))
    {
      FONT_SMALL_FAMILY_INDEX = FONT_FAMILY_INDEX;
    }
  }
  Serial.println("[font] " + String(FONT_FAMILY_NAMES[FONT_FAMILY_INDEX])
                 + ", small text "
                 + String(FONT_FAMILY_NAMES[FONT_SMALL_FAMILY_INDEX]));

  JsonObjectConst battery = doc["battery"];
  WARN_BATTERY_VOLTAGE     = constrain(battery["warn_voltage_mv"]     | static_cast<long>(WARN_BATTERY_VOLTAGE),     2000L, 5500L);
  LOW_BATTERY_VOLTAGE      = constrain(battery["low_voltage_mv"]      | static_cast<long>(LOW_BATTERY_VOLTAGE),      2000L, 5500L);
  VERY_LOW_BATTERY_VOLTAGE = constrain(battery["very_low_voltage_mv"] | static_cast<long>(VERY_LOW_BATTERY_VOLTAGE), 2000L, 5500L);
  CRIT_LOW_BATTERY_VOLTAGE = constrain(battery["crit_low_voltage_mv"] | static_cast<long>(CRIT_LOW_BATTERY_VOLTAGE), 2000L, 5500L);
  LOW_BATTERY_SLEEP_INTERVAL      = constrain(battery["low_sleep_interval_minutes"]      | static_cast<long>(LOW_BATTERY_SLEEP_INTERVAL),      1L, 10080L);
  VERY_LOW_BATTERY_SLEEP_INTERVAL = constrain(battery["very_low_sleep_interval_minutes"] | static_cast<long>(VERY_LOW_BATTERY_SLEEP_INTERVAL), 1L, 10080L);
  MAX_BATTERY_VOLTAGE = constrain(battery["max_voltage_mv"] | static_cast<long>(MAX_BATTERY_VOLTAGE), 2500L, 5500L);
  MIN_BATTERY_VOLTAGE = constrain(battery["min_voltage_mv"] | static_cast<long>(MIN_BATTERY_VOLTAGE), 2500L, 5500L);
  if (MAX_BATTERY_VOLTAGE <= MIN_BATTERY_VOLTAGE)
  { // the battery percentage divides by their difference
    MAX_BATTERY_VOLTAGE = MIN_BATTERY_VOLTAGE + 1000;
  }

  JsonObjectConst api = doc["api"];
  NWS_USER_AGENT = api["nws_user_agent"] | NWS_USER_AGENT;
  AIRNOW_APIKEY  = api["airnow_api_key"] | AIRNOW_APIKEY;
  POLLEN_APIKEY  = api["pollen_api_key"] | POLLEN_APIKEY;
  LOCAL_RELAY    = api["local_relay"]    | LOCAL_RELAY;
  LOCAL_RELAY.trim();
  LOCAL_OUTDOOR_SENSOR = api["local_outdoor_sensor"] | LOCAL_OUTDOOR_SENSOR;
  CURRENT_SOURCE = api["current_source"] | CURRENT_SOURCE;
  if (CURRENT_SOURCE != "google" && CURRENT_SOURCE != "nws")
  {
    CURRENT_SOURCE = "open-meteo";
  }
  FORECAST_SOURCE = api["forecast_source"] | FORECAST_SOURCE;
  if (FORECAST_SOURCE != "ims" && FORECAST_SOURCE != "open-meteo")
  {
    FORECAST_SOURCE = "nws";
  }
  IMS_LOCATION_ID = api["ims_location_id"] | IMS_LOCATION_ID;
  AQI_SOURCE = api["aqi_source"] | AQI_SOURCE;
  if (AQI_SOURCE != "airnow" && AQI_SOURCE != "israel" && AQI_SOURCE != "model")
  {
    AQI_SOURCE = "auto";
  }
  IL_AQ_STATION_ID = api["il_aq_station_id"] | IL_AQ_STATION_ID;

  JsonObjectConst shabbat = doc["shabbat"];
  if (!shabbat["show"].isNull())
  {
    SHABBAT_TIMES = shabbat["show"].as<bool>() ? 1 : 0;
  }
  CANDLE_LIGHTING_MINUTES = shabbat["candle_lighting_minutes"] | CANDLE_LIGHTING_MINUTES;
  HAVDALAH_MINUTES        = shabbat["havdalah_minutes"]        | HAVDALAH_MINUTES;
  CANDLE_LIGHTING_MINUTES = constrain(CANDLE_LIGHTING_MINUTES, 0, 90);
  HAVDALAH_MINUTES        = constrain(HAVDALAH_MINUTES, 0, 120);

  JsonObjectConst portal = doc["portal"];
  if (!portal["ap_password"].isNull())
  {
    const String ap = portal["ap_password"].as<String>();
    if (ap.isEmpty() || (ap.length() >= 8 && ap.length() <= 63))
    {
      PORTAL_AP_PASSWORD = ap;
    }
    else
    {
      Serial.println("[settings] portal.ap_password must be 8-63 chars or empty; keeping default");
    }
  }
  PORTAL_TIMEOUT     = portal["timeout_minutes"] | PORTAL_TIMEOUT;
  PORTAL_TIMEOUT     = constrain(PORTAL_TIMEOUT, 1, 240);
  HTTP_CLIENT_TCP_TIMEOUT = api["http_client_tcp_timeout_ms"] | HTTP_CLIENT_TCP_TIMEOUT;

  JsonObjectConst widgets = doc["widget_positions"];
  POS_SUNRISE    = widgets["sunrise"]     | POS_SUNRISE;
  POS_SUNSET     = widgets["sunset"]      | POS_SUNSET;
  POS_WIND       = widgets["wind"]        | POS_WIND;
  POS_HUMIDITY   = widgets["humidity"]    | POS_HUMIDITY;
  POS_DEWPOINT   = widgets["dewpoint"]    | POS_DEWPOINT;
  POS_HEAT_STRESS = widgets["heat_stress"] | POS_HEAT_STRESS;
  // Where heat stress is the everyday measure (the Hebrew locale), a config
  // that does not place the widget gets it in the dew point's slot.
  if (LC_PREFER_HEAT_STRESS && widgets["heat_stress"].isNull())
  {
    POS_HEAT_STRESS = POS_DEWPOINT;
    POS_DEWPOINT = -1;
  }
  POS_UVI        = widgets["uvi"]         | POS_UVI;
  POS_PRESSURE   = widgets["pressure"]    | POS_PRESSURE;
  POS_AIR_QUALITY = widgets["air_quality"] | POS_AIR_QUALITY;
  POS_MOON_PHASE = widgets["moon_phase"]  | POS_MOON_PHASE;
  POS_POLLEN     = widgets["pollen"]      | POS_POLLEN;
  POS_VISIBILITY = widgets["visibility"]  | POS_VISIBILITY;
  POS_INTEMP     = widgets["intemp"]      | POS_INTEMP;
  POS_INHUMIDITY = widgets["inhumidity"]  | POS_INHUMIDITY;

#if defined(DISP_7C_709)
  JsonArrayConst slots = doc["panel_slots"];
  if (!slots.isNull())
  {
    for (int i = 0; i < 8; ++i)
    {
      PANEL_SLOTS[i] = (i < static_cast<int>(slots.size()))
                     ? String(static_cast<const char *>(slots[i] | "")) : String();
    }
  }
  else if (LC_PREFER_HEAT_STRESS)
  { // as the widgets do in a Hebrew build: heat stress in the dew point's place
    for (String &k : PANEL_SLOTS)
    {
      if (k == "dewpoint") k = "heat_stress";
    }
  }
  if (!doc["graph_layout"].isNull())
  {
    GRAPH_LAYOUT = (String(doc["graph_layout"] | "") == "stacked") ? 1 : 0;
  }
  GRAPH_STRIP = doc["graph_strip"] | GRAPH_STRIP;
  if (!doc["graph_curve"].isNull())
  {
    const String gc = String(doc["graph_curve"] | "");
    if (gc == "feels")     GRAPH_CURVE = 1;
    else if (gc == "none") GRAPH_CURVE = 2;
    else                   GRAPH_CURVE = 0;
  }
  FAST_REFRESH = doc["fast_refresh"] | FAST_REFRESH;
  PORTRAIT_709 = doc["portrait"] | PORTRAIT_709;
  JsonArrayConst graphs = doc["graph_slots"];
  if (!graphs.isNull())
  {
    for (int i = 0; i < 4; ++i)
    {
      GRAPH_SLOTS[i] = (i < static_cast<int>(graphs.size()))
                     ? String(static_cast<const char *>(graphs[i] | "")) : String();
    }
  }
#endif
#if defined(DISP_7C_E6)
  FAST_REFRESH = doc["fast_refresh"] | FAST_REFRESH;
#endif

#if defined(BOARD_M5_PAPERDIY)
  DISPLAY_ROTATION = (doc["display_rotation"] | 0) == 180 ? 180 : 0;
#endif
#if defined(PAPER_960)
  // its own key: a 4.26in config's three "home_tiles" would leave three
  // of the six empty
  JsonArrayConst tiles = doc["paper_tiles"];
  if (!tiles.isNull())
  {
    for (int i = 0; i < 6; ++i)
    {
      PAPER_TILES[i] = (i < static_cast<int>(tiles.size()))
                     ? String(static_cast<const char *>(tiles[i] | "")) : String();
    }
  }
#elif defined(DISP_4G_426)
  JsonArrayConst tiles = doc["home_tiles"];
  if (!tiles.isNull())
  {
    for (int i = 0; i < 3; ++i)
    {
      HOME_TILES[i] = (i < static_cast<int>(tiles.size()))
                    ? String(static_cast<const char *>(tiles[i] | "")) : String();
    }
  }
#endif

  // A country's own service only where it answers (coverage.h): weather.gov
  // and AirNow in the US, IMS and the Ministry's stations in Israel. A
  // config that names one for coordinates outside its country (a Hebrew
  // build's IMS default used abroad, a device moved, a config file copied
  // from another device) gets the service that covers the spot, or the
  // world-wide one, instead of a failed fetch on every wake.
  const float lat = atof(LAT.c_str()), lon = atof(LON.c_str());
  if ((FORECAST_SOURCE == "nws" && !inUS(lat, lon))
      || (FORECAST_SOURCE == "ims" && !inIsrael(lat, lon)))
  {
    const char *instead = inUS(lat, lon) ? "nws"
                        : inIsrael(lat, lon) ? "ims" : "open-meteo";
    Serial.println("[settings] forecast_source " + FORECAST_SOURCE
                   + " does not cover these coordinates; using " + instead);
    FORECAST_SOURCE = instead;
  }
  if ((AQI_SOURCE == "airnow" && !inUS(lat, lon))
      || (AQI_SOURCE == "israel" && !inIsrael(lat, lon)))
  {
    Serial.println("[settings] aqi_source " + AQI_SOURCE
                   + " does not cover these coordinates; using auto");
    AQI_SOURCE = "auto";
  }

  Serial.println("[settings] Loaded /config.json");
  return true;
} // end loadSettings
