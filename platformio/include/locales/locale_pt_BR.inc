/* Brazilian Portuguese locale data for esp32-weather-epd.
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

/* Special thanks to Apiasi Piasi (apiasi) for contributing this translation.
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
constexpr const char *LC_NAME = "Português (Brasil)";
const int LC_FONT_ENCODING = 0;
const char *const LC_UNITS[5] = {"celsius", "km/h", "hPa", "km", "mm"};
constexpr const char *LC_TIMEZONE = "<-03>3";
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
const char *const LC_D_T_FMT     = "%a %d %b %Y %T";
// D_FMT                   date format string
const char *const LC_D_FMT       = "%d/%m/%Y";
// T_FMT                   time format string
const char *const LC_T_FMT       = "%T";
// T_FMT_AMPM              a.m. or p.m. time format string
const char *const LC_T_FMT_AMPM  = "%I:%M:%S %p";
// AM_STR                  Ante Meridian affix
const char *const LC_AM_STR      = "AM";
// PM_STR                  Post Meridian affix
const char *const LC_PM_STR      = "PM";
// DAY_{1-7}               name of the n-th day of the week
const char *const LC_DAY[7]      = {"Domingo",      "Segunda-feira", "Terça-feira", "Quarta-feira",
                              "Quinta-feira", "Sexta-feira",   "Sábado"};
// ABDAY_{1-7}             abbreviated name of the n-th day of the week
const char *const LC_ABDAY[7]    = {"Dom", "Seg", "Ter", "Qua", "Qui", "Sex", "Sáb"};
// MON_{1-12}              name of the n-th month of the year
const char *const LC_MON[12]     = {"Janeiro",   "Fevereiro", "Março", "Abril",
                              "Maio",      "Junho",     "Julho",    "Agosto",
                              "Setembro",  "Outubro",   "Novembro", "Dezembro"};
// ABMON_{1-12}            abbreviated name of the n-th month of the year
const char *const LC_ABMON[12]   = {"Jan", "Fev", "Mar", "Abr", "Mai", "Jun",
                              "Jul", "Ago", "Set", "Out", "Nov", "Dez"};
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
constexpr const char *OWM_LANG = "pt_br";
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
const char *const TXT_FEELS_LIKE         = "Sensação";
const char *const TXT_TAB_NOW            = "Agora";
const char *const TXT_TAB_FORECAST       = "Previsão";
const char *const TXT_PERIOD_HIGH        = "Máx";
const char *const TXT_PERIOD_LOW         = "Mín";
const char *const TXT_UPDATED            = "atualizado";
const char *const TXT_NEW_VERSION        = "Nova versão";
const char *const TXT_FORECAST_WORDS_NWS_ONLY = "A previsão em texto vem do weather.gov (só EUA).";
const char *const TXT_SUNRISE            = "Nascer do Sol";
const char *const TXT_SUNSET             = "Pôr do Sol";
const char *const TXT_MOONRISE           = "Nascer da Lua";
const char *const TXT_MOONSET            = "Pôr da Lua";
const char *const TXT_WIND               = "Vento";
const char *const TXT_HUMIDITY           = "Umidade";
const char *const TXT_UV_INDEX           = "Índice UV";
const char *const TXT_PRESSURE           = "Pressão";
const char *const TXT_AIR_QUALITY        = "Qualidade do Ar";
const char *const TXT_AIR_POLLUTION      = "Poluição do Ar";
const char *const TXT_VISIBILITY         = "Visibilidade";
const char *const TXT_MORE_THAN          = "> ";
const char *const TXT_POLLEN             = "Pólen";
// Pollen type driving the index, shown as a small tag beside the
// "Pollen" label. Keep these short -- they must fit the widget cell.
const char *const TXT_POLLEN_TREE        = "arvore";
const char *const TXT_POLLEN_GRASS       = "grama";
const char *const TXT_POLLEN_WEED        = "erva";
const char *const TXT_POLLEN_ALL         = "todos";
const char *const TXT_INDOOR_TEMPERATURE = "Temp. Interna";
const char *const TXT_INDOOR_HUMIDITY    = "Umidade Interna";
const char *const TXT_DEWPOINT           = "Ponto de orvalho";
const char *const TXT_TEMPERATURE        = "Temperatura";

// the 4.26" layout
const char *const TXT_INDOOR     = "Interior";
const char *const TXT_GUSTS      = "rajadas";
const char *const TXT_SETUP_MODE = "Configuração";

// MOON PHASE
const char *const TXT_MOONPHASE       = "Fase lunar";
const char *const TXT_NEW_MOON        = "Lua Nova";
const char *const TXT_WAXING_CRESCENT = "Lua Crescente (Côncava)";
const char *const TXT_FIRST_QUARTER   = "Quarto Crescente";
const char *const TXT_WAXING_GIBBOUS  = "Lua Gibosa Crescente";
const char *const TXT_FULL_MOON       = "Lua Cheia";
const char *const TXT_WANING_GIBBOUS  = "Lua Gibosa Minguante";
const char *const TXT_THIRD_QUARTER   = "Quarto Minguante";
const char *const TXT_WANING_CRESCENT = "Lua Minguante (Côncava)";

// UV INDEX
const char *const TXT_UV_LOW       = "Baixo";
const char *const TXT_UV_MODERATE  = "Moderado";
const char *const TXT_UV_HIGH      = "Alto";
const char *const TXT_UV_VERY_HIGH = "Muito Alto";
const char *const TXT_UV_EXTREME   = "Extremo";

// HEAT STRESS (Israel Meteorological Service discomfort-index levels)
const char *const TXT_HEAT_STRESS = "Heat Stress";
const char *const TXT_HEAT_STRESS_LEVEL[6] = {"None", "Light", "Mild", "Moderate", "Heavy", "Extreme"};

// WIFI
const char *const TXT_WIFI_EXCELLENT     = "Excelente";
const char *const TXT_WIFI_GOOD          = "Bom";
const char *const TXT_WIFI_FAIR          = "Regular";
const char *const TXT_WIFI_WEAK          = "Fraco";
const char *const TXT_WIFI_NO_CONNECTION = "Sem Conexão";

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
const char *const TXT_LOW_BATTERY = "Bateria Baixa";
const char *const TXT_NETWORK_NOT_AVAILABLE = "Rede Não Disponível";
const char *const TXT_TIME_SYNCHRONIZATION_FAILED = "Falha na Sincronização do Tempo";
const char *const TXT_WIFI_CONNECTION_FAILED = "Falha na Conexão WiFi";
// First Word Capitalized
const char *const TXT_ATTEMPTING_HTTP_REQ = "Tentando Requisição HTTP";
const char *const TXT_AWAKE_FOR = "Acordado por";
const char *const TXT_BATTERY_VOLTAGE = "Voltagem da Bateria";
const char *const TXT_CONNECTING_TO = "Conectando a";
const char *const TXT_COULD_NOT_CONNECT_TO = "Não foi possível conectar a";
const char *const TXT_ENTERING_DEEP_SLEEP_FOR = "Entrando em hibernação por";
const char *const TXT_READING_FROM = "Lendo de";
const char *const TXT_FAILED  = "Falhou";
const char *const TXT_SUCCESS = "Sucesso";
const char *const TXT_UNKNOWN = "Desconhecido";
// All Lowercase
const char *const TXT_NOT_FOUND = "não encontrado";
const char *const TXT_READ_FAILED = "falha na leitura";
// Complete Sentences
const char *const TXT_FAILED_TO_GET_TIME = "Falha ao obter o horário!";
const char *const TXT_HIBERNATING_INDEFINITELY_NOTICE = "Hibernando sem hora de despertar!";
const char *const TXT_REFERENCING_OLDER_TIME_NOTICE = "Falha ao sincronizar o tempo antes da hibernação, referenciando tempo anterior.";
const char *const TXT_WAITING_FOR_SNTP = "Aguardando sincronização SNTP.";
const char *const TXT_LOW_BATTERY_VOLTAGE = "Baixa voltagem da bateria!";
const char *const TXT_VERY_LOW_BATTERY_VOLTAGE = "Voltagem da bateria muito baixa!";
const char *const TXT_CRIT_LOW_BATTERY_VOLTAGE = "Voltagem da bateria criticamente baixa!";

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
constexpr words_t ALERT_URGENCY = {"outlook", "statement", "watch", "advisory", "warning", "emergency"}; // US National Weather Service
// constexpr words_t ALERT_URGENCY = {"yellow", "amber", "red"};                 // United Kingdom's national weather service (MET Office)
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
  "Boa",
  "Moderada",
  "Insalubre para grupos sensíveis",
  "Insalubre",
  "Muito insalubre",
  "Perigosa",
};
/* Short forms of the above, for the AQI widget's badge when the column is
 * too narrow for the full name (see _locale.h).
 */
