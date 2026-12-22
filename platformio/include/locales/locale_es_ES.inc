/* Spanish locale data for esp32-weather-epd.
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
constexpr const char *LC_NAME = "Español";
const int LC_FONT_ENCODING = 0;
const char *const LC_UNITS[5] = {"celsius", "km/h", "hPa", "km", "mm"};
constexpr const char *LC_TIMEZONE = "CET-1CEST,M3.5.0,M10.5.0/3";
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
const char *const LC_D_T_FMT     = "%a %d %b %Y %T %Z";
// LC_D_FMT                date format string
const char *const LC_D_FMT       = "%d/%m/%y";
// T_FMT                   time format string
const char *const LC_T_FMT       = "%T";
// T_FMT_AMPM              a.m. or p.m. time format string
const char *const LC_T_FMT_AMPM  = "";
// AM_STR                  Ante Meridian affix
const char *const LC_AM_STR      = "";
// PM_STR                  Post Meridian affix
const char *const LC_PM_STR      = "";
// DAY_{1-7}               name of the n-th day of the week
const char *const LC_DAY[7]      = {"Domingo", "Lunes", "Martes", "Miércoles",
                              "Jueves", "Viernes", "Sábado"};
// ABDAY_{1-7}             abbreviated name of the n-th day of the week
const char *const LC_ABDAY[7]    = {"Dom", "Lun", "Mar", "Mié", "Jue", "Vie", "Sáb"};
// MON_{1-12}              name of the n-th month of the year
const char *const LC_MON[12]     = { "Enero",      "Febrero",  "Marzo",     "Abril",
                               "Mayo",       "Junio",    "Julio",     "Agosto",
                               "Septiembre", "Octubre",  "Noviembre", "Diciembre"};
// ABMON_{1-12}            abbreviated name of the n-th month of the year
const char *const LC_ABMON[12]   = {"Ene", "Feb", "Mar", "Abr", "May", "Jun",
                              "Jul", "Ago", "Sep", "Oct", "Nov", "Dic"};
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
constexpr const char *OWM_LANG = "es";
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
const char *const TXT_FEELS_LIKE         = "Sensación";
const char *const TXT_TAB_NOW            = "Ahora";
const char *const TXT_TAB_FORECAST       = "Pronóstico";
const char *const TXT_PERIOD_HIGH        = "Máx";
const char *const TXT_PERIOD_LOW         = "Mín";
const char *const TXT_UPDATED            = "actualizado";
const char *const TXT_NEW_VERSION        = "Nueva versión";
const char *const TXT_FORECAST_WORDS_NWS_ONLY = "El pronóstico en texto viene de weather.gov (solo EE. UU.).";
const char *const TXT_SUNRISE            = "Amanecer";
const char *const TXT_SUNSET             = "Atardecer";
const char *const TXT_MOONRISE           = "Salida de la Luna";
const char *const TXT_MOONSET            = "Puesta de la Luna";
const char *const TXT_WIND               = "Viento";
const char *const TXT_HUMIDITY           = "Humedad";
const char *const TXT_UV_INDEX           = "Índice UV";
const char *const TXT_PRESSURE           = "Presión";
const char *const TXT_AIR_QUALITY        = "Calidad aire";
const char *const TXT_AIR_POLLUTION      = "Contaminación";
const char *const TXT_VISIBILITY         = "Visibilidad";
const char *const TXT_MORE_THAN          = "> ";
const char *const TXT_POLLEN             = "Polen";
// Pollen type driving the index, shown as a small tag beside the
// "Pollen" label. Keep these short -- they must fit the widget cell.
const char *const TXT_POLLEN_TREE        = "arbol";
const char *const TXT_POLLEN_GRASS       = "hierba";
const char *const TXT_POLLEN_WEED        = "maleza";
const char *const TXT_POLLEN_ALL         = "todos";
const char *const TXT_INDOOR_TEMPERATURE = "Temperatura";
const char *const TXT_INDOOR_HUMIDITY    = "Humedad";
const char *const TXT_DEWPOINT           = "Punto de rocío";
const char *const TXT_TEMPERATURE        = "Temperatura";

// the 4.26" layout
const char *const TXT_INDOOR     = "Interior";
const char *const TXT_GUSTS      = "rachas";
const char *const TXT_SETUP_MODE = "Configuración";

// MOON PHASE
const char *const TXT_MOONPHASE       = "Fase lunar";
const char *const TXT_NEW_MOON        = "Nueva";
const char *const TXT_WAXING_CRESCENT = "Creciente";
const char *const TXT_FIRST_QUARTER   = "Cuarto creciente";
const char *const TXT_WAXING_GIBBOUS  = "Creciente gibosa";
const char *const TXT_FULL_MOON       = "Llena";
const char *const TXT_WANING_GIBBOUS  = "Menguante gibosa";
const char *const TXT_THIRD_QUARTER   = "Cuarto menguante";
const char *const TXT_WANING_CRESCENT = "Menguante";

// UV INDEX
const char *const TXT_UV_LOW       = "Bajo";
const char *const TXT_UV_MODERATE  = "Moderado";
const char *const TXT_UV_HIGH      = "Alto";
const char *const TXT_UV_VERY_HIGH = "Muy Alto";
const char *const TXT_UV_EXTREME   = "Extremo";

// HEAT STRESS (Israel Meteorological Service discomfort-index levels)
const char *const TXT_HEAT_STRESS = "Heat Stress";
const char *const TXT_HEAT_STRESS_LEVEL[6] = {"None", "Light", "Mild", "Moderate", "Heavy", "Extreme"};

// WIFI
const char *const TXT_WIFI_EXCELLENT     = "Excelente";
const char *const TXT_WIFI_GOOD          = "Bueno";
const char *const TXT_WIFI_FAIR          = "Aceptable";
const char *const TXT_WIFI_WEAK          = "Débil";
const char *const TXT_WIFI_NO_CONNECTION = "Sin conexión";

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
const char *const TXT_LOW_BATTERY = "Batería Baja";
const char *const TXT_NETWORK_NOT_AVAILABLE = "Red No Disponible";
const char *const TXT_TIME_SYNCHRONIZATION_FAILED = "Fallo en la Sincronización de la Hora";
const char *const TXT_WIFI_CONNECTION_FAILED = "Fallo en la Conexión WiFi";
// First Word Capitalized
const char *const TXT_ATTEMPTING_HTTP_REQ = "Intentando petición HTTP";
const char *const TXT_AWAKE_FOR = "Despierto durante";
const char *const TXT_BATTERY_VOLTAGE = "Voltaje de la batería";
const char *const TXT_CONNECTING_TO = "Conectando a";
const char *const TXT_COULD_NOT_CONNECT_TO = "No se pudo conectar a";
const char *const TXT_ENTERING_DEEP_SLEEP_FOR = "Entrando en sueño profundo durante";
const char *const TXT_READING_FROM = "Leyendo de";
const char *const TXT_FAILED  = "Fallo";
const char *const TXT_SUCCESS = "Éxitoso";
const char *const TXT_UNKNOWN = "Desconocido";
// All Lowercase
const char *const TXT_NOT_FOUND = "no encontrado";
const char *const TXT_READ_FAILED = "fallo en la lectura";
// Complete Sentences
const char *const TXT_FAILED_TO_GET_TIME = "¡Error al obtener la hora!";
const char *const TXT_HIBERNATING_INDEFINITELY_NOTICE = "¡Hibernando sin tiempo de despertar!";
const char *const TXT_REFERENCING_OLDER_TIME_NOTICE = "Fallo al sincronizar la hora antes del sueño profundo, haciendo referencia a la hora anterior.";
const char *const TXT_WAITING_FOR_SNTP = "Esperando la sincronización SNTP.";
const char *const TXT_LOW_BATTERY_VOLTAGE = "¡Voltaje de la batería bajo!";
const char *const TXT_VERY_LOW_BATTERY_VOLTAGE = "¡Voltaje de la batería muy bajo!";
const char *const TXT_CRIT_LOW_BATTERY_VOLTAGE = "¡Voltaje de la batería críticamente bajo!";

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
// constexpr words_t ALERT_URGENCY = {"yellow", "amber", "red"};                 // United Kingdom's national weather service (MET Office)
constexpr words_t ALERT_URGENCY = {"minor", "moderate", "severe", "extreme"}; // METEO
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
const aqi_scale_t AQI_SCALE = EUROPEAN_UNION_CAQI;

const char *const AUSTRALIA_AQI_TXT[6] =
{
  "Muy Bueno",
  "Bueno",
  "Aceptable",
  "Pobre",
  "Muy Pobre",
  "Peligroso",
};
const char *const CANADA_AQHI_TXT[4] =
{
  "Bajo",
  "Moderado",
  "Alto",
  "Muy Alto",
};
const char *const EUROPEAN_UNION_CAQI_TXT[5] =
{
  "Muy Bajo",
  "Bajo",
  "Medio",
  "Alto",
  "Muy Alto",
};
const char *const HONG_KONG_AQHI_TXT[5] =
{
  "Bajo",
  "Moderado",
  "Alto",
  "Muy Alto",
  "Peligroso",
};
const char *const INDIA_AQI_TXT[6] =
{
  "Bueno",
  "Satisfactorio",
  "Moderado",
  "Pobre",
  "Muy Pobre",
  "Severo",
};
const char *const CHINA_AQI_TXT[6] =
{
  "Excelente",
  "Bueno",
  "Ligeramente Contaminado",
  "Moderadamente Contaminado",
  "Muy Contaminado",
  "Severamente Contaminado",
};
const char *const SINGAPORE_PSI_TXT[5] =
{
  "Bueno",
  "Moderado",
  "Poco Saludable",
  "Muy Poco Saludable",
  "Peligroso",
};
const char *const SOUTH_KOREA_CAI_TXT[4] =
{
  "Bueno",
  "Medio",
  "Poco Saludable",
  "Muy Poco Saludable",
};
const char *const UNITED_KINGDOM_DAQI_TXT[4] =
{
  "Bajo",
  "Moderado",
  "Alto",
  "Muy Alto",
};
const char *const UNITED_STATES_AQI_TXT[6] =
{
  "Bueno",
  "Moderado",
  "Poco Saludable para Grupos Sensibles",
  "Poco Saludable",
  "Muy Poco Saludable",
  "Peligroso",
};
/* Short forms of the above, for the AQI widget's badge when the column is
 * too narrow for the full name (see _locale.h).
 */
