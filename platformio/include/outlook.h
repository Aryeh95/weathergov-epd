#pragma once
#include <cmath>
#include <cstdint>

// A window is a contiguous run of hourly probabilities, never a sum.
// end is the first dry hour, or -1 if coverage ends while it is still wet.
struct Outlook
{
  int first = -1, end = -1, windowPeak = -1, peak = -1, gust = -1, change = -1;
  bool snow = false, rain = false, storm = false, mixed = false;
  bool complete = true;
};

template <typename Hour>
Outlook summarizeHours(const Hour *hours, int n, int available = 0)
{
  Outlook o;
  bool closed = false;
  // Only extend past the graph to finish a window that started on it.
  for (int i = 0; i < n || (i < available && o.first >= 0 && !closed); ++i)
  {
    const auto &h = hours[i];
    if (i && h.dt != hours[i - 1].dt + 3600)
    {
      o.complete = false;
      if (o.first >= 0) closed = true;
    }
    if (h.dt <= 0 || !std::isfinite(h.pop) || h.pop < 0 || h.pop > 1)
    {
      o.complete = false;
      if (o.first >= 0) closed = true;
      continue;
    }
    if (i < n && (o.peak < 0 || h.pop > hours[o.peak].pop)) o.peak = i;
    if (i < n && h.wind_gust >= 13.41f && (o.gust < 0 || h.wind_gust > hours[o.gust].wind_gust))
      o.gust = i;
    if (i > 0 && i <= 12 && std::fabs(h.temp - hours[0].temp) >= 6.0f &&
        (o.change < 0 || std::fabs(h.temp - hours[0].temp) >
                         std::fabs(hours[o.change].temp - hours[0].temp)))
      o.change = i;
    if (closed) continue;
    if (h.pop < 0.5f)
    {
      if (o.first >= 0) { o.end = i; closed = true; }
      continue;
    }
    if (o.first < 0) o.first = i;
    if (o.windowPeak < 0 || h.pop > hours[o.windowPeak].pop) o.windowPeak = i;
    const int id = h.weather.id;
    o.storm |= id >= 200 && id < 300;
    o.mixed |= id == 511 || (id >= 611 && id <= 616);
    o.snow |= id >= 600 && id < 700;
    o.rain |= id >= 300 && id < 600;
  }
  o.mixed |= o.snow && o.rain;
  return o;
}
