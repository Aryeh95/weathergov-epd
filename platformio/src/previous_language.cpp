/* The language of the firmware before this one (settings.h).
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
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <memory>
#include "config.h"
#include "ota_target.h"
#include "portal.h"
#include "settings.h"

// what the firmware in the other app slot calls itself; "" if it does not
static String otherSlotLanguage()
{
  const esp_partition_t *other = esp_ota_get_next_update_partition(nullptr);
  if (!other) return "";
  constexpr size_t CHUNK = 4096;
  std::unique_ptr<uint8_t[]> buf(new (std::nothrow) uint8_t[CHUNK]);
  if (!buf) return "";
  TargetScanner scanner(releaseLine(), RELEASE_LINE_PREFIX_LEN);
  for (size_t at = 0; at < other->size && !scanner.found(); at += CHUNK)
  {
    if (esp_partition_read(other, at, buf.get(), CHUNK) != ESP_OK) return "";
    if (at == 0 && buf[0] != 0xE9) return ""; // no firmware there
    scanner.feed(buf.get(), CHUNK);
  }
  char code[6];
  return scanner.found() && profileLanguage(scanner.target(), code) ? code : "";
}

String previousLanguage()
{
  static const char KEY[] = "prevLang";
  Preferences store;
  if (!store.begin(NVS_NAMESPACE, false)) return "";
  String code;
  if (store.isKey(KEY))
  {
    code = store.getString(KEY);
  }
  else
  { // once: the next update overwrites the slot this was read from
    const uint32_t start = millis();
    code = otherSlotLanguage();
    store.putString(KEY, code);
    Serial.printf("[settings] the firmware before this one: %s (%lu ms)\n",
                  code.isEmpty() ? "language unknown" : code.c_str(),
                  static_cast<unsigned long>(millis() - start));
  }
  store.end();
  return code;
}
