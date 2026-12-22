/* Finnish locale data for esp32-weather-epd.
 * Copyright (C) 2022-2026  Luke Marzen
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

/* Special thanks to Lassi Lappalainen (Runweasel) for contributing this
 * translation.
 *
 * If you have any feedback or suggestions on translations, please open an issue
 * on this project's github page:
 * <https://github.com/lmarzen/esp32-weather-epd/issues>
 */


// THIS LANGUAGE
// Its name in the portal's list, the code page its letters need (fonts/
// font_encoding.h: 0 Latin-1, 1 Hebrew, 2 Central European), and what a
// device set to it starts with until its settings say otherwise: units
// (temperature, wind, pressure, distance, precipitation, named as in
// units.cpp), time zone and forecast source.
constexpr const char *LC_NAME = "Suomi";
const int LC_FONT_ENCODING = 0;
const char *const LC_UNITS[5] = {"celsius", "km/h", "hPa", "km", "mm"};
constexpr const char *LC_TIMEZONE = "EET-2EEST,M3.5.0/3,M10.5.0/4";
constexpr const char *LC_FORECAST_SOURCE = "open-meteo";

// LC_TIME
// locale-based information,
// see https://man7.org/linux/man-pages/man3/nl_langinfo.3.html for more info.
// Note to Translators:
//   The LC_TIME definitions are included in the localedata/locales directory of
//   the glibc source tree, in files named after the locale codes and encoding
//   schemes. For example, the en_US locale data is stored in the
//   localedata/locales/en_US file, which contains the definitions for date and
//   time formats, month and day names, and other time-related settings for the
//   LC_TIME category.
//   https://www.gnu.org/software/libc/sources.html
// D_T_FMT                 string for formatting date and time
const char *const LC_D_T_FMT     = "%a %e. %Bta %Y %H.%M.%S";
// LC_D_FMT                date format string
const char *const LC_D_FMT       = "%d.%m.%Y";
// T_FMT                   time format string
const char *const LC_T_FMT       = "%H.%M.%S";
// T_FMT_AMPM              a.m. or p.m. time format string
const char *const LC_T_FMT_AMPM  = "%H.%M.%S %p";
// AM_STR                  Ante Meridian affix
const char *const LC_AM_STR      = "AM";
// PM_STR                  Post Meridian affix
const char *const LC_PM_STR      = "PM";
// DAY_{1-7}               name of the n-th day of the week
const char *const LC_DAY[7]      = {"Sunnuntai", "Maanantai", "Tiistai", "Keskiviikko",
                              "Torstai", "Perjantai", "Lauantai"};
// ABDAY_{1-7}             abbreviated name of the n-th day of the week
const char *const LC_ABDAY[7]    = {"Su", "Ma", "Ti", "Ke", "To", "Pe", "La"};
// MON_{1-12}              name of the n-th month of the year
const char *const LC_MON[12]     = {"Tammikuu",  "Helmikuu",   "Maaliskuu",   "Huhtikuu",
                               "Toukokuu", "Kesäkuu", "Heinäkuu", "Elokuu",
                               "Syyskuu",  "Lokakuu",    "Marraskuu",   "Joulukuu"};
// ABMON_{1-12}            abbreviated name of the n-th month of the year
const char *const LC_ABMON[12]   = {"Tammi",   "Helmi", "Maalis", "Huhti", "Touko",  "Kesä",
                              "Heinä", "Elo",  "Syys",   "Loka",  "Marras", "Joulu"};
// ERA                     era description segments
const char *const LC_ERA         = "";
// ERA_D_FMT               era date format string
const char *const LC_ERA_D_FMT   = "";
// ERA_D_T_FMT             era date and time format string
const char *const LC_ERA_D_T_FMT = "";
// ERA_T_FMT               era time format string
const char *const LC_ERA_T_FMT   = "";

