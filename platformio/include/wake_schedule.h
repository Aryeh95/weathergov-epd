#pragma once
#include <algorithm>
#include <ctime>

// Evaluate real minutes in the configured zone. A spring-forward gap has
// no matching minute, and the two occurrences of a fall-back hour remain
// distinct. Include the last slot at bedtime. Equal hours disable quiet time.
inline int nextWeatherWake(time_t now, int interval, int wake, int bed)
{
  tm local = {};
  localtime_r(&now, &local);
  const int active = ((bed - wake + 24) % 24) * 60;
  const int guard = std::min(120, interval * 15);
  const int first = 60 - local.tm_sec;
  int prev = ((local.tm_hour - wake + 24) % 24) * 60 + local.tm_min;
  for (int delay = first; delay <= 26 * 3600; delay += 60)
  {
    const time_t candidate = now + delay;
    localtime_r(&candidate, &local);
    const int minute = ((local.tm_hour - wake + 24) % 24) * 60 + local.tm_min;
    // Wake at the first valid minute if the configured start was skipped.
    const bool skipped = prev > 1320 && minute > 0 && minute < 120;
    prev = minute;
    if (delay < guard || (active && minute > active && !skipped)) continue;
    if (skipped || minute % interval == 0) return delay;
  }
  return interval * 60;
}
