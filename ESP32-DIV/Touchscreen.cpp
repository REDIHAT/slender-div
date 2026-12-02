#include "SettingsStore.h"
#include "Touchscreen.h"
#include <TFT_eSPI.h>
#include <nvs.h>
#include <nvs_flash.h>

extern TFT_eSPI tft;

bool feature_active = false;
static bool s_touchInitialized = false;

static constexpr const char* TOUCH_CAL_NVS_NS = "sdiv_touch";

static bool isValidTouchCal(uint16_t x0, uint16_t x1, uint16_t y0, uint16_t y1) {
  return x0 > 0 && x1 > 0 && y0 > 0 && y1 > 0 &&
         abs((int32_t)x1 - (int32_t)x0) >= 200 &&
         abs((int32_t)y1 - (int32_t)y0) >= 200;
}

static bool ensureNvsReady() {
  esp_err_t err = nvs_flash_init();
  if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    if (nvs_flash_erase() != ESP_OK) return false;
    err = nvs_flash_init();
  }
  return (err == ESP_OK || err == ESP_ERR_INVALID_STATE);
}

#if defined(BOARD_CYD)

CYD28_TouchR cydTouch(TFT_WIDTH, TFT_HEIGHT);

void setupTouchscreen() {
  if (s_touchInitialized) {
    return;
  }

  pinMode(XPT2046_CS, OUTPUT);
  digitalWrite(XPT2046_CS, HIGH);

  if (!cydTouch.begin()) {
    Serial.println("[touch] Warning: CYD XPT2046 probe failed");
  }
  cydTouch.setRotation(TOUCH_ROTATION);
  cydTouch.setThreshold(165);
  s_touchInitialized = true;

  if (!touchLoadCalibration()) {
    uint16_t defaults[5] = {TOUCH_X_MIN, TOUCH_X_MAX, TOUCH_Y_MIN, TOUCH_Y_MAX, 0};
    cydTouch.setTouch(defaults);
  }
}

static bool touchReadRawPoint(uint16_t zThresh, CYD28_TS_Point& out) {
  if (!s_touchInitialized) setupTouchscreen();
  cydTouch.setThreshold(zThresh);
  out = cydTouch.getPointRaw();
  return out.z >= (int16_t)zThresh;
}

static bool sampleTouchPointScaled(uint16_t zThresh, int& x, int& y) {
  if (!s_touchInitialized) setupTouchscreen();
  cydTouch.setThreshold(zThresh);
  CYD28_TS_Point p = cydTouch.getPointScaled();
  if (p.z < (int16_t)zThresh) return false;
  x = p.x;
  y = p.y;
  return true;
}

bool isTouchDown(uint16_t zThresh) {
  CYD28_TS_Point p;
  return touchReadRawPoint(zThresh, p);
}

bool isTouchDownDismiss(uint16_t zThresh) {
  return isTouchDown(zThresh);
}

bool readTouchRawXY(int16_t& x, int16_t& y, uint16_t zThresh) {
  CYD28_TS_Point p;
  if (!touchReadRawPoint(zThresh, p)) return false;
  x = p.x;
  y = p.y;
  return true;
}

bool readTouchXY(int& x, int& y) {
  return sampleTouchPointScaled(165, x, y);
}

bool readTouchXYDismiss(int& x, int& y) {
  return sampleTouchPointScaled(115, x, y);
}

bool touchLoadCalibration() {
  if (!ensureNvsReady()) return false;

  nvs_handle_t handle;
  if (nvs_open(TOUCH_CAL_NVS_NS, NVS_READONLY, &handle) != ESP_OK) {
    return false;
  }

  uint16_t x0 = 0, x1 = 0, y0 = 0, y1 = 0;
  uint8_t rot = 0;
  esp_err_t err = nvs_get_u16(handle, "x0", &x0);
  err |= nvs_get_u16(handle, "x1", &x1);
  err |= nvs_get_u16(handle, "y0", &y0);
  err |= nvs_get_u16(handle, "y1", &y1);
  err |= nvs_get_u8(handle, "r", &rot);
  nvs_close(handle);

  rot &= 0x07;
  if (err != ESP_OK || !isValidTouchCal(x0, x1, y0, y1)) {
    return false;
  }

  uint16_t params[5] = {x0, x1, y0, y1, rot};
  cydTouch.setTouch(params);

  auto& s = settings();
  s.touchXMin = x0;
  s.touchXMax = x1;
  s.touchYMin = y0;
  s.touchYMax = y1;

  Serial.printf("[touch] NVS loaded: x0=%u x1=%u y0=%u y1=%u rot=%u\n", x0, x1, y0, y1, rot);
  return true;
}

