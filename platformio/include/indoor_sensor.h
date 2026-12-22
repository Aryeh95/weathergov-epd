/* The indoor temperature and humidity sensor.
 *
 * SENSOR_AUTO (config.h), the DIY build's default, finds which of a BME280,
 * BME680 and SHT4x is wired; the other SENSOR_ macros look for that one
 * only.
 */
#ifndef __INDOOR_SENSOR_H__
#define __INDOOR_SENSOR_H__

#include <Arduino.h>

/* Powers the sensor, reads it and lets go of it. Celsius and percent, NAN
 * where there is none or it does not answer. Returns what to tell in the
 * status bar: "BME280 Not found" for one that should be there, else "".
 */
String readIndoorSensor(float &temperature, float &humidity);

/* The one last found ("SHT4x"), "none", or "" before the first reading since
 * the power came on.
 */
const char *indoorSensorName();

#endif