// OWM LANGUAGE
// For full list of languages, see
// https://openweathermap.org/api/one-call-api#multi
// Note: "[only] The contents of the 'description' field will be translated."
constexpr const char *OWM_LANG = "fi";
const bool LC_RTL = false;
const char *const LC_HEB_MON[14] = {"Tishrei", "Cheshvan", "Kislev", "Tevet", "Shevat", "Adar", "Adar I",
                              "Adar II", "Nisan", "Iyar", "Sivan", "Tammuz", "Av", "Elul"};
const bool  LC_HEBCAL_LETTERS = false;
const char *const LC_HEBCAL_MONTH_PREFIX = "";
const bool  LC_PREFER_HEAT_STRESS = false;
const char *const LC_HEB_HOLIDAYS[25] = {
  "Rosh Hashanah", "Tzom Gedaliah", "Yom Kippur", "Sukkot", "Chol HaMoed Sukkot",
  "Hoshana Rabbah", "Simchat Torah", "Hanukkah", "Asara BeTevet", "Tu BiShvat",
  "Taanit Esther", "Purim", "Shushan Purim", "Pesach", "Chol HaMoed Pesach",
  "Shvii shel Pesach", "Yom HaShoah", "Yom HaZikaron", "Yom HaAtzmaut", "Lag BaOmer",
  "Yom Yerushalayim", "Shavuot", "Shiva Asar BeTammuz", "Tisha BeAv", "Tu BeAv"};
const char *const TXT_CANDLE_LIGHTING = "Candle lighting";
const char *const TXT_SHABBAT_ENDS    = "Shabbat ends";
const char *const TXT_HOLIDAY_ENDS    = "Holiday ends";
const bool  LC_SHABBAT_TIMES = false;
const char *const TXT_IL_AQI[4] = {"Good", "Medium", "Low", "Very Low"};
const char *const TXT_IL_AQI_TAG = "(MoEP)";
const char *const TXT_AQI_TAG_EPA = "(EPA)";
const char *const TXT_AQI_TAG_MODEL = "(model)";
const char *const TXT_PORTAL_ON_WIFI = "Connected to WiFi: ";
const char *const TXT_PORTAL_OPEN = "Open ";
const char *const TXT_PORTAL_OR = "or ";
const char *const TXT_PORTAL_JOIN = "Join WiFi network: ";
const char *const TXT_PORTAL_PASSWORD = "Password: ";
const char *const TXT_PORTAL_THEN_OPEN = "Then open ";
const char *const TXT_PORTAL_PAUSED[3] = {"Setup paused to save power.", "Press the reset (RST) button", "to start the setup hotspot again."};

// CURRENT CONDITIONS
const char *const TXT_FEELS_LIKE         = "Tuntuu kuin";
const char *const TXT_TAB_NOW            = "Nyt";
const char *const TXT_TAB_FORECAST       = "Ennuste";
const char *const TXT_PERIOD_HIGH        = "Ylin";
const char *const TXT_PERIOD_LOW         = "Alin";
const char *const TXT_UPDATED            = "päivitetty";
const char *const TXT_NEW_VERSION        = "Uusi versio";
const char *const TXT_FORECAST_WORDS_NWS_ONLY = "Tekstiennuste tulee weather.gov:sta (vain USA).";
const char *const TXT_SUNRISE            = "Auringon nousu";
const char *const TXT_SUNSET             = "Auringon lasku";
const char *const TXT_MOONRISE           = "Kuutõusu";
const char *const TXT_MOONSET	           = "Kuunlasku";
const char *const TXT_WIND               = "Tuuli";
const char *const TXT_HUMIDITY           = "Kosteus";
const char *const TXT_UV_INDEX           = "UV-indeksi";
const char *const TXT_PRESSURE           = "Ilmanpaine";
const char *const TXT_AIR_QUALITY        = "Ilmanlaatu";
const char *const TXT_AIR_POLLUTION      = "Ilmansaaste";
const char *const TXT_VISIBILITY         = "Näkyvyys";
const char *const TXT_MORE_THAN          = "> ";
const char *const TXT_POLLEN             = "Siitepöly";
// Pollen type driving the index, shown as a small tag beside the
// "Pollen" label. Keep these short -- they must fit the widget cell.
const char *const TXT_POLLEN_TREE        = "puu";
const char *const TXT_POLLEN_GRASS       = "heina";
const char *const TXT_POLLEN_WEED        = "rikkaruoho";
const char *const TXT_POLLEN_ALL         = "kaikki";
const char *const TXT_INDOOR_TEMPERATURE = "Lämpötila";
const char *const TXT_INDOOR_HUMIDITY    = "Kosteus";
const char *const TXT_DEWPOINT           = "Kastepiste";
const char *const TXT_TEMPERATURE        = "Lämpötila";