bool touchSaveCalibration(uint16_t x0, uint16_t x1, uint16_t y0, uint16_t y1, uint8_t rot) {
  if (!isValidTouchCal(x0, x1, y0, y1)) return false;
  if (!ensureNvsReady()) return false;

  nvs_handle_t handle;
  if (nvs_open(TOUCH_CAL_NVS_NS, NVS_READWRITE, &handle) != ESP_OK) {
    return false;
  }

  rot &= 0x07;
  esp_err_t err = nvs_set_u16(handle, "x0", x0);
  err |= nvs_set_u16(handle, "x1", x1);
  err |= nvs_set_u16(handle, "y0", y0);
  err |= nvs_set_u16(handle, "y1", y1);
  err |= nvs_set_u8(handle, "r", rot);
  if (err == ESP_OK) err = nvs_commit(handle);
  nvs_close(handle);

  return err == ESP_OK;
}

static void calDrawArrow(uint8_t corner, uint16_t arrowColor, uint16_t bgColor) {
  const int16_t w = tft.width();
  const int16_t h = tft.height();

  tft.fillRect(0, 0, 34, 34, bgColor);
  tft.fillRect(w - 34, 0, 34, 34, bgColor);
  tft.fillRect(w - 34, h - 34, 34, 34, bgColor);
  tft.fillRect(0, h - 34, 34, 34, bgColor);

  const int16_t len = 28;
  const int16_t head = 9;
  const bool right = (corner == 1 || corner == 2);
  const bool bottom = (corner >= 2);
  const int16_t x0 = right ? (w - 1) : 0;
  const int16_t y0 = bottom ? (h - 1) : 0;
  const int16_t sx = right ? -1 : 1;
  const int16_t sy = bottom ? -1 : 1;

  tft.drawLine(x0 + sx * len, y0 + sy * len, x0, y0, arrowColor);
  tft.drawLine(x0 + sx * len + sx, y0 + sy * len, x0 + sx, y0, arrowColor);
  tft.drawLine(x0, y0, x0 + sx * head, y0, arrowColor);
  tft.drawLine(x0, y0, x0, y0 + sy * head, arrowColor);
  tft.drawLine(x0, y0 + sy, x0 + sx * (head + 1), y0 + sy, arrowColor);
  tft.drawLine(x0 + sx, y0, x0 + sx, y0 + sy * (head + 1), arrowColor);
}

