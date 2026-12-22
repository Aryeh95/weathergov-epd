// Desktop check that logged addresses do not tell where a display is
// (platformio/include/log_privacy.h).
// CI builds and runs it: .github/workflows/build.yaml.
#include <cstdio>

#include "log_privacy.h"

static int failures = 0;

static void check(const std::string &url, const std::string &want)
{
  const std::string got = hideLocation(url);
  if (got != want)
  {
    ++failures;
    printf("FAIL  %s\n  got  %s\n  want %s\n", url.c_str(), got.c_str(), want.c_str());
  }
}

int main()
{
  const std::string nws = "https://api.weather.gov";
  check(nws + "/points/38.6270,-90.1994", nws + "/points/{hidden}");
  check(nws + "/alerts/active?point=38.6270,-90.1994", nws + "/alerts/active?point={hidden}");
  check(nws + "/gridpoints/LSX/95,74/forecast", nws + "/gridpoints/{hidden}/forecast");
  check(nws + "/gridpoints/LSX/95,74/forecast/hourly", nws + "/gridpoints/{hidden}/forecast/hourly");
  check(nws + "/gridpoints/LSX/95,74", nws + "/gridpoints/{hidden}");
  check("https://api.open-meteo.com/v1/forecast?latitude=38.6270&longitude=-90.1994&timezone=auto",
        "https://api.open-meteo.com/v1/forecast?latitude={hidden}&longitude={hidden}&timezone=auto");
  // the last thing in the address
  check("https://a/b?latitude=38.6270&longitude=-90.1994", "https://a/b?latitude={hidden}&longitude={hidden}");
  check("https://pollen.googleapis.com/v1/forecast:lookup?location.latitude=38.6270"
        "&location.longitude=-90.1994&days=1&key={API key}",
        "https://pollen.googleapis.com/v1/forecast:lookup?location.latitude={hidden}"
        "&location.longitude={hidden}&days=1&key={API key}");
  check("https://www.airnowapi.org/aq/data/?format=application/json&BBOX=-90.4994,38.3270,-89.8994,38.9270"
        "&dataType=B", "https://www.airnowapi.org/aq/data/?format=application/json&BBOX={hidden}&dataType=B");
  check("https://ims.gov.il/en/forecast_data/2", "https://ims.gov.il/en/forecast_data/{hidden}");
  check("https://ims.gov.il/en/now_analysis/2", "https://ims.gov.il/en/now_analysis/{hidden}");
  // nothing to hide
  for (const char *url : {"https://ims.gov.il/en/warnings", "https://ims.gov.il/en/now_analysis",
                          "https://ims.gov.il/en/locations_info", "", "https://a/latitude"})
  {
    check(url, url);
  }
  printf(failures ? "%d failed\n" : "All passed\n", failures);
  return failures ? 1 : 0;
}
