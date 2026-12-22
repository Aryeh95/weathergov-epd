/* Locale source for esp32-weather-epd.
 * Copyright (C) 2022-2024  Luke Marzen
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

#include <cstring>
#include "_locale.h"
#include "config.h"
#include "locale_names.h"
#include "units.h"

// NOTE: because the build's own .inc file is included through a computed
// macro, the build system may not see it as a dependency of this file. After
// editing any locales/locale_*.inc file, force this file to recompile (delete
// .pio/build/*/src/locale.cpp.o or run a clean build), otherwise the old
// strings -- or missing new ones -- linger in the stale object file.

/* Each language file is included inside a namespace of its own, where its
 * definitions are constants in flash. A Language lists where they are, in
 * the order of locale_names.h, and setLocale() copies those pointers into
 * the names of _locale.h that the rest of the firmware reads.
 */
struct Language
{
  const char *code;
  const char *name;
  const char *const *const *texts;  // LOCALE_TEXTS, then LOCALE_ARRAYS
  const words_t *const *words;      // LOCALE_WORDS
  const char *const *units;
  const char *timezone, *source, *owm;
  int fontEncoding;
  bool rtl, hebcalLetters, preferHeatStress, shabbatTimes;
  aqi_scale_t aqiScale;
};
#define TEXT_AT(name) &name,
#define ARRAY_AT(name, count) name,
#define WORDS_AT(name) &name,
#define LANGUAGE_TABLES(code_)                                              \
  const char *const *const TEXTS[] = {LOCALE_TEXTS(TEXT_AT)                 \
                                      LOCALE_ARRAYS(ARRAY_AT)};             \
  const words_t *const WORDS[] = {LOCALE_WORDS(WORDS_AT)};                  \
  constexpr Language LANGUAGE = {code_, LC_NAME, TEXTS, WORDS, LC_UNITS,    \
    LC_TIMEZONE, LC_FORECAST_SOURCE, OWM_LANG, LC_FONT_ENCODING, LC_RTL,    \
    LC_HEBCAL_LETTERS, LC_PREFER_HEAT_STRESS, LC_SHABBAT_TIMES, AQI_SCALE};

#if LANGUAGES_ALL
namespace de_DE {
#include "locales/locale_de_DE.inc"
LANGUAGE_TABLES("de_DE")
}
namespace en_GB {
#include "locales/locale_en_GB.inc"
LANGUAGE_TABLES("en_GB")
}
namespace en_US {
#include "locales/locale_en_US.inc"
LANGUAGE_TABLES("en_US")
}
namespace es_ES {
#include "locales/locale_es_ES.inc"
LANGUAGE_TABLES("es_ES")
}
namespace et_EE {
#include "locales/locale_et_EE.inc"
LANGUAGE_TABLES("et_EE")
}
namespace fi_FI {
#include "locales/locale_fi_FI.inc"
LANGUAGE_TABLES("fi_FI")
}
namespace fr_FR {
#include "locales/locale_fr_FR.inc"
LANGUAGE_TABLES("fr_FR")
}
namespace he_IL {
#include "locales/locale_he_IL.inc"
LANGUAGE_TABLES("he_IL")
}
namespace it_IT {
#include "locales/locale_it_IT.inc"
LANGUAGE_TABLES("it_IT")
}
namespace nl_BE {
#include "locales/locale_nl_BE.inc"
LANGUAGE_TABLES("nl_BE")
}
namespace pl_PL {
#include "locales/locale_pl_PL.inc"
LANGUAGE_TABLES("pl_PL")
}
namespace pt_BR {
#include "locales/locale_pt_BR.inc"
LANGUAGE_TABLES("pt_BR")
}
static const Language *const LANGUAGES[] = {
  &en_US::LANGUAGE,
  &en_GB::LANGUAGE,
  &de_DE::LANGUAGE,
  &es_ES::LANGUAGE,
  &et_EE::LANGUAGE,
  &fi_FI::LANGUAGE,
  &fr_FR::LANGUAGE,
  &he_IL::LANGUAGE,
  &it_IT::LANGUAGE,
  &nl_BE::LANGUAGE,
  &pl_PL::LANGUAGE,
  &pt_BR::LANGUAGE,
};
#else
#define X_LOCALE_INC(code) LOCALE_XSTR(locales/locale_ ## code.inc)
#define LOCALE_INC(code) X_LOCALE_INC(code)
namespace only {
#include LOCALE_INC(LOCALE)
LANGUAGE_TABLES(LOCALE_STR(LOCALE))
}
static const Language *const LANGUAGES[] = {&only::LANGUAGE};
#endif

