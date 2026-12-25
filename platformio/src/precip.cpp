/* Daily precipitation amounts -- see precip.h. Desktop-compilable on purpose.
 */
#include "precip.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <ctime>

int32_t parseIsoDurationSeconds(const char *s)
{
  if (!s || *s != 'P')
  {
    return 0;
  }
  ++s;
  bool inTime = false;
  int64_t total = 0;
  while (*s)
  {
    if (*s == 'T')
    {
      inTime = true;
      ++s;
      continue;
    }
    char *end = nullptr;
    long n = strtol(s, &end, 10);
    if (end == s || n < 0)
    {
      return 0;
    }
    s = end;
    switch (*s)
    {
      case 'D': total += n * 86400LL; break;
      case 'H': total += n * 3600LL;  break;
      case 'M':
        if (!inTime) return 0; // months: not a fixed length, never used here
        total += n * 60LL;
        break;
      case 'S': total += n; break;
      default:  return 0;
    }
    ++s;
  }
  return (total > INT32_MAX) ? 0 : static_cast<int32_t>(total);
} // end parseIsoDurationSeconds

/* Local midnight at or before t. */
static int64_t localMidnight(int64_t t)
{
  time_t tt = static_cast<time_t>(t);
  tm lt;
  localtime_r(&tt, &lt);
  lt.tm_hour = 0;
  lt.tm_min  = 0;
  lt.tm_sec  = 0;
  lt.tm_isdst = -1; // let mktime decide -- a DST switch day is 23 or 25 h
  return static_cast<int64_t>(mktime(&lt));
} // end localMidnight

daily_precip_pick_t pickDailyPrecip(int64_t dayAnchor, int64_t now,
                                    const std::vector<qpf_bucket_t> &qpf,
                                    const om_daily_precip_t &om)
{
  daily_precip_pick_t out = { NAN, PRECIP_SRC_NONE };
  if (dayAnchor <= 0)
  {
    return out;
  }

  const int64_t dayStart = localMidnight(dayAnchor);
  // 36 h on, floored to midnight: the next midnight whatever DST does.
  const int64_t dayEnd   = localMidnight(dayStart + 36 * 3600LL);

  // For today, what matters is what is still to come: a bucket that is
  // already behind us counts for nothing, and one straddling "now" counts
  // pro rata. Other days need covering from midnight.
  const int64_t needStart = std::max(dayStart, now);
  const int64_t need      = dayEnd - needStart;

  if (need > 0)
  {
    int64_t covered = 0;
    double  sum     = 0.0;
    for (const qpf_bucket_t &b : qpf)
    {
      if (b.seconds <= 0)
      {
        continue;
      }
      const int64_t s = std::max(b.start, needStart);
      const int64_t e = std::min(b.start + b.seconds, dayEnd);
      if (e > s)
      {
        covered += (e - s);
        sum     += static_cast<double>(b.mm) * static_cast<double>(e - s)
                   / static_cast<double>(b.seconds);
      }
    }
    // One hour of slack: the first bucket can start a little after "now"
    // when the grid was issued a few minutes ago, and that must not push a
    // whole day over to the other source.
    // ...but slack is not coverage: in the day's last hour `need` is under
    // 3600, and with no bucket at all this used to report a confirmed
    // 0.0 from NWS instead of asking the other source.
    if (covered > 0 && covered >= need - 3600)
    {
      out.mm  = static_cast<float>(sum);
      out.src = PRECIP_SRC_NWS;
      return out;
    }
  }

  // Open-Meteo stamps each day at local midnight for the coordinate's own
  // zone; allow a few hours in case that zone and TZ disagree on an edge.
  for (int k = 0; k < om.n; ++k)
  {
    if (std::llabs(om.time[k] - dayStart) <= 3 * 3600LL && !std::isnan(om.mm[k]))
    {
      out.mm  = om.mm[k];
      out.src = PRECIP_SRC_OPEN_METEO;
      return out;
    }
  }
  return out;
} // end pickDailyPrecip

