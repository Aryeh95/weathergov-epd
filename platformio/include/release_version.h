/* Which release is the newer one, for esp32-weather-epd.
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

#ifndef __RELEASE_VERSION_H__
#define __RELEASE_VERSION_H__

#include <stdint.h>
#include <string.h>

/* A release's version: "v1.2.3", "v1.2.3-beta.4" or "v1.2.3-dev.5".
 *
 * Nothing here needs Arduino, so that it can be tested on a PC
 * (tools/release_version_test).
 */
struct release_version_t
{
  uint32_t major, minor, patch;
  uint32_t kind; // 0 development, 1 beta, 2 stable
  uint32_t revision;
};

// up to six digits, without a leading zero
inline bool readVersionNumber(const char *&p, uint32_t &out)
{
  const char *start = p;
  out = 0;
  while (*p >= '0' && *p <= '9' && p - start < 6)
  {
    out = out * 10 + static_cast<uint32_t>(*p++ - '0');
  }
  return p > start && !(*start == '0' && p - start > 1);
}

inline bool parseReleaseVersion(const char *text, release_version_t &v)
{
  const char *p = text;
  if (*p++ != 'v' || !readVersionNumber(p, v.major) || *p++ != '.'
      || !readVersionNumber(p, v.minor) || *p++ != '.'
      || !readVersionNumber(p, v.patch))
  {
    return false;
  }
  v.kind = 2;
  v.revision = 0;
  if (*p == '\0')
  {
    return true;
  }
  if (strncmp(p, "-dev.", 5) == 0)
  {
    v.kind = 0;
    p += 5;
  }
  else if (strncmp(p, "-beta.", 6) == 0)
  {
    v.kind = 1;
    p += 6;
  }
  else
  {
    return false;
  }
  return readVersionNumber(p, v.revision) && *p == '\0';
}

inline bool isNewerRelease(const release_version_t &a, const release_version_t &b)
{
  if (a.major != b.major) return a.major > b.major;
  if (a.minor != b.minor) return a.minor > b.minor;
  if (a.patch != b.patch) return a.patch > b.patch;
  if (a.kind != b.kind) return a.kind > b.kind;
  return a.revision > b.revision;
}

/* The release to offer a device: the newest of `list` (one version a line,
 * anything else is skipped) that is newer than `own` and at least as stable.
 * A stable release is never told of a beta; a beta is of the stable release
 * that follows it. False, and an empty `out`, if there is none, or if `own`
 * is not a release at all but a build of one's own ("local").
 */
inline bool newestRelease(const char *list, const char *own, char *out, size_t size)
{
  out[0] = '\0';
  release_version_t mine;
  if (!parseReleaseVersion(own, mine))
  {
    return false;
  }
  release_version_t best = mine;
  while (*list)
  {
    const size_t n = strcspn(list, "\r\n");
    char line[40];
    release_version_t v;
    if (n > 0 && n < sizeof(line) && n < size)
    {
      memcpy(line, list, n);
      line[n] = '\0';
      if (parseReleaseVersion(line, v) && v.kind >= mine.kind
          && isNewerRelease(v, best))
      {
        best = v;
        memcpy(out, line, n + 1);
      }
    }
    list += n;
    list += strspn(list, "\r\n");
  }
  return out[0] != '\0';
}

#endif
