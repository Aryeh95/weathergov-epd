#include <initializer_list>
#include <vector>
#include <cassert>
#include <cstdlib>
#ifdef _WIN32
#include "../sim480/shim/win_time.h"
#endif
#include "wake_schedule.h"
#include "outlook.h"
#include "alert_times.h"
#include "refresh_count.h"
#define GREYS_75
#include "current_icon.h"

template <size_t N, size_t M>
static void checkRows(const uint16_t (&offsets)[N], const uint8_t (&data)[M], int width, int height)
{
  assert(N == (CurrentArt::Unavailable + 1) * height);
  for (auto offset : offsets)
  {
    int x = 0;
    while (x < width)
    {
      assert(offset < M);
      x += (data[offset++] & 63) + 1;
    }
    assert(x == width);
  }
}

static void checkCurrentIcons()
{
  using namespace CurrentArt;
  assert(selectIcon(803, false, true, false) == MostlyCloudyNight);
  assert(selectIcon(802, true, false, false) == PartlyCloudyDay);
  assert(selectIcon(511, false, false, false) == FreezingRainNight);
  assert(selectIcon(601, true, true, true) == BlowingSnow);
  assert(selectIcon(502, true, false, false) == HeavyRainDay);
  assert(selectIcon(0, false, false, false) == Unavailable);

  // Every row must decode exactly to the canvas width without reading
  // past the compressed data. Exercise every variant, including fallback.
  bool seen[Unavailable + 1] = {};
  for (int id = 0; id < 900; ++id)
    for (int flags = 0; flags < 8; ++flags)
      seen[selectIcon(id, flags & 1, flags & 2, flags & 4)] = true;
  for (bool reachable : seen) assert(reachable);
  checkRows(rows, runs, Width, Height);
  checkRows(rowsCompact, runsCompact, CompactWidth, CompactHeight);
}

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

static void checkRefreshCount()
{
  assert(refreshProblem(17800, false) == REFRESH_OK);
  assert(refreshProblem(60010, true) == REFRESH_STUCK);
  assert(refreshProblem(10, false) == REFRESH_NOSTART);
  assert(refreshProblem(0, true) == REFRESH_STUCK);
  refresh_count_t c = {};
  refreshRecord(c, 17800, REFRESH_OK, 0); // the clock not set yet
  assert(c.version == REFRESH_COUNT_VERSION && c.count == 1 && c.since == 0);
  refreshRecord(c, 17700, REFRESH_OK, 1000);
  assert(c.count == 2 && c.failed == 0 && c.since == 1000 && c.lastMs == 17700);
  refreshRecord(c, 60010, REFRESH_STUCK, 2000);
  refreshRecord(c, 17800, REFRESH_OK, 3000); // a good one keeps the failure
  assert(c.count == 4 && c.failed == 1 && c.problem == REFRESH_STUCK);
  assert(c.since == 1000 && c.lastFailed == 2000 && c.lastMs == 17800);
}