const char *const UNITED_STATES_AQI_SHORT_TXT[6] =
{
  "Bueno",
  "Moderado",
  "PS Sensibles",
  "Poco Salud.",
  "Muy Poco Salud.",
  "Peligroso",
};


// COMPASS POINT
const char *const COMPASS_POINT_NOTATION[32] = {
//   0°   11.25°   22.5°   33.75°   45°   56.25°   67.5°   78.75°
   "N",  "NpE",  "NNE",   "NEpN",  "NE", "NEpE",  "ENE",  "EpN",
//  90°  101.25°  112.5°  123.75°  135°  146.25°  157.5°  168.75°
   "E",  "EpS",   "ESE",  "SEpE",  "SE", "SEpS",  "SSE",  "SpE",
// 180°  191.25°  202.5°  213.75°  225°  236.25°  247.5°  258.75°
   "S",  "SpO",   "SSO",  "SOpS",  "SO", "SOpO",  "OSO",  "OpS",
// 270°  281.25°  292.5°  303.75°  315°  326.25°  337.5°  348.75°
   "O",  "OpN",   "ONO",  "NOpO",  "NO", "NOpN",  "NNO",  "NpO",
};

// HTTP CLIENT ERRORS
const char *const TXT_HTTPC_ERROR_CONNECTION_REFUSED   = "Conexión Rechazada";
const char *const TXT_HTTPC_ERROR_SEND_HEADER_FAILED   = "Fallo al Enviar Encabezado";
const char *const TXT_HTTPC_ERROR_SEND_PAYLOAD_FAILED  = "Fallo al Enviar Carga";
const char *const TXT_HTTPC_ERROR_NOT_CONNECTED        = "No Conectado";
const char *const TXT_HTTPC_ERROR_CONNECTION_LOST      = "Conexión Perdida";
const char *const TXT_HTTPC_ERROR_NO_STREAM            = "Ningún Flujo";
const char *const TXT_HTTPC_ERROR_NO_HTTP_SERVER       = "Ningún Servidor HTTP";
const char *const TXT_HTTPC_ERROR_TOO_LESS_RAM         = "Poca Memoria RAM";
const char *const TXT_HTTPC_ERROR_ENCODING             = "Transfer-Encoding No Soportado";
const char *const TXT_HTTPC_ERROR_STREAM_WRITE         = "Error de Escritura de Flujo";
const char *const TXT_HTTPC_ERROR_READ_TIMEOUT         = "Tiempo de Espera de Lectura Excedido";

