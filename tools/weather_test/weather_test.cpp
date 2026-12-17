#include <cassert>
#include <cstdlib>
#ifdef _WIN32
#include "../sim480/shim/win_time.h"
#endif
#include "wake_schedule.h"

static time_t at(int month, int day, int hour, int minute = 0, int sec = 0)
{
  tm t = {};
  t.tm_year = 126;
  t.tm_mon = month - 1;
  t.tm_mday = day;
  t.tm_hour = hour;
  t.tm_min = minute;
  t.tm_sec = sec;
  t.tm_isdst = -1;
  return mktime(&t);
}

int main()
{
#ifdef _WIN32
  _putenv_s("TZ", "EST5EDT");
  _tzset();
#else
  setenv("TZ", "EST5EDT,M3.2.0,M11.1.0", 1);
  tzset();
#endif
  assert(nextWeatherWake(at(1, 5, 5, 0, 20), 2, 5, 0) == 100);
  assert(nextWeatherWake(at(1, 5, 5, 1, 50), 2, 5, 0) == 130);
  assert(nextWeatherWake(at(1, 5, 23, 45), 15, 5, 0) == 900);
  assert(nextWeatherWake(at(3, 8, 0), 15, 5, 0) == 4 * 3600);
  assert(nextWeatherWake(at(11, 1, 0), 15, 5, 0) == 6 * 3600);
  assert(nextWeatherWake(at(3, 8, 0), 1440, 2, 2) == 2 * 3600);
  assert(nextWeatherWake(at(3, 7, 5), 1440, 5, 5) == 23 * 3600);
}
