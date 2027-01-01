/* PC preview of the 1600x1200 layout for esp32-weather-epd.
 *
 * Builds the firmware's own renderer (renderer709.cpp) and display class
 * (epd709.cpp) for a PC, feeds them sample weather, and writes what they
 * drew as a picture in the panel's measured ink colours -- so the layout
 * can be checked, and changed, without the panel. See build.py. With
 * SIM709_WEATHER naming a file sim480 wrote (weather_dump.h), it draws that
 * weather instead: the same as the 800x480 previews.
 *
 * Part of esp32-weather-epd; GNU General Public License v3 or later.
 */

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "config.h"
#include "font_choice.h"
#include "_locale.h"
#include "_strftime.h"
#include "api_response.h"
#include "display_utils.h"
#include "history.h"
#include "renderer.h"
#include "sun.h"
#include "icons/icons_196x196.h"
#include "weather_dump.h"

SerialStub Serial;
extern time_t hostNow;

// ---------------------------------------------------------------- stand-ins
// for the parts of display_utils.cpp and history.cpp the renderer calls;
// those files themselves need the ESP32's headers.
float heatStressIndex(float tempC, int humidity)
{ // display_utils.cpp's, copied
  if (std::isnan(tempC) || humidity <= 0)
  {
    return NAN;
  }
  const float t = tempC, rh = static_cast<float>(humidity);
  const float tw = t * atanf(0.151977f * sqrtf(rh + 8.313659f))
                 + atanf(t + rh) - atanf(rh - 1.676331f)
                 + 0.00391838f * powf(rh, 1.5f) * atanf(0.023101f * rh)
                 - 4.686035f;
  return 0.5f * (t + tw);
}

int heatStressLevel(float index)
{
  if (std::isnan(index))
  {
    return -1;
  }
  const int r = static_cast<int>(std::floor(index + 0.4999f));
  return (r <= 22) ? 0 : (r <= 24) ? 1 : (r <= 26) ? 2 : (r <= 28) ? 3
       : (r <= 30) ? 4 : 5;
}

