/* Main program for esp32-weather-epd.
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

#include "config.h"
#include <Arduino.h>
#include <Adafruit_Sensor.h>
#include <Preferences.h>
#include <time.h>
#include <esp_sntp.h>
#include <WiFi.h>
#include <Wire.h>

#include "_locale.h"
#include "api_response.h"
#include "client_utils.h"
#include "config.h"
#include "diag.h"
#include "display_utils.h"
#include "icons/icons_196x196.h"
#include "portal.h"
#include "renderer.h"
#include "build_rev.h"
#include "history.h"
#include "settings.h"
#include "update_check.h"
#include <algorithm>
#include "snapshot.h"
#include "indoor_sensor.h"
#include "wake_schedule.h"
#include "sun.h"

#if defined(USE_HTTPS_NO_CERT_VERIF) || defined(USE_HTTPS_WITH_CERT_VERIF)
  #include <WiFiClientSecure.h>
#endif
#ifdef USE_HTTPS_WITH_CERT_VERIF
  #include "cert.h"
#endif

// too large to allocate locally on stack
#if defined(BOARD_M5_PAPERDIY)
// Live mode fetches the weather from deeper in the stack than a plain wake
// does, and the default 8 KB left too little of it for a TLS handshake.
SET_LOOP_TASK_STACK_SIZE(16 * 1024);
#endif
static owm_current_t            current;
static owm_hourly_t             hourly[OWM_NUM_HOURLY];
static owm_daily_t              daily[OWM_NUM_DAILY];
static std::vector<owm_alerts_t> alerts;
static owm_resp_air_pollution_t air_quality;

Preferences prefs;

// Double-reset detector for entering the configuration web portal.
// The marker must live in NVS flash: on the ESP32 the RST button performs a
// power-on-class reset (rst:0x1 POWERON_RESET) that wipes RTC memory, so an
// RTC_DATA_ATTR flag cannot survive a button press. Each wake arms the "drd"
// marker at boot and disarms it just before entering deep sleep, so the
// marker can only still be armed at the next boot if the previous wake was
// cut short -- ie. the user pressed RST twice while the device was awake
// (anytime within the ~40s wake window).
static void disarmDoubleReset()
{
  prefs.begin(NVS_NAMESPACE, false);
  prefs.putBool("drd", false);
  prefs.end();
}

// WAKE BUTTONS (boards that have them, e.g. reTerminal E1002)
// Armed before every deep sleep: the PORTAL button (EXT0) wakes straight
// into the configuration portal, the REFRESH button (EXT1) wakes into an
// immediate weather refresh. Both are active low, so internal RTC pullups
// are enabled for the sleep period.
#if defined(PIN_UNUSED) && SOC_PM_SUPPORT_EXT_WAKEUP
#include <driver/rtc_io.h>
static void enableButtonWake()
{
  if (PIN_BTN_PORTAL != PIN_UNUSED)
  {
    rtc_gpio_pullup_en(static_cast<gpio_num_t>(PIN_BTN_PORTAL));
    rtc_gpio_pulldown_dis(static_cast<gpio_num_t>(PIN_BTN_PORTAL));
    esp_sleep_enable_ext0_wakeup(static_cast<gpio_num_t>(PIN_BTN_PORTAL), 0);
  }
  // EXT1: the refresh button and, where pages turn, the page button. On
  // the ESP32-S3, EXT1 wakes when any of its pins is low.
  uint64_t ext1 = 0;
  if (PIN_BTN_REFRESH != PIN_UNUSED)
  {
    rtc_gpio_pullup_en(static_cast<gpio_num_t>(PIN_BTN_REFRESH));
    rtc_gpio_pulldown_dis(static_cast<gpio_num_t>(PIN_BTN_REFRESH));
    ext1 |= 1ULL << PIN_BTN_REFRESH;
  }
#if defined(PAGE_TURNING) && !defined(DISP_426_ON_E6)
  rtc_gpio_pullup_en(static_cast<gpio_num_t>(PIN_BTN_PAGE));
  rtc_gpio_pulldown_dis(static_cast<gpio_num_t>(PIN_BTN_PAGE));
  ext1 |= 1ULL << PIN_BTN_PAGE;
  if (ext1)
  {
    esp_sleep_enable_ext1_wakeup(ext1, ESP_EXT1_WAKEUP_ANY_LOW);
  }
#else
  if (ext1)
  {
    esp_sleep_enable_ext1_wakeup(ext1, ESP_EXT1_WAKEUP_ALL_LOW);
  }
#endif
}
#else
// No EXT0/EXT1 wake on this SoC (ESP32-C3) or no wake buttons wired.
static void enableButtonWake() {}
#endif

#if defined(PAGE_TURNING)
// The page on the panel (0 the home page, see renderer426.cpp) and when the
// next update of the weather is due by the clock, both kept through deep
// sleep. A press of KEY3 while the board waits awake on a computer's USB
// port (sleepOrWait) is kept in s_turnAsked for the wake that follows.
RTC_DATA_ATTR static uint8_t s_page = 0;
RTC_DATA_ATTR static int64_t s_nextUpdate = 0;
RTC_DATA_ATTR static bool s_turnAsked = false;
RTC_DATA_ATTR static int16_t s_lastRssi = 0;
#if defined(DISP_4G_426)
// The indoor trend of the last update, for a home page drawn again from the
// snapshot (a page turned back home), which does not read the history.
RTC_DATA_ATTR static int8_t s_inTrend = TREND_UNKNOWN;
static bool s_historyRead = false;   // this wake updated the history
#endif

// KEY3, watched every 10 ms by a task of its own from the start of each
// wake. A press is a release of 30 ms then a press of 30 ms, so the press
// that woke the board, still held at boot, is not counted again. While the
// board is busy -- drawing a page, fetching the weather -- a press is kept
// here, and the page turns once it is free; and on USB a quick tap is not
// lost between the wait loop's looks at the keys.
static volatile bool s_pageKeyPressed = false;

static void pageKeyTask(void *)
{
  pinMode(PIN_BTN_PAGE, INPUT_PULLUP);
  int low = 0, high = 0;
  bool armed = false, down = false;
  for (;;)
  {
    if (digitalRead(PIN_BTN_PAGE) == LOW)
    {
      high = 0;
      if (++low >= 3 && armed && !down)
      {
        down = true;
        s_pageKeyPressed = true;
      }
    }
    else
    {
      low = 0;
      if (++high >= 3)
      {
        armed = true;
        down = false;
      }
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

static void watchPageKey()
{
  xTaskCreate(pageKeyTask, "key3", 2048, nullptr, 2, nullptr);
}
// How long a turned page stays up before the home page comes back.
static const uint32_t PAGE_HOLD_SECONDS = 5 * 60;
#endif

#if defined(PAPER_960)
#include <ESPmDNS.h>
#include <WebServer.h>
#include "units.h"
#include "paperdiy_panel.h"

/* On USB power the PaperDIY stays awake between its updates instead of
 * sleeping (sleepOrWait): each minute it redraws the clock in the header,
 * every LIVE_NOW_MINUTES it fetches the weather again and redraws the
 * reading now, both as quick partial refreshes (no flash); the whole page,
 * with a clean refresh, comes with the next scheduled update, at most
 * LIVE_FULL_MINUTES away. Meanwhile it answers on the network as
 * http://weather.local: a page of what it shows, a picture of the screen
 * and, at /settings, the settings page (portalLiveBegin: its passwords and
 * keys are sent out as placeholders, never as they are).
 */
static const uint32_t LIVE_NOW_MINUTES = 10;
static const uint32_t LIVE_FULL_MINUTES = 30;
static const char *const LIVE_HOSTNAME = "weather";
static WebServer *s_liveServer = nullptr;   // the portal's (portal.h)
static time_t s_liveFetched = 0;   // when the reading now was fetched

static bool liveFetch()
{
#ifdef USE_HTTP
  WiFiClient client;
#elif defined(USE_HTTPS_NO_CERT_VERIF)
  WiFiClientSecure client;
  client.setInsecure();
#elif defined(USE_HTTPS_WITH_CERT_VERIF)
  WiFiClientSecure client;
  client.setCACert(cert_root_ca_bundle);
#endif
  const bool useIMS = (FORECAST_SOURCE == "ims");
  const bool useOM  = (FORECAST_SOURCE == "open-meteo");
  String failedStep;
  const unsigned long t0 = millis();
  const int rx = useIMS ? getIMSWeather(client, current, hourly, daily, failedStep)
               : useOM  ? getOpenMeteoWeather(client, current, hourly, daily, failedStep)
                        : getNWSWeather(client, current, hourly, daily, failedStep);
  Serial.printf("[live] weather fetched again: %d (%lu ms)\n", rx,
                millis() - t0);
  if (rx == HTTP_CODE_OK)
  {
    s_liveFetched = time(nullptr);
    setPageTime(s_liveFetched);
    return true;
  }
  return false;
}

static String htmlEscape(const String &in)
{
  String out;
  for (unsigned i = 0; i < in.length(); ++i)
  {
    const char c = in[i];
    if (c == '<') {out += "&lt;";}
    else if (c == '>') {out += "&gt;";}
    else if (c == '&') {out += "&amp;";}
    else if (c == '"') {out += "&quot;";}
    else {out += c;}
  }
  return out;
}

static String liveTemp(float kelvin)
{
  if (std::isnan(kelvin)) {return "--";}
  String unit = tempUnitText(); // the degree sign in it is one byte
  unit.replace("\260", "&deg;");
  return String(static_cast<int>(std::lround(tempInUnit(kelvin)))) + unit;
}

