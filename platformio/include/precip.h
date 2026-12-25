/* Daily precipitation amounts for the forecast row: weather.gov's gridpoint
 * QPF where it reaches, Open-Meteo beyond.
 *
 * Kept free of Arduino types on purpose: the day-bucketing logic below is the
 * part that is easy to get subtly wrong (6-hour UTC buckets against local
 * calendar days, DST, "today" starting now rather than at midnight), and this
 * way it compiles and runs on a desktop against saved API responses.
 */
#ifndef __PRECIP_H__
#define __PRECIP_H__

#include <cstdint>
#include <vector>
#include <cmath>

// A sequence of confident forecast periods, never inferred from temperature.
enum class PrecipPhase : uint8_t { Unknown, Rain, Snow, Ice, Mix, RainSnow, SnowRain };

inline PrecipPhase wetType(int id)
{
  if (id == 511 || (id >= 611 && id <= 613)) return PrecipPhase::Ice;
  if (id == 615 || id == 616) return PrecipPhase::Mix;
  if (id >= 600 && id < 700) return PrecipPhase::Snow;
  if ((id >= 200 && id < 400) || (id >= 500 && id < 600)) return PrecipPhase::Rain;
  return PrecipPhase::Unknown;
}

inline bool changesType(PrecipPhase w)
{
  return w == PrecipPhase::RainSnow || w == PrecipPhase::SnowRain;
}

inline PrecipPhase appendWet(PrecipPhase before, PrecipPhase next)
{
  if (before == PrecipPhase::Unknown) return next;
  if (next == PrecipPhase::Unknown || before == next) return before;
  if (before == PrecipPhase::Rain && next == PrecipPhase::Snow) return PrecipPhase::RainSnow;
  if (before == PrecipPhase::Snow && next == PrecipPhase::Rain) return PrecipPhase::SnowRain;
  if (before == PrecipPhase::RainSnow && next == PrecipPhase::Snow) return before;
  if (before == PrecipPhase::SnowRain && next == PrecipPhase::Rain) return before;
  return PrecipPhase::Mix;
}

// Hourly order resolves an ambiguous daily icon. If just one type was
// observed, keep an explicit period transition or report disagreement as mix.
inline PrecipPhase reconcilePhase(PrecipPhase period, PrecipPhase hours)
{
  if (hours == PrecipPhase::Unknown) return period;
  if (changesType(hours) || hours == PrecipPhase::Mix || period == PrecipPhase::Unknown)
    return hours;
  if (changesType(period) || period == hours) return period;
  return PrecipPhase::Mix;
}

// Only a dedicated accumulation series can supply new snow. A compact
// cell cannot identify which part of a transition its number describes.
inline float displayAmount(PrecipPhase w, float liquid, float snow, bool labeled = false)
{
  if (w == PrecipPhase::Snow || (labeled && changesType(w)))
    return std::isfinite(snow) && snow > 0 ? snow : NAN;
  if (w == PrecipPhase::Mix || w == PrecipPhase::Ice || changesType(w)) return NAN;
  return liquid;
}


/* One quantitativePrecipitation bucket from weather.gov's raw gridpoint
 * (/gridpoints/WFO/x,y). Buckets are 1-6 hours long (occasionally 12),
 * aligned to UTC, and reach ~3 days out; the value is liquid-equivalent
 * precipitation over the whole bucket, in mm.
 */
typedef struct qpf_bucket
{
  int64_t start;    // unix, UTC
  int32_t seconds;  // bucket length
  float   mm;       // liquid-equivalent precipitation over the bucket
} qpf_bucket_t;

/* Open-Meteo daily precipitation_sum, one entry per local calendar day. */
#define OM_DAILY_MAX 8
typedef struct om_daily_precip
{
  int     n;
  int64_t time[OM_DAILY_MAX];  // local midnight, unix (timezone=auto)
  float   mm[OM_DAILY_MAX];    // liquid-equivalent, NaN where absent
} om_daily_precip_t;

// Which source a day's amount came from (owm_daily_t.precip_src).
#define PRECIP_SRC_NONE        0
#define PRECIP_SRC_NWS         1
#define PRECIP_SRC_OPEN_METEO  2

typedef struct daily_precip_pick
{
  float   mm;   // NaN when no source covered the day
  uint8_t src;  // PRECIP_SRC_*
} daily_precip_pick_t;

/* ISO 8601 duration as weather.gov writes it -- P[nD][T[nH][nM][nS]], e.g.
 * "PT6H", "P1D", "P1DT6H". Returns 0 for anything it does not understand
 * (months and years are never used by the gridpoint data).
 */
int32_t parseIsoDurationSeconds(const char *s);

/* The amount to show for the local calendar day containing `dayAnchor`.
 *
 * weather.gov wins wherever its buckets cover the part of that day that is
 * still ahead (from `now` for today, from midnight otherwise); 6-hour buckets
 * that straddle midnight are split pro rata. A day the buckets do not fully
 * reach falls back to Open-Meteo's daily sum for that date, and a day neither
 * source has comes back NaN.
 *
 * Uses the process time zone (TZ must be set, as main.cpp does at boot).
 */
daily_precip_pick_t pickDailyPrecip(int64_t dayAnchor, int64_t now,
                                    const std::vector<qpf_bucket_t> &qpf,
                                    const om_daily_precip_t &om);

/* The gridpoint's hourly series that weather.gov's hourly forecast lacks,
 * for the 7.09in layout's stacked graphs: wind gusts (km/h), sky cover (%)
 * and apparent temperature (degC). Same bucket shape as the QPF, `mm`
 * holding the value; the buckets are an hour long, or a few where the value
 * holds.
 */
typedef struct grid_series
{
  std::vector<qpf_bucket_t> gust, sky, feel;
} grid_series_t;

/* The value of the bucket that holds `t`, NaN when none does. */
float bucketAt(const std::vector<qpf_bucket_t> &b, int64_t t);

/* Hourly amounts from the QPF buckets, for the hours starting at
 * hourStart[0..n-1]. The buckets are six hours long, which would draw as
 * flat steps, so each bucket's amount is shared among its hours by their
 * chance of rain (pop, 0..1): the hours of a 6-hour bucket in which rain is
 * likelier get more of it, and the bucket's total is kept. Hours of a
 * bucket outside the list (already past, or beyond its end) are weighed at
 * the mean chance of those inside. An hour no bucket covers comes out NaN.
 */
void spreadQpf(const std::vector<qpf_bucket_t> &qpf, const int64_t *hourStart,
               const float *pop, int n, float *mm,
               const PrecipPhase *phase = nullptr,
               const std::vector<qpf_bucket_t> *snow = nullptr);

void spreadSnow(const std::vector<qpf_bucket_t> &snow, const int64_t *start,
                const float *pop, const PrecipPhase *phase, int n, float *mm);

#endif