void toTitleCase(String &text)
{
  text.setCharAt(0, toUpperCase(text.charAt(0)));
  for (unsigned i = 1; i < text.length(); ++i)
  {
    const char before = text.charAt(i - 1);
    text.setCharAt(i, (before == ' ' || before == '-' || before == '(')
                      ? toUpperCase(text.charAt(i))
                      : toLowerCase(text.charAt(i)));
  }
}
static bool hasAsciiWord(const String &s, const char *word)
{ // display_utils.cpp's, copied
  const int wlen = static_cast<int>(strlen(word));
  const int slen = static_cast<int>(s.length());
  for (int i = 0; i <= slen - wlen; ++i)
  {
    bool match = true;
    for (int k = 0; k < wlen && match; ++k)
    {
      match = tolower(static_cast<unsigned char>(s.charAt(i + k))) == word[k];
    }
    if (match
        && (i == 0 || !isalpha(static_cast<unsigned char>(s.charAt(i - 1))))
        && (i + wlen == slen
            || !isalpha(static_cast<unsigned char>(s.charAt(i + wlen)))))
    {
      return true;
    }
  }
  return false;
}
int alertColorSeverity(const String &event)
{ // display_utils.cpp's, copied
  String lower = event;
  lower.toLowerCase();
  const bool redFlag = lower.indexOf("red flag") >= 0;
  if ((hasAsciiWord(event, "red") && !redFlag) || event.indexOf("אדומ") >= 0)
    return 3;
  if (hasAsciiWord(event, "orange") || hasAsciiWord(event, "amber")
      || event.indexOf("כתומ") >= 0)
    return 2;
  if (hasAsciiWord(event, "yellow") || event.indexOf("צהוב") >= 0)
    return 1;
  return 0;
}
int alertColorSeverity(const owm_alerts_t &alert)
{
  const int c = alertColorSeverity(alert.description);
  return (c > 0) ? c : alertColorSeverity(alert.event);
}
void filterAlerts(std::vector<owm_alerts_t> &resp, int *ignore, int max_alerts)
{
  const int count = std::min<int>(static_cast<int>(resp.size()), OWM_NUM_ALERTS);
  int valid = 0;
  for (int i = 0; i < count; ++i)
  {
    resp[i].event.toLowerCase();
    ignore[i] = (valid < max_alerts) ? 0 : 1;
    if (!ignore[i]) ++valid;
  }
}
const char *getUVIdesc(unsigned int uvi)
{
  return (uvi <= 2) ? TXT_UV_LOW : (uvi <= 5) ? TXT_UV_MODERATE
       : (uvi <= 7) ? TXT_UV_HIGH : (uvi <= 10) ? TXT_UV_VERY_HIGH
                                                : TXT_UV_EXTREME;
}
const char *getWiFidesc(int rssi)
{
  return (rssi == 0) ? TXT_WIFI_NO_CONNECTION : (rssi >= -50) ? TXT_WIFI_EXCELLENT
       : (rssi >= -60) ? TXT_WIFI_GOOD : (rssi >= -70) ? TXT_WIFI_FAIR
                                                       : TXT_WIFI_WEAK;
}
const char *getMoonPhaseDesc(int phase)
{
  const int q = MOON_PHASE_STEPS / 4, i = phase % MOON_PHASE_STEPS;
  if (i == 0)     {return TXT_NEW_MOON;}
  if (i < q)      {return TXT_WAXING_CRESCENT;}
  if (i == q)     {return TXT_FIRST_QUARTER;}
  if (i < 2 * q)  {return TXT_WAXING_GIBBOUS;}
  if (i == 2 * q) {return TXT_FULL_MOON;}
  if (i < 3 * q)  {return TXT_WANING_GIBBOUS;}
  if (i == 3 * q) {return TXT_THIRD_QUARTER;}
  return TXT_WANING_CRESCENT;
}
uint32_t calcBatPercent(uint32_t v, uint32_t minv, uint32_t maxv)
{
  if (v <= minv || maxv <= minv)
  {
    return 0;
  }
  const uint32_t p = static_cast<uint32_t>(
    105 - (105 / (1 + pow(1.724 * (v - minv) / (maxv - minv), 5.5))));
  return p >= 100 ? 100 : p;
}
int historyPressureTrend() { return TREND_RISING; }
int historyIndoorTrend() { return TREND_STEADY; }
int historyBatteryDaysLeft() { return 41; }

// A newer release to announce (SIM_UPDATE, ex. "v9.0.0").
const char *availableUpdate()
{
  const char *version = getenv("SIM_UPDATE");
  return version ? version : "";
}

// ---------------------------------------------------------------- sample weather
static float f2k(float f) { return (f - 32) * 5 / 9 + 273.15f; }

static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
// the afternoon the mockups were drawn for: hours counted from 3 pm
static float tempAt(float h)
{
  const float T0 = 15, day = (T0 + h) / 24;
  return 61 + 10 * sinf((T0 + h - 9) / 24 * 2 * M_PI)
       - 5 * clamp01((h - 26) / 10) + 1.5f * sinf(day * 5);
}
static float dewAt(float h)
{
  return 47 + 5 * clamp01((h - 18) / 12) + 2 * sinf((15 + h) / 24 * 2 * M_PI);
}
// hours by which the sample's rain and cloud come early: the README's
// picture shows a 24-hour graph, which the rain at hour 33 would miss
static float g_rainLead = 0;
static bool g_dryWeek = false; // the week without rain (the hours keep theirs)
static float popAt(float h)
{
  h += g_rainLead;
  return std::max(0.0f, 85 * expf(-powf((h - 33) / 5.5f, 2)) - 3);
}
static float cloudAt(float h)
{
  h += g_rainLead;
  static const float K[][2] = {{0, 20}, {6, 12}, {11, 18}, {16, 40}, {24, 78}, {30, 100},
                               {37, 95}, {40, 70}, {44, 45}, {48, 35}, {96, 30}};
  for (size_t i = 1; i < sizeof(K) / sizeof(K[0]); ++i)
  {
    if (h <= K[i][0])
    {
      return K[i - 1][1] + (K[i][1] - K[i - 1][1]) * (h - K[i - 1][0]) / (K[i][0] - K[i - 1][0]);
    }
  }
  return 30;
}

