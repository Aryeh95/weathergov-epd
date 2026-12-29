/* Flashless 2-pass strict-0V custom-LUT 4-grey driver for the 7.5in GDEY075T7
 * (UC8179) panel on ESP32 (GREYS_75).
 *
 * Part of esp32-weather-epd; GNU General Public License v3 or later.
 */

#include "epd75_fast.h"

#if defined(DISP_BW_V2) && defined(GREYS_75) && defined(ESP32) \
    && !defined(PANEL_GDEQ0426T82)

#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <SPI.h>
#include <esp_heap_caps.h>
#include <algorithm>
#include <cstring>

#include "display_utils.h"
#if defined(G75_GRAPH_TRIAL)
#include "epd75_graph.h"
static bool s_trialNextFlip = false;
void epd75TrialNextFlip() { s_trialNextFlip = true; }
#endif

namespace {

constexpr int kW = 800;
constexpr int kH = 480;
constexpr size_t k2bBytes = (kW * kH) / 4;   // 96,000 bytes (4 px/byte, MSB-first)
constexpr size_t k1bBytes = (kW * kH) / 8;   // 48,000 bytes (8 px/byte, MSB-first)

// GxEPD2_4G 2-bit pixel levels (verified against GxEPD2_4G_4G.h):
//   0 = Black (K), 1 = Dark Grey (DG), 2 = Light Grey (LG), 3 = White (W)
constexpr uint8_t kLvlK  = 0;
constexpr uint8_t kLvlDG = 1;
constexpr uint8_t kLvlLG = 2;
constexpr uint8_t kLvlW  = 3;

// Calibrated on physical GDEY075T7 (UC8179, OTP voltages, VCOM=0x30, ~49 Hz):
//   Pass 1 uses all 4 UC8179 LUT slots in one ~800 ms pass (34 frames total):
//     - WW (1,1): unchanged pixel -> strict 0 V
//     - KW (0,1): K/DG -> W -> 34F pure VDL (erases heavy black text completely, no VDH pre-darkening!)
//     - KK (0,0): LG   -> W -> 19F pure VDL (lifts light grey to exact paper white without over-whitening!)
//     - WK (1,0): -> K/DG/LG -> 6F VDL pre-shake + 28F VDH (equalizes K->LG vs W->LG history)
//   Pass 2: DG = 3F VDL from Black, LG = 5F VDL from Black (~205 ms)
//           Silk-smooth, zero-grain 4-grey ramp with strict 0 V on unchanged pixels & border.
constexpr uint8_t kPass1ClearDarkF  = 34; // K/DG -> W (VDL)
constexpr uint8_t kPass1ClearLightF = 19; // LG   -> W (VDL; 14F slightly grey, 22F slightly bright)
constexpr uint8_t kPass1BlackPreF   = 6;  // -> K/DG/LG pre-shake (VDL)
constexpr uint8_t kPass1BlackDrvF   = 28; // -> K/DG/LG drive (VDH)
constexpr uint8_t kPass2DgFrames    = 3;
constexpr uint8_t kPass2LgFrames    = 5;
constexpr uint8_t kCleanEveryN      = 10;    // 9 flashless updates, then 1 clean scrub
// Routine :15/:30/:45 weather refreshes (numbers, indoor sensors, wind, clock)
// change ~2.7k-5k px and stay 100% flashless & ghost-free. Top-of-the-hour (:00)
// hourly graph scrolls (~14k-16k px, shifting solid grey rain bars, night shading,
// and curves) and full-page flips (>100k px, Page 1 <-> Page 2, setup portal,
// errors) auto-promote to a clean scrub so grey areas never accumulate seams.
constexpr size_t  kCleanDiffThreshold = 10000; // ~2.6% of 800x480 screen

static const char *kPrevPath = "/g75_prev.rle";
static const char *kTmpPath  = "/g75_prev.tmp";
static const char *kNvsKey   = "g75fn";

struct RleHeader
{
  char magic[4];
  uint8_t version;
  uint8_t reserved;
  uint16_t width;
  uint16_t height;
};

static uint8_t *s_curr2b   = nullptr;
static uint8_t *s_prev2b   = nullptr;
static uint8_t *s_planeOld = nullptr;
static uint8_t *s_planeNew = nullptr;
static bool s_allocFailed  = false;
static bool s_hadCleanBoot = false;

static bool ensureBuffers()
{
  if (s_curr2b && s_prev2b && s_planeOld && s_planeNew)
  {
    return true;
  }
  if (s_allocFailed)
  {
    return false;
  }
  auto alloc = [](uint8_t *&ptr, size_t bytes) {
    if (ptr) return;
    ptr = static_cast<uint8_t *>(
        heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!ptr)
    {
      ptr = static_cast<uint8_t *>(malloc(bytes));
    }
  };
  alloc(s_curr2b,   k2bBytes);
  alloc(s_prev2b,   k2bBytes);
  alloc(s_planeOld, k1bBytes);
  alloc(s_planeNew, k1bBytes);
  if (!s_curr2b || !s_prev2b || !s_planeOld || !s_planeNew)
  {
    Serial.println("[g75fast] buffer allocation failed; falling back to stock 4G");
    s_allocFailed = true;
    return false;
  }
  memset(s_curr2b, 0xFF, k2bBytes);
  memset(s_prev2b, 0xFF, k2bBytes);
  return true;
}

// ---------------- LittleFS RLE frame persistence ----------------
// PackBits-style byte RLE:
//   hdr 0x00..0x7F -> repeat next byte (hdr + 1) times (1..128)
//   hdr 0x80..0xFF -> copy next (hdr - 0x80 + 1) literal bytes (1..128)

static bool loadPrevFrame(uint8_t *dst)
{
  if (!LittleFS.begin(false) || !LittleFS.exists(kPrevPath))
  {
    return false;
  }
  File f = LittleFS.open(kPrevPath, "r");
  if (!f)
  {
    return false;
  }
  RleHeader h = {};
  if (f.read(reinterpret_cast<uint8_t *>(&h), sizeof(h)) != sizeof(h)
      || memcmp(h.magic, "G75F", 4) != 0 || h.version != 1
      || h.width != kW || h.height != kH)
  {
    f.close();
    return false;
  }
  // Buffered read for speed (~15-30 ms for ~15-25 KB RLE file)
  uint8_t inBuf[512];
  size_t inPos = 0, inLen = 0;
  auto nextByte = [&](int &out) -> bool {
    if (inPos >= inLen)
    {
      inLen = f.read(inBuf, sizeof(inBuf));
      inPos = 0;
      if (inLen == 0) return false;
    }
    out = inBuf[inPos++];
    return true;
  };

  size_t pos = 0;
  while (pos < k2bBytes)
  {
    int hdr = 0;
    if (!nextByte(hdr))
    {
      f.close();
      return false;
    }
    if ((hdr & 0x80) == 0)
    {
      const size_t run = static_cast<size_t>(hdr) + 1;
      int val = 0;
      if (!nextByte(val) || pos + run > k2bBytes)
      {
        f.close();
        return false;
      }
      memset(dst + pos, static_cast<uint8_t>(val), run);
      pos += run;
    }
    else
    {
      const size_t lit = static_cast<size_t>(hdr & 0x7F) + 1;
      if (pos + lit > k2bBytes)
      {
        f.close();
        return false;
      }
      for (size_t k = 0; k < lit; ++k)
      {
        int val = 0;
        if (!nextByte(val))
        {
          f.close();
          return false;
        }
        dst[pos++] = static_cast<uint8_t>(val);
      }
    }
  }
  f.close();
  return (pos == k2bBytes);
}

static bool savePrevFrame(const uint8_t *src, size_t *outBytes = nullptr)
{
  if (!LittleFS.begin(false))
  {
    return false;
  }
  File f = LittleFS.open(kTmpPath, "w");
  if (!f)
  {
    return false;
  }
  RleHeader h = {{'G', '7', '5', 'F'}, 1, 0, kW, kH};
  if (f.write(reinterpret_cast<const uint8_t *>(&h), sizeof(h)) != sizeof(h))
  {
    f.close();
    LittleFS.remove(kTmpPath);
    return false;
  }

  uint8_t outBuf[512];
  size_t outPos = 0;
  size_t totalWritten = sizeof(h);
  auto flushBuf = [&]() -> bool {
    if (outPos == 0) return true;
    const size_t w = f.write(outBuf, outPos);
    totalWritten += w;
    const bool ok = (w == outPos);
    outPos = 0;
    return ok;
  };
  auto emit = [&](uint8_t b) -> bool {
    outBuf[outPos++] = b;
    if (outPos == sizeof(outBuf)) return flushBuf();
    return true;
  };

  size_t i = 0;
  bool ok = true;
  while (i < k2bBytes && ok)
  {
    // Count identical run (up to 128)
    size_t run = 1;
    while (i + run < k2bBytes && run < 128 && src[i + run] == src[i])
    {
      ++run;
    }
    if (run >= 3)
    {
      ok = emit(static_cast<uint8_t>(run - 1)) && emit(src[i]);
      i += run;
    }
    else
    {
      // Literal span until a run of >=3 identical bytes or 128 bytes
      size_t start = i;
      size_t lit = 0;
      while (i + lit < k2bBytes && lit < 128)
      {
        if (i + lit + 2 < k2bBytes
            && src[i + lit] == src[i + lit + 1]
            && src[i + lit] == src[i + lit + 2])
        {
          break;
        }
        ++lit;
      }
      if (lit == 0) lit = 1;
      ok = emit(static_cast<uint8_t>(0x80 | (lit - 1)));
      for (size_t k = 0; k < lit && ok; ++k)
      {
        ok = emit(src[start + k]);
      }
      i += lit;
    }
  }
  ok = ok && flushBuf();
  f.close();
  if (!ok)
  {
    LittleFS.remove(kTmpPath);
    return false;
  }
  if (LittleFS.exists(kPrevPath))
  {
    LittleFS.remove(kPrevPath);
  }
  if (!LittleFS.rename(kTmpPath, kPrevPath))
  {
    LittleFS.remove(kTmpPath);
    return false;
  }
  if (outBytes) *outBytes = totalWritten;
  return true;
}

// ---------------- Low-level UC8179 SPI helpers ----------------

static inline void ucCmd(uint8_t c)
{
  digitalWrite(PIN_EPD_DC, LOW);
  digitalWrite(PIN_EPD_CS, LOW);
  SPI.transfer(c);
  digitalWrite(PIN_EPD_CS, HIGH);
  digitalWrite(PIN_EPD_DC, HIGH);
}

static inline void ucData(uint8_t d)
{
  digitalWrite(PIN_EPD_DC, HIGH);
  digitalWrite(PIN_EPD_CS, LOW);
  SPI.transfer(d);
  digitalWrite(PIN_EPD_CS, HIGH);
}

static void ucDataBuf(const uint8_t *b, size_t n)
{
  digitalWrite(PIN_EPD_DC, HIGH);
  digitalWrite(PIN_EPD_CS, LOW);
  SPI.writeBytes(b, n);
  digitalWrite(PIN_EPD_CS, HIGH);
}

static bool ucWaitBusy(const char *tag, uint32_t timeoutMs, bool allowLightSleep)
{
  delay(2);
  if (digitalRead(PIN_EPD_BUSY) != LOW)
  {
    return true;
  }
  if (allowLightSleep)
  {
    const int16_t holdPins[] = {
      static_cast<int16_t>(PIN_EPD_PWR),
      static_cast<int16_t>(PIN_EPD_CS),
      static_cast<int16_t>(PIN_EPD_DC),
      static_cast<int16_t>(PIN_EPD_RST),
      static_cast<int16_t>(PIN_SD_EN),
      static_cast<int16_t>(PIN_SD_CS),
    };
    waitBusyLightSleep(PIN_EPD_BUSY, LOW, timeoutMs, holdPins,
                       sizeof(holdPins) / sizeof(holdPins[0]));
  }
  const unsigned long t0 = millis();
  while (digitalRead(PIN_EPD_BUSY) == LOW)
  {
    if (millis() - t0 > timeoutMs)
    {
      Serial.printf("[g75fast] BUSY timeout (%s)\n", tag);
      return false;
    }
    delay(1);
  }
  return true;
}

static void ucWriteLut42(uint8_t reg, const uint8_t *lut, size_t len)
{
  uint8_t pad[42] = {0};
  memcpy(pad, lut, std::min<size_t>(len, 42));
  ucCmd(reg);
  ucDataBuf(pad, 42);
}

static void ucInit(bool regLut)
{
  digitalWrite(PIN_EPD_RST, HIGH);
  delay(10);
  digitalWrite(PIN_EPD_RST, LOW);
  delay(10);
  digitalWrite(PIN_EPD_RST, HIGH);
  delay(10);

  // Intentionally omit 0x01 POWER SETTING so the panel retains its factory OTP
  // voltage rails (per commit 092940d / ZinggJM/GxEPD2_4G#1).
  ucCmd(0x06); // Booster Soft Start
  ucData(0x17);
  ucData(0x17);
  ucData(0x28);
  ucData(0x17);

  ucCmd(0x00); // Panel Setting: 0x3F = register LUTs (KW), 0x1F = OTP LUTs (KW)
  ucData(regLut ? 0x3F : 0x1F);

  ucCmd(0x61); // TRES 800x480
  ucData(kW >> 8);
  ucData(kW & 0xFF);
  ucData(kH >> 8);
  ucData(kH & 0xFF);

  ucCmd(0x15); // DUSPI disabled
  ucData(0x00);

  ucCmd(0x50); // VCOM & Data Interval: 0x31 = LUTBD border, N2OCP=0, DDX=01
  ucData(regLut ? 0x31 : 0x29);
  ucData(0x07);

  ucCmd(0x60); // TCON Setting
  ucData(0x22);

  ucCmd(0xE3); // PWS
  ucData(0x22);

  if (regLut)
  {
    ucCmd(0x82); // VCOM_DC (-2.5V, matches GxEPD2_4G)
    ucData(0x30);
  }
}

// Stock GxEPD2_4G AC-balanced 1-pass 4-grey LUT for clean refreshes (~2.3 s).
// Using the factory 4G waveform for clean refreshes (cold boot, :00 hourly
// graph scrolls, KEY2 page flips, and every 10th update) completely erases
// prior ghosting and renders glass-uniform solid grey rain bars/shading, while
// routine :15/:30/:45 updates (<=10k changed px) run our 1.0 s strict-0V
// flashless 2-pass LUT on only the changed digits/widgets.
static const uint8_t kLut4gVcom[42] PROGMEM = {
  0x00, 0x0A, 0x00, 0x00, 0x00, 0x01,
  0x60, 0x14, 0x14, 0x00, 0x00, 0x01,
  0x00, 0x14, 0x0A, 0x00, 0x00, 0x01,
  0x00, 0x13, 0x0A, 0x01, 0x00, 0x01,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static const uint8_t kLut4gWw[42] PROGMEM = {
  0x40, 0x0A, 0x00, 0x00, 0x00, 0x01,
  0x90, 0x14, 0x14, 0x00, 0x00, 0x01,
  0x10, 0x14, 0x0A, 0x00, 0x00, 0x01,
  0xA0, 0x13, 0x0A, 0x00, 0x00, 0x01,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static const uint8_t kLut4gBw[42] PROGMEM = {
  0x40, 0x0A, 0x00, 0x00, 0x00, 0x01,
  0x90, 0x14, 0x14, 0x00, 0x00, 0x01,
  0x00, 0x14, 0x0A, 0x00, 0x00, 0x01,
  0x99, 0x0C, 0x01, 0x03, 0x04, 0x01,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static const uint8_t kLut4gWb[42] PROGMEM = {
  0x40, 0x0A, 0x00, 0x00, 0x00, 0x01,
  0x90, 0x14, 0x14, 0x00, 0x00, 0x01,
  0x00, 0x14, 0x0A, 0x00, 0x00, 0x01,
  0x99, 0x0B, 0x04, 0x04, 0x01, 0x01,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static const uint8_t kLut4gBb[42] PROGMEM = {
  0x80, 0x0A, 0x00, 0x00, 0x00, 0x01,
  0x90, 0x14, 0x14, 0x00, 0x00, 0x01,
  0x20, 0x14, 0x0A, 0x00, 0x00, 0x01,
  0x50, 0x13, 0x01, 0x00, 0x00, 0x01,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

static bool ucClean4G(const uint8_t *curr2b, unsigned long *outDrfMs)
{
  // Pack 2-bit frame into GxEPD2_4G bitplanes:
  //   0x10 (OLD) = MSB of 2-bit level (W=1, LG=1, DG=0, K=0)
  //   0x13 (NEW) = LSB of 2-bit level (W=1, LG=0, DG=1, K=0)
  for (size_t i = 0; i < k1bBytes; ++i)
  {
    const uint8_t c0 = curr2b[2 * i];
    const uint8_t c1 = curr2b[2 * i + 1];
    uint8_t ob = 0, nb = 0;
    for (int bit = 0; bit < 8; ++bit)
    {
      const uint8_t cb = (bit < 4) ? c0 : c1;
      const int shift = 2 * (3 - (bit & 3));
      const uint8_t lvl = (cb >> shift) & 0x03;
      ob = static_cast<uint8_t>((ob << 1) | ((lvl >> 1) & 1));
      nb = static_cast<uint8_t>((nb << 1) | (lvl & 1));
    }
    s_planeOld[i] = ob;
    s_planeNew[i] = nb;
  }

  ucInit(true);
  ucWriteLut42(0x20, kLut4gVcom, 42);
  ucWriteLut42(0x21, kLut4gWw,   42); // (1,1) = White
  ucWriteLut42(0x22, kLut4gBw,   42); // (0,1) = Dark Grey
  ucWriteLut42(0x23, kLut4gWb,   42); // (1,0) = Light Grey
  ucWriteLut42(0x24, kLut4gBb,   42); // (0,0) = Black
  ucWriteLut42(0x25, kLut4gWw,   42); // Border = White

  ucCmd(0x10);
  ucDataBuf(s_planeOld, k1bBytes);
  ucCmd(0x13);
  ucDataBuf(s_planeNew, k1bBytes);

  ucCmd(0x04); // PON
  bool ok = ucWaitBusy("PON", 1000, false);
  const unsigned long tDrf = millis();
  ucCmd(0x12); // DRF
  ok = ucWaitBusy("CLEAN_4G", 10000, true) && ok;
  if (outDrfMs) *outDrfMs = millis() - tDrf;
  ucCmd(0x02); // POF
  ok = ucWaitBusy("POF", 1000, false) && ok;
  ucCmd(0x07); // Deep Sleep
  ucData(0xA5);
  return ok;
}

static void ucLoadPass1Lut()
{
  // Total duration = 34 frames (~795 ms):
  //   WW (1,1) = strict 0 V (unchanged)
  //   KW (0,1) = K/DG -> W : 34F VDL (10)
  //   KK (0,0) = LG   -> W : 19F VDL (10) + 15F GND (00)
  //   WK (1,0) = -> K/DG/LG: 6F VDL (10) + 28F VDH (01)
  const uint8_t tTot = kPass1ClearDarkF;
  const uint8_t lVcom[6] = {0x00, tTot, 0, 0, 0, 1};
  const uint8_t lZero[6] = {0x00, tTot, 0, 0, 0, 1};
  const uint8_t lKw[6]   = {0x80, kPass1ClearDarkF, 0, 0, 0, 1};
  const uint8_t lKk[6]   = {0x80, kPass1ClearLightF,
                            static_cast<uint8_t>(tTot - kPass1ClearLightF), 0, 0, 1};
  const uint8_t lWk[6]   = {0x90, kPass1BlackPreF, kPass1BlackDrvF, 0, 0, 1};
  ucWriteLut42(0x20, lVcom, 6);
  ucWriteLut42(0x21, lZero, 6); // WW (1,1): strict 0 V (unchanged)
  ucWriteLut42(0x22, lKw,   6); // KW (0,1): K/DG -> 100% White
  ucWriteLut42(0x23, lWk,   6); // WK (1,0): changed -> 100% Black
  ucWriteLut42(0x24, lKk,   6); // KK (0,0): LG -> exact paper White
  ucWriteLut42(0x25, lZero, 6); // BD      : strict 0 V (no border flash)
}

static void ucLoadPass2Lut()
{
  const uint8_t tMax = std::max(kPass2DgFrames, kPass2LgFrames);
  const uint8_t lVcom[6] = {0x00, tMax, 0, 0, 0, 1};
  const uint8_t lZero[6] = {0x00, tMax, 0, 0, 0, 1};
  const uint8_t lLg[6]   = {0x80, kPass2LgFrames,
                            static_cast<uint8_t>(tMax - kPass2LgFrames), 0, 0, 1};
  const uint8_t lDg[6]   = {0x80, kPass2DgFrames,
                            static_cast<uint8_t>(tMax - kPass2DgFrames), 0, 0, 1};
  ucWriteLut42(0x20, lVcom, 6);
  ucWriteLut42(0x21, lZero, 6); // WW (1,1): strict 0 V (unchanged + K + W)
  ucWriteLut42(0x22, lLg,   6); // KW (0,1): changed LG -> VDL from Black
  ucWriteLut42(0x23, lZero, 6); // WK (1,0): strict 0 V
  ucWriteLut42(0x24, lDg,   6); // KK (0,0): changed DG -> VDL from Black
  ucWriteLut42(0x25, lZero, 6); // BD      : strict 0 V
}

} // namespace

bool epd75FastEnabled()
{
  return FAST_REFRESH && ensureBuffers();
}

void epd75FastBeginFrame()
{
  if (ensureBuffers())
  {
    memset(s_curr2b, 0xFF, k2bBytes);
  }
}

void epd75FastWriteBand(const uint8_t *buf2b, int16_t x, int16_t y,
                        int16_t w, int16_t h)
{
  if (!buf2b || !ensureBuffers()) return;
  if (x < 0 || y < 0 || w <= 0 || h <= 0) return;
  if (x == 0 && w == kW && y + h <= kH)
  {
    memcpy(s_curr2b + static_cast<size_t>(y) * (kW / 4), buf2b,
           static_cast<size_t>(h) * (kW / 4));
    return;
  }
  const int16_t xByte = x / 4;
  const int16_t wBytes = w / 4;
  const int16_t hClamped = std::min<int16_t>(h, kH - y);
  const int16_t wClamped = std::min<int16_t>(wBytes, (kW / 4) - xByte);
  if (hClamped <= 0 || wClamped <= 0) return;
  for (int16_t row = 0; row < hClamped; ++row)
  {
    memcpy(s_curr2b + static_cast<size_t>(y + row) * (kW / 4) + xByte,
           buf2b + static_cast<size_t>(row) * wBytes, wClamped);
  }
}

void epd75FastInvalidate()
{
  if (LittleFS.begin(false))
  {
    if (LittleFS.exists(kPrevPath)) LittleFS.remove(kPrevPath);
    if (LittleFS.exists(kTmpPath))  LittleFS.remove(kTmpPath);
  }
  Preferences store;
  store.begin(NVS_NAMESPACE, false);
  if (store.getUChar(kNvsKey, 0) != 0)
  {
    store.putUChar(kNvsKey, 0);
  }
  store.end();
}

bool epd75FastRefresh(bool forceClean)
{
#if defined(G75_GRAPH_TRIAL)
  const bool pageTrial = s_trialNextFlip;
  s_trialNextFlip = false;
#else
  constexpr bool pageTrial = false;
#endif
  if (!ensureBuffers())
  {
    return false;
  }
  const unsigned long tAll = millis();

  Preferences store;
  store.begin(NVS_NAMESPACE, true);
  uint8_t fastCount = store.getUChar(kNvsKey, 0);
  store.end();

  bool graph = false;
  const esp_reset_reason_t rst = esp_reset_reason();
  const bool coldBoot = !s_hadCleanBoot
      && (rst == ESP_RST_POWERON || rst == ESP_RST_EXT
          || rst == ESP_RST_WDT || rst == ESP_RST_INT_WDT
          || rst == ESP_RST_TASK_WDT);
  bool needClean = forceClean || coldBoot || (fastCount >= (kCleanEveryN - 1));
  if (!needClean)
  {
    const unsigned long tLoad = millis();
    if (!loadPrevFrame(s_prev2b))
    {
      needClean = true;
    }
    else
    {
      // Count differing pixels before deciding clean vs flashless
      size_t diffPx = 0;
      for (size_t i = 0; i < k2bBytes; ++i)
      {
        uint8_t x = s_prev2b[i] ^ s_curr2b[i];
        if (!x) continue;
        if (x & 0x03) ++diffPx;
        if (x & 0x0C) ++diffPx;
        if (x & 0x30) ++diffPx;
        if (x & 0xC0) ++diffPx;
      }
      Serial.printf("[g75fast] loaded prev frame in %lu ms (count=%u, diff=%u px)\n",
                    millis() - tLoad, fastCount, static_cast<unsigned>(diffPx));
      if (diffPx == 0)
      {
        Serial.println("[g75fast] 0 changed pixels, refresh skipped");
        return true;
      }
      if (diffPx > kCleanDiffThreshold || pageTrial)
      {
#if defined(G75_GRAPH_TRIAL)
        graph = g75::prepareGraph(s_prev2b, s_curr2b, diffPx, pageTrial);
        // Don't trust the previous frame after an interrupted graph drive.
        if (graph && !LittleFS.remove(kPrevPath)) graph = false;
#endif
        if (!graph)
        {
          Serial.printf("[g75fast] large diff (%u > %u px); promoting to clean refresh\n",
                        static_cast<unsigned>(diffPx),
                        static_cast<unsigned>(kCleanDiffThreshold));
          needClean = true;
        }
      }
    }
  }
  s_hadCleanBoot = true;

  const uint32_t savedMhz = getCpuFrequencyMhz();
  if (savedMhz > 80) setCpuFrequencyMhz(80);
  SPI.beginTransaction(SPISettings(10000000, MSBFIRST, SPI_MODE0));

  bool ok = true;
  size_t changedPx = 0;
  unsigned long dt1 = 0, dt2 = 0;

  if (needClean)
  {
    ok = ucClean4G(s_curr2b, &dt1);
    changedPx = kW * kH;
  }
  else
  {
    // Pack Pass 1 planes for strict-0V flashless diff update
    bool anyGray = false;
    for (size_t i = 0; i < k1bBytes; ++i)
    {
      const uint8_t p0 = s_prev2b[2 * i],     p1 = s_prev2b[2 * i + 1];
      const uint8_t c0 = s_curr2b[2 * i],     c1 = s_curr2b[2 * i + 1];
      if (p0 == c0 && p1 == c1)
      {
        s_planeOld[i] = 0xFF;
        s_planeNew[i] = 0xFF;
        continue;
      }
      uint8_t ob = 0, nb = 0;
      for (int bit = 0; bit < 8; ++bit)
      {
        const uint8_t pb = (bit < 4) ? p0 : p1;
        const uint8_t cb = (bit < 4) ? c0 : c1;
        const int shift = 2 * (3 - (bit & 3));
        const uint8_t oldL = (pb >> shift) & 0x03;
        const uint8_t newL = (cb >> shift) & 0x03;
        uint8_t o = 1, n = 1; // (1,1) = strict 0 V
        if (newL != oldL)
        {
          ++changedPx;
          if (newL == kLvlW)
          {
            if (oldL == kLvlLG)
            {
              o = 0; n = 0; // (0,0) = KK -> gentle 19F VDL (LG -> paper White)
            }
            else
            {
              o = 0; n = 1; // (0,1) = KW -> strong 34F VDL (K/DG -> 100% White)
            }
          }
          else
          {
            o = 1; n = 0; // (1,0) = WK -> 6F VDL + 28F VDH (K, DG, LG all start from Black)
          }
          if (newL == kLvlDG || newL == kLvlLG)
          {
            anyGray = true;
          }
        }
        ob = static_cast<uint8_t>((ob << 1) | o);
        nb = static_cast<uint8_t>((nb << 1) | n);
      }
      s_planeOld[i] = ob;
      s_planeNew[i] = nb;
    }

    if (changedPx == 0)
    {
      SPI.endTransaction();
      if (getCpuFrequencyMhz() != savedMhz) setCpuFrequencyMhz(savedMhz);
      Serial.println("[g75fast] 0 changed pixels, refresh skipped");
      return true;
    }

    ucInit(true);
    ucCmd(0x04);
    ok = ucWaitBusy("PON", 1000, false);
    if (ok)
    {
      // Pass 1: strict-0V B&W saturation on changed pixels only
#if defined(G75_GRAPH_TRIAL)
      if (graph)
      {
        for (unsigned row = 0; row < 6; ++row)
          ucWriteLut42(0x20 + row, g75::graphLut[row], 6);
      }
      else
#endif
      {
        ucLoadPass1Lut();
      }
      ucCmd(0x10);
      ucDataBuf(s_planeOld, k1bBytes);
      ucCmd(0x13);
      ucDataBuf(s_planeNew, k1bBytes);
      const unsigned long t1 = millis();
      ucCmd(0x12);
      ok = ucWaitBusy("PASS1", 4000, true) && ok;
      dt1 = millis() - t1;
    }

    // Pass 2: strict-0V VDL greyscale overlay from Black on changed DG/LG pixels
    if (ok && anyGray)
    {
      for (size_t i = 0; i < k1bBytes; ++i)
      {
        const uint8_t p0 = s_prev2b[2 * i],     p1 = s_prev2b[2 * i + 1];
        const uint8_t c0 = s_curr2b[2 * i],     c1 = s_curr2b[2 * i + 1];
        if (p0 == c0 && p1 == c1)
        {
          s_planeOld[i] = 0xFF;
          s_planeNew[i] = 0xFF;
          continue;
        }
        uint8_t ob = 0, nb = 0;
        for (int bit = 0; bit < 8; ++bit)
        {
          const uint8_t pb = (bit < 4) ? p0 : p1;
          const uint8_t cb = (bit < 4) ? c0 : c1;
          const int shift = 2 * (3 - (bit & 3));
          const uint8_t oldL = (pb >> shift) & 0x03;
          const uint8_t newL = (cb >> shift) & 0x03;
          uint8_t o = 1, n = 1; // (1,1) = strict 0 V
          if (newL != oldL)
          {
            if (newL == kLvlLG)      { o = 0; n = 1; } // (0,1) = KW -> LG
            else if (newL == kLvlDG) { o = 0; n = 0; } // (0,0) = KK -> DG
          }
          ob = static_cast<uint8_t>((ob << 1) | o);
          nb = static_cast<uint8_t>((nb << 1) | n);
        }
        s_planeOld[i] = ob;
        s_planeNew[i] = nb;
      }
      ucLoadPass2Lut();
      ucCmd(0x10);
      ucDataBuf(s_planeOld, k1bBytes);
      ucCmd(0x13);
      ucDataBuf(s_planeNew, k1bBytes);
      const unsigned long t2 = millis();
      ucCmd(0x12);
      ok = ucWaitBusy("PASS2", 2000, false) && ok;
      dt2 = millis() - t2;
    }

    ucCmd(0x02); // POF
    ok = ucWaitBusy("POF", 1000, false) && ok;
    ucCmd(0x07); // Deep Sleep
    ucData(0xA5);
  }

  SPI.endTransaction();
  if (getCpuFrequencyMhz() != savedMhz) setCpuFrequencyMhz(savedMhz);

  if (!ok)
  {
    Serial.println("[g75fast] refresh error; invalidating tracked frame");
    epd75FastInvalidate();
    return false;
  }

  size_t rleBytes = 0;
  const unsigned long tSave = millis();
  const bool saved = savePrevFrame(s_curr2b, &rleBytes);
  const unsigned long dtSave = millis() - tSave;

  store.begin(NVS_NAMESPACE, false);
  store.putUChar(kNvsKey, needClean ? 0 : static_cast<uint8_t>(fastCount + 1));
  store.end();

  Serial.printf("[g75fast] %s | changed=%u px | P1=%lu ms | P2=%lu ms | save=%lu ms (%u B, ok=%d) | total=%lu ms\n",
                needClean ? "CLEAN+4G" : (pageTrial ? "PAGE_TRIAL" : (graph ? "GRAPH_TRIAL" : "FLASHLESS")),
                static_cast<unsigned>(changedPx), dt1, dt2, dtSave,
                static_cast<unsigned>(rleBytes), saved, millis() - tAll);
  return true;
}

#endif // DISP_BW_V2 && GREYS_75 && ESP32 && !PANEL_GDEQ0426T82
