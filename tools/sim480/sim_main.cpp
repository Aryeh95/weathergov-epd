/* PC preview of the 800x480 layout for esp32-weather-epd, on real data.
 *
 * Builds the firmware's own renderer (renderer.cpp, display_utils.cpp) and
 * its own parsers (api_response.cpp) for a PC, feeds the parsers saved API
 * replies from data/, and writes what the renderer drew as a picture in the
 * Spectra 6 panel's measured ink colours. Made for the Hebrew / Israel
 * Meteorological Service build, where there is no panel to try yet; see
 * build.py.
 *
 * Part of esp32-weather-epd; GNU General Public License v3 or later.
 */

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "config.h"
#include "_locale.h"
#include "_strftime.h"
#include "api_response.h"
#include "display_utils.h"
#include "history.h"
#include "renderer.h"
#include "sun.h"
#include "fonts/font_names.h"
#include "precip.h"
#include "settings.h"
#include "weather_dump.h"
#include "icons/icons_196x196.h"
#include <WiFi.h>
#if defined(DISP_4G_426) && !defined(PAPER_960)
  #include "GxEPD2_4G_4G.h" // host426Frame()
#endif
#if defined(PAPER_960)
  // the PaperDIY's power chip, as display_utils.cpp asks it
  int paperBatteryMv() { return 0; }
  int paperBatteryPercent() { return -1; }
  bool paperUsbPowered() { return true; }
#endif
#ifdef _WIN32
  #include <stdlib.h>
  static int setenv(const char *k, const char *v, int) { return _putenv_s(k, v); }
  #define tzset _tzset
#endif

SerialStub Serial;
SPIStub SPI;

// The clock the firmware reads (the parsers cut the hourly series at "now",
// the renderer dates the page by it).
time_t hostNow = 0;
extern "C" time_t time(time_t *t)
{
  if (t) *t = hostNow;
  return hostNow;
}

// stand-ins for history.cpp, which needs the ESP32's NVS
int historyPressureTrend() { return TREND_STEADY; }
int historyIndoorTrend() { return TREND_STEADY; }
int historyBatteryDaysLeft() { return 37; }

static owm_current_t current;
static owm_hourly_t hourly[OWM_NUM_HOURLY];
static owm_daily_t daily[OWM_NUM_DAILY];
static owm_resp_air_pollution_t air;
static pollen_info_t pollen;
static std::vector<owm_alerts_t> alerts;
static std::string dataDir;

static bool parse(const char *file, std::function<DeserializationError(WiFiClient &)> fn)
{
  WiFiClient c;
  const std::string path = dataDir + "/" + file;
  if (!c.load(path.c_str()))
  {
    fprintf(stderr, "cannot read %s\n", path.c_str());
    return false;
  }
  DeserializationError err = fn(c);
  printf("%-24s %s\n", file, err ? err.c_str() : "ok");
  return !err;
}

// Israel local time (IST/IDT) to unix
static time_t local(int y, int mo, int d, int h, int mi)
{
  tm t = {};
  t.tm_year = y - 1900; t.tm_mon = mo - 1; t.tm_mday = d; t.tm_hour = h; t.tm_min = mi;
  t.tm_isdst = -1;
  return mktime(&t);
}

// the panel's inks: index 0/2 paper, 1 black, 3 red, 4 yellow, 5 green,
// 6 blue, 7 orange. The Spectra 6 values are the reTerminal E1002's own,
// measured on its ink card (2026-10-17, measured_e6.json): each ink against
// the panel's white from a flatbed scan, and that white (41 % of white
// paper, a little cyan) from a raw photo beside paper, so paper = 255.
// Orange is the red/yellow checker the panel shows for it. The monochrome
// and three-colour 7.5in panels have a lighter paper and only use the
// first inks.
static const uint8_t INK_RGB_E6[8][3] = {
  {166, 173, 172}, {21, 19, 27},  {166, 173, 172}, {117, 17, 30},
  {197, 169, 52},  {60, 83, 68},  {36, 78, 140},   {160, 108, 44}};
static const uint8_t INK_RGB_BW[8][3] = {
  {214, 216, 212}, {30, 32, 34}, {214, 216, 212}, {30, 32, 34},
  {30, 32, 34},    {30, 32, 34}, {30, 32, 34},    {30, 32, 34}};
static const uint8_t INK_RGB_3C[8][3] = {
  {214, 216, 212}, {30, 32, 34}, {214, 216, 212}, {150, 34, 32},
  {30, 32, 34},    {30, 32, 34}, {30, 32, 34},    {30, 32, 34}};
static const uint8_t (*INK_RGB)[3] = INK_RGB_E6;

