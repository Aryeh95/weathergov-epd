// Desktop check for which release a display is told about
// (platformio/include/release_version.h).
// CI builds and runs it: .github/workflows/build.yaml.
#include <cstdio>
#include <cstring>

#include "release_version.h"

static int failures = 0;

static void check(const char *list, const char *own, const char *want)
{
  char got[40];
  const bool found = newestRelease(list, own, got, sizeof(got));
  if (strcmp(got, want) != 0 || found != (want[0] != '\0'))
  {
    ++failures;
    printf("FAIL  own %s: got '%s', want '%s'\n", own, got, want);
  }
}

int main()
{
  static const char SITE[] = "v0.1.0\nv0.2.0-beta.1\nv0.2.0-dev.6\n";
  // no less stable than what runs, and newer
  check(SITE, "v0.0.9", "v0.1.0");
  check(SITE, "v0.1.0", "");
  check(SITE, "v0.1.0-beta.1", "v0.2.0-beta.1");
  check(SITE, "v0.1.0-dev.9", "v0.2.0-beta.1");
  check(SITE, "v0.2.0-dev.5", "v0.2.0-beta.1");
  check("v0.1.0\nv0.2.0-dev.6\n", "v0.2.0-dev.5", "v0.2.0-dev.6");
  check("v0.1.0\nv0.2.0-dev.6\n", "v0.2.0-dev.6", "");
  // the stable release follows its own betas
  check("v0.2.0\n", "v0.2.0-beta.3", "v0.2.0");
  check("v0.2.0-beta.3\n", "v0.2.0", "");
  // numbers, not text
  check("v0.10.0\n", "v0.9.9", "v0.10.0");
  check("v0.2.0-dev.10\r\n", "v0.2.0-dev.9", "v0.2.0-dev.10");
  check("v0.9.9\n", "v0.10.0", "");
  // a build of one's own is told nothing
  check(SITE, "local", "");
  check(SITE, "", "");
  // whatever else a reply may hold
  check("<!doctype html>\nv\nv1\nv1.2\nv1.2.3.4\nv1.2.3-rc.1\nv1.2.3-dev.\nv01.2.3\n"
        "v9999999.0.0\n v2.0.0\nv2.0.0 \n", "v0.1.0-dev.1", "");
  check("v1.2.3-dev.11111111111111111111111111111111111111111111111\nv0.3.0", "v0.1.0-dev.1", "v0.3.0");
  check("", "v0.1.0", "");
  check("\n\n\n", "v0.1.0", "");
  printf(failures ? "%d failed\n" : "all passed\n", failures);
  return failures != 0;
}
