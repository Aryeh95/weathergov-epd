/* Configuration web portal for esp32-weather-epd.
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

#include <Arduino.h>
#include <vector>
#include <ArduinoJson.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include "release_verifier.h"
#include <driver/rtc_io.h>
#include <WebServer.h>
#include <WiFi.h>

#include "client_utils.h"
#include "diag.h"
#include "config.h"
#include "ota_target.h"
#include "portal.h"
#include "preview_weather.h"
#include "renderer.h"
#include "settings.h"
#include "update_check.h"
#include "units.h"
#include "indoor_sensor.h"
#include "build_rev.h"
#include "portal_page.h"
#include "fonts/font_names.h"
#include "_locale.h"
#define PORTAL_XSTR(x) #x
#define PORTAL_STR(x) PORTAL_XSTR(x)

// icon header files
#include "icons/icons_196x196.h"

// Note: on-screen and web text in this file is English-only, matching the
// (English) web page itself, and is deliberately not routed through the
// locale system.

static WebServer server(80);
static DNSServer dnsServer;
static bool apMode = false;
static unsigned long lastActivity = 0;
static unsigned long restartAt = 0; // 0 = no restart scheduled
// live mode (portalLiveBegin): the page answers on the home network for
// as long as the device is on USB, so the secrets in config.json never
// leave it
static bool liveMode = false;
static String liveMdns;
static const char SECRET_MASK[] = "********";

static const char *AP_SSID = "WeatherEPD-Setup";

// What this firmware was built for, as one line of text inside the image
// (config.h). An uploaded image carries its own; the two have to agree.
static const char OWN_TARGET[] = FIRMWARE_TARGET;

// Keep the legacy manual-upload marker intact. Automatic selection also
// needs the locale, sensor and any nonstandard 7.09-inch orientation.
#if defined(SENSOR_AUTO)
#define OTA_SENSOR "auto"
#elif defined(SENSOR_BME280)
#define OTA_SENSOR "bme280"
#elif defined(SENSOR_BME680)
#define OTA_SENSOR "bme680"
#elif defined(SENSOR_SHT4X)
#define OTA_SENSOR "sht4x"
#else
#define OTA_SENSOR "none"
#endif
#if defined(DISP_7C_709) && EPD709_ROTATION != 1
#define OTA_ROTATION "-rot" PORTAL_STR(EPD709_ROTATION)
#else
#define OTA_ROTATION ""
#endif
#define OTA_PROFILE BUILD_ENV "-" PANEL_NAME "-" PORTAL_STR(LOCALE) "-" OTA_SENSOR OTA_ROTATION
static const char releaseIdentity[] = "WGEPD-RELEASE:" OTA_PROFILE "/" OTA_VERSION ";";
const char *releaseLine() { return releaseIdentity; }
static bool portalLowBattery = false;

static String ownTarget()
{
  String t = OWN_TARGET + FIRMWARE_TARGET_PREFIX_LEN;
  t.remove(t.length() - 1); // the ';'
  return t;
}

// Scan results cached right before the hotspot starts: scanning while the
// soft-AP is up (AP_STA) is unreliable on some chips (observed on the
// ESP32-S3: live scans return zero networks with a client connected), so
// the page falls back to this snapshot when a live scan comes up empty.
struct scan_entry_t { String ssid; int32_t rssi; bool open; };
static std::vector<scan_entry_t> scanCache;

static void cacheScanResults()
{
  int found = WiFi.scanNetworks();
  for (int i = 0; i < found; ++i)
  {
    String ssid = WiFi.SSID(i);
    if (ssid.isEmpty())
    {
      continue;
    }
    bool seen = false;
    for (const scan_entry_t &e : scanCache)
    {
      if (e.ssid == ssid)
      {
        seen = true;
        break;
      }
    }
    if (!seen)
    {
      scanCache.push_back({ssid, WiFi.RSSI(i),
                           WiFi.encryptionType(i) == WIFI_AUTH_OPEN});
    }
  }
  WiFi.scanDelete();
  Serial.printf("[portal] cached %u networks from pre-hotspot scan\n",
                scanCache.size());
}
static const IPAddress AP_IP(192, 168, 4, 1);

/* Serves the settings page. The page is part of the firmware
 * (scripts/embed_portal.py packs data/portal.html into it), so that an
 * update installed from the page brings the page that belongs to it. Kept
 * on the filesystem, as it used to be, the page stayed behind at every
 * update, and the new one needed a cable.
 */