// the names of _locale.h
#define DEFINE_TEXT(name) const char *name;
#define DEFINE_ARRAY(name, count) const char *name[count];
#define DEFINE_WORDS(name) words_t name;
LOCALE_TEXTS(DEFINE_TEXT)
LOCALE_ARRAYS(DEFINE_ARRAY)
LOCALE_WORDS(DEFINE_WORDS)
String OWM_LANG;
int LC_FONT_ENCODING;
const char *LC_TIMEZONE;
const char *LC_FORECAST_SOURCE;
bool LC_RTL;
bool LC_HEBCAL_LETTERS;
bool LC_PREFER_HEAT_STRESS;
bool LC_SHABBAT_TIMES;
aqi_scale_t AQI_SCALE;

// where they are, in the order of a Language's texts and words
struct Slot { const char **at; int count; };
#define TEXT_SLOT(name) {&name, 1},
#define ARRAY_SLOT(name, count) {name, count},
static const Slot SLOTS[] = {LOCALE_TEXTS(TEXT_SLOT) LOCALE_ARRAYS(ARRAY_SLOT)};
static words_t *const WORD_SLOTS[] = {LOCALE_WORDS(WORDS_AT)};

static const Language *s_language = nullptr;

// the language this firmware was built for: its units, time zone and source
// can be chosen in config.h or on the command line
static bool isBuilds(const Language *l) { return !strcmp(l->code, LOCALE_STR(LOCALE)); }

static void use(const Language *l)
{
  int i = 0;
  for (const Slot &s : SLOTS)
  {
    memcpy(s.at, l->texts[i++], s.count * sizeof(*s.at));
  }
  i = 0;
  for (words_t *w : WORD_SLOTS)
  {
    *w = *l->words[i++];
  }
  OWM_LANG = l->owm;
  LC_FONT_ENCODING = l->fontEncoding;
  LC_TIMEZONE = isBuilds(l) ? DEFAULT_TIMEZONE : l->timezone;
  LC_FORECAST_SOURCE = isBuilds(l) ? DEFAULT_FORECAST_SOURCE : l->source;
  LC_RTL = l->rtl;
  LC_HEBCAL_LETTERS = l->hebcalLetters;
  LC_PREFER_HEAT_STRESS = l->preferHeatStress;
  LC_SHABBAT_TIMES = l->shabbatTimes;
  AQI_SCALE = l->aqiScale;
  s_language = l;
}

static const Language *find(const char *code)
{
  for (const Language *l : LANGUAGES)
  {
    if (code && !strcmp(l->code, code)) return l;
  }
  return nullptr;
}

bool setLocale(const char *code)
{
  const Language *l = find(code);
  if (!l) return false;
  use(l);
  for (int k = 0; k < UNIT_KEY_COUNT; ++k)
  {
    setUnit(k, isBuilds(l) ? buildUnitName(k) : l->units[k]);
  }
  return true;
}

// before anything draws or logs, settings or not
static const bool s_started = (use(find(LOCALE_STR(LOCALE))), true);

const char *localeCode() { return s_language->code; }
#if LANGUAGES_ALL
bool localeIsEnglish() { return !strncmp(localeCode(), "en_", 3); }
#endif
int localeCount() { return sizeof(LANGUAGES) / sizeof(LANGUAGES[0]); }
const char *localeCodeAt(int i) { return LANGUAGES[i]->code; }
const char *localeNameAt(int i) { return LANGUAGES[i]->name; }
const char *localeUnitAt(int i, int key)
{
  return isBuilds(LANGUAGES[i]) ? buildUnitName(key) : LANGUAGES[i]->units[key];
}
