/* Custom 2-pass strict-0V 4-level greyscale SSD1677 driver for the Seeed XIAO
 * EE05's 4.26in GDEQ0426T82 panel (800x480).
 * Copyright (C) 2026
 *
 * Custom LUTs adapted from open-x4-epaper/community-sdk for GDEQ0426T82
 * (MIT, see epd426_waves.h).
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
#include "epd426_waves.h"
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

// A pass over sooner than this never ran: BUSY did not rise. (Measured: about
// 300, 291 and 62 ms and, each of the clean's two, 3.8 s.)
const uint32_t kNudgeMinMs = 100;
const uint32_t kPass1MinMs = 100;
const uint32_t kPass2MinMs = 20;
const uint32_t kWipeMinMs  = 300;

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

bool Epd426::runPass(uint8_t sequence, uint32_t minMs, uint32_t timeoutMs)
{
  cmd(0x21);
  data(0x00);
  data(0x00);
  cmd(0x22);
  data(sequence);
  cmd(0x20);
  const unsigned long t0 = millis();
  const bool ok = waitBusy(timeoutMs, true);
  const uint32_t ms = static_cast<uint32_t>(millis() - t0);
  if (ok && ms < minMs)
  {
    Serial.printf("[epd426] pass over in %lu ms: the panel did not start\n",
                  static_cast<unsigned long>(ms));
    _noStart = true;
    return false;
  }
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
  ok = runPass(0xF7, kWipeMinMs, 6000);

  if (ok)
  {
    memset(_planeA, 0xFF, kBwBytes);
    setFullRamArea();
    writeRam(0x26, _planeA, kBwBytes);
    writeRam(0x24, _planeA, kBwBytes);
    ok = runPass(0xF7, kWipeMinMs, 6000);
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
    for (const char *path : {kFramePath, kFrameTmp})
    {
      if (LittleFS.exists(path))
      {
        LittleFS.remove(path);
      }
    }
  }
}

// Marks (in _prev, above the level) the pixels to drive for the sake of an even
// tone: see Epd426Waves::Mark. On an update as large as a page turn the light grey
// that stays is drawn again too, to match the new light grey around it.
void Epd426::markPixels()
{
  using namespace Epd426Waves;
  size_t changed = 0;
  for (size_t i = 0; i < Epd426Frame::PIXELS; ++i)
  {
    changed += _frame[i] != _prev[i];
  }
  const bool page = changed >= Epd426Frame::PIXELS / 10;

  for (int y = 0; y < HEIGHT; ++y)
  {
    for (int x = 0; x < WIDTH; ++x)
    {
      const size_t at = static_cast<size_t>(y) * WIDTH + x;
      const uint8_t from = _prev[at] & 3, to = _frame[at];
      if (to == 2 && (from == 3 || (from == 2 && page)))
      {
        _prev[at] |= MARK_FULL << 2;
      }
      if ((from < 2) == (to < 2))
      {
        continue;
      }
      for (int ny = max(0, y - 1); ny <= min(HEIGHT - 1, y + 1); ++ny)
      {
        for (int nx = max(0, x - 1); nx <= min(WIDTH - 1, x + 1); ++nx)
        {
          const size_t n = static_cast<size_t>(ny) * WIDTH + nx;
          const uint8_t level = _frame[n];
          if ((_prev[n] & 3) != level)
          {
            continue;
          }
          if (level == 2)
          {
            _prev[n] |= MARK_FULL << 2;
          }
          else if (from < 2 && level != 1)
          {
            _prev[n] |= MARK_RIM << 2;
          }
        }
      }
    }
  }

  // the white pixels of a checker, once it is known which of its greys are driven
  for (int y = 0; y < HEIGHT; ++y)
  {
    for (int x = 0; x < WIDTH; ++x)
    {
      const size_t at = static_cast<size_t>(y) * WIDTH + x;
      if (_frame[at] != 3 || (_prev[at] & 3) != 3)
      {
        continue;
      }
      const auto driven = [this](size_t n)
      {
        return _frame[n] == 2 && ((_prev[n] & 3) < 2 || (_prev[n] >> 2) & MARK_FULL);
      };
      // two of them, so that the white around a grey area is left alone
      const int greys = (x > 0 && driven(at - 1)) + (x < WIDTH - 1 && driven(at + 1)) +
                        (y > 0 && driven(at - WIDTH)) +
                        (y < HEIGHT - 1 && driven(at + WIDTH));
      if (greys >= 2)
      {
        _prev[at] |= MARK_FULL << 2;
      }
    }
  }
}

void Epd426::buildPlanes(uint8_t (*rowOf)(uint8_t from, uint8_t to, uint8_t mark))
{
  uint8_t rows[64]; // by (mark, old level, new level), see markPixels()
  for (uint8_t k = 0; k < 64; ++k)
  {
    rows[k] = rowOf((k >> 2) & 3, k & 3, k >> 4);
  }
  // upside down (rotation 2) is the same pixels from the last to the first
  const bool flip = (_rot == 2);
  const int step = flip ? -1 : 1;
  const uint8_t *from = _prev + (flip ? Epd426Frame::PIXELS - 1 : 0);
  const uint8_t *to = _frame + (flip ? Epd426Frame::PIXELS - 1 : 0);
  for (size_t at = 0; at < kBwBytes; ++at)
  {
    uint32_t a = 0, b = 0;
    for (int bit = 0; bit < 8; ++bit, from += step, to += step)
    {
      const uint8_t row = rows[((*from & 15) << 2) | (*to & 3)];
      a = (a << 1) | (row >> 1);
      b = (b << 1) | (row & 1);
    }
    _planeA[at] = static_cast<uint8_t>(a); // 0x26
    _planeB[at] = static_cast<uint8_t>(b); // 0x24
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
  _noStart = false;

  // From here the glass changes: a reset partway, or a frame that cannot be
  // stored, must not leave the old one behind to compare the next with.
  forgetPrevFrame();

  if (clean)
  {
    ok = cleanWipe();
  }

  // The pixels that change are taken to black or white, the ones already on that
  // side by way of a nudge off it, and Pass 2 makes the greys from there. The
  // pixels at the rim of a change go along; every other one stays at (0,0) = L0
  // = strict 0 V throughout.
  markPixels();
  size_t changes[64] = {}; // pixels by (mark, old level, new level)
  for (size_t i = 0; i < Epd426Frame::PIXELS; ++i)
  {
    ++changes[((_prev[i] & 15) << 2) | (_frame[i] & 3)];
  }
  changedPx = 0;
  bool nudge = false, pass1 = false, pass2 = false;
  for (uint8_t k = 0; k < 64; ++k)
  {
    if (changes[k] != 0)
    {
      const uint8_t from = (k >> 2) & 3, to = k & 3;
      const uint8_t mark = k >> 4;
      changedPx += from != to ? changes[k] : 0;
      nudge = nudge || Epd426Waves::nudgeRow(from, to, mark) != 0;
      pass1 = pass1 || Epd426Waves::passOneRow(from, to, mark) != 0;
      pass2 = pass2 || Epd426Waves::passTwoRow(from, to, mark) != 0;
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

  if (ok && nudge)
  {
    buildPlanes(Epd426Waves::nudgeRow);
    setFullRamArea();
    writeRam(0x26, _planeA, kBwBytes);
    writeRam(0x24, _planeB, kBwBytes);
    loadCustomLut(Epd426Waves::kLutNudge);
    ok = runPass(0x0C, kNudgeMinMs, 4000);
  }

  // Pass 1: Strict-0V full-saturation B&W base pass
  if (ok && pass1)
  {
    buildPlanes(Epd426Waves::passOneRow);
    setFullRamArea();
    writeRam(0x26, _planeA, kBwBytes);
    writeRam(0x24, _planeB, kBwBytes);
    loadCustomLut(Epd426Waves::kLutPartialBW);
    ok = runPass(0x0C, kPass1MinMs, 4000);
  }

  // Pass 2: Overlay DG / LG from the saturated B/W rail
  if (ok && pass2)
  {
    buildPlanes(Epd426Waves::passTwoRow);
    setFullRamArea();
    writeRam(0x26, _planeA, kBwBytes);
    writeRam(0x24, _planeB, kBwBytes);
    loadCustomLut(Epd426Waves::kLutGrayscale);
    ok = runPass(0x0C, kPass2MinMs, 4000);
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
  // by the passes, not the clock: a grey-only update is over in less than
  // REFRESH_MIN_MS
  refreshReport(ok ? REFRESH_OK : _noStart ? REFRESH_NOSTART : REFRESH_STUCK);
  refreshNote(elapsedMs, !ok);

  if (!ok)
  {
    Serial.printf("[epd426] refresh failed after %lu ms; a clean one next time\n",
                  static_cast<unsigned long>(elapsedMs));
    return false;
  }

  const uint8_t nextFastCount = clean ? 0 : static_cast<uint8_t>(prevFastCount + 1);
  savePrevFrame(nextFastCount);
  Serial.printf("[epd426] %s (%lu ms, %u px, gray=%d)\n",
                clean ? "clean + 4G" : "fast 4G",
                static_cast<unsigned long>(elapsedMs),
                static_cast<unsigned>(changedPx),
                pass2 ? 1 : 0);
  return false; // single-pass framebuffer: done!
}

void Epd426::hibernate()
{
  // nextPage() already puts SSD1677 into deep sleep (0x10 0x01) before returning.
}

#endif // DISP_4G_426 && !DISP_426_ON_E6 && ESP32
