#pragma once
#include <cmath>
#include <cstdint>

enum class Wet : uint8_t { Other, Rain, Snow, Mix, Storm };

// A window is a contiguous run of hourly probabilities, never a sum.
// end is the first dry hour, or -1 if coverage ends while it is still wet.
struct Outlook
{
  int first = -1, end = -1, windowPeak = -1, peak = -1, gust = -1, change = -1;
  // stop is one past the window's last wet hour, known even when end is not.
  // kind names the window as a whole. When storms or snow are only part of
  // it, part names them and [partFirst, partStop) is when; else part == kind.
  int stop = -1, partFirst = -1, partStop = -1;
  Wet kind = Wet::Other, part = Wet::Other;
  bool complete = true;
};

inline Wet wetKind(int id)
{
  if (id >= 200 && id < 300) return Wet::Storm;
  if (id == 511 || (id >= 611 && id <= 616)) return Wet::Mix;
  if (id >= 600 && id < 700) return Wet::Snow;
  if (id >= 300 && id < 600) return Wet::Rain;
  return Wet::Other;
}

template <typename Hour>
void nameWindow(const Hour *hours, Outlook &o)
{
  struct Span { int first = -1, stop = -1; Wet kind = Wet::Other; };
  Span storm, cold;
  for (int i = o.first; i < o.stop; ++i)
  {
    const Wet k = wetKind(hours[i].weather.id);
    if (k == Wet::Other || k == Wet::Rain) continue;
    Span &s = k == Wet::Storm ? storm : cold;
    if (s.first < 0) s.first = i;
    s.stop = i + 1;
    s.kind = k;
  }
  // snow all through, or snow with rain or ice among it
  for (int i = cold.first; i >= 0 && i < cold.stop; ++i)
  {
    const Wet k = wetKind(hours[i].weather.id);
    if (k == Wet::Rain || k == Wet::Mix) cold.kind = Wet::Mix;
  }
  // one line has room for one of them: the one that comes first
  const bool useStorm = storm.first >= 0 &&
                        (cold.first < 0 || storm.first <= cold.first);
  const Span &s = useStorm ? storm : cold;
  bool rain = false;
  Wet rest = Wet::Other;
  for (int i = o.first; i < o.stop; ++i)
  {
    if (i >= s.first && i < s.stop) continue;
    const Wet k = wetKind(hours[i].weather.id);
    rain |= k == Wet::Rain;
    if (k != Wet::Other) rest = k == Wet::Storm || k == Wet::Rain ? k : cold.kind;
  }
  if (rain) rest = Wet::Rain;
  if (s.first < 0 || rest == Wet::Other)
  { // one kind of weather from beginning to end
    o.kind = o.part = s.first < 0 ? rest : s.kind;
    o.partFirst = o.first;
    o.partStop = o.stop;
    return;
  }
  o.kind = rest;
  o.part = s.kind;
  o.partFirst = s.first;
  o.partStop = s.stop;
}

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
    o.stop = i + 1;
  }
  if (o.first >= 0) nameWindow(hours, o);
  return o;
}