void touchRunCalibrationScreen() {
  if (!s_touchInitialized) setupTouchscreen();

  struct RawPt { uint16_t x; uint16_t y; };
  const uint16_t bg = TFT_BLACK;
  const uint16_t pri = RED;
  const uint16_t txt = TFT_WHITE;

  for (int attempt = 0; attempt < 3; ++attempt) {
    tft.setRotation(TFT_ROTATION);
    tft.fillScreen(bg);
    tft.setTextDatum(MC_DATUM);
    tft.setTextFont(2);
    tft.setTextSize(1);
    tft.setTextColor(pri, bg);
    tft.drawString("Slender Touch Calibration", tft.width() / 2, tft.height() / 2 - 28);
    tft.drawFastHLine(24, tft.height() / 2 - 12, tft.width() - 48, pri);
    tft.setTextColor(txt, bg);
    tft.drawString("Tap each corner arrow", tft.width() / 2, tft.height() / 2 + 6);
    tft.drawString("Release between taps", tft.width() / 2, tft.height() / 2 + 24);
    delay(350);

    RawPt p[4]{};
    for (uint8_t corner = 0; corner < 4; ++corner) {
      tft.fillRect(60, tft.height() / 2 + 42, 120, 20, bg);
      tft.setTextColor(UI_DIM_TEXT, bg);
      char stepBuf[16];
      snprintf(stepBuf, sizeof(stepBuf), "Corner %u / 4", (unsigned)(corner + 1));
      tft.drawString(stepBuf, tft.width() / 2, tft.height() / 2 + 52);

      calDrawArrow(corner, pri, bg);

      // Wait until previous touch is fully released.
      while (isTouchDownDismiss(115)) {
        delay(8);
      }
      // Wait for next press (allow light resistive corner taps).
      while (!isTouchDown(140)) {
        delay(8);
      }
      delay(25);

      uint16_t xs[12]{}, ys[12]{};
      uint8_t good = 0;
      for (uint8_t k = 0; k < 14 && good < 12; ++k) {
        int16_t rx = 0, ry = 0;
        if (readTouchRawXY(rx, ry, 130) && rx > 0 && ry > 0) {
          xs[good] = (uint16_t)rx;
          ys[good] = (uint16_t)ry;
          good++;
        }
        delay(8);
      }
      if (good == 0) {
        int16_t rx = 0, ry = 0;
        readTouchRawXY(rx, ry, 90);
        p[corner].x = (uint16_t)max<int16_t>(rx, 1);
        p[corner].y = (uint16_t)max<int16_t>(ry, 1);
      } else {
        auto trimmedMedianMean = [&](uint16_t* arr, uint8_t n) -> uint16_t {
          for (uint8_t a = 1; a < n; ++a) {
            uint16_t v = arr[a];
            int8_t b = (int8_t)a - 1;
            while (b >= 0 && arr[b] > v) {
              arr[b + 1] = arr[b];
              --b;
            }
            arr[b + 1] = v;
          }
          const uint8_t lo = (n >= 6) ? (n / 4) : 0;
          const uint8_t hi = (n >= 6) ? (uint8_t)(n - lo) : n;
          uint32_t sum = 0;
          for (uint8_t idx = lo; idx < hi; ++idx) sum += arr[idx];
          return (uint16_t)(sum / (hi - lo));
        };
        p[corner].x = trimmedMedianMean(xs, good);
        p[corner].y = trimmedMedianMean(ys, good);
      }

      Serial.printf("[touch-cal] corner=%u raw=(%u, %u)\n", corner, p[corner].x, p[corner].y);

      while (isTouchDownDismiss(115)) {
        delay(8);
      }
    }

    const int32_t leftRawX = ((int32_t)p[0].x + p[3].x) / 2;
    const int32_t rightRawX = ((int32_t)p[1].x + p[2].x) / 2;
    const int32_t leftRawY = ((int32_t)p[0].y + p[3].y) / 2;
    const int32_t rightRawY = ((int32_t)p[1].y + p[2].y) / 2;
    const int32_t topRawX = ((int32_t)p[0].x + p[1].x) / 2;
    const int32_t botRawX = ((int32_t)p[2].x + p[3].x) / 2;
    const int32_t topRawY = ((int32_t)p[0].y + p[1].y) / 2;
    const int32_t botRawY = ((int32_t)p[2].y + p[3].y) / 2;

    const uint8_t swapXY = (abs(rightRawX - leftRawX) < abs(rightRawY - leftRawY)) ? 1 : 0;
    const uint8_t invertX = swapXY ? (leftRawY > rightRawY ? 1 : 0) : (leftRawX > rightRawX ? 1 : 0);
    const uint8_t invertY = swapXY ? (topRawX > botRawX ? 1 : 0) : (topRawY > botRawY ? 1 : 0);
    const uint8_t rot = (uint8_t)((swapXY & 0x01) | ((invertX & 0x01) << 1) | ((invertY & 0x01) << 2));

    uint16_t x0 = swapXY ? p[0].y : p[0].x;
    uint16_t x1 = x0;
    uint16_t y0 = swapXY ? p[0].x : p[0].y;
    uint16_t y1 = y0;
    for (uint8_t i = 1; i < 4; ++i) {
      const uint16_t rx = swapXY ? p[i].y : p[i].x;
      const uint16_t ry = swapXY ? p[i].x : p[i].y;
      if (rx < x0) x0 = rx;
      if (rx > x1) x1 = rx;
      if (ry < y0) y0 = ry;
      if (ry > y1) y1 = ry;
    }

    if (!isValidTouchCal(x0, x1, y0, y1)) {
      tft.fillScreen(bg);
      tft.setTextColor(UI_WARN, bg);
      tft.drawString("Tap spread too small!", tft.width() / 2, tft.height() / 2 - 8);
      tft.setTextColor(txt, bg);
      tft.drawString("Please tap the 4 corners", tft.width() / 2, tft.height() / 2 + 14);
      delay(1200);
      continue;
    }

    uint16_t params[5] = {x0, x1, y0, y1, rot};
    cydTouch.setTouch(params);

    const bool nvsOk = touchSaveCalibration(x0, x1, y0, y1, rot);
    auto& s = settings();
    s.touchXMin = x0;
    s.touchXMax = x1;
    s.touchYMin = y0;
    s.touchYMax = y1;
    (void)settingsSave();

    tft.fillScreen(bg);
    tft.setTextColor(nvsOk ? GREEN : UI_WARN, bg);
    tft.drawString(nvsOk ? "Calibration Saved" : "NVS Save Failed", tft.width() / 2, tft.height() / 2 - 20);
    tft.setTextFont(1);
    tft.setTextColor(txt, bg);
    char info[64];
    snprintf(info, sizeof(info), "X:%u..%u Y:%u..%u", x0, x1, y0, y1);
    tft.drawString(info, tft.width() / 2, tft.height() / 2 + 4);
    snprintf(info, sizeof(info), "swap=%u invX=%u invY=%u", swapXY, invertX, invertY);
    tft.drawString(info, tft.width() / 2, tft.height() / 2 + 20);
    tft.setTextDatum(TL_DATUM);

    Serial.printf("[touch-cal] saved=%d x0=%u x1=%u y0=%u y1=%u rot=%u\n",
                  nvsOk ? 1 : 0, x0, x1, y0, y1, rot);
    delay(900);
    return;
  }
  tft.setTextDatum(TL_DATUM);
}