static void liveRoot()
{
  const time_t now = time(nullptr);
  String h = F("<!doctype html><meta charset=utf-8>"
               "<meta name=viewport content='width=device-width'>"
               "<meta http-equiv=refresh content=60><title>Weather</title>"
               "<body style='font-family:sans-serif;max-width:60em;margin:1.5em auto;"
               "padding:0 1em;background:#eee'>");
  h += "<h2 style='margin:0'>" + htmlEscape(CITY_STRING) + "</h2>";
  h += "<p style='font-size:2.5em;margin:.2em 0'>" + liveTemp(current.temp) + "</p>";
  h += "<p>Feels like " + liveTemp(current.feels_like) + ", humidity "
       + String(current.humidity) + "%</p>";
  if (s_liveFetched)
  {
    h += "<p>Fetched " + String((now - s_liveFetched) / 60) + " min ago.</p>";
  }
  h += F("<p><img src='/screen.bmp' style='width:100%;border:1px solid #999'"
         " alt='the screen'></p><p style='color:#666'>Build " GIT_REV
         ". <a href='/settings'>Settings</a></p>");
  s_liveServer->sendHeader("Cache-Control", "no-store");
  s_liveServer->send(200, "text/html", h);
}

/* The screen as an 8-bit grey BMP, its levels as light as they look. */
static void liveScreen()
{
  const uint8_t *frame = paper960Frame();
  if (!frame)
  {
    s_liveServer->send(404, "text/plain", "nothing drawn");
    return;
  }
  const int w = 960, h = 540;
  const uint32_t pixOff = 14 + 40 + 256 * 4, size = pixOff + w * h;
  uint8_t head[14 + 40];
  memset(head, 0, sizeof(head));
  auto put32 = [&](int at, uint32_t v) {
    for (int i = 0; i < 4; ++i) {head[at + i] = (v >> (8 * i)) & 0xFF;}
  };
  head[0] = 'B'; head[1] = 'M';
  put32(2, size); put32(10, pixOff);
  put32(14, 40); put32(18, w); put32(22, h);
  head[26] = 1; head[28] = 8;
  put32(46, 256);
  static const float VIS[16] = {0.000f, 0.031f, 0.095f, 0.129f, 0.168f, 0.221f,
                                0.259f, 0.359f, 0.429f, 0.473f, 0.595f, 0.702f,
                                0.900f, 0.927f, 0.968f, 1.000f}; // as renderer960's
  uint8_t pal[256 * 4];
  memset(pal, 0, sizeof(pal));
  for (int l = 0; l < 16; ++l)
  {
    const uint8_t v = static_cast<uint8_t>(30 + 200 * VIS[l]);
    pal[l * 4] = pal[l * 4 + 1] = pal[l * 4 + 2] = v;
  }
  s_liveServer->setContentLength(size);
  s_liveServer->sendHeader("Cache-Control", "no-store");
  s_liveServer->send(200, "image/bmp", "");
  s_liveServer->sendContent(reinterpret_cast<const char *>(head), sizeof(head));
  s_liveServer->sendContent(reinterpret_cast<const char *>(pal), sizeof(pal));
  for (int y = h - 1; y >= 0; --y)   // bottom row first
  {
    s_liveServer->sendContent(reinterpret_cast<const char *>(frame + y * w), w);
  }
}

static void liveServe()
{
  if (s_liveServer)
  {
    return;
  }
  if (MDNS.begin(LIVE_HOSTNAME))
  {
    MDNS.addService("http", "tcp", 80);
  }
  s_liveServer = &portalLiveServer();
  portalLiveBegin(LIVE_HOSTNAME);
  s_liveServer->on("/", HTTP_GET, liveRoot);
  s_liveServer->on("/screen.bmp", HTTP_GET, liveScreen);
  s_liveServer->onNotFound([]() { s_liveServer->send(404, "text/plain", "not here"); });
  s_liveServer->begin();
  Serial.println("[live] answering at http://" + WiFi.localIP().toString()
                 + " and http://" + LIVE_HOSTNAME + ".local");
}

/* Awake until the next update (`seconds` from now, at most
 * LIVE_FULL_MINUTES), keeping the page current; then a one-second sleep, so
 * the update starts as a timed wake would. Does not return. */
static void paperLive(uint64_t seconds)
{
  seconds = std::min<uint64_t>(seconds, LIVE_FULL_MINUTES * 60ULL);
  Serial.printf("[live] on USB power: awake for %u s, the clock each minute, "
                "the reading every %u min\n", static_cast<unsigned>(seconds),
                static_cast<unsigned>(LIVE_NOW_MINUTES));
  Serial.flush();
  const unsigned long t0 = millis();
  unsigned long lastFetch = millis(), lastPower = millis();
  uint64_t sleepFor = 1;
  int rssi = 0;
  if (startWiFi(rssi) == WL_CONNECTED)
  {
    liveServe();
  }
  pinMode(PIN_BTN_PORTAL, INPUT_PULLUP);
  tm t = {};
  time_t now = time(nullptr);
  localtime_r(&now, &t);
  int lastMin = t.tm_min;
  while (millis() - t0 < seconds * 1000ULL)
  {
    if (s_liveServer)
    {
      s_liveServer->handleClient();
      portalLivePoll();
    }
#if defined(PAGE_TURNING)
    if (s_pageKeyPressed)
    { // the next page: wake at once
      s_pageKeyPressed = false;
      s_turnAsked = true;
      sleepFor = 0;
      Serial.println("[live] G4: turning the page");
      break;
    }
#endif
    if (digitalRead(PIN_BTN_PORTAL) == LOW)
    { // the portal, on the next boot (see portalBtn in setup())
      Preferences prefs;
      prefs.begin(NVS_NAMESPACE, false);
      prefs.putBool("portalBtn", true);
      prefs.end();
      killWiFi();
      delay(50);
      esp_restart();
    }
    if (millis() - lastPower >= 10000)
    {
      lastPower = millis();
      if (!paperUsbPowered())
      { // unplugged: sleep out the rest, as on battery
        const uint64_t done = (millis() - t0) / 1000;
        sleepFor = seconds > done ? seconds - done : 1;
        Serial.println("[live] USB power gone: sleeping");
        break;
      }
    }
    now = time(nullptr);
    localtime_r(&now, &t);
    if (t.tm_min != lastMin)
    {
      lastMin = t.tm_min;
      const unsigned long c0 = millis();
      paperRedrawClock(t);
      Serial.printf("[live] clock %02d:%02d shown in %lu ms\n", t.tm_hour,
                    t.tm_min, millis() - c0);
    }
    if (millis() - lastFetch >= LIVE_NOW_MINUTES * 60000UL)
    {
      lastFetch = millis();
      if (WiFi.status() != WL_CONNECTED && startWiFi(rssi) == WL_CONNECTED)
      {
        liveServe();
      }
      if (WiFi.status() == WL_CONNECTED && liveFetch())
      {
        now = time(nullptr);
        localtime_r(&now, &t);
        const unsigned long c0 = millis();
        paperRedrawNow(current, t);
        Serial.printf("[live] the reading now shown in %lu ms\n", millis() - c0);
      }
    }
    delay(20);
  }
  if (s_liveServer)
  {
    s_liveServer->stop();
  }
  MDNS.end();
  killWiFi();
  esp_sleep_enable_timer_wakeup(sleepFor ? sleepFor * 1000000ULL : 100000ULL);
  enableButtonWake();
  Serial.flush();
  esp_deep_sleep_start();
}
#endif

/* Sleep until the next wake, which the caller has armed. On a XIAO board with a
 * computer on its USB port -- one sends a start-of-frame every millisecond;
 * a charger or power bank sends none -- the board waits awake instead, so
 * the port stays up: it can be flashed and its log read at any time
 * without pressing reset. The wait ends in a one-second sleep, so the next
 * wake starts exactly as a timed one would. Unplugged during the wait, it
 * sleeps out the rest; a button pressed during the wait does what it would
 * have done from sleep. `seconds` 0 is a sleep with no timer (a test card):
 * the wait lasts as long as the computer is there.
 */
#if defined(BOARD_USB_WAIT) && ARDUINO_USB_CDC_ON_BOOT
// How the last wait ended, kept through deep sleep and reported at the next
// boot: the board is off the USB port by then, so it cannot say at the time.
// 0 none, 1 the computer went, 2 the refresh button, 3 the time was up,
// 4 the page button.
RTC_DATA_ATTR static uint8_t s_waitEnd = 0;
RTC_DATA_ATTR static uint32_t s_waitSecs = 0;
#endif

static void sleepOrWait(uint64_t seconds)
{
#if defined(PAGE_TURNING)
  if (s_pageKeyPressed)
  { // KEY3 was pressed while the board was busy: the next page, now
    s_pageKeyPressed = false;
    s_turnAsked = true;
    Serial.println("[page] KEY3 pressed while busy: turning the page");
    Serial.flush();
    esp_sleep_enable_timer_wakeup(100000ULL);
    esp_deep_sleep_start();
  }
#endif
#if defined(PAPER_960)
  if (PAPER_LIVE && seconds > 2)
  {
    paperLive(seconds);
  }
#endif
#if defined(BOARD_USB_WAIT) && ARDUINO_USB_CDC_ON_BOOT
  if ((seconds == 0 || seconds > 2) && HWCDC::isPlugged())
  {
    Serial.println("[usb] computer attached: waiting awake, not asleep");
    Serial.flush();
    pinMode(PIN_BTN_PORTAL, INPUT_PULLUP);
    if (PIN_BTN_REFRESH != PIN_UNUSED)
    {
      pinMode(PIN_BTN_REFRESH, INPUT_PULLUP);
    }
#if defined(PAGE_TURNING)
    pinMode(PIN_BTN_PAGE, INPUT_PULLUP);
#endif
    const unsigned long t0 = millis();
    const uint64_t waitMs = seconds ? (seconds - 1) * 1000ULL : 0;
    uint64_t left = 1;
    bool timed = (seconds != 0);
    // The core calls the computer gone when its 1 ms start-of-frame has
    // been missing for 5 ms. Hold out for 3 s of silence before believing
    // it: a glitch on the bus must not end the wait (it did, on the EE02
    // and the EE05, both on a computer's port the whole time).
    unsigned long quietSince = 0;
    s_waitEnd = 3;
    while (seconds == 0 || millis() - t0 < waitMs)
    {
      if (!HWCDC::isPlugged())
      {
        if (quietSince == 0)
        {
          quietSince = millis() | 1;
        }
        else if (millis() - quietSince >= 3000)
        {
          const uint64_t elapsed = millis() - t0;
          left = seconds ? ((elapsed < waitMs) ? (waitMs - elapsed) / 1000ULL + 1 : 1) : 0;
          s_waitEnd = 1;
          break;
        }
      }
      else
      {
        quietSince = 0;
      }
      if (digitalRead(PIN_BTN_PORTAL) == LOW)
      { // the portal, on the next boot (see portalBtn in setup())
        Preferences prefs;
        prefs.begin(NVS_NAMESPACE, false);
        prefs.putBool("portalBtn", true);
        prefs.end();
        delay(50);
        esp_restart();
      }
      if (PIN_BTN_REFRESH != PIN_UNUSED
          && digitalRead(PIN_BTN_REFRESH) == LOW)
      {
        left = 1;                    // a refresh: wake in a second
        timed = true;
        s_waitEnd = 2;
        break;
      }
#if defined(PAGE_TURNING)
      if (s_pageKeyPressed)
      {
        s_pageKeyPressed = false;
        left = 0;                    // the next page: wake at once (100 ms)
        timed = true;
        s_turnAsked = true;
        s_waitEnd = 4;
        break;
      }
#endif
      delay(20);
    }
    s_waitSecs = (millis() - t0) / 1000;
    if (timed)
    {
      // left 0: a page turn, which someone is waiting for
      esp_sleep_enable_timer_wakeup(left ? left * 1000000ULL : 100000ULL);
    }
    enableButtonWake();
  }
#else
  (void)seconds;
#endif
  esp_deep_sleep_start();
}