float bucketAt(const std::vector<qpf_bucket_t> &b, int64_t t)
{
  for (const qpf_bucket_t &q : b)
  {
    if (t >= q.start && t < q.start + q.seconds)
    {
      return q.mm;
    }
  }
  return NAN;
}

void spreadQpf(const std::vector<qpf_bucket_t> &qpf, const int64_t *hourStart,
               const float *pop, int n, float *mm,
               const PrecipPhase *phase, const std::vector<qpf_bucket_t> *snow)
{
  // a little weight even at 0 %, so that a bucket whose hours all say 0 %
  // still spreads evenly rather than divides by nothing
  const double FLOOR = 0.05;
  for (int i = 0; i < n; ++i)
  {
    mm[i] = NAN;
  }
  for (const qpf_bucket_t &b : qpf)
  {
    if (b.seconds <= 0)
    {
      continue;
    }
    const int64_t bEnd = b.start + b.seconds;
    // A water-equivalent total cannot be split into rain and snow.
    // Reject the entire rain estimate even if the change is between
    // displayed columns, or snowfall starts outside the retained hours.
    bool ambiguous = false;
    if (snow)
    {
      for (const auto &s : *snow)
        if (s.mm > 0 && s.start < bEnd && s.start + s.seconds > b.start)
          ambiguous = true;
    }
    double inside = 0, popSum = 0;
    for (int i = 0; i < n; ++i)
    {
      const int64_t s = std::max(b.start, hourStart[i]);
      const int64_t e = std::min(bEnd, hourStart[i] + 3600);
      if (e > s)
      {
        if (phase && phase[i] != PrecipPhase::Unknown && phase[i] != PrecipPhase::Rain)
          ambiguous = true;
        inside += static_cast<double>(e - s);
        popSum += static_cast<double>(e - s) * pop[i];
      }
    }
    if (ambiguous || inside <= 0)
    {
      continue;
    }
    const double meanPop = popSum / inside;
    double total = (b.seconds - inside) * (meanPop + FLOOR);
    total += popSum + inside * FLOOR;
    for (int i = 0; i < n; ++i)
    {
      const int64_t s = std::max(b.start, hourStart[i]);
      const int64_t e = std::min(bEnd, hourStart[i] + 3600);
      if (e > s)
      {
        const double w = static_cast<double>(e - s) * (pop[i] + FLOOR);
        mm[i] = (std::isnan(mm[i]) ? 0.f : mm[i])
              + static_cast<float>(b.mm * w / total);
      }
    }
  }
}

// Allocate new snowfall only to snow hours. Keep a proportional share
// for missing hours and for possible snow during mixed periods, without
// displaying a quantity for the mix itself.
void spreadSnow(const std::vector<qpf_bucket_t> &snow, const int64_t *start,
                const float *pop, const PrecipPhase *phase, int n, float *mm)
{
  for (int i = 0; i < n; ++i) mm[i] = NAN;
  for (const auto &b : snow)
  {
    if (!(b.mm > 0) || b.seconds <= 0) continue;
    auto overlap = [&](int i) {
      return std::max<int64_t>(0, std::min<int64_t>(start[i] + 3600, b.start + b.seconds)
                                 - std::max(start[i], b.start));
    };
    int64_t covered = 0;
    double weight = 0;
    for (int i = 0; i < n; ++i)
    {
      const int64_t duration = overlap(i);
      covered += duration;
      if (phase[i] == PrecipPhase::Snow || phase[i] == PrecipPhase::Mix)
        weight += duration * (pop[i] + 0.05);
    }
    if (!(weight > 0)) continue;
    const double share = b.mm * std::min<int64_t>(covered, b.seconds) / b.seconds / weight;
    for (int i = 0; i < n; ++i)
    {
      if (phase[i] != PrecipPhase::Snow || !overlap(i)) continue;
      mm[i] = (std::isnan(mm[i]) ? 0.f : mm[i]) + share * overlap(i) * (pop[i] + 0.05);
    }
  }
}
