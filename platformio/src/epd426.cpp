/* Custom 2-pass strict-0V 4-level greyscale SSD1677 driver for the Seeed XIAO
 * EE05's 4.26in GDEQ0426T82 panel (800x480).
 * Copyright (C) 2026
 *
 * Custom LUTs adapted from open-x4-epaper/community-sdk for GDEQ0426T82.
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

#include "config.h"

#if defined(DISP_4G_426) && !defined(DISP_426_ON_E6) && defined(ESP32)

#include "epd426.h"
#include "epd426_frame.h"
#include "diag.h"
#include "display_utils.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <SPI.h>
#include <GxEPD2_4G.h>
#include <esp_heap_caps.h>

#include <cstring>
#include <vector>

namespace
{

const size_t kBwBytes = (Epd426::WIDTH * Epd426::HEIGHT) / 8; // 48,000
const SPISettings kSpiSettings(16000000, MSBFIRST, SPI_MODE0);

const char *const kFramePath = "/last426.bin";
const char *const kFrameTmp  = "/last426.tmp";

// Custom SSD1677 greyscale LUT (12 fast frames, ~150 ms) for GDEQ0426T82.
// Measured via flatbed scan against panel white (rel L*):
//   0: K  (L0, base Black) : L* =  22.6
//   1: DG (L3, from Black) : L* =  43.3
//   2: LG (L1, from White) : L* =  77.8
//   3: W  (L0, base White) : L* = 100.0
const uint8_t kLutGrayscale[112] PROGMEM = {
  // L0 (0,0) untouched black/white -> strict 0 V
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  // L1 (0,1) Light Grey from White (01 = VSH1, 7 pulses)
  0x54, 0x54, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  // L2 (1,0) Mid Grey from Black (10 = VSL, 9 pulses)
  0xAA, 0xA0, 0xA8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  // L3 (1,1) Dark Grey from Black (10 = VSL, 6 pulses)
  0xA2, 0x22, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  // L4 (VCOM)
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,

  // TP/RP groups (12 fast frames total)
  0x01, 0x01, 0x01, 0x01, 0x00,
  0x01, 0x01, 0x01, 0x01, 0x00,
  0x01, 0x01, 0x01, 0x01, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,

  // Frame rate
  0x8F, 0x8F, 0x8F, 0x8F, 0x8F,

  // Voltages: VGH, VSH1, VSH2, VSL, VCOM
  0x17, 0x41, 0xA8, 0x32, 0x30,
  0x00, 0x00,
};

// Strict-0V full-saturation B&W partial LUT for Pass 1 (56 fast frames, ~550 ms).
// Unlike factory OTP Mode 2 (0x3C), L0 (0,0) and L3 (1,1) are strictly 0x00 (0 V),
// so unchanged pixels never drift while every changed pixel is driven all the way
// to full Black or full White before Pass 2 overlays DG/LG from a saturated rail.
const uint8_t kLutPartialBW[112] PROGMEM = {
  // L0 (0,0) untouched -> strict 0 V
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  // L1 (0,1) drive to full White (2 frames VSH1 pre-shake + 54 frames VSL)
  0x6A, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0x00, 0x00, 0x00,
  // L2 (1,0) drive to full Black (2 frames VSL pre-shake + 54 frames VSH1)
  0x95, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x00, 0x00, 0x00,
  // L3 (1,1) untouched -> strict 0 V
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  // L4 (VCOM)
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,

  // TP/RP groups (56 fast frames total)
  0x02, 0x02, 0x02, 0x02, 0x00,
  0x02, 0x02, 0x02, 0x02, 0x00,
  0x02, 0x02, 0x02, 0x02, 0x00,
  0x02, 0x02, 0x02, 0x02, 0x00,
  0x02, 0x02, 0x02, 0x02, 0x00,
  0x02, 0x02, 0x02, 0x02, 0x00,
  0x02, 0x02, 0x02, 0x02, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00,

  // Frame rate
  0x8F, 0x8F, 0x8F, 0x8F, 0x8F,

  // Voltages: VGH, VSH1, VSH2, VSL, VCOM (identical rail to kLutGrayscale)
  0x17, 0x41, 0xA8, 0x32, 0x30,
  0x00, 0x00,
};

inline void levelToBits(uint8_t lvl, bool &bw, bool &lsb, bool &msb)
{
  switch (lvl)
  {
  case 0: bw = false; lsb = false; msb = false; break; // K  (L0, Black base)
  case 1: bw = false; lsb = true;  msb = true;  break; // DG (L3, from Black)
  case 2: bw = true;  lsb = true;  msb = false; break; // LG (L1, from White)
  default: bw = true; lsb = false; msb = false; break; // W  (L0, White base)
  }
}

} // namespace

Epd426::Epd426(uint8_t cs, uint8_t dc, uint8_t rst, uint8_t busy)
  : Adafruit_GFX(WIDTH, HEIGHT), _cs(cs), _dc(dc), _rst(rst), _busy(busy)
{}

uint8_t Epd426::levelOf(uint16_t color)
{
  if (color == GxEPD_BLACK)     return 0;
  if (color == GxEPD_WHITE)     return 3;
  if (color == GxEPD_DARKGREY)  return 1;
  if (color == GxEPD_LIGHTGREY) return 2;
  const uint32_t b = uint32_t(color & 0xF800)
                   + (uint32_t(color & 0x07E0) << 5)
                   + (uint32_t(color & 0x001F) << 11);
  return static_cast<uint8_t>((b - 1) / 0xC000ul);
}

bool Epd426::ensureBuffers()
{
  auto alloc = [](uint8_t *&p, size_t n) {
    if (!p)
    {
      p = static_cast<uint8_t *>(heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
      if (!p)
      {
        p = static_cast<uint8_t *>(malloc(n));
      }
    }
  };
  alloc(_frame,  Epd426Frame::PIXELS);
  alloc(_prev,   Epd426Frame::PIXELS);
  alloc(_planeA, kBwBytes);
  alloc(_planeB, kBwBytes);
  return _frame && _prev && _planeA && _planeB;
}

void Epd426::init()
{
  ensureBuffers();
  pinMode(_cs, OUTPUT);
  digitalWrite(_cs, HIGH);
  pinMode(_dc, OUTPUT);
  digitalWrite(_dc, HIGH);
  pinMode(_rst, OUTPUT);
  digitalWrite(_rst, HIGH);
  pinMode(_busy, INPUT);
}

void Epd426::setRotation(uint8_t r)
{
  _rot = r & 3;
  Adafruit_GFX::setRotation(0); // logical canvas is always 800x480 landscape
}

void Epd426::firstPage()
{
  if (ensureBuffers())
  {
    memset(_frame, 3, Epd426Frame::PIXELS); // white
  }
}

void Epd426::fillScreen(uint16_t color)
{
  if (_frame)
  {
    memset(_frame, levelOf(color), Epd426Frame::PIXELS);
  }
}

void Epd426::drawPixel(int16_t x, int16_t y, uint16_t color)
{
  if (!_frame || x < 0 || y < 0 || x >= WIDTH || y >= HEIGHT)
  {
    return;
  }
  _frame[static_cast<size_t>(y) * WIDTH + static_cast<size_t>(x)] = levelOf(color);
}

void Epd426::drawInvertedBitmap(int16_t x, int16_t y, const uint8_t *bitmap,
                                int16_t w, int16_t h, uint16_t color)
{
  if (!_frame || !bitmap)
  {
    return;
  }
  const uint8_t lvl = levelOf(color);
  const int16_t byteWidth = (w + 7) / 8;
  for (int16_t j = 0; j < h; ++j)
  {
    const int16_t py = y + j;
    if (py < 0 || py >= HEIGHT)
    {
      continue;
    }
    uint8_t *row = _frame + static_cast<size_t>(py) * WIDTH;
    for (int16_t i = 0; i < w; ++i)
    {
      const int16_t px = x + i;
      if (px < 0 || px >= WIDTH)
      {
        continue;
      }
      if (!(pgm_read_byte(&bitmap[j * byteWidth + i / 8]) & (0x80 >> (i & 7))))
      {
        row[px] = lvl;
      }
    }
  }
}

bool Epd426::waitBusy(uint32_t timeoutMs, bool allowLightSleep)
{
  delay(1);
  if (allowLightSleep)
  {
    const int16_t holdPins[] = {
      static_cast<int16_t>(PIN_EPD_PWR),
      static_cast<int16_t>(_cs),
      static_cast<int16_t>(_dc),
      static_cast<int16_t>(_rst),
    };
    const bool ok = waitBusyLightSleep(_busy, HIGH, timeoutMs, holdPins,
                                       sizeof(holdPins) / sizeof(holdPins[0]));
    if (!ok)
    {
      Serial.println("[epd426] BUSY timeout");
    }
    return ok;
  }
  const unsigned long t0 = millis();
  while (digitalRead(_busy) == HIGH)
  {
    if (millis() - t0 > timeoutMs)
    {
      Serial.println("[epd426] BUSY timeout");
      return false;
    }
    delay(1);
  }
  return true;
}

void Epd426::cmd(uint8_t c)
{
  SPI.beginTransaction(kSpiSettings);
  digitalWrite(_dc, LOW);
  digitalWrite(_cs, LOW);
  SPI.transfer(c);
  digitalWrite(_cs, HIGH);
  digitalWrite(_dc, HIGH);
  SPI.endTransaction();
}

void Epd426::data(uint8_t d)
{
  SPI.beginTransaction(kSpiSettings);
  digitalWrite(_dc, HIGH);
  digitalWrite(_cs, LOW);
  SPI.transfer(d);
  digitalWrite(_cs, HIGH);
  SPI.endTransaction();
}

void Epd426::writeRam(uint8_t ramCmd, const uint8_t *buf, size_t len)
{
  SPI.beginTransaction(kSpiSettings);
  digitalWrite(_dc, LOW);
  digitalWrite(_cs, LOW);
  SPI.transfer(ramCmd);
  digitalWrite(_dc, HIGH);
  SPI.writeBytes(buf, static_cast<uint32_t>(len));
  digitalWrite(_cs, HIGH);
  SPI.endTransaction();
}

void Epd426::setFullRamArea()
{
  cmd(0x11); // X increment, Y decrement (GDEQ0426T82 gate order)
  data(0x01);
  cmd(0x44);
  data(0x00);
  data(0x00);
  data((WIDTH - 1) & 0xFF);
  data((WIDTH - 1) >> 8);
  cmd(0x45);
  data((HEIGHT - 1) & 0xFF);
  data((HEIGHT - 1) >> 8);
  data(0x00);
  data(0x00);
  cmd(0x4E);
  data(0x00);
  data(0x00);
  cmd(0x4F);
  data((HEIGHT - 1) & 0xFF);
  data((HEIGHT - 1) >> 8);
}

void Epd426::loadCustomLut(const uint8_t *lut)
{
  SPI.beginTransaction(kSpiSettings);
  digitalWrite(_dc, LOW);
  digitalWrite(_cs, LOW);
  SPI.transfer(0x32);
  digitalWrite(_dc, HIGH);
  for (int i = 0; i < 105; ++i)
  {
    SPI.transfer(pgm_read_byte(&lut[i]));
  }
  digitalWrite(_cs, HIGH);
  SPI.endTransaction();

  cmd(0x03); // VGH
  data(pgm_read_byte(&lut[105]));
  cmd(0x04); // VSH1, VSH2, VSL
  data(pgm_read_byte(&lut[106]));
  data(pgm_read_byte(&lut[107]));
  data(pgm_read_byte(&lut[108]));
  cmd(0x2C); // VCOM
  data(pgm_read_byte(&lut[109]));
}

bool Epd426::wakeAndInit(uint8_t borderVal)
{
  digitalWrite(_rst, HIGH);
  delay(2);
  digitalWrite(_rst, LOW);
  delay(10);
  digitalWrite(_rst, HIGH);
  delay(10);

  cmd(0x12); // SWRESET
  delay(10);
  bool ok = waitBusy(3000, false);

  cmd(0x0C); // Booster soft start
  data(0xAE);
  data(0xC7);
  data(0xC3);
  data(0xC0);
  data(0x80);

  cmd(0x01); // Driver output control
  data((HEIGHT - 1) & 0xFF);
  data((HEIGHT - 1) >> 8);
  data(0x02);

  cmd(0x3C); // Border waveform (0x80 = Hi-Z floating for flashless updates)
  data(borderVal);

  cmd(0x18); // Internal temperature sensor
  data(0x80);

  setFullRamArea();
  return ok;
}

bool Epd426::cleanWipe()
{
  bool ok = wakeAndInit(0x01);
  if (!ok)
  {
    return false;
  }

  // Full Black flash, then full White flash (OTP Mode 1, 0xF7)
  memset(_planeA, 0x00, kBwBytes);
  setFullRamArea();
  writeRam(0x26, _planeA, kBwBytes);
  writeRam(0x24, _planeA, kBwBytes);
  cmd(0x21);
  data(0x00);
  data(0x00);
  cmd(0x22);
  data(0xF7);
  cmd(0x20);
  ok = waitBusy(6000, true) && ok;

  if (ok)
  {
    memset(_planeA, 0xFF, kBwBytes);
    setFullRamArea();
    writeRam(0x26, _planeA, kBwBytes);
    writeRam(0x24, _planeA, kBwBytes);
    cmd(0x21);
    data(0x00);
    data(0x00);
    cmd(0x22);
    data(0xF7);
    cmd(0x20);
    ok = waitBusy(6000, true) && ok;
  }
  return ok;
}

bool Epd426::powerOffAndSleep()
{
  cmd(0x22);
  data(0x83);
  cmd(0x20);
  const bool ok = waitBusy(3000, false);
  cmd(0x10); // Deep sleep
  data(0x01);
  return ok;
}

bool Epd426::loadPrevFrame(uint8_t &fastCount)
{
  if (!LittleFS.begin(false))
  {
    return false;
  }
  File f = LittleFS.open(kFramePath, "r");
  if (!f)
  {
    return false;
  }
  const size_t sz = f.size();
  if (sz < sizeof(Epd426Frame::Header) || sz > Epd426Frame::PACKED_BYTES + 2048)
  {
    f.close();
    return false;
  }
  std::vector<uint8_t> raw(sz);
  const size_t got = f.read(raw.data(), sz);
  f.close();
  if (got != sz)
  {
    return false;
  }
  return Epd426Frame::decode(raw.data(), raw.size(), _rot, _prev, fastCount);
}

void Epd426::savePrevFrame(uint8_t fastCount)
{
  if (!LittleFS.begin(false))
  {
    return;
  }
  std::vector<uint8_t> encoded;
  Epd426Frame::encode(_frame, _rot, fastCount, encoded);
  File f = LittleFS.open(kFrameTmp, "w");
  if (!f)
  {
    Serial.println("[epd426] failed to open temp frame file");
    return;
  }
  const size_t wrote = f.write(encoded.data(), encoded.size());
  f.close();
  if (wrote != encoded.size())
  {
    LittleFS.remove(kFrameTmp);
    Serial.println("[epd426] short write saving frame");
    return;
  }
  LittleFS.remove(kFramePath);
  if (!LittleFS.rename(kFrameTmp, kFramePath))
  {
    LittleFS.remove(kFrameTmp);
    Serial.println("[epd426] failed to rename frame file");
    return;
  }
  Serial.printf("[epd426] saved frame (%u B, fast=%u/%u)\n",
                static_cast<unsigned>(encoded.size()),
                static_cast<unsigned>(fastCount),
                static_cast<unsigned>(CLEAN_EVERY));
}

void Epd426::forgetPrevFrame()
{
  if (LittleFS.begin(false))
  {
    LittleFS.remove(kFramePath);
    LittleFS.remove(kFrameTmp);
  }
}

bool Epd426::nextPage()
{
  if (!ensureBuffers())
  {
    Serial.println("[epd426] PSRAM/heap allocation failed");
    return false;
  }

  uint8_t prevFastCount = 0;
  bool clean = _forceClean;
  _forceClean = false;

  if (!clean)
  {
    if (!loadPrevFrame(prevFastCount))
    {
      clean = true;
    }
    else if (prevFastCount >= CLEAN_EVERY)
    {
      Serial.printf("[epd426] scheduled clean scrub (%u fast updates)\n",
                    static_cast<unsigned>(prevFastCount));
      clean = true;
    }
  }

  if (clean)
  {
    memset(_prev, 3, Epd426Frame::PIXELS); // glass will be wiped to White
  }

  const bool flip = (_rot == 2);
  bool anyNewGray = false;
  size_t changedPx = 0;

  // Quick pre-scan on fast updates so an identical frame skips powering up the panel.
  if (!clean)
  {
    for (size_t i = 0; i < Epd426Frame::PIXELS; ++i)
    {
      if (_frame[i] != _prev[i])
      {
        changedPx = 1;
        break;
      }
    }
    if (changedPx == 0)
    {
      Serial.println("[epd426] unchanged frame, skipping refresh");
      return false;
    }
  }

  const unsigned long t0 = millis();
  bool ok = true;

  if (clean)
  {
    ok = cleanWipe();
  }

  // Pass 1 prep: drive EVERY changed pixel to 100% full Black or 100% full White;
  // keep every unchanged pixel at (0,0) = L0 = strict 0 V.
  changedPx = 0;
  for (int ny = 0; ny < HEIGHT; ++ny)
  {
    const int cy = flip ? (HEIGHT - 1 - ny) : ny;
    const size_t rowByte = static_cast<size_t>(ny) * (WIDTH / 8);
    const size_t rowOff  = static_cast<size_t>(cy) * WIDTH;
    for (int bx = 0; bx < WIDTH / 8; ++bx)
    {
      uint8_t redB = 0, bwB = 0;
      const int nxBase = bx * 8;
      for (int bit = 0; bit < 8; ++bit)
      {
        const int nx = nxBase + bit;
        const int cx = flip ? (WIDTH - 1 - nx) : nx;
        const uint8_t oldL = _prev[rowOff + cx];
        const uint8_t newL = _frame[rowOff + cx];

        bool rBit = false, bBit = false; // (0,0) = strict 0 V
        if (newL != oldL)
        {
          ++changedPx;
          bool newBw, newLsb, newMsb;
          levelToBits(newL, newBw, newLsb, newMsb);
          if (newBw)
          {
            rBit = false;
            bBit = true;  // L1 -> 100% full White
          }
          else
          {
            rBit = true;
            bBit = false; // L2 -> 100% full Black
          }
          if (newLsb || newMsb)
          {
            anyNewGray = true;
          }
        }
        redB = static_cast<uint8_t>((redB << 1) | (rBit ? 1 : 0));
        bwB  = static_cast<uint8_t>((bwB  << 1) | (bBit ? 1 : 0));
      }
      _planeA[rowByte + bx] = redB;
      _planeB[rowByte + bx] = bwB;
    }
  }

  // Wake with floating border (0x80) and power on clock + analog rails once
  if (ok && changedPx > 0)
  {
    ok = wakeAndInit(0x80);
    if (ok)
    {
      cmd(0x22);
      data(0xC0);
      cmd(0x20);
      ok = waitBusy(3000, false) && ok;
    }
  }

  // Pass 1: Strict-0V full-saturation B&W base pass on changed pixels only
  if (ok && changedPx > 0)
  {
    setFullRamArea();
    writeRam(0x26, _planeA, kBwBytes);
    writeRam(0x24, _planeB, kBwBytes);
    loadCustomLut(kLutPartialBW);
    cmd(0x21);
    data(0x00);
    data(0x00);
    cmd(0x22);
    data(0x0C);
    cmd(0x20);
    ok = waitBusy(4000, true) && ok;
  }

  // Pass 2: Overlay DG / LG ONLY on changed grey pixels from saturated B/W rail
  if (ok && anyNewGray)
  {
    for (int ny = 0; ny < HEIGHT; ++ny)
    {
      const int cy = flip ? (HEIGHT - 1 - ny) : ny;
      const size_t rowByte = static_cast<size_t>(ny) * (WIDTH / 8);
      const size_t rowOff  = static_cast<size_t>(cy) * WIDTH;
      for (int bx = 0; bx < WIDTH / 8; ++bx)
      {
        uint8_t msbB = 0, lsbB = 0;
        const int nxBase = bx * 8;
        for (int bit = 0; bit < 8; ++bit)
        {
          const int nx = nxBase + bit;
          const int cx = flip ? (WIDTH - 1 - nx) : nx;
          const uint8_t oldL = _prev[rowOff + cx];
          const uint8_t newL = _frame[rowOff + cx];
          bool bwUnused = false, lsb = false, msb = false;
          if (newL != oldL)
          {
            levelToBits(newL, bwUnused, lsb, msb);
          }
          msbB = static_cast<uint8_t>((msbB << 1) | (msb ? 1 : 0));
          lsbB = static_cast<uint8_t>((lsbB << 1) | (lsb ? 1 : 0));
        }
        _planeA[rowByte + bx] = msbB; // 0x26 RED = MSB
        _planeB[rowByte + bx] = lsbB; // 0x24 BW  = LSB
      }
    }
    setFullRamArea();
    writeRam(0x26, _planeA, kBwBytes);
    writeRam(0x24, _planeB, kBwBytes);
    loadCustomLut(kLutGrayscale);
    cmd(0x21);
    data(0x00);
    data(0x00);
    cmd(0x22);
    data(0x0C);
    cmd(0x20);
    ok = waitBusy(4000, true) && ok;
  }

  if (changedPx > 0)
  {
    ok = powerOffAndSleep() && ok;
  }
  else if (clean && ok)
  {
    cmd(0x10); // cleanWipe()'s 0xF7 already powered off analog/clock
    data(0x01);
  }

  const uint32_t elapsedMs = static_cast<uint32_t>(millis() - t0);
  refreshNote(elapsedMs, !ok);

  if (!ok)
  {
    forgetPrevFrame();
    Serial.printf("[epd426] refresh failed after %lu ms; cleared saved frame\n",
                  static_cast<unsigned long>(elapsedMs));
    return false;
  }

  const uint8_t nextFastCount = clean ? 0 : static_cast<uint8_t>(prevFastCount + 1);
  savePrevFrame(nextFastCount);
  Serial.printf("[epd426] %s (%lu ms, %u px, gray=%d)\n",
                clean ? "clean + 4G" : "fast 4G",
                static_cast<unsigned long>(elapsedMs),
                static_cast<unsigned>(changedPx),
                anyNewGray ? 1 : 0);
  return false; // single-pass framebuffer: done!
}

void Epd426::hibernate()
{
  // nextPage() already puts SSD1677 into deep sleep (0x10 0x01) before returning.
}

#endif // DISP_4G_426 && !DISP_426_ON_E6 && ESP32