/* A wake that could not fetch the weather. True if the screen should be
 * left as it is: the weather is on it, and it has been there for less than
 * OUTAGE_GRACE minutes of failed attempts (or for any time at all when
 * OUTAGE_GRACE is negative, "always").
 *
 * Only a wake by the timer holds the screen. Someone who pressed a button
 * or reset the device is standing in front of it waiting for something to
 * happen, and is owed the reason that nothing did.
 */
static bool holdLastScreen()
{
#if defined(SIMULATE_OUTAGE)
  const bool byTimer = true;
#else
  const bool byTimer =
    (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER);
#endif
  Preferences store;
  store.begin(NVS_NAMESPACE, false);
  const bool good = store.getBool("goodScreen", false) && store.getLong64("screenTime", 0) > 0;
  const int age = store.getInt("outageMin", 0);
  const bool hold = good && byTimer && (OUTAGE_GRACE < 0 || age < OUTAGE_GRACE);
  if (good && !hold)
  { // an error screen is about to replace the weather
    store.putBool("goodScreen", false);
  }
  store.end();
  if (hold)
  {
    Serial.println("[outage] " + String(age) + " min without an update; "
                   "leaving the last weather on the screen ("
                   + (OUTAGE_GRACE < 0 ? String("for as long as it lasts")
                                       : "up to " + String(OUTAGE_GRACE)
                                         + " min")
                   + ")");
  }
  return hold;
} // end holdLastScreen

// Only allow page turns and outage redraws from the most recent update.
// Record the intended timestamp before drawing, so interrupted file swaps
// cannot roll the screen back to an older, still-valid snapshot.
static bool loadDisplayedWeather(snapshot_meta_t &meta)
{
  Preferences p;
  p.begin(NVS_NAMESPACE, true);
  const int64_t expected = p.getLong64("screenTime", 0);
  const bool good = p.getBool("goodScreen", false);
  p.end();
  if (!good || expected <= 0) return false;
  if (!snapshotLoad(current, hourly, daily, alerts, air_quality, meta) ||
      meta.when != expected)
  {
    alerts.clear();
    snapshotForget();
    p.begin(NVS_NAMESPACE, false);
    p.remove("screenTime");
    p.end();
    return false;
  }
  HOURLY_GRAPH_MAX = std::min(HOURLY_GRAPH_MAX,
                              std::max(8, static_cast<int>(meta.graphHours)));
  return true;
}

static void appendNote(String &notes, const String &note)
{
  if (note.isEmpty()) return;
  if (!notes.isEmpty()) notes += "; ";
  notes += note;
}

/* The weather page. `stale` marks the time in the status bar as old. */
static void drawWeatherPage(const tm &timeInfo, const String &dateStr,
                            const String &refreshTimeStr,
                            const String &statusStr, int rssi,
                            uint32_t batteryVoltage,
                            const pollen_info_t &pollen, float inTemp,
                            float inHumidity, bool stale, bool alertFailure)
{
  const time_t now = time(nullptr);
  alerts.erase(std::remove_if(alerts.begin(), alerts.end(),
      [now](const owm_alerts_t &a) { return a.end > 0 && a.end <= now; }), alerts.end());
  int64_t expiry = 0;
  for (const auto &a : alerts)
  {
    if (a.end > 0 && (!expiry || a.end < expiry)) expiry = a.end;
  }
  Preferences state;
  state.begin(NVS_NAMESPACE, false);
  if (state.getLong64("alertUntil", 0) != expiry) state.putLong64("alertUntil", expiry);
  state.end();
  ALERT_FAILURE = alertFailure;
#if defined(GREYS_75) || defined(DISP_7C_E6) || defined(DISP_3C_B)
  prepareDashboardAlerts(alerts);
#endif
#ifdef DISP_7C_709
  layout709Begin(alerts, hourly);
#endif
#if defined(DISP_4G_426)
  // this wake's trend if it read the history, else the last update's
  if (s_historyRead)
  {
    s_inTrend = static_cast<int8_t>(historyIndoorTrend());
  }
  INDOOR_TREND_426 = s_inTrend;
  ALERT_426 = !alerts.empty();
#endif
#if defined(GREYS_75)
#if DISPLAY_ALERTS
  ALERT_75 = !alerts.empty();
#else
  ALERT_75 = false;
#endif
  const uint32_t cpuMhz = getCpuFrequencyMhz();
  if (cpuMhz < 240)
  {
    setCpuFrequencyMhz(240);
  }
#endif
#if defined(DISP_7C_E6)
  e6ArmFastRefresh(FAST_REFRESH);
#endif
  initDisplay();
  do
  {
    fillDisplayBackground();
    drawCurrentConditions(current, daily[0], air_quality, pollen,
                          inTemp, inHumidity);
    drawOutlookGraph(hourly, daily, timeInfo);
    drawForecast(daily, timeInfo);
    drawLocationDate(CITY_STRING, dateStr);
#if DISPLAY_ALERTS
    drawAlerts(alerts, CITY_STRING, dateStr);
#endif
    drawStatusBar(statusStr, refreshTimeStr, rssi, batteryVoltage,
                  historyBatteryDaysLeft(), stale);
  } while (display.nextPage());
  powerOffDisplay();
#if defined(GREYS_75)
  if (getCpuFrequencyMhz() != cpuMhz)
  {
    setCpuFrequencyMhz(cpuMhz);
  }
#endif
#if defined(PAGE_TURNING)
  s_page = 0;
#endif
} // end drawWeatherPage

/* The first failed wake of an outage: the last weather is drawn once more
 * with its time marked as old -- in red, or with a warning sign where there
 * is no red -- so that the screen itself says the forecast is not current.
 * The later wakes of the same outage leave the screen alone. `reason` goes
 * in the status bar. True if the page was drawn.
 */
static bool markStale(const String &reason, int rssi, uint32_t batteryVoltage)
{
  Preferences store;
  store.begin(NVS_NAMESPACE, false);
  const int64_t expires = store.getLong64("alertUntil", 0);
  const bool marked = store.getBool("staleShown", false)
                      && !(expires > 0 && time(nullptr) >= expires);
  store.end();
  if (marked)
  {
    return false;
  }

  snapshot_meta_t meta;
  if (!loadDisplayedWeather(meta))
  { // nothing was drawn, so a later wake of this outage may try again
    Serial.println("[outage] no saved weather to draw again");
    return false;
  }
  // The page is marked as shown before it is drawn, not after: a wake cut
  // short in the middle of the refresh must not try again every time.
  store.begin(NVS_NAMESPACE, false);
  store.putBool("staleShown", true);
  store.end();
  // the page as it was: its own time, its own graph length
  setenv("TZ", TIMEZONE, 1);
  tzset();
  const time_t when = static_cast<time_t>(meta.when);
  tm timeInfo = {};
  localtime_r(&when, &timeInfo);
  setSunTimes(current.sunrise, current.sunset);
  setPageTime(when);
  // The trends and the battery estimate come from the history. Nothing
  // new is known about the weather, so only the battery gets a sample --
  // and nothing at all if the clock is not set, as a record dated 1970
  // would throw the others out.
  if (time(nullptr) > 1600000000L)
  {
    prefs.begin(NVS_NAMESPACE, false);
#if BATTERY_MONITORING
    historyUpdate(time(nullptr), NAN, NAN, batteryVoltage, prefs);
#else
    historyUpdate(time(nullptr), NAN, NAN, 0, prefs);
#endif
#if defined(DISP_4G_426)
    s_historyRead = true;
#endif
    prefs.end();
  }

  Serial.println("[outage] drawing the weather of " + meta.refreshTime
                 + " again, marked as old");
  const unsigned long drawStart = millis();
  drawWeatherPage(timeInfo, meta.date, meta.refreshTime, reason, rssi,
                  batteryVoltage, meta.pollen, meta.inTemp, meta.inHumidity,
                  true, meta.alertsUnavailable);
  wakeDiag.drawMs = millis() - drawStart;
  return true;
} // end markStale

/* On the way to sleep: if this wake did not get the weather, the outage is
 * older by the wake and by the sleep that follows it. Counted this way
 * rather than read off the clock because one of the failures is not having
 * a clock.
 */