// HTTP RESPONSE STATUS CODES
// 1xx - Informational Responses
const char *const TXT_HTTP_RESPONSE_100 = "Continuar";
const char *const TXT_HTTP_RESPONSE_101 = "Cambiando Protocolos";
const char *const TXT_HTTP_RESPONSE_102 = "Procesando";
const char *const TXT_HTTP_RESPONSE_103 = "Pistas Tempranas";
// 2xx - Successful Responses
const char *const TXT_HTTP_RESPONSE_200 = "OK";
const char *const TXT_HTTP_RESPONSE_201 = "Creado";
const char *const TXT_HTTP_RESPONSE_202 = "Aceptado";
const char *const TXT_HTTP_RESPONSE_203 = "Informacion No Autorizada";
const char *const TXT_HTTP_RESPONSE_204 = "Sin Contenido";
const char *const TXT_HTTP_RESPONSE_205 = "Restablecer Contenido";
const char *const TXT_HTTP_RESPONSE_206 = "Contenido Parcial";
const char *const TXT_HTTP_RESPONSE_207 = "Multi-Estado";
const char *const TXT_HTTP_RESPONSE_208 = "Ya Informado";
const char *const TXT_HTTP_RESPONSE_226 = "IM Usado";
// 3xx - Redirection Responses
const char *const TXT_HTTP_RESPONSE_300 = "Multiples Opciones";
const char *const TXT_HTTP_RESPONSE_301 = "Movido Permanentemente";
const char *const TXT_HTTP_RESPONSE_302 = "Encontrado";
const char *const TXT_HTTP_RESPONSE_303 = "Ver Otros";
const char *const TXT_HTTP_RESPONSE_304 = "No Modificado";
const char *const TXT_HTTP_RESPONSE_305 = "Usar Proxy";
const char *const TXT_HTTP_RESPONSE_307 = "Redireccion Temporal";
const char *const TXT_HTTP_RESPONSE_308 = "Redireccion Permanente";
// 4xx - Client Error Responses
const char *const TXT_HTTP_RESPONSE_400 = "Solicitud Incorrecta";
const char *const TXT_HTTP_RESPONSE_401 = "No Autorizado";
const char *const TXT_HTTP_RESPONSE_402 = "Pago Requerido";
const char *const TXT_HTTP_RESPONSE_403 = "Prohibido";
const char *const TXT_HTTP_RESPONSE_404 = "No Encontrado";
const char *const TXT_HTTP_RESPONSE_405 = "Metodo No Permitido";
const char *const TXT_HTTP_RESPONSE_406 = "No Aceptable";
const char *const TXT_HTTP_RESPONSE_407 = "Se Requiere Autenticacion de Proxy";
const char *const TXT_HTTP_RESPONSE_408 = "Tiempo de Espera de Solicitud Agotado";
const char *const TXT_HTTP_RESPONSE_409 = "Conflicto";
const char *const TXT_HTTP_RESPONSE_410 = "Perdido";
const char *const TXT_HTTP_RESPONSE_411 = "Longitud Requerida";
const char *const TXT_HTTP_RESPONSE_412 = "Fallo de Precondicion";
const char *const TXT_HTTP_RESPONSE_413 = "Entidad de Solicitud Demasiado Grande";
const char *const TXT_HTTP_RESPONSE_414 = "URI Demasiado Largo";
const char *const TXT_HTTP_RESPONSE_415 = "Tipo de Medio No Soportado";
const char *const TXT_HTTP_RESPONSE_416 = "Solicitud de Rango No Satisfactoria";
const char *const TXT_HTTP_RESPONSE_417 = "Expectativa Fallida";
const char *const TXT_HTTP_RESPONSE_418 = "Soy una tetera"; //TODO
const char *const TXT_HTTP_RESPONSE_421 = "Solicitud Mal Dirigida";
const char *const TXT_HTTP_RESPONSE_422 = "Entidad No Procesable";
const char *const TXT_HTTP_RESPONSE_423 = "Bloqueado";
const char *const TXT_HTTP_RESPONSE_424 = "Dependencia Fallida";
const char *const TXT_HTTP_RESPONSE_425 = "Demasiado Pronto";
const char *const TXT_HTTP_RESPONSE_426 = "Se Requiere Actualizacion";
const char *const TXT_HTTP_RESPONSE_428 = "Se Requiere Precondicion";
const char *const TXT_HTTP_RESPONSE_429 = "Demasiadas Solicitudes";
const char *const TXT_HTTP_RESPONSE_431 = "Campos de Encabezado de Solicitud Demasiado Grandes";
const char *const TXT_HTTP_RESPONSE_451 = "No Disponible por Razones Legales";
// 5xx - Server Error Responses
const char *const TXT_HTTP_RESPONSE_500 = "Error Interno del Servidor";
const char *const TXT_HTTP_RESPONSE_501 = "No Implementado";
const char *const TXT_HTTP_RESPONSE_502 = "Puerta de Enlace Incorrecta";
const char *const TXT_HTTP_RESPONSE_503 = "Servicio No Disponible";
const char *const TXT_HTTP_RESPONSE_504 = "Tiempo de Espera de la Puerta de Enlace";
const char *const TXT_HTTP_RESPONSE_505 = "Version HTTP No Soportada";
const char *const TXT_HTTP_RESPONSE_506 = "La Variante Tambien Negocia";
const char *const TXT_HTTP_RESPONSE_507 = "Almacenamiento Insuficiente";
const char *const TXT_HTTP_RESPONSE_508 = "Bucle Detectado";
const char *const TXT_HTTP_RESPONSE_510 = "No Extendido";
const char *const TXT_HTTP_RESPONSE_511 = "Se Requiere Autenticacion de Red";

