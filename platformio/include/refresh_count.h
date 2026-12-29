/* Refresh counter for esp32-weather-epd.
 * Copyright (C) 2026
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


#ifndef __REFRESH_COUNT_H__
#define __REFRESH_COUNT_H__

#include <stdint.h>

/* How many pages the panel has shown, and how many of those refreshes went
 * wrong as far as the board can tell: BUSY never let go, or never moved. A
 * picture that came out wrong still counts as good, since the panel does not
 * report it. No Arduino in here, so that a PC can test it.
 */

#define REFRESH_COUNT_VERSION 1

// what went wrong with a refresh
#define REFRESH_OK      0
#define REFRESH_STUCK   1 // still busy when the wait ran out
#define REFRESH_NOSTART 2 // over at once: the panel never began
// not a problem, and never stored: the page was already on the panel
#define REFRESH_SKIPPED 3

// no panel here refreshes a whole page in less
#define REFRESH_MIN_MS 300U

typedef struct refresh_count
{
  uint8_t  version;
  uint8_t  problem;    // REFRESH_* of the last failure
  uint16_t reserved;
  uint32_t count;      // pages, failed ones included
  uint32_t failed;
  uint32_t lastMs;     // how long the last refresh took
  int64_t  since;      // when counting began, Unix UTC; 0 = not known
  int64_t  lastFailed; // when the last failure was; 0 = none, or not known
} refresh_count_t;

inline uint8_t refreshProblem(uint32_t ms, bool timedOut)
{
  return timedOut ? REFRESH_STUCK
       : ms < REFRESH_MIN_MS ? REFRESH_NOSTART : REFRESH_OK;
}

// now: Unix UTC, or 0 if the clock is not set
inline void refreshRecord(refresh_count_t &c, uint32_t ms, uint8_t problem,
                          int64_t now)
{
  c.version = REFRESH_COUNT_VERSION;
  ++c.count;
  c.lastMs = ms;
  if (c.since == 0)
  {
    c.since = now;
  }
  if (problem != REFRESH_OK)
  {
    ++c.failed;
    c.problem = problem;
    c.lastFailed = now;
  }
}

#endif