static void countOutage(unsigned long startTime, uint64_t sleepSeconds)
{
  if (wakeDiag.outcome != DIAG_HELD && wakeDiag.outcome != DIAG_STALE
   && wakeDiag.outcome != DIAG_WIFI
   && wakeDiag.outcome != DIAG_CLOCK && wakeDiag.outcome != DIAG_WEATHER)
  {
    return;
  }
  Preferences store;
  store.begin(NVS_NAMESPACE, false);
  const int age = store.getInt("outageMin", 0);
  if (age < 100000)
  {
    const uint64_t seconds = sleepSeconds + (millis() - startTime) / 1000;
    store.putInt("outageMin", age + static_cast<int>((seconds + 30) / 60));
  }
  store.end();
} // end countOutage

/* Put esp32 into ultra low-power deep sleep (<11μA).
 * Aligns wake time to the minute. Sleep times defined in config.cpp.
 */
void beginDeepSleep(unsigned long startTime, tm *timeInfo)
{
  disarmDoubleReset();
  if (!getLocalTime(timeInfo))
  {
    Serial.println(TXT_REFERENCING_OLDER_TIME_NOTICE);
  }

  tm local = *timeInfo;
  uint64_t sleepDuration = nextWeatherWake(mktime(&local), SLEEP_DURATION,
                                          WAKE_TIME, BED_TIME);

  // add extra delay to compensate for esp32's with fast RTCs.
  sleepDuration += 3ULL;
  sleepDuration *= 1.0015f;

#if DEBUG_LEVEL >= 1
  printHeapUsage();
#endif

  countOutage(startTime, sleepDuration);
  diagSave(startTime, static_cast<uint32_t>(sleepDuration));
#if defined(PAGE_TURNING)
  s_nextUpdate = static_cast<int64_t>(time(nullptr)) + sleepDuration;
#endif
  esp_sleep_enable_timer_wakeup(sleepDuration * 1000000ULL);
  enableButtonWake();
  Serial.print(TXT_AWAKE_FOR);
  Serial.println(" "  + String((millis() - startTime) / 1000.0, 3) + "s");
  Serial.print(TXT_ENTERING_DEEP_SLEEP_FOR);
  Serial.println(" " + String(sleepDuration) + "s");
  sleepOrWait(sleepDuration);
} // end beginDeepSleep

/* Put esp32 into deep sleep for a fixed number of minutes.
 *
 * Used instead of beginDeepSleep() when WiFi or time sync fails: those paths
 * cannot trust the clock (a fresh boot starts at the 1970 epoch until NTP
 * syncs), and beginDeepSleep()'s bedtime-aligned math computed from a bogus
 * clock can schedule multi-hour sleeps. A plain fixed interval means the
 * device just keeps retrying and recovers on its own once its network is
 * reachable again.
 */
void beginFixedSleep(unsigned long startTime, unsigned long minutes)
{
  disarmDoubleReset();
  countOutage(startTime, minutes * 60ULL);
  diagSave(startTime, static_cast<uint32_t>(minutes * 60UL));
#if defined(PAGE_TURNING)
  s_nextUpdate = static_cast<int64_t>(time(nullptr)) + minutes * 60LL;
#endif
  esp_sleep_enable_timer_wakeup(minutes * 60ULL * 1000000ULL);
  enableButtonWake();
  Serial.print(TXT_AWAKE_FOR);
  Serial.println(" " + String((millis() - startTime) / 1000.0, 3) + "s");
  Serial.print(TXT_ENTERING_DEEP_SLEEP_FOR);
  Serial.println(" " + String(minutes) + "min");
  sleepOrWait(minutes * 60ULL);
} // end beginFixedSleep

#if defined(PAGE_TURNING)
/* A wake that only changes the page. KEY3 turns to the next page (after
 * the last, the home page again); a turned page goes back to the home page
 * after PAGE_HOLD_SECONDS, or with the next update, whichever is sooner.
 * Drawn from the weather the last update kept, without the network.
 * Returns, with nothing drawn, if nothing was kept: the wake then updates
 * the weather as any other would.
 */
static void turnPage(bool next, unsigned long startTime,
                     uint32_t batteryVoltage)
{
  snapshot_meta_t meta;
  if (!loadDisplayedWeather(meta))
  {
    Serial.println("[page] no saved weather to draw; updating instead");
    return;
  }
  const uint8_t page = next ? (s_page + 1) % PAGES_426 : 0;
  Serial.printf("[page] %s: page %u\n", next ? "turned" : "back home",
                static_cast<unsigned>(page));
  setenv("TZ", TIMEZONE, 1);
  tzset();
  const time_t when = static_cast<time_t>(meta.when);
  setSunTimes(current.sunrise, current.sunset);
  setPageTime(when);
  // someone is waiting for this page: draw it at full speed (the board
  // runs at 80 MHz to save the battery, and drawing took 0.8 s for a black
  // and white page, 2.4 s for the grey home page at that speed)
  const uint32_t cpuMhz = getCpuFrequencyMhz();
  setCpuFrequencyMhz(240);
  const unsigned long drawStart = millis();
  Preferences store;
  store.begin(NVS_NAMESPACE, true);
  const bool stale = store.getBool("staleShown", false);
  if (page == 0)
  {
#if BATTERY_MONITORING
    historyLoad(when, batteryVoltage, store);
#else
    historyLoad(when, 0, store);
#endif
    store.end();
    tm timeInfo = {};
    localtime_r(&when, &timeInfo);
    drawWeatherPage(timeInfo, meta.date, meta.refreshTime, meta.status, s_lastRssi,
                    batteryVoltage, meta.pollen, meta.inTemp,
                    meta.inHumidity, stale, meta.alertsUnavailable);
  }
  else
  {
    store.end();
#if !defined(GREYS_75)
    // black and white, for the panel's quicker refresh (the 7.5in's
    // forecast page stays in greys: its words are smoothed)
    setGreyMode426(false);
#endif
    initDisplay();
    do
    {
      drawPage426(page, current, hourly, daily, air_quality, meta.pollen,
                  meta.inTemp, meta.inHumidity, CITY_STRING, meta.date,
                  meta.refreshTime, batteryVoltage, stale, meta.status);
    } while (display.nextPage());
    powerOffDisplay();
#if !defined(GREYS_75)
    setGreyMode426(true);
#endif
  }
  s_page = page;
  Serial.printf("[page] drawn in %lu ms\n", millis() - drawStart);
  setCpuFrequencyMhz(cpuMhz);

  // a key still held would wake the board again at once
  pinMode(PIN_BTN_PAGE, INPUT_PULLUP);
  const unsigned long held = millis();
  while (digitalRead(PIN_BTN_PAGE) == LOW && millis() - held < 5000)
  {
    delay(10);
  }
  const int64_t now = static_cast<int64_t>(time(nullptr));
  uint64_t seconds = (s_nextUpdate > now)
                   ? static_cast<uint64_t>(s_nextUpdate - now)
                   : PAGE_HOLD_SECONDS;
  if (page != 0)
  {
    seconds = std::min<uint64_t>(seconds, PAGE_HOLD_SECONDS);
  }
  seconds = std::max<uint64_t>(seconds, 5);
  esp_sleep_enable_timer_wakeup(seconds * 1000000ULL);
  enableButtonWake();
  Serial.print(TXT_AWAKE_FOR);
  Serial.println(" " + String((millis() - startTime) / 1000.0, 3) + "s");
  Serial.print(TXT_ENTERING_DEEP_SLEEP_FOR);
  Serial.println(" " + String(static_cast<uint32_t>(seconds)) + "s");
  sleepOrWait(seconds);
} // end turnPage
#endif

/* Program entry point.
 */
