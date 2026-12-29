/* Wake diagnostics for esp32-weather-epd.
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

#include <Preferences.h>
#include <time.h>
#include "config.h"
#include "diag.h"

wake_diag_t wakeDiag = {};

void diagOutcome(uint8_t outcome, int code, const String &note)
{
  wakeDiag.outcome = outcome;
  wakeDiag.code = static_cast<int16_t>(code);
  if (!note.isEmpty())
  {
    strlcpy(wakeDiag.note, note.c_str(), sizeof(wakeDiag.note));
  }
}

void diagSave(unsigned long startTime, uint32_t sleepSeconds)
{
  wakeDiag.version = DIAG_VERSION;
  wakeDiag.awakeMs = millis() - startTime;
  wakeDiag.sleepS = sleepSeconds;
  const time_t now = time(nullptr);
  wakeDiag.when = (now > 1600000000L) ? static_cast<int64_t>(now) : 0;

  Preferences store;
  store.begin(NVS_NAMESPACE, false);
  store.putBytes("diag", &wakeDiag, sizeof(wakeDiag));
  if (wakeDiag.outcome != DIAG_OK)
  {
    store.putBytes("diagErr", &wakeDiag, sizeof(wakeDiag));
  }
  store.end();
}

// Unix UTC, or 0 while the clock is not set
static int64_t clockNow()
{
  const time_t now = time(nullptr);
  return (now > 1600000000L) ? static_cast<int64_t>(now) : 0;
}

static bool s_refreshed = false; // since the last refreshSave()
static uint32_t s_refreshMs = 0;
static uint8_t s_refreshProblem = REFRESH_OK;
static int16_t s_refreshReport = -1; // -1: the driver said nothing

void refreshReport(uint8_t result)
{
  s_refreshReport = result;
}

void refreshNote(uint32_t ms, bool timedOut)
{
  const int16_t reported = s_refreshReport;
  s_refreshReport = -1;
  if (reported == REFRESH_SKIPPED)
  {
    return;
  }
  const uint8_t problem = reported >= 0
                        ? static_cast<uint8_t>(reported)
                        : refreshProblem(ms, timedOut);
  s_refreshed = true;
  s_refreshMs = ms;
  if (problem != REFRESH_OK)
  {
    s_refreshProblem = problem;
    Serial.println(problem == REFRESH_STUCK
                   ? "[refresh] the panel stayed busy"
                   : "[refresh] the panel did not start");
  }
}

static refresh_count_t refreshLoad(Preferences &store)
{
  refresh_count_t c = {};
  if (!store.isKey("refreshes")
      || store.getBytesLength("refreshes") != sizeof(c)
      || store.getBytes("refreshes", &c, sizeof(c)) != sizeof(c)
      || c.version != REFRESH_COUNT_VERSION)
  {
    c = {};
  }
  return c;
}

void refreshSave()
{
  if (!s_refreshed)
  {
    return;
  }
  Preferences store;
  store.begin(NVS_NAMESPACE, false);
  refresh_count_t c = refreshLoad(store);
  refreshRecord(c, s_refreshMs, s_refreshProblem, clockNow());
  store.putBytes("refreshes", &c, sizeof(c));
  store.end();
  Serial.printf("[refresh] %u, %u failed, last %u ms\n",
                static_cast<unsigned>(c.count),
                static_cast<unsigned>(c.failed),
                static_cast<unsigned>(c.lastMs));
  s_refreshed = false;
  s_refreshProblem = REFRESH_OK;
}

void refreshReset()
{
  refresh_count_t c = {};
  c.version = REFRESH_COUNT_VERSION;
  c.since = clockNow();
  Preferences store;
  store.begin(NVS_NAMESPACE, false);
  store.putBytes("refreshes", &c, sizeof(c));
  store.end();
}

static const char *outcomeText(uint8_t outcome)
{
  switch (outcome)
  {
  case DIAG_OK:      return "Weather updated";
  case DIAG_HELD:    return "Could not update; the last weather was left on the screen";
  case DIAG_WIFI:    return "No WiFi connection";
  case DIAG_CLOCK:   return "Could not get the time";
  case DIAG_WEATHER: return "The weather service did not answer";
  case DIAG_BATTERY: return "Battery low; did not update";
  case DIAG_STALE:   return "Could not update; the last weather was drawn again, marked as old";
  default:           return "Unknown";
  }
}

static void recordToJson(JsonObject o, const wake_diag_t &d)
{
  o["outcome"]    = d.outcome;
  o["summary"]    = outcomeText(d.outcome);
  o["code"]       = d.code;
  o["when"]       = d.when;
  o["awake_ms"]   = d.awakeMs;
  o["wifi_ms"]    = d.wifiMs;
  o["clock_ms"]   = d.clockMs;
  o["fetch_ms"]   = d.fetchMs;
  o["draw_ms"]    = d.drawMs;
  o["sleep_s"]    = d.sleepS;
  o["battery_mv"] = d.batteryMv;
  o["rssi"]       = d.rssi;
  o["cause"]      = d.cause;
  // the text was cut to fit; make sure it ends
  char note[sizeof(d.note) + 1];
  memcpy(note, d.note, sizeof(d.note));
  note[sizeof(d.note)] = '\0';
  o["note"] = String(note);
}

void diagToJson(JsonDocument &doc)
{
  Preferences store;
  store.begin(NVS_NAMESPACE, true);
  static const char *const KEYS[2][2] = {{"diag", "last_wake"},
                                         {"diagErr", "last_problem"}};
  for (const auto &key : KEYS)
  {
    wake_diag_t d;
    if (store.isKey(key[0])
        && store.getBytesLength(key[0]) == sizeof(d)
        && store.getBytes(key[0], &d, sizeof(d)) == sizeof(d)
        && d.version == DIAG_VERSION)
    {
      recordToJson(doc[key[1]].to<JsonObject>(), d);
    }
  }
  const refresh_count_t c = refreshLoad(store);
  if (c.version != 0)
  {
    JsonObject o = doc["refreshes"].to<JsonObject>();
    o["count"]       = c.count;
    o["failed"]      = c.failed;
    o["problem"]     = c.problem;
    o["last_ms"]     = c.lastMs;
    o["since"]       = c.since;
    o["last_failed"] = c.lastFailed;
  }
  store.end();
}