static void handleRoot()
{
  lastActivity = millis();
  server.sendHeader("Content-Encoding", "gzip");
  server.sendHeader("Cache-Control", "no-cache");
  server.send_P(200, "text/html", reinterpret_cast<const char *>(PORTAL_PAGE),
                PORTAL_PAGE_LEN);
} // end handleRoot

/* Rejects cross-origin requests (CSRF): browsers will not attach a custom
 * header across origins without a CORS preflight, and no CORS allow headers
 * are served here.
 */
static bool checkPortalHeader()
{
  if (server.header("X-Requested-With") == "WeatherEPD")
  {
    return true;
  }
  server.send(403, "application/json",
              "{\"ok\":false,\"error\":\"Missing request header\"}");
  return false;
}

/* A setting that must not leave the device in live mode: a password, a key,
 * a token or a secret. */
static bool isSecretName(const char *name)
{
  String n(name);
  n.toLowerCase();
  return n.indexOf("password") >= 0 || n.indexOf("key") >= 0
      || n.indexOf("token") >= 0 || n.indexOf("secret") >= 0;
}

/* Replaces every non-empty secret string in `v` by SECRET_MASK. */
static void maskSecrets(JsonVariant v)
{
  if (v.is<JsonObject>())
  {
    for (JsonPair kv : v.as<JsonObject>())
    {
      JsonVariant val = kv.value();
      if (val.is<const char *>() && isSecretName(kv.key().c_str()))
      {
        if (strlen(val.as<const char *>()) > 0) {val.set(SECRET_MASK);}
      }
      else
      {
        maskSecrets(val);
      }
    }
  }
  else if (v.is<JsonArray>())
  {
    for (JsonVariant e : v.as<JsonArray>()) {maskSecrets(e);}
  }
}

/* Puts back the stored value of every secret that came back as
 * SECRET_MASK (left alone on the page); a changed one stays as typed. */
static void restoreSecrets(JsonVariant posted, JsonVariantConst stored)
{
  if (!posted.is<JsonObject>())
  {
    return;
  }
  for (JsonPair kv : posted.as<JsonObject>())
  {
    JsonVariant val = kv.value();
    JsonVariantConst old = stored[kv.key()];
    if (val.is<const char *>() && isSecretName(kv.key().c_str())
        && strcmp(val.as<const char *>(), SECRET_MASK) == 0)
    {
      val.set(old.is<const char *>() ? old.as<const char *>() : "");
    }
    else
    {
      restoreSecrets(val, old);
    }
  }
}

/* The stored configuration, parsed (comments allowed); empty if none. */
static void readStoredConfig(JsonDocument &doc)
{
  File f = LittleFS.open("/config.json", "r");
  if (!f)
  {
    f = LittleFS.open("/config.bak", "r");
  }
  if (f)
  {
    deserializeJson(doc, f);
    f.close();
  }
}

/* Serves the current /config.json (raw, comments included), falling back to
 * /config.bak or an empty JSON object on a freshly flashed device that has
 * never had a filesystem uploaded.
 */
static void handleGetConfig()
{
  lastActivity = millis();
  if (!checkPortalHeader())
  {
    return;
  }
  server.sendHeader("Cache-Control", "no-store");
  if (liveMode)
  { // parsed, its secrets masked (and its comments dropped)
    JsonDocument doc;
    readStoredConfig(doc);
    if (doc.isNull()) {doc.to<JsonObject>();}
    maskSecrets(doc.as<JsonVariant>());
    String out;
    serializeJson(doc, out);
    server.send(200, "application/json", out);
    return;
  }
  File f = LittleFS.open("/config.json", "r");
  if (!f)
  {
    f = LittleFS.open("/config.bak", "r");
  }
  if (!f)
  {
    server.send(200, "application/json", "{}\n");
    return;
  }
  server.streamFile(f, "application/json");
  f.close();
} // end handleGetConfig

