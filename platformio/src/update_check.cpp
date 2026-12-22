/* The daily look for a newer release (update_check.h).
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

#include <Arduino.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <time.h>
#include "config.h"
#include "ota_target.h"
#include "portal.h"
#include "release_version.h"
#include "update_check.h"

static const char UPDATE_HOST[] = "aryeh95.github.io";
static const char UPDATE_PATH[] = "/weathergov-epd/latest/";
static const char KEY_WHEN[]  = "updWhen";
static const char KEY_FOUND[] = "updFound";
static const time_t CHECK_INTERVAL = 24 * 3600;
static const int REPLY_MAX = 256;

// this firmware's own line without its prefix and ';', cut in two at the '/'
static bool ownRelease(String &profile, String &version)
{
  String line = releaseLine() + RELEASE_LINE_PREFIX_LEN;
  const int slash = line.lastIndexOf('/');
  if (slash < 0 || !line.endsWith(";")) return false;
  profile = line.substring(0, slash);
  version = line.substring(slash + 1, line.length() - 1);
  return true;
}

void checkForUpdate(WiFiClient &client)
{
#if !defined(USE_HTTP)
  String profile, version;
  release_version_t own;
  if (!UPDATE_CHECK || !ownRelease(profile, version)
      || !parseReleaseVersion(version.c_str(), own))
  {
    return;
  }
  Preferences store;
  if (!store.begin(NVS_NAMESPACE, false)) return;
  const time_t now = time(nullptr);
  const time_t last = static_cast<time_t>(store.getLong64(KEY_WHEN, 0));
  if (last > 0 && now >= last && now - last < CHECK_INTERVAL)
  {
    store.end();
    return;
  }
  // noted before the answer: a failure waits for tomorrow too, rather than
  // costing every wake its time
  store.putLong64(KEY_WHEN, static_cast<int64_t>(now));

  client.stop(); // still open to a weather service
  HTTPClient http;
  http.setReuse(false);
  http.useHTTP10(true);
  http.setConnectTimeout(5000);
  http.setTimeout(5000);
  const unsigned long start = millis();
  int status = -1;
  String reply;
  if (http.begin(client, UPDATE_HOST, 443, UPDATE_PATH + profile + ".txt", true))
  {
    status = http.GET();
    const int size = http.getSize();
    if (status == HTTP_CODE_OK && size > 0 && size <= REPLY_MAX)
    {
      char text[REPLY_MAX + 1] = {};
      const size_t got = http.getStream().readBytes(text, size);
      if (got == static_cast<size_t>(size)) reply = text;
    }
    http.end();
  }
  client.stop();
  if (!reply.isEmpty())
  {
    char found[40];
    newestRelease(reply.c_str(), version.c_str(), found, sizeof(found));
    if (store.getString(KEY_FOUND, "") != found)
    {
      store.putString(KEY_FOUND, found);
    }
    Serial.printf("[update] %s installed, %s\n", version.c_str(),
                  found[0] ? found : "nothing newer");
  }
  else
  {
    Serial.printf("[update] no answer (%d)\n", status);
  }
  Serial.printf("[update] looked in %lu ms\n", millis() - start);
  store.end();
#else
  (void)client;
#endif
}

const char *availableUpdate()
{
  static char found[40];
  found[0] = '\0';
  if (!UPDATE_CHECK) return found;
  String profile, version;
  Preferences store;
  if (!ownRelease(profile, version) || !store.begin(NVS_NAMESPACE, false))
  {
    return found;
  }
  if (store.isKey(KEY_FOUND))
  { // what was newer then may be what runs now
    newestRelease(store.getString(KEY_FOUND, "").c_str(), version.c_str(),
                  found, sizeof(found));
  }
  store.end();
  return found;
}