int main()
{
  checkCurrentIcons();
  checkRefreshCount();
#ifdef _WIN32
  _putenv_s("TZ", "EST5EDT");
  _tzset();
#else
  setenv("TZ", "EST5EDT,M3.2.0,M11.1.0", 1);
  tzset();
#endif
  struct Hour
  {
    int dt;
    float pop, temp, wind_gust;
    struct { int id; } weather;
  };
  Hour h[] = {{3600, 0, 280, 1, {800}}, {7200, .5f, 283, 16, {500}},
              {10800, .7f, 287, 3, {600}}, {14400, .2f, 285, 1, {800}},
              {18000, .9f, 280, 1, {501}}};
  auto o = summarizeHours(h, 5);
  assert(o.first == 1 && o.end == 3 && o.peak == 4);
  assert(o.kind == Wet::Rain && o.part == Wet::Snow);
  assert(o.partFirst == 2 && o.partStop == 3 && o.stop == 3);
  assert(o.windowPeak == 2 && summarizeHours(h, 2, 5).windowPeak == 2);
  assert(o.gust == 1 && o.change == 2);
  assert(summarizeHours(h, 1).first == -1);
  assert(summarizeHours(h, 3).end == -1);
  assert(summarizeHours(h, 2, 5).end == 3);
  assert(summarizeHours(h, 1, 5).first == -1);
  h[2].pop = NAN;
  o = summarizeHours(h, 5);
  assert(!o.complete && o.end == -1 && o.part == Wet::Rain);
  h[2].pop = 0;
  h[2].dt += 3600;
  assert(summarizeHours(h, 5).end == -1);

  // what each part of a wet spell is called, and when it is
  const auto spell = [](std::initializer_list<int> ids, bool closes = true) {
    std::vector<Hour> v{{3600, 0, 280, 1, {800}}};
    for (int id : ids) v.push_back({v.back().dt + 3600, .9f, 280, 1, {id}});
    if (closes) v.push_back({v.back().dt + 3600, 0, 280, 1, {800}});
    return summarizeHours(v.data(), static_cast<int>(v.size())); };
  const auto is = [](const Outlook &w, Wet kind, Wet part, int from, int stop) {
    return w.kind == kind && w.part == part && w.partFirst == from && w.partStop == stop; };
  assert(is(spell({500, 500, 500}), Wet::Rain, Wet::Rain, 1, 4));
  assert(is(spell({600, 601}), Wet::Snow, Wet::Snow, 1, 3));
  assert(is(spell({800, 600, 803}), Wet::Snow, Wet::Snow, 1, 4));
  assert(is(spell({803, 803}), Wet::Other, Wet::Other, 1, 3));
  assert(is(spell({500, 500, 500, 600}), Wet::Rain, Wet::Snow, 4, 5));
  assert(is(spell({600, 500, 500}), Wet::Rain, Wet::Snow, 1, 2));
  assert(is(spell({500, 616, 600}), Wet::Rain, Wet::Mix, 2, 4));
  assert(is(spell({500, 600, 500, 600}), Wet::Rain, Wet::Mix, 2, 5));
  assert(is(spell({600, 500, 600}), Wet::Mix, Wet::Mix, 1, 4));
  assert(is(spell({500, 201, 500, 500}), Wet::Rain, Wet::Storm, 2, 3));
  assert(is(spell({201, 202}), Wet::Storm, Wet::Storm, 1, 3));
  assert(is(spell({500, 201, 500, 600}), Wet::Rain, Wet::Storm, 2, 3));
  assert(is(spell({201, 600, 600}), Wet::Snow, Wet::Storm, 1, 2));
  assert(is(spell({500, 600}, false), Wet::Rain, Wet::Snow, 2, 3));
  assert(spell({500, 600}, false).end == -1 && spell({500, 600}, false).stop == 3);

  const auto told = [](time_t start, time_t end, bool ahead, bool startDay, bool endDay) {
    const AlertTimes t = alertTimes(start, end, at(12, 26, 19, 47));
    return t.ahead == ahead && t.startDay == startDay && t.endDay == endDay; };
  assert(told(at(12, 26, 18), at(12, 26, 21), false, false, false)); // until 9pm
  assert(told(at(12, 26, 18), at(12, 28, 19), false, false, true));  // until Mon 7pm
  assert(told(at(12, 28, 1), at(12, 28, 19), true, true, false));    // Mon 1am-7pm
  assert(told(at(12, 26, 22), at(12, 27, 6), true, false, true));    // 10pm-Sun 6am
  assert(told(at(12, 27, 19), at(12, 29, 6), true, true, true));     // Sun 7pm-Tue 6am
  assert(told(at(12, 28, 1), 0, true, true, false));                 // from Mon 1am
  assert(told(0, 0, false, false, false));
  assert(told(at(12, 28, 1), at(12, 26, 21), false, false, false));  // muddled: until

  assert(nextWeatherWake(at(1, 5, 5, 0, 20), 2, 5, 0) == 100);
  assert(nextWeatherWake(at(1, 5, 5, 1, 50), 2, 5, 0) == 130);
  assert(nextWeatherWake(at(1, 5, 23, 45), 15, 5, 0) == 900);
  assert(nextWeatherWake(at(3, 8, 0), 15, 5, 0) == 4 * 3600);
  assert(nextWeatherWake(at(11, 1, 0), 15, 5, 0) == 6 * 3600);
  assert(nextWeatherWake(at(3, 8, 0), 1440, 2, 2) == 2 * 3600);
  assert(nextWeatherWake(at(3, 7, 5), 1440, 5, 5) == 23 * 3600);
}