/* Validates and saves a new /config.json, then schedules a restart so the
 * device boots into its normal cycle with the new settings.
 */
static void handlePostConfig()
{
  lastActivity = millis();
  if (!checkPortalHeader())
  {
    return;
  }
  String body = server.arg("plain");
  if (body.length() > SETTINGS_MAX_BYTES)
  {
    server.send(413, "application/json",
                "{\"ok\":false,\"error\":\"The configuration is too large\"}");
    return;
  }

  // validate before touching flash. Comments are allowed (the firmware is
  // built with ARDUINOJSON_ENABLE_COMMENTS), trailing commas are not.
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, body);
  if (err)
  {
    server.send(400, "application/json",
                String("{\"ok\":false,\"error\":\"Invalid JSON: ")
                + err.c_str() + "\"}");
    return;
  }
  if (liveMode)
  { // the secrets the page was sent as placeholders: the stored ones
    JsonDocument stored;
    readStoredConfig(stored);
    restoreSecrets(doc.as<JsonVariant>(), stored.as<JsonVariantConst>());
    body = "";
    serializeJsonPretty(doc, body);
  }
  if (doc["wifi"]["ssid"].isNull()
   || String(doc["wifi"]["ssid"].as<const char *>()).isEmpty())
  {
    server.send(400, "application/json",
                "{\"ok\":false,\"error\":\"wifi.ssid is required\"}");
    return;
  }

  const String problem = settingsProblem(doc);
  if (!problem.isEmpty())
  {
    JsonDocument reply;
    reply["ok"] = false;
    reply["error"] = problem;
    String out;
    serializeJson(reply, out);
    server.send(400, "application/json", out);
    return;
  }

  // Write the new configuration beside the old one and only swap them
  // once every byte of it is on flash. The one being replaced stays as
  // /config.bak, which loadSettings() falls back on. Until the swap, a
  // full filesystem or a power cut costs nothing.
  File f = LittleFS.open("/config.tmp", "w");
  const size_t written = f ? f.print(body) : 0;
  if (f)
  {
    f.close();
  }
  if (written != body.length())
  {
    LittleFS.remove("/config.tmp");
    server.send(500, "application/json",
                "{\"ok\":false,\"error\":\"Could not write the configuration "
                "(is the filesystem full?). Nothing was changed.\"}");
    return;
  }
  if (LittleFS.exists("/config.bak"))
  {
    LittleFS.remove("/config.bak");
  }
  const bool hadConfig = LittleFS.exists("/config.json");
  if ((hadConfig && !LittleFS.rename("/config.json", "/config.bak"))
      || !LittleFS.rename("/config.tmp", "/config.json"))
  {
    // put back whatever was moved; the old configuration stays in force
    if (!LittleFS.exists("/config.json") && LittleFS.exists("/config.bak"))
    {
      LittleFS.rename("/config.bak", "/config.json");
    }
    LittleFS.remove("/config.tmp");
    server.send(500, "application/json",
                "{\"ok\":false,\"error\":\"Could not replace the configuration. "
                "Nothing was changed.\"}");
    return;
  }

  server.send(200, "application/json",
              "{\"ok\":true,\"message\":\"Saved. Restarting...\"}");
  restartAt = millis() + 1500; // give the response time to flush
} // end handlePostConfig

/* Reports how the portal is currently reachable; the web page shows this in
 * a banner at the top.
 */
