/* The indoor temperature and humidity sensor (indoor_sensor.h).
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

#include "indoor_sensor.h"
#include <cmath>
#include <Wire.h>
#include "_locale.h"
#include "config.h"

#if defined(SENSOR_AUTO) || defined(SENSOR_BME280)
  #include <Adafruit_BME280.h>
#endif
#if defined(SENSOR_AUTO) || defined(SENSOR_BME680)
  #include <Adafruit_BME680.h>
#endif
#if defined(SENSOR_AUTO) || defined(SENSOR_SHT4X)
  #include <Adafruit_SHT4x.h>
#endif

enum Sensor : uint8_t { UNTRIED, NONE, BME280, BME680, SHT4X };
static const char *const NAMES[] = {"", "none", "BME280", "BME680", "SHT4x"};

/* The one last found. It lives through deep sleep but not a loss of power,
 * so a sensor that stops answering is reported, and one taken off for good
 * is forgotten at the next power-up.
 */
RTC_DATA_ATTR static uint8_t s_found = UNTRIED;

const char *indoorSensorName() { return NAMES[s_found]; }

#if !defined(SENSOR_NONE)

#if defined(SENSOR_AUTO) || defined(SENSOR_BME280) || defined(SENSOR_BME680)
/* The address where a Bosch sensor with this chip id answers, else 0. Both
 * kinds answer at 0x76 or 0x77 and tell what they are in the same register.
 */
static uint8_t boschAt(TwoWire &wire, uint8_t chipId)
{
  for (const uint8_t address : {0x76, 0x77})
  {
    wire.beginTransmission(address);
    wire.write(0xD0);
    if (wire.endTransmission() == 0 && wire.requestFrom(address, uint8_t{1}) == 1
        && wire.read() == chipId)
    {
      return address;
    }
  }
  return 0;
}

template <typename Bme>
static void readBme(Bme &bme, float &temperature, float &humidity)
{
  temperature = bme.readTemperature(); // Celsius
  humidity = bme.readHumidity();       // %
}
#endif

// Looks for the sensors this build knows; reads the one that answers.
static Sensor findAndRead(TwoWire &wire, float &temperature, float &humidity)
{
#if defined(SENSOR_AUTO) || defined(SENSOR_BME280)
  if (const uint8_t address = boschAt(wire, 0x60))
  {
    Adafruit_BME280 bme;
    if (bme.begin(address, &wire))
    {
      readBme(bme, temperature, humidity);
      return BME280;
    }
  }
#endif
#if defined(SENSOR_AUTO) || defined(SENSOR_BME680)
  if (const uint8_t address = boschAt(wire, 0x61))
  {
    Adafruit_BME680 bme(&wire);
    if (bme.begin(address))
    {
      readBme(bme, temperature, humidity);
      return BME680;
    }
  }
#endif
#if defined(SENSOR_AUTO) || defined(SENSOR_SHT4X)
  Adafruit_SHT4x sht4;
  if (sht4.begin(&wire))
  {
    sht4.setPrecision(SHT4X_HIGH_PRECISION);
    sht4.setHeater(SHT4X_NO_HEATER);
    sensors_event_t humEvent, tempEvent;
    // up to three tries: a sensor on long wires (the EE02's, soldered to
    // spare pads) can miss one measurement now and then (2026-10-15)
    for (int attempt = 0; attempt < 3; ++attempt)
    {
      if (sht4.getEvent(&humEvent, &tempEvent))
      {
        temperature = tempEvent.temperature;       // Celsius
        humidity = humEvent.relative_humidity;     // %
        break;
      }
      delay(50);
    }
    return SHT4X;
  }
#endif
  return NONE;
}
#endif

String readIndoorSensor(float &temperature, float &humidity)
{
  temperature = humidity = NAN;
#if defined(SENSOR_NONE)
  s_found = NONE;
  return "";
#else
  if (PIN_BME_PWR != PIN_UNUSED)
  {
    pinMode(PIN_BME_PWR, OUTPUT);
    digitalWrite(PIN_BME_PWR, HIGH);
  }
#if defined(SENSOR_INIT_DELAY_MS) && SENSOR_INIT_DELAY_MS > 0
  delay(SENSOR_INIT_DELAY_MS);
#endif
  TwoWire wire = TwoWire(0);
  wire.begin(PIN_BME_SDA, PIN_BME_SCL, 100000); // 100kHz
  Sensor found = findAndRead(wire, temperature, humidity);
#if defined(SENSOR_AUTO)
  if (found == NONE && s_found != NONE)
  { // some take longer to start; a board known to have none is not kept up
    delay(300);
    found = findAndRead(wire, temperature, humidity);
  }
#endif
  if (PIN_BME_PWR != PIN_UNUSED)
  {
    // let go of the lines before the sensor loses its supply, or it
    // would draw through them
    wire.end();
    if (PIN_BME_PWR != PIN_EPD_PWR)
    { // a supply shared with the panel stays up: the panel is next
      digitalWrite(PIN_BME_PWR, LOW);
    }
  }

  const Sensor before = static_cast<Sensor>(s_found);
  if (found != NONE || before == UNTRIED)
  {
    s_found = found;
  }
  if (found != NONE)
  {
    // (readings are checked again before drawing: "--" for NAN)
    const bool ok = !std::isnan(temperature) && !std::isnan(humidity);
    Serial.println(String("[sensor] ") + NAMES[found] + " "
                   + (ok ? TXT_SUCCESS : TXT_READ_FAILED));
    return ok ? String() : String(NAMES[found]) + " " + TXT_READ_FAILED;
  }
  Serial.println(String("[sensor] ") + TXT_NOT_FOUND);
#if defined(SENSOR_OPTIONAL)
  return ""; // none fitted, which is how the board comes
#elif defined(SENSOR_AUTO)
  // the one that answered before: check its wiring
  return before == UNTRIED || before == NONE
         ? String() : String(NAMES[before]) + " " + TXT_NOT_FOUND;
#elif defined(SENSOR_SHT4X)
  return String("SHT4x ") + TXT_NOT_FOUND;
#else
  return String("BME ") + TXT_NOT_FOUND;
#endif
#endif
}