// the 4.26" layout
const char *const TXT_INDOOR     = "Sisällä";
const char *const TXT_GUSTS      = "puusk.";
const char *const TXT_SETUP_MODE = "Asetustila";

// MOON PHASE
const char *const TXT_MOONPHASE       = "Kuunvaihe";
const char *const TXT_NEW_MOON        = "Uusikuu";
const char *const TXT_WAXING_CRESCENT = "Kasvava puolikuu";
const char *const TXT_FIRST_QUARTER   = "Ensimmäinen neljännes";
const char *const TXT_WAXING_GIBBOUS  = "Kasvava kupera kuu";
const char *const TXT_FULL_MOON       = "Täysikuu";
const char *const TXT_WANING_GIBBOUS  = "Vähenevä kupera kuu";
const char *const TXT_THIRD_QUARTER   = "Viimeinen neljännes";
const char *const TXT_WANING_CRESCENT = "Vähenevä puolikuu";

// UV INDEX
const char *const TXT_UV_LOW       = "Matala";
const char *const TXT_UV_MODERATE  = "Kohtalainen";
const char *const TXT_UV_HIGH      = "Korkea";
const char *const TXT_UV_VERY_HIGH = "Erittäin korkea";
const char *const TXT_UV_EXTREME   = "Äärimmäinen";

// HEAT STRESS (Israel Meteorological Service discomfort-index levels)
const char *const TXT_HEAT_STRESS = "Heat Stress";
const char *const TXT_HEAT_STRESS_LEVEL[6] = {"None", "Light", "Mild", "Moderate", "Heavy", "Extreme"};

// WIFI
const char *const TXT_WIFI_EXCELLENT     = "Erinomainen";
const char *const TXT_WIFI_GOOD          = "Hyvä";
const char *const TXT_WIFI_FAIR          = "Tyydyttävä";
const char *const TXT_WIFI_WEAK          = "Heikko";
const char *const TXT_WIFI_NO_CONNECTION = "Ei yhteyttä";

// UNIT SYMBOLS - TEMPERATURE
const char *const TXT_UNITS_TEMP_KELVIN     = "K";
const char *const TXT_UNITS_TEMP_CELSIUS    = "°C";
const char *const TXT_UNITS_TEMP_FAHRENHEIT = "°F";
// UNIT SYMBOLS - WIND SPEED
const char *const TXT_UNITS_SPEED_METERSPERSECOND   = "m/s";
const char *const TXT_UNITS_SPEED_FEETPERSECOND     = "ft/s";
const char *const TXT_UNITS_SPEED_KILOMETERSPERHOUR = "km/h";
const char *const TXT_UNITS_SPEED_MILESPERHOUR      = "mph";
const char *const TXT_UNITS_SPEED_KNOTS             = "kt";
const char *const TXT_UNITS_SPEED_BEAUFORT          = "";
// UNIT SYMBOLS - PRESSURE
const char *const TXT_UNITS_PRES_HECTOPASCALS             = "hPa";
const char *const TXT_UNITS_PRES_PASCALS                  = "Pa";
const char *const TXT_UNITS_PRES_MILLIMETERSOFMERCURY     = "mmHg";
const char *const TXT_UNITS_PRES_INCHESOFMERCURY          = "inHg";
const char *const TXT_UNITS_PRES_MILLIBARS                = "mbar";
const char *const TXT_UNITS_PRES_ATMOSPHERES              = "atm";
const char *const TXT_UNITS_PRES_GRAMSPERSQUARECENTIMETER = "g/cm²";
const char *const TXT_UNITS_PRES_POUNDSPERSQUAREINCH      = "lb/in²";
// UNITS SYMBOLS - VISIBILITY DISTANCE
const char *const TXT_UNITS_DIST_KILOMETERS = "km";
const char *const TXT_UNITS_DIST_MILES      = "mi";
// UNITS SYMBOLS - PRECIPITATION
const char *const TXT_UNITS_PRECIP_MILLIMETERS = "mm";
const char *const TXT_UNITS_PRECIP_CENTIMETERS = "cm";
const char *const TXT_UNITS_PRECIP_INCHES      = "in";

