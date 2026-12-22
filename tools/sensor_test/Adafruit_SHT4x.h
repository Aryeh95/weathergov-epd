#pragma once
#include "Wire.h"
struct sensors_event_t{float temperature,relative_humidity;};
#define SHT4X_HIGH_PRECISION 0
#define SHT4X_NO_HEATER 0
struct Adafruit_SHT4x{bool begin(TwoWire*){return there(0x44);}void setPrecision(int){}void setHeater(int){}bool getEvent(sensors_event_t*h,sensors_event_t*t){h->relative_humidity=43;t->temperature=23;return !fail;}};