// ARDUINOJSON DESERIALIZATION ERROR CODES
const char *const TXT_DESERIALIZATION_ERROR_OK               = "Desserialización OK";
const char *const TXT_DESERIALIZATION_ERROR_EMPTY_INPUT      = "Entrada Vacia para Desserialización";
const char *const TXT_DESERIALIZATION_ERROR_INCOMPLETE_INPUT = "Entrada Incompleta para Desserialización";
const char *const TXT_DESERIALIZATION_ERROR_INVALID_INPUT    = "Entrada Invalida para Desserialización";
const char *const TXT_DESERIALIZATION_ERROR_NO_MEMORY        = "Sin Memoria para Desserialización";
const char *const TXT_DESERIALIZATION_ERROR_TOO_DEEP         = "Desserialización Demasiado Profunda";

// WIFI STATUS
const char *const TXT_WL_NO_SHIELD       = "Sin Modulo WiFi";
const char *const TXT_WL_IDLE_STATUS     = "Inactivo";
const char *const TXT_WL_NO_SSID_AVAIL   = "Ninguna Red Disponible";
const char *const TXT_WL_SCAN_COMPLETED  = "Escaneo Completado";
const char *const TXT_WL_CONNECTED       = "Conectado";
const char *const TXT_WL_CONNECT_FAILED  = "Fallo en la Conexión";
const char *const TXT_WL_CONNECTION_LOST = "Conexión Perdida";
const char *const TXT_WL_DISCONNECTED    = "Desconectado";

// WIFI FAILURE DETAILS
// Shown on the 2nd line of the connection error screen.
const char *const TXT_WIFI_REASON_NO_AP_FOUND    = "Red no encontrada";
const char *const TXT_WIFI_REASON_AUTH_FAIL      = "Contraseña posiblemente incorrecta";
const char *const TXT_WIFI_REASON_ASSOC_FAIL     = "El router rechazó la conexión";
const char *const TXT_WIFI_REASON_BEACON_TIMEOUT = "Señal débil";
const char *const TXT_WIFI_REASON_TIMEOUT        = "Sin respuesta del router";
const char *const TXT_WIFI_REASON_UNKNOWN        = "Motivo desconocido";