// MISCELLANEOUS MESSAGES
// Title Case
const char *const TXT_LOW_BATTERY = "Low Battery";
const char *const TXT_NETWORK_NOT_AVAILABLE = "Network Not Available";
const char *const TXT_TIME_SYNCHRONIZATION_FAILED = "Time Synchronization Failed";
const char *const TXT_WIFI_CONNECTION_FAILED = "WiFi Connection Failed";
// First Word Capitalized
const char *const TXT_ATTEMPTING_HTTP_REQ = "Attempting HTTP request";
const char *const TXT_AWAKE_FOR = "Awake for";
const char *const TXT_BATTERY_VOLTAGE = "Battery voltage";
const char *const TXT_CONNECTING_TO = "Connecting to";
const char *const TXT_COULD_NOT_CONNECT_TO = "Could not connect to";
const char *const TXT_ENTERING_DEEP_SLEEP_FOR = "Entering deep sleep for";
const char *const TXT_READING_FROM = "Reading from";
const char *const TXT_FAILED  = "Failed";
const char *const TXT_SUCCESS = "Success";
const char *const TXT_UNKNOWN = "Unknown";
// All Lowercase
const char *const TXT_NOT_FOUND = "not found";
const char *const TXT_READ_FAILED = "read failed";
// Complete Sentences
const char *const TXT_FAILED_TO_GET_TIME = "Failed to get the time!";
const char *const TXT_HIBERNATING_INDEFINITELY_NOTICE = "Hibernating without wake time!";
const char *const TXT_REFERENCING_OLDER_TIME_NOTICE = "Failed to synchronize time before deep-sleep, referencing older time.";
const char *const TXT_WAITING_FOR_SNTP = "Waiting for SNTP synchronization.";
const char *const TXT_LOW_BATTERY_VOLTAGE = "Low battery voltage!";
const char *const TXT_VERY_LOW_BATTERY_VOLTAGE = "Very low battery voltage!";
const char *const TXT_CRIT_LOW_BATTERY_VOLTAGE = "Critically low battery voltage!";

// ALERTS
// The display can show up to 2 alerts, but alerts can be unpredictable in
// severity and number. If more than 2 alerts are active, the esp32 will attempt
// to interpret the urgency of each alert and prefer to display the most urgent
// and recently issued alerts of each event type. Depending on your region
// different keywords are used to convey the level of urgency.
//
// A vector array is used to store these keywords. Urgency is ranked from low to
// high where the first index of the vector is the least urgent keyword and the
// last index is the most urgent keyword. Expected as all lowercase.
//
// Note to Translators:
//   OpenWeatherMap returns alerts in English regardless of the OWM LANGUAGE
//   option or territory. For this reason it is preferred that you do not
//   translate text related to Alerts. Understandably, it may be undesirable to
//   see English alerts in territories where English is uncommon. To satisfy
//   this, users should set the DISPLAY_ALERTS macro to 0 in config.h.
//
// Here are a few examples, uncomment the array for your region (or create your
// own).
// constexpr words_t ALERT_URGENCY = {"outlook", "statement", "watch", "advisory", "warning", "emergency"}; // US National Weather Service
constexpr words_t ALERT_URGENCY = {"yellow", "amber", "red"};                 // United Kingdom's national weather service (MET Office)
// constexpr words_t ALERT_URGENCY = {"minor", "moderate", "severe", "extreme"}; // METEO
// constexpr words_t ALERT_URGENCY = {}; // Disable urgency interpretation (algorithm will fallback to only prefer the most recently issued alerts)