static time_t utc(int y, int mo, int d, int h, int mi)
{
  tm t = {};
  t.tm_year = y - 1900;
  t.tm_mon = mo - 1;
  t.tm_mday = d;
  t.tm_hour = h;
  t.tm_min = mi;
#ifdef _WIN32
  return _mkgmtime(&t);
#else
  return timegm(&t);
#endif
}

static owm_current_t current;
static owm_hourly_t hourly[OWM_NUM_HOURLY];
static owm_daily_t daily[OWM_NUM_DAILY];
static owm_resp_air_pollution_t air;
static pollen_info_t pollen;

// the weather of SIM709_WEATHER, when it names a file: drawn instead of the
// sample below
static weather_dump_t g_file;
static bool g_fromFile = false;

static void sample(bool night)
{
  if (g_fromFile)
  {
    hostNow = static_cast<time_t>(g_file.now);
    current = g_file.current;
    for (int i = 0; i < OWM_NUM_HOURLY; ++i) hourly[i] = g_file.hourly[i];
    for (int i = 0; i < OWM_NUM_DAILY; ++i) daily[i] = g_file.daily[i];
    air = g_file.air;
    pollen = g_file.pollen;
    return;
  }
  // 2026-09-28, Eastern Daylight Time (UTC-4): 3:40 pm, or 11:40 pm
  const int shift = night ? 8 : 0;
  hostNow = utc(2026, 9, 28, 19 + shift, 40);
  const time_t firstHour = utc(2026, 9, 28, 19 + shift, 0);

  current = owm_current_t();
  current.dt = hostNow;
  current.sunrise = utc(2026, 9, 28, 10, 56); // 6:56 am
  current.sunset = utc(2026, 9, 28, 23, 0);   // 7:00 pm
  current.temp = f2k(night ? 54 : 68);
  current.feels_like = f2k(night ? 53 : 66);
  current.humidity = night ? 78 : 64;
  current.dew_point = f2k(47);
  current.pressure = night ? 1021 : 1020;
  current.uvi = night ? 0 : 5;
  current.visibility = 16000;
  current.wind_speed = (night ? 4 : 7) * 0.44704f;
  current.wind_deg = night ? 0 : 315;
  current.clouds = 20;
  current.weather.id = 801;
  current.weather.icon = night ? "n" : "d";

  for (int i = 0; i < OWM_NUM_HOURLY; ++i)
  {
    const float h = i + shift;
    hourly[i] = owm_hourly_t();
    hourly[i].dt = firstHour + i * 3600;
    hourly[i].temp = f2k(tempAt(h));
    hourly[i].dew_point = f2k(dewAt(h));
    hourly[i].pop = popAt(h + 0.5f) / 100.0f;
    hourly[i].clouds = static_cast<int>(cloudAt(h + 0.5f));
    const float c = cloudAt(h + 0.5f);
    hourly[i].weather.id = (hourly[i].pop > 0.30f) ? 500
                         : (c <= 10) ? 800 : (c <= 30) ? 801 : (c <= 60) ? 802
                         : (c <= 85) ? 803 : 804;
    hourly[i].weather.icon = "d"; // NWS's own flag; the renderer goes by the sun
    // wind: a breeze that builds in the afternoon and with the rain
    const float wet = popAt(h + 0.5f) / 100.0f;
    const float mph = 6 + 4 * sinf((15 + h - 10) / 24 * 2 * M_PI) + 7 * wet;
    hourly[i].wind_speed = mph * 0.44704f;
    hourly[i].wind_gust = (mph * 1.5f + 2 + 10 * wet) * 0.44704f;
    hourly[i].wind_deg = 200 + static_cast<int>(h * 4);
    // humidity from the temperature and the dew point (Magnus)
    const float tc = (tempAt(h) - 32) * 5 / 9, dc = (dewAt(h) - 32) * 5 / 9;
    hourly[i].humidity = static_cast<int>(100 * expf(17.62f * dc / (243.12f + dc))
                                              / expf(17.62f * tc / (243.12f + tc)));
    hourly[i].precip = (wet > 0.3f) ? (wet - 0.28f) * 3.2f : 0;
    // feels like: the wind takes a few degrees off, more when it is cool
    const float tf = tempAt(h);
    const float chill = std::max(0.0f, mph - 3) * (tf < 60 ? 0.45f : 0.2f);
    hourly[i].feels_like = f2k(tf - chill - 4 * std::max(0.0f, wet - 0.3f));
  }

  static const struct { int id; float hi, lo, pop, inches; } WEEK[7] = {
    {801, 73, 50, 0.00f, 0}, {803, 72, 45, 0.80f, 0.4f}, {803, 67, 52, 0.20f, 0.04f},
    {500, 64, 54, 0.70f, 0.3f}, {803, 63, 48, 0.20f, 0}, {800, 69, 46, 0, 0},
    {800, 74, 51, 0, 0}};
  for (int i = 0; i < OWM_NUM_DAILY; ++i)
  {
    daily[i] = owm_daily_t();
    daily[i].dt = utc(2026, 9, 28 + i, 10, 0);
    daily[i].temp.max = f2k(WEEK[i].hi);
    daily[i].temp.min = f2k(WEEK[i].lo);
    daily[i].pop = g_dryWeek ? 0 : WEEK[i].pop;
    daily[i].rain = g_dryWeek ? 0 : WEEK[i].inches * 25.4f;
    daily[i].snow = 0;
    daily[i].clouds = 50;
    daily[i].weather.id = WEEK[i].id;
    daily[i].weather.icon = "d";
  }

  memset(&air.components, 0, sizeof(air.components));
  air.us_aqi = night ? 42 : 39;
  air.valid = true;
  pollen.tree = 1;
  pollen.grass = 2;
  pollen.weed = 4;
  pollen.max_upi = 4;
}