static void handleGetInfo()
{
  lastActivity = millis();
  JsonDocument doc;
  if (apMode)
  {
    doc["mode"]        = "hotspot";
    doc["ssid"]        = AP_SSID;
    doc["ap_password"] = PORTAL_AP_PASSWORD;
    doc["ip"]          = AP_IP.toString();
  }
  else
  {
    doc["mode"] = "wifi";
    doc["ssid"] = WIFI_SSID;
    doc["ip"]   = WiFi.localIP().toString();
    doc["mdns"] = liveMode ? liveMdns : String("weatherepd.local");
    if (liveMode) {doc["live"] = true;}
  }
  const esp_partition_t *slot = esp_ota_get_next_update_partition(nullptr);
  doc["ota_limit"] = slot ? slot->size : 0;
  doc["ota_low_battery"] = portalLowBattery;
#if !defined(BOARD_M5_PAPERDIY)
  // (no releases are published for the PaperDIY: the page leaves out the
  // online updates without this, and takes a file)
  doc["profile"] = OTA_PROFILE;
#endif
  doc["version"] = OTA_VERSION;
  if (availableUpdate()[0] != '\0')
  {
    doc["update"] = availableUpdate();
  }
  doc["timeout_minutes"] = PORTAL_TIMEOUT;
  // commit the firmware was built from (scripts/git_rev.py), plus the
  // compile time, so an update can be confirmed from a phone
  doc["build"] = String(GIT_REV) + " (" __DATE__ " " __TIME__ ")";
#if defined(BOARD_XIAO_EE02)
  doc["board"] = "Seeed XIAO EE02, GDEB0709E01 1600x1200";
#elif defined(BOARD_XIAO_EE05)
  doc["board"] = "Seeed XIAO EE05, 4.26in 800x480";
#elif defined(BOARD_M5_PAPERDIY)
  doc["board"] = "M5Stack PaperDIY, 4.7in 960x540, 16 greys";
#elif defined(BOARD_XIAO_EE04) && defined(GREYS_75)
  doc["board"] = "Seeed XIAO EE04 (TRMNL kit), 7.5in 800x480, greys";
#elif defined(BOARD_XIAO_EE04)
  doc["board"] = "Seeed XIAO EE04 (TRMNL kit), 7.5in 800x480";
#elif defined(BOARD_RETERMINAL_E1001) && defined(GREYS_75)
  doc["board"] = "Seeed reTerminal E1001, greys";
#elif defined(BOARD_RETERMINAL_E1001)
  doc["board"] = "Seeed reTerminal E1001";
#elif defined(BOARD_RETERMINAL_E1002)
  doc["board"] = "Seeed reTerminal E1002";
#else
  doc["board"] = "FireBeetle ESP32";
#endif
#if defined(DISP_7C_709) || defined(DISP_4G_426)
  // The 1600x1200 and 4.26in layouts are fixed: no widget slots, one
  // pairing of fonts, no dark version. The page hides the settings that do
  // not apply.
  doc["layout"] = "fixed";
#endif
#if defined(BOARD_M5_PAPERDIY)
  // the page can be turned upside down (display_rotation)
  doc["rotation"] = true;
#endif
#if defined(PAPER_960)
  // the PaperDIY's own layout: six tiles, and its today strip is always 24
  // hours with no dew point line (the page hides those two settings)
  doc["tiles"] = 6;
#elif defined(DISP_4G_426)
  // its home page has three tiles to fill, not the 1600x1200's eight cells
  doc["tiles"] = 3;
#endif
#if defined(DISP_7C_709)
  // its hourly graph can be one graph or several stacked (graph_layout)
  doc["graphs"] = true;
#endif
#if defined(DISP_7C_E6)
  // the weather page can take the faster waveform (fast_refresh)
  doc["fast_e6"] = true;
#endif
#if defined(MULTICOLOR_DISPLAY)
  doc["color"] = true;
#elif defined(DISP_3C_B)
  doc["red"] = true;
#elif defined(DISP_BW_V1)
  doc["short_panel"] = true;
#endif
  doc["target"] = ownTarget();
  diagToJson(doc);
  if (indoorSensorName()[0] != '\0')
  {
    doc["sensor"] = indoorSensorName();
  }
  // the language in use, so the page can show its defaults (Hebrew places
  // the heat stress widget where the dew point was), and those to choose
  // from with the units each starts with
  doc["locale"] = localeCode();
  JsonArray languages = doc["languages"].to<JsonArray>();
  for (int i = 0; i < localeCount(); ++i)
  {
    JsonObject l = languages.add<JsonObject>();
    l["code"] = localeCodeAt(i);
    l["name"] = localeNameAt(i);
    for (int k = 0; k < UNIT_KEY_COUNT; ++k)
    {
      l["units"][UNIT_KEYS[k]] = localeUnitAt(i, k);
    }
  }
  doc["rtl"] = LC_RTL;
  doc["heat_stress_default"] = LC_PREFER_HEAT_STRESS;
  doc["default_timezone"] = LC_TIMEZONE;
  for (int i = 0; i < UNIT_KEY_COUNT; ++i)
  { // those in use now
    doc["units"][UNIT_KEYS[i]] = unitName(i);
  }
  doc["default_forecast_source"] = LC_FORECAST_SOURCE;
  // font families for the Font dropdown: those compiled in that carry the
  // language's letters, Bitter first in the grey layout
  JsonArray fonts = doc["fonts"].to<JsonArray>();
  for (int pass = 0; pass < 2; ++pass)
  {
    for (int i = 0; i < FONT_FAMILY_NAME_COUNT; ++i)
    {
#if defined(GREYS_75)
      const bool first = strcmp(FONT_FAMILY_NAMES[i], "Bitter") == 0;
#else
      const bool first = true;
#endif
      if (first == (pass == 0)
          && FONT_FAMILY_ENCODING[i] == LC_FONT_ENCODING)
      {
        fonts.add(FONT_FAMILY_NAMES[i]);
      }
    }
  }
  String out;
  serializeJson(doc, out);
  server.send(200, "application/json", out);
} // end handleGetInfo