// ALERT TERMINOLOGY
// Weather terminology associated with each alert icon
constexpr words_t TERM_SMOG =
    {"smog"};
constexpr words_t TERM_SMOKE =
    {"smoke"};
constexpr words_t TERM_FOG =
    {"fog", "haar"};
constexpr words_t TERM_METEOR =
    {"meteor", "asteroid"};
constexpr words_t TERM_NUCLEAR =
    {"nuclear", "ionizing radiation"};
constexpr words_t TERM_BIOHAZARD =
    {"biohazard", "biological hazard"};
constexpr words_t TERM_EARTHQUAKE =
    {"earthquake"};
constexpr words_t TERM_FIRE =
    {"fire", "red flag"};
constexpr words_t TERM_HEAT =
    {"heat"};
constexpr words_t TERM_WINTER =
    {"blizzard", "winter", "ice", "icy", "snow", "sleet", "cold",
     "freezing rain", "wind chill", "freeze", "frost", "hail"};
constexpr words_t TERM_TSUNAMI =
    {"tsunami", "surf"};
constexpr words_t TERM_LIGHTNING =
    {"thunderstorm", "storm cell", "pulse storm", "squall line", "supercell",
     "lightning"};
constexpr words_t TERM_SANDSTORM =
    {"sandstorm", "blowing dust", "dust storm"};
constexpr words_t TERM_FLOOD =
    {"flood", "storm surge", "seiche", "swell", "high seas", "high tides",
     "tidal surge", "hydrologic"};
constexpr words_t TERM_VOLCANO =
    {"volcanic", "ash", "volcano", "eruption"};
constexpr words_t TERM_AIR_QUALITY =
    {"air", "stagnation", "pollution"};
constexpr words_t TERM_TORNADO =
    {"tornado"};
constexpr words_t TERM_SMALL_CRAFT_ADVISORY =
    {"small craft", "wind advisory"};
constexpr words_t TERM_GALE_WARNING =
    {"gale"};
constexpr words_t TERM_STORM_WARNING =
    {"storm warning"};
constexpr words_t TERM_HURRICANE_WARNING =
    {"hurricane force wind", "extreme wind", "high wind"};
constexpr words_t TERM_HURRICANE =
    {"hurricane", "tropical storm", "typhoon", "cyclone"};
constexpr words_t TERM_DUST =
    {"dust", "sand"};
constexpr words_t TERM_STRONG_WIND =
    {"wind", "monsoon"};

// AIR QUALITY INDEX
// Seemingly every country uses a different scale for Air Quality Index (AQI).
// I have written a library to calculate many of the most popular AQI scales.
// Feel free to request the addition of a new AQI scale by opening an Issue.
// https://github.com/lmarzen/pollutant-concentration-to-aqi
// Please choose this region's preferred AQI scale.
//   AUSTRALIA_AQI        CANADA_AQHI          EUROPEAN_UNION_CAQI
//   HONG_KONG_AQHI       INDIA_AQI            CHINA_AQI
//   SINGAPORE_PSI        SOUTH_KOREA_CAI      UNITED_KINGDOM_DAQI
//   UNITED_STATES_AQI
const aqi_scale_t AQI_SCALE = UNITED_STATES_AQI;

