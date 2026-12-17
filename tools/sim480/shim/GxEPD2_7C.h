/* Stand-in for GxEPD2_7C.h on a PC: the panel class names renderer.h mentions
 * and a display template drawing into HostDisplay. */
#pragma once
#include "HostDisplay.h"
#ifndef SIM480_PANELS
#define SIM480_PANELS
struct SimPanel800
{
  static const uint16_t WIDTH = 800, HEIGHT = 480;
  SimPanel800(int16_t, int16_t, int16_t, int16_t) {}
  void powerOff() {}
  void _writeCommand(uint8_t) {}
  void _writeData(uint8_t) {}
  void _writeData(const uint8_t *, size_t) {}
  void _waitWhileBusy(const char *, uint16_t) {}
  static constexpr uint16_t power_off_time = 0;
  virtual ~SimPanel800() {}
  virtual void refresh(bool = false) {}
  virtual void refresh(int16_t, int16_t, int16_t, int16_t) {}
  void setBusyCallback(void (*)(const void *), const void * = 0) {}
protected:
  uint32_t _busy_timeout = 0;
  int16_t _cs = -1, _dc = -1, _rst = -1, _busy = -1;
  int _busy_level = 0;
  bool _power_is_on = false;
};
struct SimPanel640
{
  static const uint16_t WIDTH = 640, HEIGHT = 384;
  SimPanel640(int16_t, int16_t, int16_t, int16_t) {}
};
typedef SimPanel800 GxEPD2_750_GDEY075T7;
typedef SimPanel800 GxEPD2_750c_GDEY075Z08;
typedef SimPanel800 GxEPD2_730c_GDEY073D46;
typedef SimPanel800 GxEPD2_730c_GDEP073E01;
typedef SimPanel640 GxEPD2_750;
#endif
template <typename GxEPD2_Type, const uint16_t page_height>
class GxEPD2_7C : public HostDisplay
{
public:
  GxEPD2_Type epd2;
  GxEPD2_7C(GxEPD2_Type e) : HostDisplay(GxEPD2_Type::WIDTH, GxEPD2_Type::HEIGHT), epd2(e) {}
};