static std::vector<owm_alerts_t> alertsOf(int n)
{
  if (g_fromFile)
  {
    return g_file.alerts;
  }
  static const struct { const char *event; int endDay, endHour, endMin; } A[4] = {
    {"Air Quality Alert", 29, 4, 0},            // midnight
    {"Heat Advisory", 30, 0, 0},                // 8 pm Tuesday
    {"Flood Watch", 30, 14, 0},                 // 10 am Wednesday
    {"Severe Thunderstorm Warning", 29, 1, 45}, // 9:45 pm
  };
  std::vector<owm_alerts_t> v;
  for (int i = 0; i < n; ++i)
  {
    owm_alerts_t a;
    a.event = (n == 1) ? "Frost Advisory" : A[i].event;
    a.tags = a.event;
    a.start = hostNow - 3600;
    a.end = (n == 1) ? utc(2026, 9, 30, 13, 0) : utc(2026, 9, A[i].endDay, A[i].endHour, A[i].endMin);
    v.push_back(a);
  }
  return v;
}

// ---------------------------------------------------------------- the picture
// The GDEB0709E01's own inks as they look beside white paper (paper = screen
// white), from test card 1 (2026-10-25) with the panel on OSPTEK's EPD0709A02
// adapter -- the EE02 drives it the same, within an average of dE 1.7 over
// the card's patches: how each ink stands to the panel's own white from a
// flatbed scan; the white itself from a raw photo beside paper, 52 % of it,
// a cool white (the scan agrees on its tint). Black is a true black, blue a
// royal blue.
static const uint8_t INK_RGB[8][3] = {
  {22, 17, 28}, {177, 194, 207}, {223, 194, 59}, {155, 12, 21},
  {255, 0, 255}, {30, 82, 152}, {69, 97, 84}, {255, 0, 255}};

// what each dot was drawn as (renderer709.cpp, host builds): written beside
// each picture as <name>.tag, uint32 per pixel, so build.py can colour the
// screens the panel was measured on with the measured colour
static std::vector<uint32_t> g_tags(1600 * 1200, 0);
void hostTag(int x, int y, uint32_t tag)
{
  const int w = display.width(), h = display.height();
  if (x >= 0 && y >= 0 && x < w && y < h)
  {
    const size_t need = static_cast<size_t>(w) * static_cast<size_t>(h);
    if (g_tags.size() != need)
    {
      g_tags.assign(need, 0u);
    }
    g_tags[static_cast<size_t>(y) * w + x] = tag;
  }
}