const char *const AUSTRALIA_AQI_TXT[6] =
{
  "Erittäin hyvä",
  "Hyvä",
  "Tyydyttävä",
  "Huono",
  "Erittäin huono",
  "Vaarallinen",
};
const char *const CANADA_AQHI_TXT[4] =
{
  "Matala",
  "Kohtalainen",
  "Korkea",
  "Erittäin korkea",
};
const char *const EUROPEAN_UNION_CAQI_TXT[5] =
{
  "Erittäin matala",
  "Matala",
  "Keskitaso",
  "Korkea",
  "Erittäin korkea",
};
const char *const HONG_KONG_AQHI_TXT[5] =
{
  "Matala",
  "Kohtalainen",
  "Korkea",
  "Erittäin korkea",
  "Vaarallinen",
};
const char *const INDIA_AQI_TXT[6] =
{
  "Hyvä",
  "Tyydyttävä",
  "Kohtalainen",
  "Huono",
  "Erittäin huono",
  "Vakava",
};
const char *const CHINA_AQI_TXT[6] =
{
  "Erinomainen",
  "Hyvä",
  "Vähän saastunut",
  "Kohtuullisesti saastunut",
  "Voimakkaasti saastunut",
  "Erittäin voimakkaasti saastunut",
};
const char *const SINGAPORE_PSI_TXT[5] =
{
  "Hyvä",
  "Kohtalainen",
  "Epäterveellinen",
  "Erittäin epäterveellinen",
  "Vaarallinen",
};
const char *const SOUTH_KOREA_CAI_TXT[4] =
{
  "Hyvä",
  "Keskitaso",
  "Epäterveellinen",
  "Erittäin epäterveellinen",
};
const char *const UNITED_KINGDOM_DAQI_TXT[4] =
{
  "Matala",
  "Kohtalainen",
  "Korkea",
  "Erittäin korkea",
};
const char *const UNITED_STATES_AQI_TXT[6] =
{
  "Hyvä",
  "Kohtalainen",
  "Epäterveellinen herkille ryhmille",
  "Epäterveellinen",
  "Erittäin epäterveellinen",
  "Vaarallinen",
};
/* Short forms of the above, for the AQI widget's badge when the column is
 * too narrow for the full name (see _locale.h).
 */
const char *const UNITED_STATES_AQI_SHORT_TXT[6] =
{
  "Hyvä",
  "Kohtal.",
  "Epät. herkille",
  "Epäterv.",
  "Eritt. epäterv.",
  "Vaarall.",
};


// COMPASS POINT
const char *const COMPASS_POINT_NOTATION[32] = {
//   0°   11.25°   22.5°   33.75°   45°   56.25°   67.5°   78.75°
   "N",  "NbE",  "NNE",   "NEbN",  "NE", "NEbE",  "ENE",  "EbN",
//  90°  101.25°  112.5°  123.75°  135°  146.25°  157.5°  168.75°
   "E",  "EbS",   "ESE",  "SEbE",  "SE", "SEbS",  "SSE",  "SbE",
// 180°  191.25°  202.5°  213.75°  225°  236.25°  247.5°  258.75°
   "S",  "SbW",   "SSW",  "SWbS",  "SW", "SWbW",  "WSW",  "WbS",
// 270°  281.25°  292.5°  303.75°  315°  326.25°  337.5°  348.75°
   "W",  "WbN",   "WNW",  "NWbW",  "NW", "NWbN",  "NNW",  "NbW",
};

// HTTP CLIENT ERRORS
const char *const TXT_HTTPC_ERROR_CONNECTION_REFUSED   = "Connection Refused";
const char *const TXT_HTTPC_ERROR_SEND_HEADER_FAILED   = "Send Header Failed";
const char *const TXT_HTTPC_ERROR_SEND_PAYLOAD_FAILED  = "Send Payload Failed";
const char *const TXT_HTTPC_ERROR_NOT_CONNECTED        = "Not Connected";
const char *const TXT_HTTPC_ERROR_CONNECTION_LOST      = "Connection Lost";
const char *const TXT_HTTPC_ERROR_NO_STREAM            = "No Stream";
const char *const TXT_HTTPC_ERROR_NO_HTTP_SERVER       = "No HTTP Server";
const char *const TXT_HTTPC_ERROR_TOO_LESS_RAM         = "Too Less Ram";
const char *const TXT_HTTPC_ERROR_ENCODING             = "Transfer-Encoding Not Supported";
const char *const TXT_HTTPC_ERROR_STREAM_WRITE         = "Stream Write Error";
const char *const TXT_HTTPC_ERROR_READ_TIMEOUT         = "Read Timeout";