/* The weather the screen last showed, for the page's preview; {} if none.
 * ?temperature=celsius&... writes it in units picked on the page but not
 * saved yet.
 */
static void handleGetWeather()
{
  lastActivity = millis();
  if (!checkPortalHeader())
  {
    return;
  }
  const char *saved[UNIT_KEY_COUNT];
  for (int i = 0; i < UNIT_KEY_COUNT; ++i)
  {
    saved[i] = unitName(i);
    setUnit(i, server.arg(UNIT_KEYS[i]).c_str()); // absent: no change
  }
  JsonDocument doc;
  doc.to<JsonObject>();
  previewWeatherToJson(doc);
  for (int i = 0; i < UNIT_KEY_COUNT; ++i)
  {
    setUnit(i, saved[i]);
  }
  String out;
  serializeJson(doc, out);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", out);
} // end handleGetWeather

/* Reports nearby WiFi networks so the page can offer a picker instead of a
 * typed SSID. The scan runs asynchronously: the first call starts it and
 * returns {"status":"scanning"}; the page polls until the results arrive.
 * Networks are already sorted strongest-first by the scanner; duplicate
 * SSIDs (multiple access points of one network) are collapsed.
 */
static void handleScan()
{
  lastActivity = millis();
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_FAILED)
  {
    WiFi.scanNetworks(true /* async */);
    server.send(200, "application/json", "{\"status\":\"scanning\"}");
    return;
  }
  if (n == WIFI_SCAN_RUNNING)
  {
    server.send(200, "application/json", "{\"status\":\"scanning\"}");
    return;
  }
  JsonDocument doc;
  doc["status"] = "done";
  JsonArray arr = doc["networks"].to<JsonArray>();
  for (int i = 0; i < n; ++i)
  {
    String ssid = WiFi.SSID(i);
    if (ssid.isEmpty())
    {
      continue;
    }
    bool seen = false;
    for (JsonObject o : arr)
    {
      if (ssid == o["ssid"].as<const char *>())
      {
        seen = true;
        break;
      }
    }
    if (seen)
    {
      continue;
    }
    JsonObject o = arr.add<JsonObject>();
    o["ssid"] = ssid;
    o["rssi"] = WiFi.RSSI(i);
    o["open"] = (WiFi.encryptionType(i) == WIFI_AUTH_OPEN);
  }
  WiFi.scanDelete();
  if (arr.size() == 0)
  { // live scan found nothing (unreliable in AP mode); serve the snapshot
    for (const scan_entry_t &e : scanCache)
    {
      JsonObject o = arr.add<JsonObject>();
      o["ssid"] = e.ssid;
      o["rssi"] = e.rssi;
      o["open"] = e.open;
    }
  }
  String out;
  serializeJson(doc, out);
  server.send(200, "application/json", out);
} // end handleScan