static void saveTags(const char *path)
{
  std::string t(path);
  t = t.substr(0, t.size() - 4) + ".tag";
  FILE *f = fopen(t.c_str(), "wb");
  if (f)
  {
    fwrite(g_tags.data(), sizeof(uint32_t), g_tags.size(), f);
    fclose(f);
  }
  std::fill(g_tags.begin(), g_tags.end(), 0u);
}

static void save(const char *path)
{
  saveTags(path);
  FILE *f = fopen(path, "wb");
  if (!f)
  {
    printf("cannot write %s\n", path);
    return;
  }
  const int w = display.width(), h = display.height();
  fprintf(f, "P6\n%d %d\n255\n", w, h);
  const uint8_t *frame = display.frame();
  const uint8_t rot = display.rotation();
  for (int y = 0; y < h; ++y)
  {
    for (int x = 0; x < w; ++x)
    {
      int nx, ny;
      switch (rot)
      {
      case 1:  nx = Epd709::WIDTH - 1 - y; ny = x;                      break;
      case 2:  nx = Epd709::WIDTH - 1 - x; ny = Epd709::HEIGHT - 1 - y; break;
      case 3:  nx = y;                     ny = Epd709::HEIGHT - 1 - x; break;
      default: nx = x;                     ny = y;                      break;
      }
      const uint8_t b = frame[ny * (Epd709::WIDTH / 2) + (nx >> 1)];
      const uint8_t ink = (nx & 1) ? (b & 0x0F) : (b >> 4);
      fwrite(INK_RGB[ink & 7], 1, 3, f);
    }
  }
  fclose(f);
  printf("wrote %s\n", path);
}

// What a wake looks like when the smaller requests failed and the forecast
// came back short: no UV index, no air quality, no pollen, five days of seven.
static void gaps()
{
  current.uvi = NAN;
  air.us_aqi = -1;
  air.valid = false;
  pollen.max_upi = -1;
  for (int i = 5; i < OWM_NUM_DAILY; ++i)
  {
    daily[i] = owm_daily_t();
    daily[i].dt = 0;
    daily[i].temp.max = NAN;
    daily[i].temp.min = NAN;
  }
}

static bool g_noSensor = false;   // draw as a board without an indoor sensor

static void weather(const char *path, bool night, int alertCount, const char *status = "",
                    bool withGaps = false, bool stale = false)
{
  sample(night);
  if (withGaps)
  {
    gaps();
  }
  std::vector<owm_alerts_t> alerts = alertsOf(alertCount);
  tm timeInfo;
  localtime_r(&hostNow, &timeInfo);
  String date, refreshed;
  {
    char buf[64] = {};
    _strftime(buf, sizeof(buf), DATE_FORMAT, &timeInfo);
    date = buf;
    date.replace("  ", " ");
    _strftime(buf, sizeof(buf), TIME_FORMAT, &timeInfo);
    refreshed = buf;
    refreshed.trim();
  }
  layout709Begin(alerts, hourly);
  initDisplay();
  do
  {
    fillDisplayBackground();
    if (g_fromFile)
    {
      drawCurrentConditions(current, daily[0], air, pollen, g_file.inTemp, g_file.inHumidity);
    }
    else if (g_noSensor)
    {
      drawCurrentConditions(current, daily[0], air, pollen, NAN, NAN);
    }
    else
    {
      drawCurrentConditions(current, daily[0], air, pollen, night ? 20.0f : 20.6f, night ? 47 : 46);
    }
    drawOutlookGraph(hourly, daily, timeInfo);
    drawForecast(daily, timeInfo);
    drawLocationDate(CITY_STRING, date);
    drawAlerts(alerts, CITY_STRING, date);
    drawStatusBar(status, refreshed, stale ? 0 : -58, 4050, historyBatteryDaysLeft(), stale);
  } while (display.nextPage());
  save(path);
}