// HTTP RESPONSE STATUS CODES
// 1xx - Informational Responses
const char *const TXT_HTTP_RESPONSE_100 = "Continue";
const char *const TXT_HTTP_RESPONSE_101 = "Switching Protocols";
const char *const TXT_HTTP_RESPONSE_102 = "Processing";
const char *const TXT_HTTP_RESPONSE_103 = "Early Hints";
// 2xx - Successful Responses
const char *const TXT_HTTP_RESPONSE_200 = "OK";
const char *const TXT_HTTP_RESPONSE_201 = "Created";
const char *const TXT_HTTP_RESPONSE_202 = "Accepted";
const char *const TXT_HTTP_RESPONSE_203 = "Non-Authoritative Information";
const char *const TXT_HTTP_RESPONSE_204 = "No Content";
const char *const TXT_HTTP_RESPONSE_205 = "Reset Content";
const char *const TXT_HTTP_RESPONSE_206 = "Partial Content";
const char *const TXT_HTTP_RESPONSE_207 = "Multi-Status";
const char *const TXT_HTTP_RESPONSE_208 = "Already Reported";
const char *const TXT_HTTP_RESPONSE_226 = "IM Used";
// 3xx - Redirection Responses
const char *const TXT_HTTP_RESPONSE_300 = "Multiple Choices";
const char *const TXT_HTTP_RESPONSE_301 = "Moved Permanently";
const char *const TXT_HTTP_RESPONSE_302 = "Found";
const char *const TXT_HTTP_RESPONSE_303 = "See Other";
const char *const TXT_HTTP_RESPONSE_304 = "Not Modified";
const char *const TXT_HTTP_RESPONSE_305 = "Use Proxy";
const char *const TXT_HTTP_RESPONSE_307 = "Temporary Redirect";
const char *const TXT_HTTP_RESPONSE_308 = "Permanent Redirect";
// 4xx - Client Error Responses
const char *const TXT_HTTP_RESPONSE_400 = "Bad Request";
const char *const TXT_HTTP_RESPONSE_401 = "Unauthorized";
const char *const TXT_HTTP_RESPONSE_402 = "Payment Required";
const char *const TXT_HTTP_RESPONSE_403 = "Forbidden";
const char *const TXT_HTTP_RESPONSE_404 = "Not Found";
const char *const TXT_HTTP_RESPONSE_405 = "Method Not Allowed";
const char *const TXT_HTTP_RESPONSE_406 = "Not Acceptable";
const char *const TXT_HTTP_RESPONSE_407 = "Proxy Authentication Required";
const char *const TXT_HTTP_RESPONSE_408 = "Request Timeout";
const char *const TXT_HTTP_RESPONSE_409 = "Conflict";
const char *const TXT_HTTP_RESPONSE_410 = "Gone";
const char *const TXT_HTTP_RESPONSE_411 = "Length Required";
const char *const TXT_HTTP_RESPONSE_412 = "Precondition Failed";
const char *const TXT_HTTP_RESPONSE_413 = "Content Too Large";
const char *const TXT_HTTP_RESPONSE_414 = "URI Too Long";
const char *const TXT_HTTP_RESPONSE_415 = "Unsupported Media Type";
const char *const TXT_HTTP_RESPONSE_416 = "Range Not Satisfiable";
const char *const TXT_HTTP_RESPONSE_417 = "Expectation Failed";
const char *const TXT_HTTP_RESPONSE_418 = "I'm a teapot";
const char *const TXT_HTTP_RESPONSE_421 = "Misdirected Request";
const char *const TXT_HTTP_RESPONSE_422 = "Unprocessable Content";
const char *const TXT_HTTP_RESPONSE_423 = "Locked";
const char *const TXT_HTTP_RESPONSE_424 = "Failed Dependency";
const char *const TXT_HTTP_RESPONSE_425 = "Too Early";
const char *const TXT_HTTP_RESPONSE_426 = "Upgrade Required";
const char *const TXT_HTTP_RESPONSE_428 = "Precondition Required";
const char *const TXT_HTTP_RESPONSE_429 = "Too Many Requests";
const char *const TXT_HTTP_RESPONSE_431 = "Request Header Fields Too Large";
const char *const TXT_HTTP_RESPONSE_451 = "Unavailable For Legal Reasons";
// 5xx - Server Error Responses
const char *const TXT_HTTP_RESPONSE_500 = "Internal Server Error";
const char *const TXT_HTTP_RESPONSE_501 = "Not Implemented";
const char *const TXT_HTTP_RESPONSE_502 = "Bad Gateway";
const char *const TXT_HTTP_RESPONSE_503 = "Service Unavailable";
const char *const TXT_HTTP_RESPONSE_504 = "Gateway Timeout";
const char *const TXT_HTTP_RESPONSE_505 = "HTTP Version Not Supported";
const char *const TXT_HTTP_RESPONSE_506 = "Variant Also Negotiates";
const char *const TXT_HTTP_RESPONSE_507 = "Insufficient Storage";
const char *const TXT_HTTP_RESPONSE_508 = "Loop Detected";
const char *const TXT_HTTP_RESPONSE_510 = "Not Extended";
const char *const TXT_HTTP_RESPONSE_511 = "Network Authentication Required";