void setup()
{
  unsigned long startTime = millis();
  Serial.begin(115200);
#if defined(BOARD_USB_WAIT)
  // Serial is the USB port here (UART0's pins drive the panel). Without a
  // computer listening, every print would wait out its timeout, so keep it
  // short -- but not 0: this core's HWCDC::write counts its retries down
  // from the timeout and tests for 0 after the decrement, so from 0 it wraps
  // and waits for ever. That hung every wake after a flash (esptool reads
  // the first lines, then lets go) until something opened the port again.
  // At 20 ms one write gives up, the driver marks the host gone, and the
  // rest are dropped at once.
  Serial.setTxTimeoutMs(20);
#endif
#if defined(PAGE_TURNING)
#if !defined(DISP_426_ON_E6)
  watchPageKey();
#endif
#endif
  Serial.println("[build] " GIT_REV " (" __DATE__ " " __TIME__ ")");
#if defined(PAPER_960)
  PAPER_LIVE = paperUsbPowered();
  if (PAPER_LIVE)
  {
    Serial.println("[live] on USB power: staying awake between updates");
  }
#endif
#if defined(BOARD_USB_WAIT) && ARDUINO_USB_CDC_ON_BOOT
  if (s_waitEnd != 0)
  {
    static const char *const why[] = {"", "the computer went (3 s without "
      "USB frames)", "the refresh button", "its time was up",
      "the page button"};
    Serial.printf("[usb] the last wait ended after %u s: %s\n",
                  static_cast<unsigned>(s_waitSecs), why[s_waitEnd]);
    s_waitEnd = 0;
  }
#endif
#if defined(USE_HTTPS_NO_CERT_VERIF)
  Serial.println("[tls] certificates are NOT verified (config_local.h)");
#endif

#if DEBUG_LEVEL >= 1
  printHeapUsage();
#endif

  wakeDiag.outcome = DIAG_OTHER;
  wakeDiag.cause = static_cast<uint8_t>(esp_sleep_get_wakeup_cause());

#if defined(DISP_7C_E6) && defined(E6_TEST_CARD)
  // Bring-up build for the 7.3in Spectra 6: the ink card, then sleep until
  // reset
#ifdef E6_EXTRA_TEST_CARD
  e6ArmFastRefresh(true);
#endif
  initDisplay();
  do
  {
    fillDisplayBackground();
#ifdef E6_EXTRA_TEST_CARD
    drawTestCardE6Extra();
#else
    drawTestCardE6();
#endif
  } while (display.nextPage());
  powerOffDisplay();
  Serial.println("[e6] test card drawn, sleeping");
  esp_deep_sleep_start();
#endif
#if defined(DISP_7C_709) && defined(EPD709_TEST_CARD)
  // Bring-up build: no WiFi, no settings, just the test card, then sleep
  // until the reset button is pressed.
  initDisplay();
  do
  {
#if defined(EPD709_TEST_CARD_PAGE) && EPD709_TEST_CARD_PAGE == 9
    drawTestCard709InkScan();
#else
    drawTestCard709();
#endif
  } while (display.nextPage());
  powerOffDisplay();
  Serial.println("[epd709] test card drawn, sleeping");
  sleepOrWait(0);
#endif
#if defined(GREYS_75) && defined(GREY75_TEST_CARD)
  // The 7.5in greys card: no WiFi, no settings; then it waits (on USB) or
  // sleeps until reset.
  initDisplay();
  do
  {
    drawTestCard75();
  } while (display.nextPage());
  powerOffDisplay();
  Serial.println("[grey75] test card drawn");
  sleepOrWait(0);
#endif
#if defined(DISP_4G_426) && defined(EE05_TEST_CARD)
  // The greys card: no WiFi, no settings; then it waits (on USB) or sleeps
  // until reset.
  initDisplay();
  do
  {
    drawTestCard426();
  } while (display.nextPage());
  powerOffDisplay();
  Serial.println("[ee05] test card drawn");
  sleepOrWait(0);
#endif

  disableBuiltinLED();
  // Before any SPI activity: an unparked microSD slot on the panel's bus
  // stops the display refreshing whenever a card is inserted.
  idleSDCard();

  // Load WiFi/location/time/battery/widget-layout settings from
  // data/config.json (LittleFS). Falls back to the compiled-in defaults in
  // config.cpp if the file is missing or invalid.
  loadSettings();

  // Open namespace for read/write to non-volatile storage
  prefs.begin(NVS_NAMESPACE, false);

  // Everything cached between wakes was fetched for one place, from one
  // set of sources, in one time zone. When any of those changes -- in the
  // portal or by uploading a new config.json -- the caches go, or the next
  // refresh would show the new city's forecast with the old city's rain,
  // pollen and air quality. (Adding a source to this key drops the caches
  // once, on the first wake of the firmware that added it.)
  {
    const String place = LAT + "," + LON + "|" + CURRENT_SOURCE + "|"
                       + TIMEZONE + "|" + FORECAST_SOURCE + ":"
                       + String(IMS_LOCATION_ID) + "|" + AQI_SOURCE + ":"
                       + String(IL_AQ_STATION_ID);
    if (!prefs.isKey("cfgKey"))
    { // the first wake of a firmware that keeps this record: what is
      // cached was fetched under the settings in force, so it stays
      prefs.putString("cfgKey", place);
    }
    else if (prefs.getString("cfgKey", "") != place)
    {
      static const char *const CACHES[] = {
        "qpfStamp", "qpfBlob", "qpfTime", "gustBlob", "skyBlob", "feelBlob",
        "pollenStamp", "pollenTree", "pollenGrass", "pollenWeed", "pollenMax",
        "airnowStamp", "airnowAqi", "omStamp", "omHum", "omDew", "omPres",
        "omVis", "dayStamp", "dayHi", "dayLo", "nwsLat", "nwsLon", "nwsFc",
        "nwsFcH", "wxhist", "ilaqStamp", "ilaqValid", "ilaqIdx",
        "goodScreen", "outageMin", "staleShown", "alertUntil", "screenTime"};
      for (const char *key : CACHES)
      {
        if (prefs.isKey(key))
        {
          prefs.remove(key);
        }
      }
      snapshotForget();
      prefs.putString("cfgKey", place);
      Serial.println("[cache] location, source or time zone changed; "
                     "cached weather dropped");
    }
  }

  const esp_sleep_wakeup_cause_t wakeCause = esp_sleep_get_wakeup_cause();
  const bool buttonPortal = (wakeCause == ESP_SLEEP_WAKEUP_EXT0);
  const bool unconfigured = (strcmp(WIFI_SSID, "ssid") == 0);
  const bool forcePortalFlag =
#if defined(FORCE_PORTAL)
      true;
#else
      false;
#endif
  const bool portalBtnSaved = prefs.getBool("portalBtn", false);

#if BATTERY_MONITORING
  uint32_t batteryVoltage = readBatteryVoltage();
  Serial.print(TXT_BATTERY_VOLTAGE);
  Serial.println(": " + String(batteryVoltage) + "mv");

  // A reading below 1.0 V means no LiPo cell is connected (e.g. XIAO EE02 or
  // EE05 powered from USB with the battery unplugged or switched off; a real
  // cell's protection circuit cuts off around 2.4-2.8 V). Setup/portal
  // requests are also allowed through so a USB-powered fresh flash never
  // locks itself out before WiFi is configured.
  const bool batteryPresent = (batteryVoltage >= 1000);
  bool lowBat = prefs.getBool("lowBat", false);

  if (batteryPresent && !buttonPortal && !portalBtnSaved && !unconfigured
      && !forcePortalFlag && batteryVoltage <= LOW_BATTERY_VOLTAGE)
  {
    const bool critical = batteryVoltage <= CRIT_LOW_BATTERY_VOLTAGE;
    // minutes since the low-battery page was last drawn
    const int lowMin = prefs.getInt("lowBatMin", 0);
    if (lowBat == false || (!critical && lowMin >= 24 * 60))
    { // battery is low for the first time, or the page is a day old
      prefs.putBool("lowBat", true);
      prefs.putBool("goodScreen", false);
      prefs.putInt("lowBatMin", 0);
      prefs.end();
      DARK_MODE = false;   // a white page, whatever the portal says
      initDisplay();
      do
      {
        drawError(battery_alert_0deg_196x196, TXT_LOW_BATTERY, "", true);
      } while (display.nextPage());
      powerOffDisplay();
    }
    else if (!critical)
    {
      prefs.putInt("lowBatMin", lowMin
                   + static_cast<int>((batteryVoltage <= VERY_LOW_BATTERY_VOLTAGE)
                                      ? VERY_LOW_BATTERY_SLEEP_INTERVAL
                                      : LOW_BATTERY_SLEEP_INTERVAL));
      prefs.end();
    }
    else
    {
      prefs.end();
    }

    const unsigned long sleepMin =
        critical ? 0UL
        : (batteryVoltage <= VERY_LOW_BATTERY_VOLTAGE)
            ? VERY_LOW_BATTERY_SLEEP_INTERVAL
            : LOW_BATTERY_SLEEP_INTERVAL;
    if (critical)
    { // critically low battery
      // don't set esp_sleep_enable_timer_wakeup();
      // We won't wake up again until someone manually presses the RST button.
      Serial.println(TXT_CRIT_LOW_BATTERY_VOLTAGE);
      Serial.println(TXT_HIBERNATING_INDEFINITELY_NOTICE);
    }
    else if (batteryVoltage <= VERY_LOW_BATTERY_VOLTAGE)
    { // very low battery
      esp_sleep_enable_timer_wakeup(sleepMin * 60ULL * 1000000ULL);
      enableButtonWake();
      Serial.println(TXT_VERY_LOW_BATTERY_VOLTAGE);
      Serial.print(TXT_ENTERING_DEEP_SLEEP_FOR);
      Serial.println(" " + String(sleepMin) + "min");
    }
    else
    { // low battery
      esp_sleep_enable_timer_wakeup(sleepMin * 60ULL * 1000000ULL);
      enableButtonWake();
      Serial.println(TXT_LOW_BATTERY_VOLTAGE);
      Serial.print(TXT_ENTERING_DEEP_SLEEP_FOR);
      Serial.println(" " + String(sleepMin) + "min");
    }
    wakeDiag.batteryMv = static_cast<uint16_t>(batteryVoltage);
    diagOutcome(DIAG_BATTERY, 0, "");
    diagSave(startTime, sleepMin * 60UL);
    if (critical)
    {
      esp_deep_sleep_start();
    }
    sleepOrWait(sleepMin * 60ULL);
  }
  // battery is no longer low (or no battery is attached), reset NVS state
  if (lowBat == true && (!batteryPresent || batteryVoltage > LOW_BATTERY_VOLTAGE))
  {
    prefs.putBool("lowBat", false);
    prefs.putInt("lowBatMin", 0);
  }
#else
  uint32_t batteryVoltage = UINT32_MAX;
#endif

  // CONFIGURATION WEB PORTAL
  // Entered when the RST button was pressed twice a few seconds apart (the
  // NVS "drd" marker from the interrupted boot is still armed), or
  // automatically when the device has no WiFi configured (fresh flash).
  // Arming happens after the low-battery check above so a battery-protection
  // wake can neither trigger nor be interrupted into the portal.
#if defined(BOARD_PORTAL_BUTTON)
  // This board has a dedicated portal button, so the double-reset detector
  // is unnecessary -- and skipping it means an interrupted wake (a firmware
  // flash, most commonly) no longer drops the next boot into the portal.
  // The one request kept across a restart is the portal button pressed
  // while the board waited awake on USB (sleepOrWait): a marker of its own,
  // which nothing else sets.
  bool portalRequested = portalBtnSaved;
  if (portalRequested)
  {
    prefs.putBool("portalBtn", false);
  }
  prefs.putBool("drd", false);
#else
  bool portalRequested = prefs.getBool("drd", false);
  size_t drdWritten = prefs.putBool("drd", true); // armed; disarmed once WiFi connect concludes
#if DEBUG_LEVEL >= 0
  Serial.printf("[drd] marker was %d, armed (%u bytes written)\n",
                portalRequested, drdWritten);
#endif
#endif // BOARD_RETERMINAL_E1002
#if defined(FORCE_PORTAL)
  Serial.println("[test] FORCE_PORTAL: opening the portal");
  portalRequested = true;
#endif
  // Wake buttons (see enableButtonWake): the PORTAL button wakes via EXT0,
  // the REFRESH button via EXT1. A refresh-button wake needs no special
  // handling -- proceeding with a normal update IS the response.
  if (wakeCause == ESP_SLEEP_WAKEUP_EXT1)
  {
#if defined(PAGE_TURNING) && !defined(DISP_426_ON_E6)
    if (esp_sleep_get_ext1_wakeup_status() & (1ULL << PIN_BTN_PAGE))
    {
      Serial.println("Woken by page button.");
    }
    else
#endif
    Serial.println("Woken by refresh button.");
  }
  if (portalRequested || buttonPortal || unconfigured)
  {
    prefs.putBool("drd", false);
    prefs.putBool("goodScreen", false); // the setup screen replaces it
    prefs.end();
    if (unconfigured)
    {
      Serial.println("No WiFi configured, starting setup hotspot.");
    }
    else if (buttonPortal)
    {
      Serial.println("Woken by portal button, starting configuration portal.");
    }
    else
    {
#if defined(BOARD_PORTAL_BUTTON)
      Serial.println("Portal button pressed, starting configuration portal.");
#else
      Serial.println("Double reset detected, starting configuration portal.");
#endif
    }
    wakeDiag.batteryMv = static_cast<uint16_t>(batteryVoltage);
    runConfigPortal(unconfigured,
                    batteryVoltage >= 1000 && batteryVoltage <= LOW_BATTERY_VOLTAGE);
  }

#if !defined(BOARD_PORTAL_BUTTON)
  // A press of RST may be the first of two. Starting WiFi at once meant the
  // second press cut a connection short as it was being made, and some
  // routers then refuse the display for a minute or two (seen: 123 s of
  // attempts without an answer). So after a reset, not after a timer wake,
  // nothing touches the radio for the time a second press takes.
  if (wakeCause == ESP_SLEEP_WAKEUP_UNDEFINED)
  {
    Serial.println("[drd] reset: waiting 3 s for a second press");
    delay(3000);
  }
#endif

  // All data should have been loaded from NVS. Close filesystem.
  prefs.end();

#if defined(PAGE_TURNING)
  // KEY3, or a turned page whose time is up: a new page, not new weather
  {
    const bool byKey = (wakeCause == ESP_SLEEP_WAKEUP_EXT1)
      && (esp_sleep_get_ext1_wakeup_status() & (1ULL << PIN_BTN_PAGE));
    const bool asked = s_turnAsked;
    s_turnAsked = false;
    const bool backHome = (wakeCause == ESP_SLEEP_WAKEUP_TIMER) && s_page != 0
      && static_cast<int64_t>(time(nullptr)) + 30 < s_nextUpdate;
    if (byKey || asked || backHome)
    {
      turnPage(byKey || asked, startTime, batteryVoltage);
    }
  }
#endif

  String statusStr = {};
  String tmpStr = {};
  // A request that failed without costing the page anything worth a warning
  // on it (pollen, AirNow): not shown on the display, but kept for the
  // portal's diagnostics, which is where someone wondering about an empty
  // pollen reading will look.
  String quietNote = {};
  tm timeInfo = {};

  // START WIFI
  int wifiRSSI = 0; // “Received Signal Strength Indicator"
#if BATTERY_MONITORING
  wakeDiag.batteryMv = static_cast<uint16_t>(batteryVoltage);
#endif
  unsigned long phaseStart = millis();
  wl_status_t wifiStatus = startWiFi(wifiRSSI);
#if defined(SIMULATE_OUTAGE)
  Serial.println("[test] SIMULATE_OUTAGE: behaving as if WiFi had failed");
  wifiStatus = WL_NO_SSID_AVAIL;
  wifiRSSI = 0;
#endif
  wakeDiag.wifiMs = millis() - phaseStart;
  wakeDiag.rssi = static_cast<int8_t>(constrain(wifiRSSI, -127, 0));
  if (wifiStatus != WL_CONNECTED)
  { // WiFi Connection Failed
    // Ask for the failure detail (possibly incorrect password, network not
    // found, no response...) before killWiFi(), which could clear the
    // stored disconnect reason.
    String wifiDetail = getWifiFailureDetail(wifiStatus);
    killWiFi();

    const char *errTitle;
    String errLine2;
    if (wifiStatus == WL_NO_SSID_AVAIL)
    { // the scan found no network with this name; show the SSID being sought
      // so a typo in config.json is immediately visible. (Also reported for
      // 5GHz-only networks -- the ESP32 only supports 2.4GHz.)
      errTitle = TXT_NETWORK_NOT_AVAILABLE;
      errLine2 = "'" + String(WIFI_SSID) + "'";
    }
    else
    {
      errTitle = TXT_WIFI_CONNECTION_FAILED;
      errLine2 = wifiDetail;
    }
    Serial.println(String(errTitle) + " - " + errLine2);

    // The device retries every WIFI_RETRY_INTERVAL minutes until it
    // reconnects, which may mean many failed attempts in a row while out of
    // range. The e-paper refresh is by far the most expensive part of a
    // wake, so only redraw the error screen when it isn't already showing
    // this exact error (tracked in non-volatile storage, same pattern as the
    // low-battery screen).
    if (holdLastScreen())
    {
      diagOutcome(markStale(errTitle, 0, batteryVoltage) ? DIAG_STALE
                                                         : DIAG_HELD,
                  0, String(errTitle) + ": " + errLine2);
      beginFixedSleep(startTime, WIFI_RETRY_INTERVAL);
    }
    diagOutcome(DIAG_WIFI, 0,
                String(errTitle) + ": " + errLine2);
    String errDescriptor = String(errTitle) + "|" + errLine2;
    prefs.begin(NVS_NAMESPACE, false);
    // isKey check avoids Preferences logging a spurious NOT_FOUND error on
    // the first failure, before the marker exists
    bool alreadyShown = prefs.isKey("wifiErr")
                     && (prefs.getString("wifiErr", "") == errDescriptor);
    if (!alreadyShown)
    {
      prefs.putString("wifiErr", errDescriptor);
      // this screen replaces any other error screen
      if (prefs.isKey("timeErr")) { prefs.remove("timeErr"); }
      if (prefs.isKey("apiErr"))  { prefs.remove("apiErr"); }
    }
    prefs.end();
    if (!alreadyShown)
    {
      initDisplay();
      do
      {
        fillDisplayBackground();
        drawError(wifi_x_196x196, errTitle, errLine2);
      } while (display.nextPage());
      powerOffDisplay();
    }

    beginFixedSleep(startTime, WIFI_RETRY_INTERVAL);
  }

  // WiFi is connected: clear the WiFi error marker -- whatever is drawn
  // from here on (weather data or a different error screen) replaces the
  // WiFi error screen, so a future WiFi failure must be drawn again.
  prefs.begin(NVS_NAMESPACE, false);
  if (prefs.isKey("wifiErr"))
  {
    prefs.remove("wifiErr");
  }
  prefs.end();

  // TIME SYNCHRONIZATION
  // The ESP32's RTC keeps time through deep sleep, but its slow clock is an
  // RC oscillator: it wanders by up to a minute over a few hours, and since
  // each wake is scheduled by that same clock the device always believes it
  // woke exactly on the minute while the real time slips. So the wake never
  // blocks on SNTP while the last sync (NVS "lastNtpSync") is recent -- the
  // RTC is good enough to start the API calls -- but SNTP is still kicked
  // off in the background and, once it has answered (well within the ~10 s
  // of network traffic), the corrected clock is what the status bar shows
  // and the next wake is aligned to. A blocking sync happens only when the
  // last one is stale, or after a power loss reset the RTC to the epoch.
  const long NTP_RESYNC_INTERVAL_SEC = 6 * 3600L;
  prefs.begin(NVS_NAMESPACE, false);
  time_t lastNtpSync = static_cast<time_t>(prefs.getLong64("lastNtpSync", 0));
  prefs.end();
  time_t rtcNow = time(nullptr);
  const unsigned long wakeMillis = millis();
  bool timeConfigured = false;
  bool ntpInBackground = false;
  if (lastNtpSync > 1600000000L && rtcNow >= lastNtpSync
      && rtcNow - lastNtpSync < NTP_RESYNC_INTERVAL_SEC)
  {
    // TZ before anything reads the local time: the variable does not
    // survive deep sleep, and without it localtime_r() answers in UTC --
    // after 8 pm Eastern that is already tomorrow, which rolled the day's
    // remembered high and low over four hours early. (Starts SNTP too; it
    // does not wait.)
    configTzTime(TIMEZONE, NTP_SERVER_1, NTP_SERVER_2);
    localtime_r(&rtcNow, &timeInfo);
    timeConfigured = true;
    Serial.println("[time] RTC synced " + String(rtcNow - lastNtpSync)
                   + "s ago, SNTP in the background");
    ntpInBackground = true;
  }
  else
  {
    Serial.println("[time] full sync: rtcNow=" + String((long)rtcNow)
                   + " lastNtpSync=" + String((long)lastNtpSync)
                   + " delta=" + String((long)(rtcNow - lastNtpSync)));
    configTzTime(TIMEZONE, NTP_SERVER_1, NTP_SERVER_2);
    phaseStart = millis();
    bool ntpSynced = false;
    timeConfigured = waitForSNTPSync(&timeInfo, &ntpSynced);
    wakeDiag.clockMs = millis() - phaseStart;
    if (ntpSynced)
    {
      prefs.begin(NVS_NAMESPACE, false);
      prefs.putLong64("lastNtpSync", static_cast<int64_t>(time(nullptr)));
      prefs.end();
    }
  }
  if (!timeConfigured)
  {
    Serial.println(TXT_TIME_SYNCHRONIZATION_FAILED);
    killWiFi();
    if (holdLastScreen())
    {
      diagOutcome(markStale(TXT_TIME_SYNCHRONIZATION_FAILED, wifiRSSI,
                            batteryVoltage) ? DIAG_STALE : DIAG_HELD,
                  0, TXT_TIME_SYNCHRONIZATION_FAILED);
      beginFixedSleep(startTime, WIFI_RETRY_INTERVAL);
    }
    diagOutcome(DIAG_CLOCK, 0, TXT_TIME_SYNCHRONIZATION_FAILED);

    // The device retries every WIFI_RETRY_INTERVAL minutes. Avoid redrawing
    // the expensive e-paper screen if the time error is already showing.
    prefs.begin(NVS_NAMESPACE, false);
    bool alreadyShown = prefs.isKey("timeErr") && prefs.getBool("timeErr", false);
    if (!alreadyShown)
    {
      prefs.putBool("timeErr", true);
      if (prefs.isKey("apiErr")) { prefs.remove("apiErr"); }
    }
    prefs.end();

    if (!alreadyShown)
    {
      initDisplay();
      do
      {
        fillDisplayBackground();
        drawError(wi_time_4_196x196, TXT_TIME_SYNCHRONIZATION_FAILED);
      } while (display.nextPage());
      powerOffDisplay();
    }
    // the clock is unreliable if sync failed, so use a fixed-interval sleep
    // rather than beginDeepSleep()'s clock-based calculation
    beginFixedSleep(startTime, WIFI_RETRY_INTERVAL);
  }
  else
  {
    prefs.begin(NVS_NAMESPACE, false);
    if (prefs.isKey("timeErr"))
    {
      prefs.remove("timeErr");
    }
    prefs.end();
  }

  // MAKE API REQUESTS
#ifdef USE_HTTP
  WiFiClient client;
#elif defined(USE_HTTPS_NO_CERT_VERIF)
  WiFiClientSecure client;
  client.setInsecure();
#elif defined(USE_HTTPS_WITH_CERT_VERIF)
  WiFiClientSecure client;
  client.setCACert(cert_root_ca_bundle);
#endif

  phaseStart = millis();
  int rxStatus = HTTP_CODE_OK;
  // The forecast provider (config.json api.forecast_source): weather.gov,
  // Open-Meteo, or the Israel Meteorological Service.
  const bool useIMS = (FORECAST_SOURCE == "ims");
  bool alertsUnavailable = false;
  const bool useOM  = (FORECAST_SOURCE == "open-meteo");
  const char *providerName = useIMS ? "ims.gov.il" : useOM ? "Open-Meteo" : "weather.gov";
#if DISPLAY_ALERTS
  // Alerts first: the reply is small and arrives over HTTP/1.1 keep-alive,
  // so the forecast requests that follow reuse its TLS session instead of
  // paying their own ~1.2 s handshake. A failed check is distinct from
  // an empty feed. Open-Meteo has no feed, so skip the check.
  if (!useOM)
  {
    rxStatus = useIMS ? getIMSAlerts(client, alerts)
                      : getNWSAlerts(client, alerts);
    if (rxStatus != HTTP_CODE_OK)
    {
      alerts.clear();
      alertsUnavailable = true;
      appendNote(statusStr, String("Alerts unavailable ") + String(rxStatus));
    }
  }
#endif

  // Forecast + current conditions from FORECAST_SOURCE. This is the primary
  // data source; if it fails there is nothing worth displaying.
  String failedStep;
  rxStatus = useIMS ? getIMSWeather(client, current, hourly, daily, failedStep)
           : useOM  ? getOpenMeteoWeather(client, current, hourly, daily, failedStep)
                    : getNWSWeather(client, current, hourly, daily, failedStep);
  if (rxStatus != HTTP_CODE_OK)
  {
    killWiFi();
    appendNote(quietNote, statusStr);
    statusStr = String(providerName) + " API (" + failedStep + ")";
    tmpStr = String(rxStatus, DEC) + ": " + getHttpResponsePhrase(rxStatus);
    Serial.println(statusStr + " - " + tmpStr);
    wakeDiag.fetchMs = millis() - phaseStart;
    if (holdLastScreen())
    {
      // (the saved weather replaces what little was fetched)
      String what = statusStr + ": " + tmpStr;
      appendNote(what, quietNote);
      diagOutcome(markStale(statusStr, wifiRSSI, batteryVoltage)
                    ? DIAG_STALE : DIAG_HELD, rxStatus, what);
      beginDeepSleep(startTime, &timeInfo);
    }
    String details = statusStr + ": " + tmpStr;
    appendNote(details, quietNote);
    diagOutcome(DIAG_WEATHER, rxStatus, details);

    // Avoid repeatedly redrawing the e-paper screen during prolonged API outages
    String errDescriptor = statusStr + "|" + tmpStr;
    prefs.begin(NVS_NAMESPACE, false);
    bool alreadyShown = prefs.isKey("apiErr")
                     && (prefs.getString("apiErr", "") == errDescriptor);
    if (!alreadyShown)
    {
      prefs.putString("apiErr", errDescriptor);
    }
    prefs.end();

    if (!alreadyShown)
    {
      initDisplay();
      do
      {
        fillDisplayBackground();
        drawError(wi_cloud_down_196x196, statusStr, tmpStr);
      } while (display.nextPage());
      powerOffDisplay();
    }
    beginDeepSleep(startTime, &timeInfo);
  }

  // Clear api error marker on successful fetch
  prefs.begin(NVS_NAMESPACE, false);
  if (prefs.isKey("apiErr"))
  {
    prefs.remove("apiErr");
  }
  prefs.end();

  // UV index and air quality (weather.gov does not provide either). Also
  // non-fatal: if this fails, the UVI/Air Quality widgets show "--" (they
  // used to show 0 and "Good", which is a reading, and a reassuring one).
  float uvi = NAN;
  air_quality.valid = false;
  rxStatus = getAirQuality(client, air_quality, uvi);
  if (rxStatus != HTTP_CODE_OK)
  {
    uvi = NAN;
    air_quality.valid = false;
    appendNote(statusStr, String("Air quality ") + String(rxStatus));
  }
  if (std::isnan(current.uvi))
  {
    current.uvi = uvi;
  }

  // Official US EPA AQI from AirNow, when an API key is configured.
  // Non-fatal: on failure (or with no key, or no monitor within range)
  // us_aqi stays -1 and the Air Quality widget falls back to the AQI
  // computed from Open-Meteo's pollutant concentrations above. Because that
  // fallback is seamless, an AirNow failure is logged to serial only -- the
  // status-bar warning is reserved for conditions that actually degrade
  // what's displayed (an Open-Meteo failure, which also loses the UV
  // index, still warns above).
  // Pollen forecast from the Google Pollen API, when a key is configured
  // and the widget occupies a slot. Non-fatal: on failure the widget shows
  // "--".
  pollen_info_t pollen;
  pollen.tree = pollen.grass = pollen.weed = 0;
  pollen.max_upi = -1;
#if defined(DISP_7C_709)
  bool wantPollen = false;
  for (const String &s : PANEL_SLOTS) { if (s == "pollen") { wantPollen = true; break; } }
#elif defined(PAPER_960)
  bool wantPollen = false;
  for (const String &s : PAPER_TILES) { if (s == "pollen") { wantPollen = true; break; } }
#elif defined(DISP_4G_426)
  bool wantPollen = false;
  for (const String &s : HOME_TILES) { if (s == "pollen") { wantPollen = true; break; } }
#else
  const bool wantPollen = (POS_POLLEN >= 0);
#endif
  if (!POLLEN_APIKEY.isEmpty() && wantPollen)
  {
    // Pollen is a daily forecast, so the result is cached in NVS and the
    // API is only called once per 3-hour bucket -- ~8 calls/day instead of
    // one per wake, keeping usage far inside Google's free monthly tier.
    time_t pNow = time(nullptr);
    tm pTm;
    localtime_r(&pNow, &pTm);
    const int32_t pollenStamp = ((pTm.tm_year + 1900) * 10000
                                 + (pTm.tm_mon + 1) * 100 + pTm.tm_mday) * 10
                                + pTm.tm_hour / 3;
    prefs.begin(NVS_NAMESPACE, false);
    if (prefs.getInt("pollenStamp", 0) == pollenStamp)
    {
      pollen.tree    = prefs.getInt("pollenTree", 0);
      pollen.grass   = prefs.getInt("pollenGrass", 0);
      pollen.weed    = prefs.getInt("pollenWeed", 0);
      pollen.max_upi = prefs.getInt("pollenMax", -1);
    }
    else
    {
      rxStatus = getGooglePollen(client, pollen);
      if (rxStatus != HTTP_CODE_OK)
      {
        pollen.max_upi = -1;
        quietNote = "Google Pollen API " + String(rxStatus, DEC) + ": "
                    + getHttpResponsePhrase(rxStatus);
        Serial.println(quietNote);
      }
      else
      {
        prefs.putInt("pollenStamp", pollenStamp);
        prefs.putInt("pollenTree", pollen.tree);
        prefs.putInt("pollenGrass", pollen.grass);
        prefs.putInt("pollenWeed", pollen.weed);
        prefs.putInt("pollenMax", pollen.max_upi);
      }
    }
    prefs.end();
  }

  air_quality.us_aqi = -1;
  air_quality.il_valid = false;
  air_quality.il_index = 0;
  // Which measured index, if any (config.json api.aqi_source). In "auto"
  // the forecast source decides first: with IMS the Israel Ministry of
  // Environmental Protection (AirNow has no stations there, and a device
  // moved from the US may still carry its AirNow key); otherwise AirNow
  // when its key is set; else Open-Meteo's model.
  const bool useIsraelAQI = (AQI_SOURCE == "israel")
                         || (AQI_SOURCE == "auto" && FORECAST_SOURCE == "ims");
  const bool useAirNow = (AQI_SOURCE == "airnow")
                      || (AQI_SOURCE == "auto" && !useIsraelAQI
                          && !AIRNOW_APIKEY.isEmpty());
  if (useAirNow && !AIRNOW_APIKEY.isEmpty())
  {
    // AirNow's gateway is routinely the slowest call of the wake (8-25s),
    // and its stations only report hourly -- so the result is cached in
    // NVS per clock hour, like the pollen forecast. A failed fetch is not
    // cached, so the next wake retries.
    time_t aNow = time(nullptr);
    tm aTm;
    localtime_r(&aNow, &aTm);
    const int32_t airnowStamp = ((aTm.tm_year + 1900) * 10000
                                 + (aTm.tm_mon + 1) * 100
                                 + aTm.tm_mday) * 100 + aTm.tm_hour;
    prefs.begin(NVS_NAMESPACE, false);
    if (prefs.getInt("airnowStamp", 0) == airnowStamp)
    {
      air_quality.us_aqi = prefs.getInt("airnowAqi", -1);
      Serial.println("[airnow] cached AQI " + String(air_quality.us_aqi)
                     + " for this hour, skipping fetch");
    }
    else
    {
      rxStatus = getAirNowAQI(client, air_quality.us_aqi);
      if (rxStatus != HTTP_CODE_OK)
      {
        const String airnowNote = "AirNow API " + String(rxStatus, DEC) + ": "
                                  + getHttpResponsePhrase(rxStatus);
        Serial.println(airnowNote + " - using Open-Meteo AQI instead");
        quietNote = quietNote.isEmpty() ? airnowNote
                                        : quietNote + "; " + airnowNote;
      }
      else
      {
        prefs.putInt("airnowStamp", airnowStamp);
        prefs.putInt("airnowAqi", air_quality.us_aqi);
      }
    }
    prefs.end();
  }
  if (useIsraelAQI)
  {
    // The Ministry's stations report hourly and its index list is ~170 KB,
    // so like AirNow the result is cached in NVS per clock hour. A station
    // with no current index is cached too (as "none"), so a quiet station
    // does not cost a fetch every wake.
    time_t aNow = time(nullptr);
    tm aTm;
    localtime_r(&aNow, &aTm);
    const int32_t ilStamp = ((aTm.tm_year + 1900) * 10000
                             + (aTm.tm_mon + 1) * 100 + aTm.tm_mday) * 100
                            + aTm.tm_hour;
    prefs.begin(NVS_NAMESPACE, false);
    if (prefs.getInt("ilaqStamp", 0) == ilStamp)
    {
      air_quality.il_valid = prefs.getBool("ilaqValid", false);
      air_quality.il_index = prefs.getInt("ilaqIdx", 0);
      Serial.println(String("[sviva] cached index for this hour (")
                     + (air_quality.il_valid ? String(air_quality.il_index)
                                             : String("none")) + ")");
    }
    else
    {
      bool found = false;
      int index = 0;
      rxStatus = getIsraelAQI(client, found, index);
      if (rxStatus != HTTP_CODE_OK)
      {
        const String note = "Israel MoEP air quality API " + String(rxStatus, DEC)
                            + ": " + getHttpResponsePhrase(rxStatus);
        Serial.println(note + " - using Open-Meteo AQI instead");
        quietNote = quietNote.isEmpty() ? note : quietNote + "; " + note;
      }
      else
      {
        air_quality.il_valid = found;
        air_quality.il_index = index;
        if (found)
        {
          const int band = (index > 50) ? 0 : (index >= 0) ? 1
                         : (index >= -200) ? 2 : 3;
          Serial.println("[sviva] index " + String(index) + " ("
                         + String(TXT_IL_AQI[band]) + ")");
        }
        prefs.putInt("ilaqStamp", ilStamp);
        prefs.putBool("ilaqValid", found);
        prefs.putInt("ilaqIdx", index);
      }
    }
    prefs.end();
  }

  // NWS serves the forecast as day/night periods and drops each period once
  // it ends, so after the daytime period passes, "today" consists only of
  // "Tonight" and its high collapses to the overnight low (70|70 while it
  // was 85 all afternoon). Remember today's widest forecast Hi|Lo across
  // wakes (NVS) instead: the 85 seen in the morning forecast still shows at
  // 9pm. The column stays purely forecast-derived -- deliberately no blend
  // with the current observation, whose station may be unrepresentative
  // (urban heat island). Rolls over automatically when the local date
  // changes. (Reaching this code implies the clock is synced, so the date
  // stamp is trustworthy.)
  prefs.begin(NVS_NAMESPACE, false);
  const int32_t todayStamp = (timeInfo.tm_year + 1900) * 10000
                             + (timeInfo.tm_mon + 1) * 100
                             + timeInfo.tm_mday;
  if (prefs.getInt("dayStamp", 0) == todayStamp)
  {
    float hi = prefs.getFloat("dayHi", daily[0].temp.max);
    float lo = prefs.getFloat("dayLo", daily[0].temp.min);
    if (hi > daily[0].temp.max && hi < 333.0f)
    {
      daily[0].temp.max = hi;
    }
    if (lo < daily[0].temp.min && lo > 200.0f)
    {
      daily[0].temp.min = lo;
    }
  }
  prefs.putInt("dayStamp", todayStamp);
  prefs.putFloat("dayHi", daily[0].temp.max);
  prefs.putFloat("dayLo", daily[0].temp.min);
  prefs.end();

  // SUNRISE/SUNSET
  // weather.gov does not report these, so they are computed locally from the
  // location and today's local date. Must happen after the API calls, which
  // zero-initialize `current`.
  if (!calcSunriseSunset(timeInfo.tm_year + 1900, timeInfo.tm_mon + 1,
                         timeInfo.tm_mday, LAT.toDouble(), LON.toDouble(),
                         current.sunrise, current.sunset))
  { // polar day or polar night, the sun does not cross the horizon today
    current.sunrise = 0;
    current.sunset = 0;
    Serial.println("Sun does not rise/set today at this latitude.");
  }
  // Icon day/night selection uses the computed sun times (see isDaytimeAt in
  // display_utils.cpp); NWS's own flag flips at fixed 6am/6pm instead.
  setSunTimes(current.sunrise, current.sunset);

  checkForUpdate(client); // once a day

  killWiFi(); // WiFi no longer needed
  wakeDiag.fetchMs = millis() - phaseStart;

  // GET INDOOR TEMPERATURE AND HUMIDITY, start indoor sensor...
  float inTemp, inHumidity;
  appendNote(statusStr, readIndoorSensor(inTemp, inHumidity));

  // Re-read the clock now that the network work is done: if the background
  // SNTP answered, this is the corrected time (and the drift it removed is
  // logged); otherwise it is the RTC, a few seconds on from the wake.
  if (timeConfigured)
  {
    time_t now = time(nullptr);
    if (ntpInBackground
        && sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED)
    {
      const long expected = rtcNow + (millis() - wakeMillis) / 1000;
      Serial.println("[time] SNTP corrected the RTC by "
                     + String((long)(now - expected)) + " s ("
                     + String((long)(rtcNow - lastNtpSync)) + " s since the last sync)");
      prefs.begin(NVS_NAMESPACE, false);
      prefs.putLong64("lastNtpSync", static_cast<int64_t>(now));
      prefs.end();
    }
    localtime_r(&now, &timeInfo);
  }
  String refreshTimeStr;
  getRefreshTimeStr(refreshTimeStr, timeConfigured, &timeInfo);
  String dateStr;
  getDateStr(dateStr, &timeInfo);

  // RENDER FULL REFRESH
  // Record this wake's readings into the NVS history and derive the
  // pressure/indoor trends and the battery-runtime estimate shown on the
  // display (see history.h).
  prefs.begin(NVS_NAMESPACE, false);
  // 0 = pressure not available (the "nws" source, or a failed fetch with
  // nothing cached). NaN makes the history ring skip the sample; logging a
  // 0 hPa would read as a 1000 hPa crash and pin the trend arrow for hours.
  const float pressureSample = (current.pressure > 0)
                             ? static_cast<float>(current.pressure) : NAN;
#if BATTERY_MONITORING
  historyUpdate(time(nullptr), pressureSample, inTemp, batteryVoltage,
                prefs);
#else
  historyUpdate(time(nullptr), pressureSample, inTemp, 0, prefs);
#endif
#if defined(DISP_4G_426)
  s_historyRead = true;
#endif
  prefs.end();
  Serial.println("[history] pressure trend " + String(historyPressureTrend())
                 + ", indoor trend " + String(historyIndoorTrend())
                 + ", battery days left " + String(historyBatteryDaysLeft()));

  phaseStart = millis();
#if defined(PAGE_TURNING)
  s_lastRssi = static_cast<int16_t>(wifiRSSI);
#endif
  const int64_t screenTime = mktime(&timeInfo);
  prefs.begin(NVS_NAMESPACE, false);
  const bool recorded = prefs.putLong64("screenTime", screenTime) != 0;
  prefs.end();
  drawWeatherPage(timeInfo, dateStr, refreshTimeStr, statusStr, wifiRSSI,
                  batteryVoltage, pollen, inTemp, inHumidity, false, alertsUnavailable);
  wakeDiag.drawMs = millis() - phaseStart;

  // Kept for the day the network is not there: see markStale().
  {
    snapshot_meta_t meta;
    meta.when = screenTime;
    meta.alertsUnavailable = alertsUnavailable;
    meta.status = statusStr;
    meta.graphHours = HOURLY_GRAPH_MAX;
    meta.inTemp = inTemp;
    meta.inHumidity = inHumidity;
    meta.pollen = pollen;
    meta.refreshTime = refreshTimeStr;
    meta.date = dateStr;
    const unsigned long saveStart = millis();
    const bool saved = recorded && snapshotSave(current, hourly, daily, alerts,
                                    air_quality, meta);
    if (!saved)
    {
      snapshotForget();
      prefs.begin(NVS_NAMESPACE, false);
      prefs.remove("screenTime");
      prefs.end();
      appendNote(quietNote, "Snapshot save failed");
    }
    Serial.println(String("[snapshot] ") + (saved ? "saved" : "NOT saved")
                   + " in " + String(millis() - saveStart) + " ms");
  }

  // The screen now shows the weather: an outage, if there was one, is over.
  prefs.begin(NVS_NAMESPACE, false);
  if (!prefs.getBool("goodScreen", false) || prefs.getInt("outageMin", 0) != 0
      || prefs.getBool("staleShown", false))
  {
    prefs.putBool("goodScreen", true);
    prefs.putInt("outageMin", 0);
    prefs.putBool("staleShown", false);
  }
  prefs.end();
  // anything that was missing (a reading that could not be fetched) rides
  // along as the note of a wake that otherwise went well
  appendNote(statusStr, quietNote);
  diagOutcome(DIAG_OK, 0, statusStr);

  // DEEP SLEEP
  beginDeepSleep(startTime, &timeInfo);
} // end setup

/* This will never run
 */
void loop()
{
} // end loop

