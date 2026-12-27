#pragma once
#include <cstdint>
#include <ctime>

// How an alert's times are told: one that is on by when it ends ("until 7pm",
// "until Mon 7pm"), one still ahead by both ends ("Mon 1am-7pm"). A weekday
// is named only where it is not the one already understood.
struct AlertTimes
{
  bool ahead = false;    // starts later than now
  bool startDay = false; // the start needs its weekday
  bool endDay = false;   // the end needs its weekday
};

inline AlertTimes alertTimes(int64_t start, int64_t end, time_t now)
{
  const auto sameDay = [](time_t a, time_t b) {
    tm x = {}, y = {};
    localtime_r(&a, &x);
    localtime_r(&b, &y);
    return x.tm_yday == y.tm_yday && x.tm_year == y.tm_year;
  };
  AlertTimes t;
  t.ahead = start > now && (end <= 0 || start < end);
  t.startDay = t.ahead && !sameDay(start, now);
  t.endDay = end > 0 && !sameDay(end, t.ahead ? static_cast<time_t>(start) : now);
  return t;
}