#if defined(PAPER_960)
// The PaperDIY's 16 levels as they look: L* measured on a scan of the
// greys card (m5_paperdiy_card960), black 12.5 .. white 71.3, spread between
// the other panels' black (L* 13) and their paper white (L* 86)
static void savePpm(const char *path)
{
  static const float LSTAR[16] = {12.5f, 14.3f, 18.1f, 20.1f, 22.4f, 25.5f,
                                  27.7f, 33.6f, 37.7f, 40.3f, 47.5f, 53.8f,
                                  65.4f, 67.0f, 69.4f, 71.3f};
  uint8_t grey[16];
  for (int l = 0; l < 16; ++l)
  {
    const double L = 13.0 + (LSTAR[l] - 12.5) / (71.3 - 12.5) * (86.0 - 13.0);
    const double fy = (L + 16.0) / 116.0;
    const double Y = (L > 8.0) ? fy * fy * fy : L / 903.3;
    const double c = (Y <= 0.0031308) ? 12.92 * Y : 1.055 * std::pow(Y, 1 / 2.4) - 0.055;
    grey[l] = static_cast<uint8_t>(std::lround(std::min(1.0, c) * 255.0));
  }
  FILE *f = fopen(path, "wb");
  if (!f) { perror(path); return; }
  fprintf(f, "P6\n960 540\n255\n");
  const uint8_t *frame = paper960Frame();
  for (int i = 0; i < 960 * 540; ++i)
  {
    const uint8_t g = grey[frame[i] & 15];
    const uint8_t rgb[3] = {g, g, static_cast<uint8_t>(g > 4 ? g - 4 : 0)};
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
  printf("wrote %s\n", path);
}
#elif defined(DISP_4G_426) || defined(GREYS_75)
// The 4.26in panel's greys, black .. white, as they look beside white paper
// (255): measured on the seeed_xiao_ee05_testcard card (measured_426.json).
// Dark grey is far lighter than its name: L* 69, against black's 16.
#if defined(GREYS_75)
// the 7.5in GDEY075T7's (measured_75.json): its dark grey is nearly black
static const uint8_t GREY_RGB_426[4][3] = {
  {33, 38, 40}, {61, 66, 68}, {133, 139, 138}, {211, 217, 214}};
#else
static const uint8_t GREY_RGB_426[4][3] = {
  {28, 32, 34}, {135, 144, 145}, {166, 172, 174}, {211, 217, 214}};
#endif

static void savePpm(const char *path)
{
  FILE *f = fopen(path, "wb");
  if (!f) { perror(path); return; }
  fprintf(f, "P6\n800 480\n255\n");
  const uint8_t *frame = host426Frame();
  for (int i = 0; i < 800 * 480; ++i)
  {
#if defined(COLOR_426)
    fwrite(INK_RGB_E6[frame[i] & 7], 1, 3, f);
#else
    fwrite(GREY_RGB_426[frame[i] & 3], 1, 3, f);
#endif
  }
  fclose(f);
  // and the level of every dot (<name>.idx), for build.py's measured mixes
  std::string idx(path);
  idx = idx.substr(0, idx.size() - 4) + ".idx";
  if (FILE *g = fopen(idx.c_str(), "wb"))
  {
    fwrite(frame, 1, 800 * 480, g);
    fclose(g);
  }
  printf("wrote %s\n", path);
}
#else
static void savePpm(const char *path)
{
  FILE *f = fopen(path, "wb");
  if (!f) { perror(path); return; }
  const int w = display.width(), h = display.height();
  fprintf(f, "P6\n%d %d\n255\n", w, h);
  const uint8_t *frame = display.frame();
  for (int i = 0; i < w * h; ++i)
  {
    fwrite(INK_RGB[frame[i] & 7], 1, 3, f);
  }
  fclose(f);
  // and the ink of every dot beside it (<name>.idx, a byte a dot), so that
  // build.py can colour dot mixes as they were measured on the panel
  std::string idx(path);
  idx = idx.substr(0, idx.size() - 4) + ".idx";
  if (FILE *g = fopen(idx.c_str(), "wb"))
  {
    for (int i = 0; i < w * h; ++i)
    {
      fputc(frame[i] & 7, g);
    }
    fclose(g);
  }
  printf("wrote %s\n", path);
}
#endif

static void loadWeather(time_t now, bool imsCurrent)
{
  hostNow = now;
  setPageTime(now);
  if (!parse("ims_forecast_he.json", [](WiFiClient &c) { return deserializeIMSForecast(c, hourly, daily); }))
  {
    exit(1);
  }
  if (imsCurrent)
  {
    imsCurrent = parse("ims_now_he.json", [](WiFiClient &c) { return deserializeIMSCurrent(c, 7, hourly[0], current); });
  }
  if (!imsCurrent)
  {
    // CURRENT_SOURCE "nws" with a stale now_analysis: the forecast's hour
    fillCurrentFromFallback(hourly[0], current);
    current.uvi = daily[0].uvi;
    current.pressure = 0;      // IMS has neither...
    current.visibility = -1;
  }
  // ...so, as finishWeather does on the device, Open-Meteo's current
  // pressure and visibility fill the two gaps (openmeteo_gaps.json is the
  // reply to the same request, "&current=pressure_msl,visibility")
  {
    om_daily_precip_t omDaily;
    om_gaps_t gaps = {0, -1};
    if (parse("openmeteo_gaps.json", [&](WiFiClient &c) {
          return deserializeOpenMeteoCurrent(c, hourly[0], current, omDaily, false, &gaps); }))
    {
      if (current.pressure <= 0)  current.pressure   = gaps.pressure;
      if (current.visibility < 0) current.visibility = gaps.visibility;
      printf("  gap fill: %d hPa, %d m\n", gaps.pressure, gaps.visibility);
    }
  }
  tm lt;
  localtime_r(&now, &lt);
  if (!calcSunriseSunset(lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday,
                         LAT.toDouble(), LON.toDouble(), current.sunrise, current.sunset))
  {
    current.sunrise = current.sunset = 0;
  }
  setSunTimes(current.sunrise, current.sunset);
  current.dt = now;

  float uvi = NAN;
  air.valid = false;
  air.us_aqi = -1;
  parse("openmeteo_air.json", [&](WiFiClient &c) { return deserializeAirQuality(c, air, uvi); });
  if (!std::isnan(uvi) && std::isnan(current.uvi)) current.uvi = uvi;

  // the Ministry of Environmental Protection's index around Netanya: the
  // worst of Derech Raziel (584) and Kiryat HaSharon (321), the two
  // stations within 15 km, as the "israel" aqi_source would show it
  air.il_valid = false;
  air.il_index = 0;
  static const std::vector<int> netanya = {584, 321};
  parse("sviva_index_region4.json", [](WiFiClient &c) {
    return deserializeSvivaIndex(c, netanya, air.il_valid, air.il_index); });
  printf("  Israeli index %s%d\n", air.il_valid ? "" : "(none) ", air.il_index);

  pollen.tree = pollen.grass = pollen.weed = 0;
  pollen.max_upi = -1;
  parse("google_pollen.json", [](WiFiClient &c) { return deserializePollen(c, pollen); });

  alerts.clear();
  parse("ims_warnings_he.json", [](WiFiClient &c) { return deserializeIMSAlerts(c, 101, alerts); });
  printf("  hourly from %lld, %d alerts for region 101\n", (long long)hourly[0].dt, (int)alerts.size());
}

static void drawPage(const char *out, const String &status, bool stale)
{
  tm timeInfo;
  localtime_r(&hostNow, &timeInfo);
  String dateStr, refreshTimeStr;
  getDateStr(dateStr, &timeInfo);
  getRefreshTimeStr(refreshTimeStr, true, &timeInfo);

  initDisplay();
  do
  {
    fillDisplayBackground();
#if defined(DISP_4G_426)
    ALERT_426 = !alerts.empty();   // as main.cpp sets it
#endif
#if defined(GREYS_75) || defined(DISP_7C_E6) || defined(DISP_3C_B)
    prepareDashboardAlerts(alerts);
#endif
#if defined(GREYS_75)
    ALERT_75 = !alerts.empty();    // as main.cpp sets it
#endif
    float temp = NAN, humidity = NAN;
    if (const char *in = getenv("SIM480_INDOOR"))
      sscanf(in, "%f,%f", &temp, &humidity);
    drawCurrentConditions(current, daily[0], air, pollen, temp, humidity);
    drawOutlookGraph(hourly, daily, timeInfo);
    drawForecast(daily, timeInfo);
    drawLocationDate(CITY_STRING, dateStr);
    drawAlerts(alerts, CITY_STRING, dateStr);
    drawStatusBar(status, refreshTimeStr, -58, 4050, historyBatteryDaysLeft(), stale);
  } while (display.nextPage());
  savePpm(out);
}

/* Kraków, in the Polish build: Open-Meteo's forecast and current
 * conditions (data/krakow, saved 2026-10-14), the air quality from the
 * same model, no pollen key, no alerts (Open-Meteo has no feed).
 */
static void loadKrakow(time_t now, bool omCurrent)
{
  hostNow = now;
  setPageTime(now);
  if (!parse("openmeteo_forecast.json", [](WiFiClient &c) { return deserializeOpenMeteoForecast(c, hourly, daily); }))
  {
    exit(1);
  }
  om_daily_precip_t omDaily;
  if (omCurrent)
  {
    parse("openmeteo_current.json", [&](WiFiClient &c) {
      return deserializeOpenMeteoCurrent(c, hourly[0], current, omDaily, true, nullptr); });
  }
  else
  {
    fillCurrentFromFallback(hourly[0], current);
  }
  tm lt;
  localtime_r(&now, &lt);
  if (!calcSunriseSunset(lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday,
                         LAT.toDouble(), LON.toDouble(), current.sunrise, current.sunset))
  {
    current.sunrise = current.sunset = 0;
  }
  setSunTimes(current.sunrise, current.sunset);
  current.dt = now;
  float uvi = NAN;
  air.valid = false;
  air.us_aqi = -1;
  air.il_valid = false;
  parse("openmeteo_air.json", [&](WiFiClient &c) { return deserializeAirQuality(c, air, uvi); });
  current.uvi = uvi;
  pollen.tree = pollen.grass = pollen.weed = 0;
  pollen.max_upi = -1;
  alerts.clear();
  printf("  hourly from %lld, %d days, %s\n", (long long)hourly[0].dt,
         (int)(daily[6].dt > 0 ? 7 : 0), current.weather.description.c_str());
}

static int mainKrakow(const std::string &outDir)
{
  // Poland, as the device would be configured. (MinGW's C runtime reads
  // only the first part of a POSIX TZ string and applies US summer-time
  // dates; the saved replies are from October, inside both rules.)
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();
  strncpy(TIMEZONE, "CET-1CEST,M3.5.0,M10.5.0/3", sizeof(TIMEZONE) - 1);
  CITY_STRING = "Kraków";
  LAT = "50.0614";
  LON = "19.9372";
  strcpy(TIME_FORMAT, "%H:%M");
  strcpy(HOUR_FORMAT, "%H");
  strcpy(DATE_FORMAT, "%A, %e %B");
  FORECAST_DAYS = 7;
  FORECAST_SOURCE = "open-meteo";
  CURRENT_SOURCE = "open-meteo";
  for (int i = 0; i < FONT_FAMILY_NAME_COUNT; ++i)
  {
    if (FONT_FAMILY_ENCODING[i] == LC_FONT_ENCODING) { FONT_FAMILY_INDEX = FONT_SMALL_FAMILY_INDEX = i; break; }
  }
  printf("font %s\n", FONT_FAMILY_NAMES[FONT_FAMILY_INDEX]);

  // 1. the moment the replies were saved (2026-10-14 09:10 CEST), Open-Meteo's
  //    current conditions
  loadKrakow(local(2026, 10, 14, 9, 10), true);
  drawPage((outDir + "/sim_krakow_morning.ppm").c_str(), "", false);
  // 2. the same day at 15:00, current conditions from the forecast hour
  loadKrakow(local(2026, 10, 14, 15, 0), false);
  drawPage((outDir + "/sim_krakow_afternoon.ppm").c_str(), "", false);
  // 2a. with a 5-day forecast row
  FORECAST_DAYS = 5;
  drawPage((outDir + "/sim_krakow_5day.ppm").c_str(), "", false);
  FORECAST_DAYS = 7;
  return 0;
}

// The firmware "in the other app slot" (SIM480_PREVIOUS, ex. "he_IL"), for
// settings that name no language.
String previousLanguage()
{
  const char *code = getenv("SIM480_PREVIOUS");
  return code ? code : "";
}

// A newer release to announce (SIM_UPDATE, ex. "v9.0.0").
const char *availableUpdate()
{
  const char *version = getenv("SIM_UPDATE");
  return version ? version : "";
}

/* The US build (--locale=en_US): the device's own config.json, read by the
 * firmware's loadSettings() from the folder SIM480_FS names, and replies
 * saved for its location (tools/sim480/fetch_us.py): weather.gov's forecast,
 * hourly forecast, gridpoint QPF and alerts, Open-Meteo's current conditions
 * and air quality, AirNow and Google Pollen when config.json has their keys.
 * Drawn for the moment the simulator runs (or SIM480_NOW, unix time), with
 * the indoor reading from SIM480_INDOOR ("celsius,percent") if set.
 */
static int mainUS(const std::string &outDir)
{
  if (!loadSettings())
  {
    fprintf(stderr, "no config.json in SIM480_FS (%s)\n", getenv("SIM480_FS") ? getenv("SIM480_FS") : "fs");
    return 1;
  }
  setenv("TZ", TIMEZONE, 1);
  tzset();
  // the PC's clock (time() is the simulated one, which starts at 0)
  const time_t now = getenv("SIM480_NOW") ? static_cast<time_t>(atoll(getenv("SIM480_NOW")))
                   : static_cast<time_t>(std::chrono::duration_cast<std::chrono::seconds>(
                         std::chrono::system_clock::now().time_since_epoch()).count());
  hostNow = now;
  setPageTime(now);

  if (!parse("nws_forecast.json", [](WiFiClient &c) { return deserializeNWSForecastDaily(c, daily); })
      || !parse("nws_hourly.json", [](WiFiClient &c) { return deserializeNWSForecastHourly(c, hourly); }))
  {
    return 1;
  }
  int got = 0;
  while (got < OWM_NUM_HOURLY && hourly[got].dt > 0) ++got;
  if (got < HOURLY_GRAPH_MAX) HOURLY_GRAPH_MAX = got;

  // as finishWeather: current conditions from CURRENT_SOURCE, daily amounts
  // from weather.gov's QPF and Open-Meteo beyond it
  std::vector<qpf_bucket_t> qpf;
  parse("nws_gridpoint.json", [&](WiFiClient &c) { return deserializeNWSGridpointQPF(c, qpf); });
  const bool useGoogle = (CURRENT_SOURCE == "google"), useNWS = (CURRENT_SOURCE == "nws");
  om_daily_precip_t omDaily = {};
  const bool omOk = parse("openmeteo_current.json", [&](WiFiClient &c) {
    return deserializeOpenMeteoCurrent(c, hourly[0], current, omDaily, !useGoogle && !useNWS, nullptr); });
  if (useGoogle)
  {
    if (!parse("google_current.json", [](WiFiClient &c) { return deserializeGoogleCurrent(c, hourly[0], current); }))
      fillCurrentFromFallback(hourly[0], current);
  }
  else if (useNWS || !omOk)
  {
    fillCurrentFromFallback(hourly[0], current);
  }
  for (int i = 0; i < OWM_NUM_DAILY; ++i)
  {
    const daily_precip_pick_t pick = pickDailyPrecip(daily[i].dt, now, qpf, omDaily);
    daily[i].rain = pick.mm;
    daily[i].snow = 0.f;
    daily[i].precip_src = pick.src;
  }
#if defined(PAPER_960)
  { // and the hours' amounts, as client_utils.cpp adds them for this board
    int64_t start[OWM_NUM_HOURLY];
    float pop[OWM_NUM_HOURLY], mm[OWM_NUM_HOURLY];
    int n = 0;
    for (; n < OWM_NUM_HOURLY && hourly[n].dt > 0; ++n)
    {
      start[n] = hourly[n].dt;
      pop[n] = hourly[n].pop;
    }
    spreadQpf(qpf, start, pop, n, mm);
    for (int i = 0; i < n; ++i) hourly[i].precip = mm[i];
  }
#endif

  tm lt;
  localtime_r(&now, &lt);
  if (!calcSunriseSunset(lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday,
                         LAT.toDouble(), LON.toDouble(), current.sunrise, current.sunset))
  {
    current.sunrise = current.sunset = 0;
  }
  setSunTimes(current.sunrise, current.sunset);
  current.dt = now;

  float uvi = NAN;
  air.valid = false;
  air.us_aqi = -1;
  air.il_valid = false;
  parse("openmeteo_air.json", [&](WiFiClient &c) { return deserializeAirQuality(c, air, uvi); });
  current.uvi = uvi;
  if (!AIRNOW_APIKEY.isEmpty())
  {
    parse("airnow.json", [](WiFiClient &c) { return deserializeAirNow(c, air.us_aqi); });
  }
  pollen.tree = pollen.grass = pollen.weed = 0;
  pollen.max_upi = -1;
  if (!POLLEN_APIKEY.isEmpty())
  {
    parse("google_pollen.json", [](WiFiClient &c) { return deserializePollen(c, pollen); });
  }
  alerts.clear();
  parse("nws_alerts.json", [](WiFiClient &c) { return deserializeNWSAlerts(c, alerts); });
  if (getenv("SIM480_NO_ALERTS")) alerts.clear();

  float inTemp = NAN, inHum = NAN;
  if (const char *in = getenv("SIM480_INDOOR"))
  {
    sscanf(in, "%f,%f", &inTemp, &inHum);
  }
  // the weather as parsed, for sim709 to draw the same (weather_dump.h)
  if (const char *dump = getenv("SIM480_DUMP"))
  {
    weather_dump_t w;
    w.now = now;
    w.city = CITY_STRING.c_str();
    w.tz = TIMEZONE;
    w.lat = LAT.c_str();
    w.lon = LON.c_str();
    w.inTemp = inTemp;
    w.inHumidity = inHum;
    w.current = current;
    for (int i = 0; i < OWM_NUM_HOURLY; ++i) w.hourly[i] = hourly[i];
    for (int i = 0; i < OWM_NUM_DAILY; ++i) w.daily[i] = daily[i];
    // what the firmware adds to the hours when the 7.09in's stacked graphs
    // are on (client_utils.cpp, getNWSWeather): the hours' rain amounts,
    // shared out of the gridpoint's 6-hour QPF by chance of rain, and the
    // gridpoint's gusts, sky cover and feels-like. Only for sim709: the
    // 800x480 layouts are drawn above without them, as on their devices.
    {
      std::vector<qpf_bucket_t> q;
      grid_series_t series;
      if (parse("nws_gridpoint.json", [&](WiFiClient &c) {
            return deserializeNWSGridpointQPF(c, q, &series); }))
      {
        int64_t start[OWM_NUM_HOURLY];
        float pop[OWM_NUM_HOURLY], mm[OWM_NUM_HOURLY];
        int n = 0;
        while (n < OWM_NUM_HOURLY && w.hourly[n].dt > 0)
        {
          start[n] = w.hourly[n].dt;
          pop[n] = w.hourly[n].pop;
          ++n;
        }
        spreadQpf(q, start, pop, n, mm);
        for (int i = 0; i < n; ++i)
        {
          const int64_t mid = w.hourly[i].dt + 1800;
          w.hourly[i].precip = mm[i];
          const float gust = bucketAt(series.gust, mid);
          if (!std::isnan(gust))
            w.hourly[i].wind_gust = std::max(w.hourly[i].wind_speed, gust / 3.6f);
          const float sky = bucketAt(series.sky, mid);
          if (!std::isnan(sky)) w.hourly[i].clouds = static_cast<int>(std::round(sky));
          const float feel = bucketAt(series.feel, mid);
          if (!std::isnan(feel)) w.hourly[i].feels_like = feel + 273.15f;
        }
      }
    }
    w.air = air;
    w.pollen = pollen;
    w.alerts = alerts;
    if (writeWeatherDump(dump, w)) printf("  weather written to %s\n", dump);
  }
  tm timeInfo;
  localtime_r(&hostNow, &timeInfo);
  String dateStr, refreshTimeStr;
  getDateStr(dateStr, &timeInfo);
  getRefreshTimeStr(refreshTimeStr, true, &timeInfo);
  // a made-up afternoon of showers (SIM480_RAIN=1), to see the rain on a
  // dry day, on any panel
  if (getenv("SIM480_RAIN"))
  {
    static const int POP[] = {10, 15, 30, 55, 70, 75, 60, 45, 30, 20, 15, 10};
    for (int i = 0; i < 12; ++i) hourly[6 + i].pop = POP[i] / 100.0f;
  }
  // the day's warmest hours moved to hour SIM480_PEAK (0 = now): a bump of
  // warmth there, to see where the high's label and the legend go
  if (const char *pk = getenv("SIM480_PEAK"))
  {
    const int k = atoi(pk);
    for (int i = 0; i < 24; ++i)
    {
      const float d = (i - k) / 3.0f;
      hourly[i].temp += 12.0f * std::exp(-d * d);
    }
  }
#if defined(DISP_4G_426)
  // the home tiles as config.json "home_tiles" would set them: "a,b,c"
  if (const char *t = getenv("SIM426_TILES"))
  {
    String rest = t;
#if defined(PAPER_960)
    String *tiles = PAPER_TILES;   // the PaperDIY's six
    const int count = 6;
#else
    String *tiles = HOME_TILES;
    const int count = 3;
#endif
    for (int i = 0; i < count; ++i)
    {
      const int comma = rest.indexOf(",");
      tiles[i] = comma < 0 ? rest : rest.substring(0, comma);
      rest = comma < 0 ? String("") : rest.substring(comma + 1);
    }
  }
  // the indoor trend the firmware hands the renderer (the history stub's)
  INDOOR_TREND_426 = historyIndoorTrend();
  // the home page in each of its palettes (SIM426_PALETTES=1), else the default
  const int palettes = getenv("SIM426_PALETTES") ? 6 : 1;
  const int chosen = PALETTE_426;
  for (int p = 0; p < palettes; ++p)
  {
    PALETTE_426 = p;
#endif
  initDisplay();
  do
  {
    fillDisplayBackground();
#if defined(DISP_4G_426)
    ALERT_426 = !alerts.empty();   // as main.cpp sets it
#endif
#if defined(GREYS_75) || defined(DISP_7C_E6) || defined(DISP_3C_B)
    prepareDashboardAlerts(alerts);
#endif
#if defined(GREYS_75)
    ALERT_75 = !alerts.empty();    // as main.cpp sets it
#endif
    drawCurrentConditions(current, daily[0], air, pollen, inTemp, inHum);
    drawOutlookGraph(hourly, daily, timeInfo);
    drawForecast(daily, timeInfo);
    drawLocationDate(CITY_STRING, dateStr);
    drawAlerts(alerts, CITY_STRING, dateStr);
    drawStatusBar("", refreshTimeStr, -58, 4050, historyBatteryDaysLeft(), false);
  } while (display.nextPage());
#if defined(DISP_4G_426)
    if (palettes > 1)
    {
      savePpm((outDir + "/sim_ee05_home_p" + std::to_string(p) + ".ppm").c_str());
    }
  }
  PALETTE_426 = chosen;
  initDisplay();
  do
  {
#if defined(DISP_4G_426)
    ALERT_426 = !alerts.empty();   // as main.cpp sets it
#endif
#if defined(GREYS_75) || defined(DISP_7C_E6) || defined(DISP_3C_B)
    prepareDashboardAlerts(alerts);
#endif
#if defined(GREYS_75)
    ALERT_75 = !alerts.empty();    // as main.cpp sets it
#endif
    drawCurrentConditions(current, daily[0], air, pollen, inTemp, inHum);
    drawOutlookGraph(hourly, daily, timeInfo);
    drawForecast(daily, timeInfo);
    drawLocationDate(CITY_STRING, dateStr);
    drawAlerts(alerts, CITY_STRING, dateStr);
    drawStatusBar("", refreshTimeStr, -58, 4050, historyBatteryDaysLeft(), false);
  } while (display.nextPage());
  // the home page, then the pages KEY3 turns to, in black and white
  savePpm((outDir + "/sim_ee05_home.ppm").c_str());
  static const char *const PAGE_FILE[] = {"", "sim_ee05_hours", "sim_ee05_week"};
  for (int page = 1; page < PAGES_426; ++page)
  {
    setGreyMode426(false);
    initDisplay();
    do
    {
      drawPage426(page, current, hourly, daily, air, pollen, inTemp, inHum,
                  CITY_STRING, dateStr, refreshTimeStr, 4050);
    } while (display.nextPage());
    setGreyMode426(true);
    savePpm((outDir + "/" + PAGE_FILE[page] + ".ppm").c_str());
  }
  // the hours page in each of its layouts (SIM426_HOURS=1)
  if (getenv("SIM426_HOURS"))
  {
    for (int l = 0; l < 4; ++l)
    {
      HOURS_LAYOUT_426 = l;
      setGreyMode426(false);
      initDisplay();
      do
      {
        drawPage426(1, current, hourly, daily, air, pollen, inTemp, inHum,
                    CITY_STRING, dateStr, refreshTimeStr, 4050);
      } while (display.nextPage());
      setGreyMode426(true);
      savePpm((outDir + "/sim_ee05_hours_l" + std::to_string(l) + ".ppm").c_str());
    }
    HOURS_LAYOUT_426 = 0;
  }
#else
  savePpm((outDir + "/sim_us_now.ppm").c_str());
  if (getenv("SIM480_ERRORS"))
  { // the error screens (main.cpp), with the texts the firmware writes:
    // the README's Troubleshooting pictures
    struct E { const char *name; const uint8_t *icon; String l1, l2; bool mono; };
    const E errs[] = {
      {"battery", battery_alert_0deg_196x196, TXT_LOW_BATTERY, "", true},
      {"wifi", wifi_x_196x196, TXT_WIFI_CONNECTION_FAILED, TXT_WIFI_REASON_AUTH_FAIL, false},
      {"api", wi_cloud_down_196x196, "weather.gov API (forecast)",
       "503: Service Unavailable", false},
      {"time", wi_time_4_196x196, TXT_TIME_SYNCHRONIZATION_FAILED, "", false},
    };
    for (const E &e : errs)
    {
      initDisplay();
      do
      {
        fillDisplayBackground();
        drawError(e.icon, e.l1, e.l2, e.mono);
      } while (display.nextPage());
      savePpm((outDir + "/sim_error_" + e.name + ".ppm").c_str());
    }
    // and the setup hotspot's screen (portal.cpp), with its default name
    // and password
    initDisplay();
    do
    {
      fillDisplayBackground();
      drawConfigPortalScreen(String(TXT_PORTAL_JOIN) + "WeatherEPD-Setup",
                             String(TXT_PORTAL_PASSWORD) + "weatherepd",
                             String(TXT_PORTAL_THEN_OPEN) + "http://192.168.4.1/");
    } while (display.nextPage());
    savePpm((outDir + "/sim_portal.ppm").c_str());
  }
#if defined(GREYS_75)
  // the page KEY3 turns to on the EE04 (renderer.cpp, drawPage426): the
  // forecast in words, in greys as on the device
  for (int page = 1; page < PAGES_426; ++page)
  {
    initDisplay();
    do
    {
      drawPage426(page, current, hourly, daily, air, pollen, inTemp, inHum,
                  CITY_STRING, dateStr, refreshTimeStr, 4050);
    } while (display.nextPage());
    savePpm((outDir + "/sim_us_forecast.ppm").c_str());
  }
#endif
#endif
  printf("  %d hourly, %d alerts, AQI %d, pollen %d\n", got, (int)alerts.size(), air.us_aqi, pollen.max_upi);
  return 0;
}

int main(int argc, char **argv)
{
  const std::string outDir = argc > 1 ? argv[1] : ".";
  dataDir = argc > 2 ? argv[2] : "data";
  const std::string panel = argc > 3 ? argv[3] : "e6";
  if (panel == "bwv2") INK_RGB = INK_RGB_BW;
  else if (panel == "3c") INK_RGB = INK_RGB_3C;
#if defined(DISP_4G_426)
  printf("panel %s, 800x480 in four greys\n", panel.c_str());
  if (getenv("SIM480_TESTCARD"))
  { // the greys card (seeed_xiao_ee05_testcard), on its own
    initDisplay();
    do
    {
      drawTestCard426();
    } while (display.nextPage());
    savePpm((outDir + "/sim_ee05_testcard.ppm").c_str());
    return 0;
  }
#else
  printf("panel %s, %dx%d\n", panel.c_str(), display.width(), display.height());
#endif
#if defined(DISP_7C_E6)
  if (getenv("SIM480_TESTCARD"))
  { // the ink card (seeed_reterminal_e1002_testcard), on its own
    initDisplay();
    do
    {
      drawTestCardE6();
    } while (display.nextPage());
    savePpm((outDir + "/sim_e6_testcard.ppm").c_str());
    return 0;
  }
#endif
  // SIM480_LANGUAGE: switched to while running, as the setting does it,
  // rather than built in (--locale)
  if (getenv("SIM480_LANGUAGE") && !setLocale(getenv("SIM480_LANGUAGE")))
  {
    fprintf(stderr, "this build has no such language\n");
    return 1;
  }
  if (strcmp(localeCode(), "pl_PL") == 0)
  {
    return mainKrakow(outDir);
  }
  if (strcmp(localeCode(), "he_IL") != 0)
  {
    return mainUS(outDir);
  }

  // Israel, as the device would be configured
  setenv("TZ", "IST-2IDT,M3.4.4/26,M10.5.0", 1);
  tzset();
  strncpy(TIMEZONE, "IST-2IDT,M3.4.4/26,M10.5.0", sizeof(TIMEZONE) - 1);
  CITY_STRING = "נתניה";
  LAT = "32.322106";
  LON = "34.857964";
  strcpy(TIME_FORMAT, "%H:%M");
  strcpy(HOUR_FORMAT, "%H");
  strcpy(DATE_FORMAT, "%A, %e ב%B, %K");
  FORECAST_DAYS = 7;
  FORECAST_SOURCE = "ims";
  CURRENT_SOURCE = "nws";

  // the family with the locale's code page, as settings.cpp would pick it
  for (int i = 0; i < FONT_FAMILY_NAME_COUNT; ++i)
  {
    if (FONT_FAMILY_ENCODING[i] == LC_FONT_ENCODING) { FONT_FAMILY_INDEX = FONT_SMALL_FAMILY_INDEX = i; break; }
  }
  printf("font %s\n", FONT_FAMILY_NAMES[FONT_FAMILY_INDEX]);
  const bool dashboard = getenv("SIM480_HE_DASHBOARD") != nullptr;
  if (dashboard)
  {
    WIDGET_ROWS = 6;
    POS_MOON_PHASE = 8;
    POS_VISIBILITY = 9;
    POS_INTEMP = 10;
    POS_INHUMIDITY = 11;
    GRAPH_DEWPOINT = true;
  }
  // as settings.cpp does for a Hebrew build: heat stress in the dew point's slot
  if (LC_PREFER_HEAT_STRESS) { POS_HEAT_STRESS = POS_DEWPOINT; POS_DEWPOINT = -1; }

  // 1. the moment the replies were saved (2026-10-05 04:49 IDT), IMS's own
  //    current conditions
  loadWeather(local(2026, 10, 5, 4, 49), true);
  drawPage((outDir + "/sim_netanya_dawn.ppm").c_str(), "", false);

  // 2. the same day at 13:30, current conditions from the forecast hour;
  //    the heat stress widget in the dew point's slot, as an Israeli layout
  //    would have it
  loadWeather(local(2026, 10, 5, 13, 30), false);
  drawPage((outDir + "/sim_netanya_afternoon.ppm").c_str(), "", false);

  // 2a. the same with a 5-day forecast row (wider columns)
  FORECAST_DAYS = 5;
  drawPage((outDir + "/sim_netanya_5day.ppm").c_str(), "", false);
  FORECAST_DAYS = 7;

  // 2b. the pollen widget in the indoor-humidity slot (no sensor in the sample)
  POS_POLLEN = POS_INHUMIDITY;
  POS_INHUMIDITY = -1;
  drawPage((outDir + "/sim_netanya_pollen.ppm").c_str(), "", false);
  printf("  pollen tree %d grass %d weed %d max %d\n", pollen.tree, pollen.grass, pollen.weed, pollen.max_upi);
  POS_INHUMIDITY = POS_POLLEN;
  POS_POLLEN = -1;

  // 3. with a warning, as IMS words them, and a failed request in the status bar
  owm_alerts_t a = {};
  a.event = "רוחות חזקות, אזהרה צהובה";
  a.tags = "רוחות חזקות";
  a.start = hostNow - 3600;
  a.end = local(2026, 10, 5, 22, 0);
  alerts.push_back(a);
  drawPage((outDir + "/sim_netanya_alert.ppm").c_str(),
           "Open-Meteo Air Quality API", false);
  // 3b. two warnings at once
  owm_alerts_t b = a;
  b.event = "גלי חום";
  b.tags = "חום";
  alerts.push_back(b);
  drawPage((outDir + "/sim_netanya_alerts2.ppm").c_str(), "", false);
  alerts.clear();

  // 4. Friday afternoon: candle lighting in the sunset widget; the date
  //    format with the holiday name (%Q, empty on an ordinary day)
  strcpy(DATE_FORMAT, "%A, %e ב%B, %K, %Q");
  loadWeather(local(2026, 10, 9, 16, 30), false);
  // the visibility widget in the pressure's slot, to see its unit
  if (!dashboard) { POS_VISIBILITY = POS_PRESSURE; POS_PRESSURE = -1; }
  drawPage((outDir + "/sim_netanya_friday.ppm").c_str(), "", false);
  if (!dashboard) { POS_PRESSURE = POS_VISIBILITY; POS_VISIBILITY = -1; }

  // 5. Shabbat noon: when it ends
  loadWeather(local(2026, 10, 10, 12, 0), false);
  drawPage((outDir + "/sim_netanya_shabbat.ppm").c_str(), "", false);
  return 0;
}