// FIRMWARE UPDATE (OTA)
// The page uploads a firmware.bin built for this board; Update writes it to
// the inactive app slot and only switches the boot partition when the image
// completes and verifies, so a failed or interrupted upload leaves the
// running firmware untouched.
static String otaError;
// true once Update.end() has committed an image: a POST that carried no
// file reaches the finish handler with no error and must not count as done
static bool otaCommitted = false;
static ReleaseVerifier verifier;

// reads what an uploaded file was built for as it streams past
static TargetScanner uploadTarget(OWN_TARGET,
                                  FIRMWARE_TARGET_PREFIX_LEN);

static void handleUpdateUpload()
{
  lastActivity = millis();
  HTTPUpload &up = server.upload();
  const bool online = server.uri() == "/online";
  if (up.status == UPLOAD_FILE_START)
  {
    otaError = "";
    otaCommitted = false;
    uploadTarget.reset();
    if (Update.isRunning())
    {
      Update.abort();
    }
    if (server.header("X-Requested-With") != "WeatherEPD")
    {
      otaError = "Missing request header";
      return;
    }
    if (portalLowBattery && (online || !server.hasArg("force")))
    {
      otaError = "Charge the battery before installing";
      return;
    }
    if (online && (server.hasArg("force") ||
                   !verifier.start(OTA_PROFILE, server.header("X-Release-Version"))))
    {
      otaError = "Invalid release request";
      return;
    }
    Serial.println("[portal] OTA upload started: " + up.filename);
    if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH))
    {
      otaError = Update.errorString();
    }
  }
  else if (up.status == UPLOAD_FILE_WRITE && otaError.isEmpty())
  {
    uploadTarget.feed(up.buf, up.currentSize);
    if (online && !verifier.feed(up.buf, up.currentSize))
    {
      Update.abort();
      otaError = "Cannot verify firmware";
      return;
    }
    if (Update.write(up.buf, up.currentSize) != up.currentSize)
    {
      otaError = Update.errorString();
      Update.abort();
    }
  }
  else if (up.status == UPLOAD_FILE_END && otaError.isEmpty())
  {
    // Nothing takes effect until Update.end(): an image for another board
    // or panel is dropped here, having only touched the spare slot.
    const bool force = !online && server.hasArg("force");
    if (online && !verifier.finish(server.header("X-Release-Signature")))
    {
      Update.abort();
      otaError = "Firmware signature or release profile mismatch";
      return;
    }
    if (!force && !uploadTarget.matches())
    {
      Update.abort();
      otaError = uploadTarget.found()
        ? "This file was built for " + String(uploadTarget.target())
          + "; this device is " + ownTarget()
        : String("This file does not say what it was built for "
                 "(an older build, or not this firmware)");
    }
    else if (Update.end(true))
    {
      if (force)
      {
        Serial.println("[portal] OTA target check overridden; file says '"
                       + String(uploadTarget.target()) + "'");
      }
      Serial.printf("[portal] OTA complete: %u bytes\n", up.totalSize);
      otaCommitted = true;
    }
    else
    {
      otaError = Update.errorString();
    }
  }
  else if (up.status == UPLOAD_FILE_ABORTED)
  {
    Update.abort();
    otaError = "upload aborted";
  }
} // end handleUpdateUpload

static void handleUpdateFinish()
{
  lastActivity = millis();
  if (otaError.length())
  {
    Serial.println("[portal] OTA failed: " + otaError);
    // the message may quote the uploaded file, so it is not pasted into
    // the reply by hand
    JsonDocument doc;
    doc["ok"] = false;
    doc["error"] = otaError;
    String out;
    serializeJson(doc, out);
    server.send(500, "application/json", out);
    return;
  }
  if (!otaCommitted)
  {
    Serial.println("[portal] OTA request carried no firmware file");
    server.send(400, "application/json",
                "{\"ok\":false,\"error\":\"No firmware file was uploaded\"}");
    return;
  }
  otaCommitted = false;
  server.send(200, "application/json",
              "{\"ok\":true,\"message\":\"Firmware updated. Restarting...\"}");
  restartAt = millis() + 1500;
} // end handleUpdateFinish