#else

#if defined(BOARD_ESP32_DIV_V1)
SPIClass touchscreenSPI = SPIClass(VSPI);
#else
SPIClass touchscreenSPI = SPIClass(HSPI);
#endif

#ifndef XPT2046_IRQ
#define XPT2046_IRQ 255
#endif

XPT2046_Touchscreen ts(XPT2046_CS, XPT2046_IRQ);

#ifndef TOUCH_ROTATION
#if defined(BOARD_ESP32_DIV_V2)
#define TOUCH_ROTATION 0
#else
#define TOUCH_ROTATION TFT_ROTATION
#endif
#endif

#if TOUCH_SHARES_TFT_SPI
static void applyTouchRotation(int16_t rawX, int16_t rawY, int16_t& x, int16_t& y) {
  switch (TOUCH_ROTATION) {
    case 0: x = 4095 - rawY; y = rawX; break;
    case 1: x = rawX; y = rawY; break;
    case 2: x = rawY; y = 4095 - rawX; break;
    default: x = 4095 - rawX; y = 4095 - rawY; break;
  }
}

static bool readSharedTouchSample(int16_t& x, int16_t& y, int16_t& z, uint16_t zThresh) {
  if (!s_touchInitialized) {
    return false;
  }

  tft.endWrite();
  z = (int16_t)tft.getTouchRawZ();
  if (z < (int16_t)zThresh) {
    x = 0;
    y = 0;
    return false;
  }

  uint16_t rawX = 0;
  uint16_t rawY = 0;
  tft.getTouchRaw(&rawX, &rawY);
  applyTouchRotation((int16_t)rawX, (int16_t)rawY, x, y);
  return true;
}
#endif

static void ensureTouchSpiReady() {
#if !TOUCH_SHARES_TFT_SPI
  touchscreenSPI.begin(XPT2046_CLK, XPT2046_MISO, XPT2046_MOSI, XPT2046_CS);
#endif
}

static bool touchSampleOk(uint16_t zThresh, int16_t& rawX, int16_t& rawY) {
#if TOUCH_SHARES_TFT_SPI
  int16_t z = 0;
  return readSharedTouchSample(rawX, rawY, z, zThresh);
#else
  ensureTouchSpiReady();
#if defined(XPT2046_IRQ) && (XPT2046_IRQ < 255)
  if (!ts.tirqTouched()) {
    return false;
  }
#endif
  if (!ts.touched()) {
    return false;
  }
  TS_Point p = ts.getPoint();
  if (p.z < (int16_t)zThresh) {
    return false;
  }
  rawX = p.x;
  rawY = p.y;
  return true;
#endif
}

void setupTouchscreen() {
  if (s_touchInitialized) {
    return;
  }

#if TOUCH_SHARES_TFT_SPI
  pinMode(XPT2046_CS, OUTPUT);
  digitalWrite(XPT2046_CS, HIGH);
#else
  ensureTouchSpiReady();
  ts.begin(touchscreenSPI);
  ts.setRotation(TOUCH_ROTATION);
#endif

  s_touchInitialized = true;
}

bool touchLoadCalibration() { return false; }
bool touchSaveCalibration(uint16_t, uint16_t, uint16_t, uint16_t, uint8_t) { return false; }
void touchRunCalibrationScreen() {}

bool isTouchDown(uint16_t zThresh) {
  int16_t x = 0;
  int16_t y = 0;
  return touchSampleOk(zThresh, x, y);
}

bool isTouchDownDismiss(uint16_t zThresh) {
  return isTouchDown(zThresh);
}

bool readTouchRawXY(int16_t& x, int16_t& y, uint16_t zThresh) {
  return touchSampleOk(zThresh, x, y);
}

static void mapTouchToScreen(int16_t rawX, int16_t rawY, int& x, int& y) {
  auto& s = settings();
  x = ::map(rawX, s.touchXMin, s.touchXMax, 0, TFT_WIDTH - 1);
  y = ::map(rawY, s.touchYMax, s.touchYMin, 0, TFT_HEIGHT - 1);
}

bool readTouchXY(int& x, int& y) {
  int16_t rawX = 0;
  int16_t rawY = 0;
  if (!touchSampleOk(200, rawX, rawY)) {
    return false;
  }
  mapTouchToScreen(rawX, rawY, x, y);
  return true;
}

bool readTouchXYDismiss(int& x, int& y) {
  int16_t rawX = 0;
  int16_t rawY = 0;
  if (!touchSampleOk(120, rawX, rawY)) {
    return false;
  }
  mapTouchToScreen(rawX, rawY, x, y);
  return true;
}

#endif
