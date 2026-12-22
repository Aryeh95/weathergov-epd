/* Hebrew (Israel) locale data for esp32-weather-epd.
 * UTF-8. Right-to-left: the renderer transcodes these strings to the Hebrew
 * font family's ISO-8859-8 page and lays each line out right to left
 * (renderer.cpp, shapeText). Needs FONT_INCLUDE_Heebo (config.h).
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


// THIS LANGUAGE
// Its name in the portal's list, the code page its letters need (fonts/
// font_encoding.h: 0 Latin-1, 1 Hebrew, 2 Central European), and what a
// device set to it starts with until its settings say otherwise: units
// (temperature, wind, pressure, distance, precipitation, named as in
// units.cpp), time zone and forecast source.
constexpr const char *LC_NAME = "עברית";
const int LC_FONT_ENCODING = 1;
const char *const LC_UNITS[5] = {"celsius", "km/h", "hPa", "km", "mm"};
constexpr const char *LC_TIMEZONE = "IST-2IDT,M3.4.4/26,M10.5.0";
constexpr const char *LC_FORECAST_SOURCE = "ims";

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
const char *const LC_D_T_FMT     = "%a %d %b %Y %H:%M:%S %Z";
// LC_D_FMT                date format string
const char *const LC_D_FMT       = "%d/%m/%y";
// T_FMT                   time format string
const char *const LC_T_FMT       = "%H:%M:%S";
// T_FMT_AMPM              a.m. or p.m. time format string
const char *const LC_T_FMT_AMPM  = "%I:%M:%S %p";
// AM_STR                  Ante Meridian affix
const char *const LC_AM_STR      = "AM";
// PM_STR                  Post Meridian affix
const char *const LC_PM_STR      = "PM";
// DAY_{1-7}               name of the n-th day of the week
const char *const LC_DAY[7]      = {"יום ראשון", "יום שני", "יום שלישי", "יום רביעי",
                              "יום חמישי", "יום שישי", "שבת"};
// ABDAY_{1-7}             abbreviated name of the n-th day of the week
const char *const LC_ABDAY[7]    = {"א'", "ב'", "ג'", "ד'", "ה'", "ו'", "ש'"};
// MON_{1-12}              name of the n-th month of the year
const char *const LC_MON[12]     = {"ינואר", "פברואר", "מרץ", "אפריל", "מאי", "יוני",
                              "יולי", "אוגוסט", "ספטמבר", "אוקטובר", "נובמבר", "דצמבר"};
// ABMON_{1-12}            abbreviated name of the n-th month of the year
const char *const LC_ABMON[12]   = {"ינו'", "פבר'", "מרץ", "אפר'", "מאי", "יוני",
                              "יולי", "אוג'", "ספט'", "אוק'", "נוב'", "דצמ'"};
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
constexpr const char *OWM_LANG = "he";
const bool LC_RTL = true;
const char *const LC_HEB_MON[14] = {"תשרי", "חשוון", "כסלו", "טבת", "שבט", "אדר", "אדר א'",
                              "אדר ב'", "ניסן", "אייר", "סיוון", "תמוז", "אב", "אלול"};
const bool  LC_HEBCAL_LETTERS = true;
const char *const LC_HEBCAL_MONTH_PREFIX = "ב";
const bool  LC_PREFER_HEAT_STRESS = true;
const char *const LC_HEB_HOLIDAYS[25] = {
  "ראש השנה", "צום גדליה", "יום כיפור", "סוכות", "חול המועד סוכות",
  "הושענא רבה", "שמחת תורה", "חנוכה", "עשרה בטבת", "ט\"ו בשבט",
  "תענית אסתר", "פורים", "שושן פורים", "פסח", "חול המועד פסח",
  "שביעי של פסח", "יום השואה", "יום הזיכרון", "יום העצמאות", "ל\"ג בעומר",
  "יום ירושלים", "שבועות", "י\"ז בתמוז", "תשעה באב", "ט\"ו באב"};
const char *const TXT_CANDLE_LIGHTING = "הדלקת נרות";
const char *const TXT_SHABBAT_ENDS    = "צאת שבת";
const char *const TXT_HOLIDAY_ENDS    = "צאת החג";
const bool  LC_SHABBAT_TIMES = true;
const char *const TXT_IL_AQI[4] = {"טובה", "בינונית", "נמוכה", "נמוכה מאד"}; // the Ministry's own wording
const char *const TXT_IL_AQI_TAG = "(הגנ\"ס)";
const char *const TXT_AQI_TAG_EPA = "(EPA)";
const char *const TXT_AQI_TAG_MODEL = "(מודל)";
const char *const TXT_PORTAL_ON_WIFI = "מחובר לרשת: ";
const char *const TXT_PORTAL_OPEN = "פתחו ";
const char *const TXT_PORTAL_OR = "או ";
const char *const TXT_PORTAL_JOIN = "התחברו לרשת: ";
const char *const TXT_PORTAL_PASSWORD = "סיסמה: ";
const char *const TXT_PORTAL_THEN_OPEN = "ואז פתחו ";
const char *const TXT_PORTAL_PAUSED[3] = {"ההתקנה הושהתה לחיסכון בסוללה.", "לחצו על כפתור האיפוס (RST)", "כדי להפעיל שוב את נקודת ההתקנה."};

// CURRENT CONDITIONS
const char *const TXT_FEELS_LIKE         = "מרגיש כמו";
const char *const TXT_TAB_NOW            = "עכשיו";
const char *const TXT_TAB_FORECAST       = "תחזית";
const char *const TXT_PERIOD_HIGH        = "גבוהה";
const char *const TXT_PERIOD_LOW         = "נמוכה";
const char *const TXT_UPDATED            = "עודכן";
const char *const TXT_NEW_VERSION        = "גרסה חדשה";
const char *const TXT_FORECAST_WORDS_NWS_ONLY = "התחזית המילולית מגיעה מ-weather.gov (ארה\"ב בלבד).";
const char *const TXT_SUNRISE            = "זריחה";
const char *const TXT_SUNSET             = "שקיעה";
const char *const TXT_MOONRISE           = "זריחת ירח";
const char *const TXT_MOONSET            = "שקיעת ירח";
const char *const TXT_WIND               = "רוח";
const char *const TXT_HUMIDITY           = "לחות";
const char *const TXT_UV_INDEX           = "מדד UV";
const char *const TXT_PRESSURE           = "לחץ אוויר";
const char *const TXT_AIR_QUALITY        = "איכות אוויר";
const char *const TXT_AIR_POLLUTION      = "זיהום אוויר";
const char *const TXT_VISIBILITY         = "ראות";
const char *const TXT_MORE_THAN          = "מעל ";
const char *const TXT_POLLEN             = "אבקנים";
// Pollen type driving the index, shown as a small tag beside the
// "Pollen" label. Keep these short -- they must fit the widget cell.
const char *const TXT_POLLEN_TREE        = "עצים";
const char *const TXT_POLLEN_GRASS       = "עשב";
const char *const TXT_POLLEN_WEED        = "עשבייה";
const char *const TXT_POLLEN_ALL         = "הכל";
const char *const TXT_INDOOR_TEMPERATURE = "טמפרטורה";
const char *const TXT_INDOOR_HUMIDITY    = "לחות";
const char *const TXT_DEWPOINT           = "נקודת טל";
const char *const TXT_TEMPERATURE        = "טמפרטורה";

// the 4.26" layout
const char *const TXT_INDOOR     = "בבית";
const char *const TXT_GUSTS      = "משבים";
const char *const TXT_SETUP_MODE = "מצב הגדרות";

// MOON PHASE
const char *const TXT_MOONPHASE       = "מופע הירח";
const char *const TXT_NEW_MOON        = "מולד הירח";
const char *const TXT_WAXING_CRESCENT = "סהר מתמלא";
const char *const TXT_FIRST_QUARTER   = "רבע ראשון";
const char *const TXT_WAXING_GIBBOUS  = "קמור מתמלא";
const char *const TXT_FULL_MOON       = "ירח מלא";
const char *const TXT_WANING_GIBBOUS  = "קמור מתמעט";
const char *const TXT_THIRD_QUARTER   = "רבע אחרון";
const char *const TXT_WANING_CRESCENT = "סהר מתמעט";

// UV INDEX
const char *const TXT_UV_LOW       = "נמוך";
const char *const TXT_UV_MODERATE  = "בינוני";
const char *const TXT_UV_HIGH      = "גבוה";
const char *const TXT_UV_VERY_HIGH = "גבוה מאוד";
const char *const TXT_UV_EXTREME   = "קיצוני";

// HEAT STRESS (the IMS's own words for its six levels)
const char *const TXT_HEAT_STRESS = "עומס חום";
const char *const TXT_HEAT_STRESS_LEVEL[6] = {"ללא", "קל", "מתון", "בינוני", "כבד", "קיצוני"};

// WIFI
const char *const TXT_WIFI_EXCELLENT     = "מצוין";
const char *const TXT_WIFI_GOOD          = "טוב";
const char *const TXT_WIFI_FAIR          = "סביר";
const char *const TXT_WIFI_WEAK          = "חלש";
const char *const TXT_WIFI_NO_CONNECTION = "אין חיבור";

// UNIT SYMBOLS - TEMPERATURE
const char *const TXT_UNITS_TEMP_KELVIN     = "K";
const char *const TXT_UNITS_TEMP_CELSIUS    = "°C";
const char *const TXT_UNITS_TEMP_FAHRENHEIT = "°F";
// UNIT SYMBOLS - WIND SPEED
const char *const TXT_UNITS_SPEED_METERSPERSECOND   = "m/s";
const char *const TXT_UNITS_SPEED_FEETPERSECOND     = "ft/s";
const char *const TXT_UNITS_SPEED_KILOMETERSPERHOUR = "קמ\"ש";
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
const char *const TXT_UNITS_DIST_KILOMETERS = "ק\"מ";
const char *const TXT_UNITS_DIST_MILES      = "mi";
// UNITS SYMBOLS - PRECIPITATION
const char *const TXT_UNITS_PRECIP_MILLIMETERS = "מ\"מ";
const char *const TXT_UNITS_PRECIP_CENTIMETERS = "cm";
const char *const TXT_UNITS_PRECIP_INCHES      = "in";

// MISCELLANEOUS MESSAGES
// Title Case
const char *const TXT_LOW_BATTERY = "סוללה חלשה";
const char *const TXT_NETWORK_NOT_AVAILABLE = "הרשת אינה זמינה";
const char *const TXT_TIME_SYNCHRONIZATION_FAILED = "סנכרון השעון נכשל";
const char *const TXT_WIFI_CONNECTION_FAILED = "החיבור ל-WiFi נכשל";
// First Word Capitalized
const char *const TXT_ATTEMPTING_HTTP_REQ = "Attempting HTTP request";
const char *const TXT_AWAKE_FOR = "Awake for";
const char *const TXT_BATTERY_VOLTAGE = "Battery voltage";
const char *const TXT_CONNECTING_TO = "Connecting to";
const char *const TXT_COULD_NOT_CONNECT_TO = "Could not connect to";
const char *const TXT_ENTERING_DEEP_SLEEP_FOR = "Entering deep sleep for";
const char *const TXT_READING_FROM = "Reading from";
const char *const TXT_FAILED  = "נכשל";
const char *const TXT_SUCCESS = "הצליח";
const char *const TXT_UNKNOWN = "לא ידוע";
// All Lowercase
const char *const TXT_NOT_FOUND = "לא נמצא";
const char *const TXT_READ_FAILED = "הקריאה נכשלה";
// Complete Sentences
const char *const TXT_FAILED_TO_GET_TIME = "קבלת השעה נכשלה!";
const char *const TXT_HIBERNATING_INDEFINITELY_NOTICE = "נכנס לשינה ללא זמן יקיצה!";
const char *const TXT_REFERENCING_OLDER_TIME_NOTICE = "סנכרון השעון לפני השינה נכשל, משתמש בשעה ישנה יותר.";
const char *const TXT_WAITING_FOR_SNTP = "ממתין לסנכרון SNTP.";
const char *const TXT_LOW_BATTERY_VOLTAGE = "מתח סוללה נמוך!";
const char *const TXT_VERY_LOW_BATTERY_VOLTAGE = "מתח סוללה נמוך מאוד!";
const char *const TXT_CRIT_LOW_BATTERY_VOLTAGE = "מתח סוללה נמוך באופן קריטי!";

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
constexpr words_t ALERT_URGENCY = {"ירוקה", "מוקדמת", "צהובה", "כתומה", "אדומה"}; // Israel Meteorological Service: early warning < yellow < orange < red
// constexpr words_t ALERT_URGENCY = {"yellow", "amber", "red"};                 // United Kingdom's national weather service (MET Office)
// constexpr words_t ALERT_URGENCY = {"minor", "moderate", "severe", "extreme"}; // METEO
// constexpr words_t ALERT_URGENCY = {}; // Disable urgency interpretation (algorithm will fallback to only prefer the most recently issued alerts)

// ALERT TERMINOLOGY
// Weather terminology associated with each alert icon
constexpr words_t TERM_SMOG =
    {"ערפיח"};
constexpr words_t TERM_SMOKE =
    {"עשן"};
constexpr words_t TERM_FOG =
    {"ערפל", "ערפילי", "ראות", "ענן נמוך"};
constexpr words_t TERM_METEOR =
    {"מטאור"};
constexpr words_t TERM_NUCLEAR =
    {"רדיואקטיבי", "קרינה"};
constexpr words_t TERM_BIOHAZARD =
    {"כימי", "ביולוגי"};
constexpr words_t TERM_EARTHQUAKE =
    {"רעידת אדמה"};
constexpr words_t TERM_FIRE =
    {"שריפות", "שריפה"};
constexpr words_t TERM_HEAT =
    {"חום", "טמפרטורות קיצוניות"};
constexpr words_t TERM_WINTER =
    {"שלג", "קרה", "קרח", "התקרחות", "קור", "ברד"};
constexpr words_t TERM_TSUNAMI =
    {"צונאמי", "ים גבוה", "רחצה", "גלים"};
constexpr words_t TERM_LIGHTNING =
    {"רעמים", "ברקים", "סופות"};
constexpr words_t TERM_SANDSTORM =
    {"אובך", "אבק", "חול"};
constexpr words_t TERM_FLOOD =
    {"שטפונות", "הצפות", "גשם", "נחלים"};
constexpr words_t TERM_VOLCANO =
    {"וולקני", "אפר"};
constexpr words_t TERM_AIR_QUALITY =
    {"זיהום", "איכות אוויר"};
constexpr words_t TERM_TORNADO =
    {"טורנדו"};
constexpr words_t TERM_SMALL_CRAFT_ADVISORY =
    {"כלי שיט"};
constexpr words_t TERM_GALE_WARNING =
    {"סערה בים"};
constexpr words_t TERM_STORM_WARNING =
    {"סערה"};
constexpr words_t TERM_HURRICANE_WARNING =
    {"רוחות קיצוניות"};
constexpr words_t TERM_HURRICANE =
    {"הוריקן", "ציקלון"};
constexpr words_t TERM_DUST =
    {"אבק", "חול"};
constexpr words_t TERM_STRONG_WIND =
    {"רוח", "רוחות", "גזירת רוח"};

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
  "Very Good",
  "Good",
  "Fair",
  "Poor",
  "Very Poor",
  "Hazardous",
};
const char *const CANADA_AQHI_TXT[4] =
{
  "Low",
  "Moderate",
  "High",
  "Very High",
};
const char *const EUROPEAN_UNION_CAQI_TXT[5] =
{
  "Very Low",
  "Low",
  "Medium",
  "High",
  "Very High",
};
const char *const HONG_KONG_AQHI_TXT[5] =
{
  "Low",
  "Moderate",
  "High",
  "Very High",
  "Hazardous",
};
const char *const INDIA_AQI_TXT[6] =
{
  "Good",
  "Satisfactory",
  "Moderate",
  "Poor",
  "Very Poor",
  "Severe",
};
const char *const CHINA_AQI_TXT[6] =
{
  "Excellent",
  "Good",
  "Lightly Polluted",
  "Moderately Polluted",
  "Heavily Polluted",
  "Severely Polluted",
};
const char *const SINGAPORE_PSI_TXT[5] =
{
  "Good",
  "Moderate",
  "Unhealthy",
  "Very Unhealthy",
  "Hazardous",
};
const char *const SOUTH_KOREA_CAI_TXT[4] =
{
  "Good",
  "Medium",
  "Unhealthy",
  "Very Unhealthy",
};
const char *const UNITED_KINGDOM_DAQI_TXT[4] =
{
  "Low",
  "Moderate",
  "High",
  "Very High",
};
const char *const UNITED_STATES_AQI_TXT[6] =
{
  "טוב",
  "בינוני",
  "לא בריא לרגישים",
  "לא בריא",
  "לא בריא מאוד",
  "מסוכן",
};
/* Short forms of the above, for the AQI widget's badge when the column is
 * too narrow for the full name (see _locale.h).
 */