/* In hotspot mode every unknown URL redirects to the portal, which is what
 * makes phone/laptop captive-portal detection pop the page up automatically.
 */
static void handleNotFound()
{
  if (apMode)
  {
    server.sendHeader("Location",
                      "http://" + AP_IP.toString() + "/", true);
    server.send(302, "text/plain", "");
  }
  else
  {
    server.send(404, "text/plain", "Not found");
  }
} // end handleNotFound

/* Draws how to reach the portal on the e-paper display.
 */
static void drawPortalScreen(const String &line1, const String &line2,
                             const String &line3)
{
  initDisplay();
  do
  {
    fillDisplayBackground();
    drawConfigPortalScreen(line1, line2, line3);
  } while (display.nextPage());
  powerOffDisplay();
} // end drawPortalScreen

/* The portal screen (hotspot name/address) stays on the panel after the
 * portal exits, but the normal cycle repaints the WiFi error screen only
 * when the failure is NEW (draw-once marker). Clearing the marker on every
 * portal exit guarantees a still-failing network repaints the error screen
 * on the next wake instead of leaving stale portal info up indefinitely.
 */
static void clearWifiErrMarker()
{
  Preferences p;
  p.begin(NVS_NAMESPACE, false);
  p.remove("wifiErr");
  p.remove("apiErr");
  p.remove("timeErr");
  p.end();
}

#if defined(PAPER_960)
WebServer &portalLiveServer() { return server; }

void portalLiveBegin(const char *mdnsName)
{
  liveMode = true;
  liveMdns = String(mdnsName) + ".local";
  static const char *PORTAL_HEADERS[] = {"X-Requested-With"};
  server.collectHeaders(PORTAL_HEADERS, 1);
  server.on("/settings", HTTP_GET, handleRoot);
  server.on("/config", HTTP_GET, handleGetConfig);
  server.on("/config", HTTP_POST, handlePostConfig);
  server.on("/info", HTTP_GET, handleGetInfo);
  server.on("/scan", HTTP_GET, handleScan);
  server.on("/weather", HTTP_GET, handleGetWeather);
  server.on("/update", HTTP_POST, handleUpdateFinish, handleUpdateUpload);
}

void portalLivePoll()
{
  if (restartAt != 0 && millis() >= restartAt)
  {
    Serial.println("[live] settings saved or firmware updated, restarting");
    clearWifiErrMarker();
    killWiFi();
    esp_restart();
  }
}
#endif