// ARDUINOJSON DESERIALIZATION ERROR CODES
const char *const TXT_DESERIALIZATION_ERROR_OK               = "Deserialization OK";
const char *const TXT_DESERIALIZATION_ERROR_EMPTY_INPUT      = "Deserialization Empty Input";
const char *const TXT_DESERIALIZATION_ERROR_INCOMPLETE_INPUT = "Deserialization Incomplete Input";
const char *const TXT_DESERIALIZATION_ERROR_INVALID_INPUT    = "Deserialization Invalid Input";
const char *const TXT_DESERIALIZATION_ERROR_NO_MEMORY        = "Deserialization No Memory";
const char *const TXT_DESERIALIZATION_ERROR_TOO_DEEP         = "Deserialization Too Deep";

// WIFI STATUS
const char *const TXT_WL_NO_SHIELD       = "No Shield";
const char *const TXT_WL_IDLE_STATUS     = "Idle";
const char *const TXT_WL_NO_SSID_AVAIL   = "No SSID Available";
const char *const TXT_WL_SCAN_COMPLETED  = "Scan Complete";
const char *const TXT_WL_CONNECTED       = "Connected";
const char *const TXT_WL_CONNECT_FAILED  = "Connection Failed";
const char *const TXT_WL_CONNECTION_LOST = "Connection Lost";
const char *const TXT_WL_DISCONNECTED    = "Disconnected";

// WIFI FAILURE DETAILS
// Shown on the 2nd line of the connection error screen.
const char *const TXT_WIFI_REASON_NO_AP_FOUND    = "Verkkoa ei löytynyt";
const char *const TXT_WIFI_REASON_AUTH_FAIL      = "Salasana mahdollisesti väärä";
const char *const TXT_WIFI_REASON_ASSOC_FAIL     = "Reititin hylkäsi yhteyden";
const char *const TXT_WIFI_REASON_BEACON_TIMEOUT = "Heikko signaali";
const char *const TXT_WIFI_REASON_TIMEOUT        = "Ei vastausta reitittimeltä";
const char *const TXT_WIFI_REASON_UNKNOWN        = "Tuntematon syy";