const char *const UNITED_STATES_AQI_SHORT_TXT[6] =
{
  "טוב",
  "בינוני",
  "לרגישים",
  "לא בריא",
  "לא בריא+",
  "מסוכן",
};


// COMPASS POINT
const char *const COMPASS_POINT_NOTATION[32] = {
  "צפונית", "צפונית",
  "צפון-צפון-מזרחית", "צפון-צפון-מזרחית",
  "צפון-מזרחית", "צפון-מזרחית",
  "מזרח-צפון-מזרחית", "מזרח-צפון-מזרחית",
  "מזרחית", "מזרחית",
  "מזרח-דרום-מזרחית", "מזרח-דרום-מזרחית",
  "דרום-מזרחית", "דרום-מזרחית",
  "דרום-דרום-מזרחית", "דרום-דרום-מזרחית",
  "דרומית", "דרומית",
  "דרום-דרום-מערבית", "דרום-דרום-מערבית",
  "דרום-מערבית", "דרום-מערבית",
  "מערב-דרום-מערבית", "מערב-דרום-מערבית",
  "מערבית", "מערבית",
  "מערב-צפון-מערבית", "מערב-צפון-מערבית",
  "צפון-מערבית", "צפון-מערבית",
  "צפון-צפון-מערבית", "צפון-צפון-מערבית",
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
const char *const TXT_WL_NO_SHIELD       = "ללא מודול";
const char *const TXT_WL_IDLE_STATUS     = "המתנה";
const char *const TXT_WL_NO_SSID_AVAIL   = "אין רשת זמינה";
const char *const TXT_WL_SCAN_COMPLETED  = "הסריקה הושלמה";
const char *const TXT_WL_CONNECTED       = "מחובר";
const char *const TXT_WL_CONNECT_FAILED  = "החיבור נכשל";
const char *const TXT_WL_CONNECTION_LOST = "החיבור אבד";
const char *const TXT_WL_DISCONNECTED    = "מנותק";

// WIFI FAILURE DETAILS
// Shown on the 2nd line of the connection error screen.
const char *const TXT_WIFI_REASON_NO_AP_FOUND    = "הרשת לא נמצאה";
const char *const TXT_WIFI_REASON_AUTH_FAIL      = "ייתכן שהסיסמה שגויה";
const char *const TXT_WIFI_REASON_ASSOC_FAIL     = "הנתב דחה את החיבור";
const char *const TXT_WIFI_REASON_BEACON_TIMEOUT = "אות חלש";
const char *const TXT_WIFI_REASON_TIMEOUT        = "אין תגובה מהנתב";
const char *const TXT_WIFI_REASON_UNKNOWN        = "Unknown Reason";