int main(int argc, char **argv)
{
#ifdef _WIN32
  _putenv_s("TZ", "EST5EDT");
  _tzset();
#else
  setenv("TZ", "EST5EDT,M3.2.0,M11.1.0", 1);
  tzset();
#endif
  const std::string out = (argc > 1) ? argv[1] : ".";
  if (getenv("SIM709_LODESTAR"))
    for (int i = 0; i < FONT_FAMILY_NAME_COUNT; ++i)
      if (usesLodestar(i)) FONT_FAMILY_INDEX = FONT_SMALL_FAMILY_INDEX = i;
  auto selectFamily = [](const char *variable, int &index) {
    const char *name = getenv(variable);
    if (!name || !*name) return true;
    for (int i = 0; i < FONT_FAMILY_NAME_COUNT; ++i)
      if (strcmp(name, FONT_FAMILY_NAMES[i]) == 0)
      {
        index = i;
        return true;
      }
    fprintf(stderr, "Unknown %s family '%s'\n", variable, name);
    return false;
  };
  if (!selectFamily("SIM709_FONT", FONT_FAMILY_INDEX)
      || !selectFamily("SIM709_FONT_SMALL", FONT_SMALL_FAMILY_INDEX))
    return 1;
  CITY_STRING = "Riverside";
  strcpy(TIME_FORMAT, "%l:%M %P");
  strcpy(HOUR_FORMAT, "%l%P");
  strcpy(DATE_FORMAT, "%A, %B %e");
  HOURLY_GRAPH_MAX = 48;
  GRAPH_DEWPOINT = true;
  FORECAST_DAYS = 7;
  LAT = "40.0";
  LON = "-75.0";
  if (const char *p = getenv("SIM709_PORTRAIT"))
  {
    PORTRAIT_709 = (strcmp(p, "0") != 0 && strcmp(p, "false") != 0 && p[0] != '\0');
  }

  if (const char *p = getenv("SIM709_COLUMNS")) // graph_columns, 8 or 12
  {
    GRAPH_COLUMNS = atoi(p) == 8 ? 8 : 12;
  }
  GRAPH_DOTS = getenv("SIM709_DOTS") != nullptr;
  if (const char *p = getenv("SIM709_CLOCK24"))
  {
    if (p[0] == '1') snprintf(HOUR_FORMAT, sizeof(HOUR_FORMAT), "%%H:%%M");
  }

  if (const char *file = getenv("SIM709_WEATHER"))
  { // the weather sim480 parsed from saved replies, drawn as the README's
    // previews are: a 24-hour graph
    if (!readWeatherDump(file, g_file))
    {
      return 1;
    }
    g_fromFile = true;
    CITY_STRING = g_file.city.c_str();
    LAT = g_file.lat.c_str();
    LON = g_file.lon.c_str();
    std::string tz = g_file.tz;
#ifdef _WIN32
    // the C library here knows "EST5EDT" and US daylight time, not the
    // POSIX rules after the comma
    tz = tz.substr(0, tz.find(','));
    _putenv_s("TZ", tz.c_str());
    _tzset();
#else
    setenv("TZ", tz.c_str(), 1);
    tzset();
#endif
    // replies saved without a pollen key have no pollen: its cell shows
    // the visibility instead of "--", as the 800x480 previews' settings do
    if (g_file.pollen.max_upi < 0)
    {
      for (String &slot : PANEL_SLOTS)
      {
        if (slot == "pollen") slot = "visibility";
      }
    }
    HOURLY_GRAPH_MAX = getenv("SIM709_HOURS") ? atoi(getenv("SIM709_HOURS")) : 24;
    weather((out + "/sim_weather.ppm").c_str(), false, 0);
    // and in dark mode
    const bool keepDark = DARK_MODE;
    DARK_MODE = true;
    weather((out + "/sim_weather_dark.ppm").c_str(), false, 0);
    DARK_MODE = keepDark;
    return 0;
  }

  if (getenv("SIM_GRAPHS"))
  { // the small-graphs preview only (2026-10-17)
    HOURLY_GRAPH_MAX = 24;
    g_rainLead = 24;
    weather((out + "/g0_now.ppm").c_str(), false, 0);
    const char *sets[6][4] = {
      {"", "", "", ""},
      {"temp_dew", "wind", "rain", ""},
      {"temp_dew", "wind", "rain", "amount"},
      {"temp_dew", "wind", "rain", "amount"},
      {"temp_dew", "wind", "rain", "amount"},
      {"temp_dew_rain", "wind", "amount", ""}};
    for (int st = 1; st <= 5; ++st)
    {
      GRAPH_LAYOUT = st;
      for (int k = 0; k < 4; ++k) GRAPH_SLOTS[k] = sets[st][k];
      char name[64];
      snprintf(name, sizeof(name), "/g%d.ppm", st);
      weather((out + name).c_str(), false, 0);
    }
    // the other choices the portal would offer
    GRAPH_LAYOUT = 2;
    const char *more[4] = {"temp", "humidity", "clouds", "wind"};
    for (int k = 0; k < 4; ++k) GRAPH_SLOTS[k] = more[k];
    weather((out + "/g6_other.ppm").c_str(), false, 0);
    // feels like and cloud cover, in three of the layouts
    const char *feel2[4] = {"temp_feels", "clouds", "wind", "rain"};
    for (int k = 0; k < 4; ++k) GRAPH_SLOTS[k] = feel2[k];
    weather((out + "/g8_feels_stacked.ppm").c_str(), false, 0);
    GRAPH_LAYOUT = 4;
    const char *feel4[4] = {"temp_feels", "clouds", "wind", "amount"};
    for (int k = 0; k < 4; ++k) GRAPH_SLOTS[k] = feel4[k];
    weather((out + "/g9_feels_table.ppm").c_str(), false, 0);
    GRAPH_LAYOUT = 3;
    const char *feel3[4] = {"temp", "feels", "clouds", "rain"};
    for (int k = 0; k < 4; ++k) GRAPH_SLOTS[k] = feel3[k];
    weather((out + "/g10_feels_grid.ppm").c_str(), false, 0);
    GRAPH_LAYOUT = 1;
    HOURLY_GRAPH_MAX = 48;
    g_rainLead = 0;
    const char *two[4] = {"temp_dew", "wind", "rain", ""};
    for (int k = 0; k < 4; ++k) GRAPH_SLOTS[k] = two[k];
    weather((out + "/g7_48h.ppm").c_str(), false, 0);
    // layout 1 with the amount and the chance of rain in one graph
    HOURLY_GRAPH_MAX = 24;
    g_rainLead = 24;
    const char *both[4] = {"temp_dew", "wind", "rain_both", ""};
    for (int k = 0; k < 4; ++k) GRAPH_SLOTS[k] = both[k];
    weather((out + "/g11_rain_both.ppm").c_str(), false, 0);
    // the cloud cover behind the rain, then without the weather strip
    const char *clouds[4] = {"temp_dew", "wind", "rain_clouds", ""};
    for (int k = 0; k < 4; ++k) GRAPH_SLOTS[k] = clouds[k];
    weather((out + "/g13_rain_clouds.ppm").c_str(), false, 0);
    GRAPH_STRIP = false;
    weather((out + "/g14_no_strip.ppm").c_str(), false, 0);
    GRAPH_LAYOUT = 0;
    weather((out + "/g15_one_no_strip.ppm").c_str(), false, 0);
    GRAPH_STRIP = true;
    // a dry week: no rain row under the days, so the hours move up (the
    // scene's own pages keep their rain: sample() runs again for each)
    GRAPH_LAYOUT = 1;
    g_dryWeek = true;
    weather((out + "/g16_dry_week.ppm").c_str(), false, 0);
    GRAPH_STRIP = false;
    weather((out + "/g17_dry_week_no_strip.ppm").c_str(), false, 0);
    GRAPH_STRIP = true;
    g_dryWeek = false;
    HOURLY_GRAPH_MAX = 48;
    g_rainLead = 0;
    GRAPH_LAYOUT = 0;
    return 0;
  }
  weather((out + "/sim_day.ppm").c_str(), false, 0);
  // the README's picture: a 24-hour graph, as the panel is usually set, with
  // the sample's rain brought forward to fall tonight
  HOURLY_GRAPH_MAX = 24;
  g_rainLead = 24;
  weather((out + "/sim_readme.ppm").c_str(), false, 0);
  g_rainLead = 0;
  HOURLY_GRAPH_MAX = 48;
  HOURLY_GRAPH_MAX = 24;
  weather((out + "/sim_day24.ppm").c_str(), false, 0);
  HOURLY_GRAPH_MAX = 36;
  weather((out + "/sim_day36.ppm").c_str(), false, 0);
  HOURLY_GRAPH_MAX = 48;
  weather((out + "/sim_night.ppm").c_str(), true, 0);
  {
    const String keep[8] = {PANEL_SLOTS[0], PANEL_SLOTS[1], PANEL_SLOTS[2], PANEL_SLOTS[3],
                            PANEL_SLOTS[4], PANEL_SLOTS[5], PANEL_SLOTS[6], PANEL_SLOTS[7]};
    const char *const alt[8] = {"heat_stress", "humidity", "wind", "", "air_quality",
                                "visibility", "uvi", "indoor"};
    for (int i = 0; i < 8; ++i) PANEL_SLOTS[i] = alt[i];
    weather((out + "/sim_cells.ppm").c_str(), false, 0);
    // no sensor, and visibility already has a cell: indoor says so
    g_noSensor = true;
    weather((out + "/sim_nosensor.ppm").c_str(), false, 0);
    g_noSensor = false;
    for (int i = 0; i < 8; ++i) PANEL_SLOTS[i] = keep[i];
  }
  DARK_MODE = true;
  weather((out + "/sim_dark.ppm").c_str(), false, 0);
  {
    // dark with the stacked graphs over 24 hours, as a panel is often set
    const int keepLayout = GRAPH_LAYOUT;
    const String keepSlots[4] = {GRAPH_SLOTS[0], GRAPH_SLOTS[1], GRAPH_SLOTS[2], GRAPH_SLOTS[3]};
    const char *slots[4] = {"temp_dew", "wind", "rain_clouds", ""};
    GRAPH_LAYOUT = 1;
    for (int k = 0; k < 4; ++k) GRAPH_SLOTS[k] = slots[k];
    HOURLY_GRAPH_MAX = 24;
    g_rainLead = 24;
    weather((out + "/sim_dark_stacked.ppm").c_str(), false, 0);
    GRAPH_LAYOUT = keepLayout;
    for (int k = 0; k < 4; ++k) GRAPH_SLOTS[k] = keepSlots[k];
    HOURLY_GRAPH_MAX = 48;
    g_rainLead = 0;
  }
  weather((out + "/sim_dark_night.ppm").c_str(), true, 0);
  weather((out + "/sim_dark_alert.ppm").c_str(), false, 1);
  DARK_MODE = false;
  weather((out + "/sim_alert1.ppm").c_str(), false, 1);
  weather((out + "/sim_alert2.ppm").c_str(), false, 2);
  weather((out + "/sim_alert4.ppm").c_str(), false, 4);
  weather((out + "/sim_status.ppm").c_str(), false, 0, "weather.gov Alerts API");
  weather((out + "/sim_gaps.ppm").c_str(), false, 0, "Open-Meteo Air Quality API", true);
  weather((out + "/sim_stale.ppm").c_str(), false, 0, "Network Not Available", false, true);

  initDisplay();
  drawTestCard709();
  save((out + "/sim_testcard.ppm").c_str());
  display.firstPage();
  drawTestCard709InkScan();
  save((out + "/sim_testcard9.ppm").c_str());
  display.firstPage();
  drawTestCard709Halves("fast refresh");
  save((out + "/sim_testcard10.ppm").c_str());
  initDisplay();
  drawError(wifi_x_196x196, TXT_WIFI_CONNECTION_FAILED, "'HomeNetwork'");
  save((out + "/sim_error.ppm").c_str());
  initDisplay();
  drawConfigPortalScreen("Connect to WiFi 'weather-epd-setup'", "then open http://192.168.4.1",
                         "Password: see the README");
  save((out + "/sim_portal.ppm").c_str());
  return 0;
}
