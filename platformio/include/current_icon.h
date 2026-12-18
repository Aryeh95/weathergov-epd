#pragma once
#include "current_art.h"

namespace CurrentArt {
// Day/night detail is useful for intermittent precipitation. Under dense
// cloud use the plain variant. These choices only affect the large icon.
inline Icon selectIcon(int id, bool day, bool cloudy, bool windy)
{
  auto sky = [=](Icon plain, Icon sun, Icon moon) {
    return cloudy ? plain : day ? sun : moon;
  };
  switch (id)
  {
    case 800: return windy ? StrongWind : day ? ClearDay : ClearNight;
    case 801: return windy ? StrongWind : day ? MostlyClearDay : MostlyClearNight;
    case 802: return windy ? Squalls : day ? PartlyCloudyDay : PartlyCloudyNight;
    case 803: return windy ? Squalls : day ? MostlyCloudyDay : MostlyCloudyNight;
    case 804: return windy ? Squalls : Overcast;
    case 230: case 231: case 232:
      return sky(StormShowers, StormShowersDay, StormShowersNight);
    case 511: return sky(FreezingRain, FreezingRainDay, FreezingRainNight);
    case 520: case 521: case 531:
      return sky(Showers, ShowersDay, ShowersNight);
    case 502: case 503: case 504: case 522:
      return sky(HeavyRain, HeavyRainDay, HeavyRainNight);
    case 611: case 612: case 613:
      return sky(Sleet, SleetDay, SleetNight);
    case 615: case 616:
      return sky(RainAndSnow, RainAndSnowDay, RainAndSnowNight);
    case 711: return Smoke;
    case 721: return sky(Haze, HazeDay, HazeNight);
    case 731: case 751: return Sandstorm;
    case 761: return Dust;
    case 762: return VolcanicAsh;
    case 771: return Squalls;
    case 781: return Tornado;
  }
  if (id >= 200 && id < 300)
    return sky(Thunderstorm, ThunderstormDay, ThunderstormNight);
  if (id >= 300 && id < 400) return sky(Drizzle, DrizzleDay, DrizzleNight);
  if (id >= 500 && id < 600)
    return windy ? sky(WindyRain, WindyRainDay, WindyRainNight)
                 : sky(Rain, RainDay, RainNight);
  if (id >= 600 && id < 700)
    return windy ? sky(BlowingSnow, BlowingSnowDay, BlowingSnowNight)
                 : sky(Snow, SnowDay, SnowNight);
  if (id >= 700 && id < 800) return sky(FogAndMist, FogAndMistDay, FogAndMistNight);
  if (id >= 800 && id < 900) return Cloudy;
  return Unavailable;
}
} // namespace CurrentArt