const char *const UNITED_STATES_AQI_SHORT_TXT[6] =
{
  "Boa",
  "Moderada",
  "Sensíveis",
  "Insalubre",
  "Insal.+",
  "Perigosa",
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
const char *const TXT_HTTPC_ERROR_CONNECTION_REFUSED   = "Conexão Recusada";
const char *const TXT_HTTPC_ERROR_SEND_HEADER_FAILED   = "Falha ao Enviar Cabeçalho";
const char *const TXT_HTTPC_ERROR_SEND_PAYLOAD_FAILED  = "Falha ao Enviar Carga";
const char *const TXT_HTTPC_ERROR_NOT_CONNECTED        = "Não Conectado";
const char *const TXT_HTTPC_ERROR_CONNECTION_LOST      = "Conexão Perdida";
const char *const TXT_HTTPC_ERROR_NO_STREAM            = "Nenhum Fluxo";
const char *const TXT_HTTPC_ERROR_NO_HTTP_SERVER       = "Nenhum Servidor HTTP";
const char *const TXT_HTTPC_ERROR_TOO_LESS_RAM         = "Pouca Memória RAM";
const char *const TXT_HTTPC_ERROR_ENCODING             = "Transfer-Encoding Não Suportado";
const char *const TXT_HTTPC_ERROR_STREAM_WRITE         = "Erro na Escrita do Fluxo";
const char *const TXT_HTTPC_ERROR_READ_TIMEOUT         = "Tempo de Leitura Excedido";

// HTTP RESPONSE STATUS CODES
// 1xx - Informational Responses
const char *const TXT_HTTP_RESPONSE_100 = "Continuar";
const char *const TXT_HTTP_RESPONSE_101 = "Mudando Protocolos";
const char *const TXT_HTTP_RESPONSE_102 = "Processando";
const char *const TXT_HTTP_RESPONSE_103 = "Dicas Iniciais";
// 2xx - Successful Responses
const char *const TXT_HTTP_RESPONSE_200 = "OK";
const char *const TXT_HTTP_RESPONSE_201 = "Criado";
const char *const TXT_HTTP_RESPONSE_202 = "Aceito";
const char *const TXT_HTTP_RESPONSE_203 = "Informações Não Autorizadas";
const char *const TXT_HTTP_RESPONSE_204 = "Nenhum Conteúdo";
const char *const TXT_HTTP_RESPONSE_205 = "Redefinir Conteúdo";
const char *const TXT_HTTP_RESPONSE_206 = "Conteúdo Parcial";
const char *const TXT_HTTP_RESPONSE_207 = "Status Multi";
const char *const TXT_HTTP_RESPONSE_208 = "Já Reportado";
const char *const TXT_HTTP_RESPONSE_226 = "IM Usado";
// 3xx - Redirection Responses
const char *const TXT_HTTP_RESPONSE_300 = "Múltiplas Escolhas";
const char *const TXT_HTTP_RESPONSE_301 = "Movido Permanentemente";
const char *const TXT_HTTP_RESPONSE_302 = "Encontrado";
const char *const TXT_HTTP_RESPONSE_303 = "Veja Outros";
const char *const TXT_HTTP_RESPONSE_304 = "Não Modificado";
const char *const TXT_HTTP_RESPONSE_305 = "Use Proxy";
const char *const TXT_HTTP_RESPONSE_306 = "Proxy Móvel";
const char *const TXT_HTTP_RESPONSE_307 = "Redirecionamento Temporário";
const char *const TXT_HTTP_RESPONSE_308 = "Redirecionamento Permanente";
// 4xx - Client Error Responses
const char *const TXT_HTTP_RESPONSE_400 = "Solicitação Incorreta";
const char *const TXT_HTTP_RESPONSE_401 = "Não Autorizado";
const char *const TXT_HTTP_RESPONSE_402 = "Pagamento Necessário";
const char *const TXT_HTTP_RESPONSE_403 = "Proibido";
const char *const TXT_HTTP_RESPONSE_404 = "Não Encontrado";
const char *const TXT_HTTP_RESPONSE_405 = "Método Não Permitido";
const char *const TXT_HTTP_RESPONSE_406 = "Não Aceitável";
const char *const TXT_HTTP_RESPONSE_407 = "Autenticação de Proxy Necessária";
const char *const TXT_HTTP_RESPONSE_408 = "Tempo Limite de Solicitação";
const char *const TXT_HTTP_RESPONSE_409 = "Conflito";
const char *const TXT_HTTP_RESPONSE_410 = "Desaparecido";
const char *const TXT_HTTP_RESPONSE_411 = "Comprimento Necessário";
const char *const TXT_HTTP_RESPONSE_412 = "Falha na Pré-condição";
const char *const TXT_HTTP_RESPONSE_413 = "Solicitação de Entidade Grande Demais";
const char *const TXT_HTTP_RESPONSE_414 = "URI Muito Longo";
const char *const TXT_HTTP_RESPONSE_415 = "Tipo de Mídia Não Suportado";
const char *const TXT_HTTP_RESPONSE_416 = "Solicitação de Faixa Não Satisfatória";
const char *const TXT_HTTP_RESPONSE_417 = "Falha na Expectativa";
const char *const TXT_HTTP_RESPONSE_418 = "I'm a teapot"; //TODO
const char *const TXT_HTTP_RESPONSE_421 = "Solicitação Direcionada para Serviços";
const char *const TXT_HTTP_RESPONSE_422 = "Entidade Não Processável";
const char *const TXT_HTTP_RESPONSE_423 = "Bloqueado";
const char *const TXT_HTTP_RESPONSE_424 = "Falha na Dependência";
const char *const TXT_HTTP_RESPONSE_425 = "Coleção Não Ordenada";
const char *const TXT_HTTP_RESPONSE_426 = "Atualização Obrigatória";
const char *const TXT_HTTP_RESPONSE_428 = "Pré-condição Requerida";
const char *const TXT_HTTP_RESPONSE_429 = "Muitas Solicitações";
const char *const TXT_HTTP_RESPONSE_431 = "Campo de Cabeçalho de Solicitação Muito Grande";
const char *const TXT_HTTP_RESPONSE_451 = "Indisponível por Motivos Legais";
// 5xx - Server Error Responses
const char *const TXT_HTTP_RESPONSE_500 = "Erro Interno do Servidor";
const char *const TXT_HTTP_RESPONSE_501 = "Não Implementado";
const char *const TXT_HTTP_RESPONSE_502 = "Porta de Entrada Ruim";
const char *const TXT_HTTP_RESPONSE_503 = "Serviço Indisponível";
const char *const TXT_HTTP_RESPONSE_504 = "Tempo Limite do Gateway";
const char *const TXT_HTTP_RESPONSE_505 = "Versão HTTP Não Suportada";
const char *const TXT_HTTP_RESPONSE_506 = "Variação de Variante Também Negocia";
const char *const TXT_HTTP_RESPONSE_507 = "Armazenamento Insuficiente";
const char *const TXT_HTTP_RESPONSE_508 = "Loop Detectado";
const char *const TXT_HTTP_RESPONSE_510 = "Não Estendido";
const char *const TXT_HTTP_RESPONSE_511 = "Autenticação de Rede Necessária";

// ARDUINOJSON DESERIALIZATION ERROR CODES
const char *const TXT_DESERIALIZATION_ERROR_OK               = "Desserialização OK";
const char *const TXT_DESERIALIZATION_ERROR_EMPTY_INPUT      = "Entrada Vazia para Desserialização";
const char *const TXT_DESERIALIZATION_ERROR_INCOMPLETE_INPUT = "Entrada Incompleta para Desserialização";
const char *const TXT_DESERIALIZATION_ERROR_INVALID_INPUT    = "Entrada Inválida para Desserialização";
const char *const TXT_DESERIALIZATION_ERROR_NO_MEMORY        = "Sem Memória para Desserialização";
const char *const TXT_DESERIALIZATION_ERROR_TOO_DEEP         = "Desserialização Muito Profunda";

// WIFI STATUS
const char *const TXT_WL_NO_SHIELD       = "Sem Módulo WiFi";
const char *const TXT_WL_IDLE_STATUS     = "Em Repouso";
const char *const TXT_WL_NO_SSID_AVAIL   = "Nenhuma Rede Disponível";
const char *const TXT_WL_SCAN_COMPLETED  = "Varredura Completa";
const char *const TXT_WL_CONNECTED       = "Conectado";
const char *const TXT_WL_CONNECT_FAILED  = "Falha na Conexão";
const char *const TXT_WL_CONNECTION_LOST = "Conexão Perdida";
const char *const TXT_WL_DISCONNECTED    = "Desconectado";

// WIFI FAILURE DETAILS
// Shown on the 2nd line of the connection error screen.
const char *const TXT_WIFI_REASON_NO_AP_FOUND    = "Rede não encontrada";
const char *const TXT_WIFI_REASON_AUTH_FAIL      = "Senha possivelmente incorreta";
const char *const TXT_WIFI_REASON_ASSOC_FAIL     = "Conexão recusada pelo roteador";
const char *const TXT_WIFI_REASON_BEACON_TIMEOUT = "Sinal fraco";
const char *const TXT_WIFI_REASON_TIMEOUT        = "Sem resposta do roteador";
const char *const TXT_WIFI_REASON_UNKNOWN        = "Motivo desconhecido";