void runConfigPortal(bool forceAp, bool lowBattery)
{
  portalLowBattery = lowBattery;
  Serial.println(releaseIdentity);
  Serial.println("[portal] starting configuration portal");

  bool staConnected = false;
  if (!forceAp)
  {
    int wifiRSSI = 0;
    // Someone is standing in front of the display, waiting: no attempt
    // waits longer than 15 s for a router that does not answer. After
    // that the hotspot opens, which works without the router.
    staConnected = (startWiFi(wifiRSSI, 15000) == WL_CONNECTED);
  }

  String urlStr;
  if (staConnected)
  {
    // no trailing slash: browsers do not need it, and in a right-to-left
    // line a slash after a letter is reordered to the line's far end
    urlStr = "http://" + WiFi.localIP().toString();
    if (MDNS.begin("weatherepd"))
    {
      MDNS.addService("http", "tcp", 80);
    }
    Serial.println("[portal] on WiFi '" + String(WIFI_SSID) + "' at " + urlStr
                   + " (or http://weatherepd.local)");
    drawPortalScreen(String(TXT_PORTAL_ON_WIFI) + WIFI_SSID,
                     String(TXT_PORTAL_OPEN) + urlStr,
                     String(TXT_PORTAL_OR) + "http://weatherepd.local");
  }
  else
  {
    apMode = true;
    WiFi.disconnect();
    WiFi.mode(WIFI_STA);
    cacheScanResults(); // AP-mode scans are unreliable; snapshot first
    // AP+STA so the STA half can run WiFi scans for the network picker while
    // the hotspot serves the page.
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0));
    WiFi.softAP(AP_SSID, PORTAL_AP_PASSWORD.c_str());
    dnsServer.start(53, "*", AP_IP);
    urlStr = "http://" + AP_IP.toString() + "/";
    Serial.println("[portal] hotspot '" + String(AP_SSID) + "' (password: "
                   + PORTAL_AP_PASSWORD + ") at " + urlStr);
    drawPortalScreen(String(TXT_PORTAL_JOIN) + AP_SSID,
                     String(TXT_PORTAL_PASSWORD) + PORTAL_AP_PASSWORD,
                     String(TXT_PORTAL_THEN_OPEN) + urlStr);
  }

  static const char *PORTAL_HEADERS[] = {"X-Requested-With", "X-Release-Version", "X-Release-Signature"};
  server.collectHeaders(PORTAL_HEADERS, sizeof(PORTAL_HEADERS) / sizeof(PORTAL_HEADERS[0]));
  server.on("/", HTTP_GET, handleRoot);
  server.on("/config", HTTP_GET, handleGetConfig);
  server.on("/config", HTTP_POST, handlePostConfig);
  server.on("/info", HTTP_GET, handleGetInfo);
  server.on("/scan", HTTP_GET, handleScan);
  server.on("/weather", HTTP_GET, handleGetWeather);
  // Resume normal operation without saving a configuration or writing LittleFS.
  server.on("/exit", HTTP_POST, []() {
    if (!checkPortalHeader()) return;
    if (restartAt || Update.isRunning())
    {
      server.send(409, "application/json", "{\"ok\":false,\"error\":\"Device busy\"}");
      return;
    }
    lastActivity = millis();
    server.send(200, "application/json", "{\"ok\":true}");
    restartAt = millis() + 1500; // allow the reply to flush before leaving WiFi
  });
  server.on("/online", HTTP_POST, handleUpdateFinish, handleUpdateUpload);
  server.on("/update", HTTP_POST, handleUpdateFinish, handleUpdateUpload);
  server.onNotFound(handleNotFound);
  server.begin();
  lastActivity = millis();

  const unsigned long timeoutMs = PORTAL_TIMEOUT * 60UL * 1000UL;
  while (true)
  {
    if (apMode)
    {
      dnsServer.processNextRequest();
    }
    server.handleClient();

    if (restartAt != 0 && millis() >= restartAt)
    {
      Serial.println("[portal] leaving setup, restarting");
      clearWifiErrMarker();
      killWiFi(); // leave the network before the restart: see killWiFi()
      esp_restart();
    }
    if (millis() - lastActivity >= timeoutMs)
    {
      if (forceAp)
      {
        // Unconfigured device: restarting would just start another hotspot
        // cycle forever (draining a battery in about a day). Show how to
        // resume setup, then hibernate until the reset button (or, on
        // boards that have one, the portal button) wakes it.
        Serial.println("[portal] setup inactive for " + String(PORTAL_TIMEOUT)
                       + "min, hibernating until reset");
        drawPortalScreen(TXT_PORTAL_PAUSED[0], TXT_PORTAL_PAUSED[1],
                         TXT_PORTAL_PAUSED[2]);
        WiFi.mode(WIFI_OFF);
#if SOC_PM_SUPPORT_EXT_WAKEUP
        if (PIN_BTN_PORTAL != PIN_UNUSED)
        {
          rtc_gpio_pullup_en(static_cast<gpio_num_t>(PIN_BTN_PORTAL));
          rtc_gpio_pulldown_dis(static_cast<gpio_num_t>(PIN_BTN_PORTAL));
          esp_sleep_enable_ext0_wakeup(
              static_cast<gpio_num_t>(PIN_BTN_PORTAL), 0);
        }
#endif
        esp_deep_sleep_start(); // no timer: sleeps until RST/button
      }
      Serial.println("[portal] inactive for " + String(PORTAL_TIMEOUT)
                     + "min, restarting into normal cycle");
      clearWifiErrMarker();
      killWiFi();
      esp_restart();
    }
    delay(2);
  }
} // end runConfigPortal
