// CYD resistive touch (XPT2046), on its own SPI bus and independent of the display object.
#pragma once

#include <Arduino.h>
#include <SPI.h>
#include <XPT2046_Touchscreen.h>

#ifdef BOARD_ORIGINAL
// The controller shares the display's SPI bus: the bus lock of beginTransaction() keeps the two tasks apart.
#define PIN_TOUCH_CS     5
#define PIN_TOUCH_IRQ  255  // poll: the original sketch never uses the interrupt line
SPIClass &displaySpi();     // src/display.cpp
#else
#define PIN_TOUCH_CLK   25
#define PIN_TOUCH_MISO  39
#define PIN_TOUCH_MOSI  32
#define PIN_TOUCH_CS 33  // not TOUCH_CS: that name would enable the TFT_eSPI touch driver
#define PIN_TOUCH_IRQ   36
#endif

// Raw readings at the screen edges in landscape (rotation 1). These are the defaults:
// SETUP > HARDWARE > Calibrate touch measures the panel and stores its own.
struct TouchCalibration {
  uint16_t magic;
  int16_t xMin, xMax, yMin, yMax;
};
const uint16_t TOUCH_CALIBRATION_MAGIC = 0x7C41;
#ifdef BOARD_ORIGINAL
// calDataH of the original sketch: the readings fall as x and y grow
const TouchCalibration TOUCH_DEFAULTS = {TOUCH_CALIBRATION_MAGIC, 3917, 387, 3801, 246};
#else
const TouchCalibration TOUCH_DEFAULTS = {TOUCH_CALIBRATION_MAGIC, 200, 3700, 240, 3800};
#endif

// Raw value at pixel 0 and at the last pixel, from the readings at two targets `inset` px inside the edges
constexpr int touchEdge(int rawNear, int rawFar, int inset, int size, bool isFar) {
  return rawNear + (rawFar - rawNear) * ((isFar ? size - 1 : 0) - inset) / (size - 2 * inset);
}
static_assert(touchEdge(400, 3200, 20, 320, false) == 200 && touchEdge(400, 3200, 20, 320, true) == 3390, "touch edges");

// A panel spans most of the 12 bit range: anything else is a missed target
#ifdef BOARD_ORIGINAL
constexpr bool isPlausibleSpan(int low, int high) { return low - high > 2500 && low - high < 4200; }
#else
constexpr bool isPlausibleSpan(int low, int high) { return high - low > 2500 && high - low < 4200; }
#endif

class CydTouch {
 public:
  void begin() {
#ifdef BOARD_ORIGINAL
    touchController.begin(displaySpi()); // already started by the display
#else
    touchSpi.begin(PIN_TOUCH_CLK, PIN_TOUCH_MISO, PIN_TOUCH_MOSI, -1);
    touchController.begin(touchSpi);
#endif
  }

  // Same numbering as the display rotation.
  void setRotation(uint8_t value) { rotation = value; }
  int width() const { return (rotation & 1) ? TFT_HEIGHT : TFT_WIDTH; }
  int height() const { return (rotation & 1) ? TFT_WIDTH : TFT_HEIGHT; }

  void setCalibration(const TouchCalibration &value) { calibration = value; }

  // Unmapped reading in landscape axes, for the calibration.
  bool getRaw(int &x, int &y) {
    touchController.setRotation(1);
    if (!touchController.touched()) return false;
    TS_Point p = touchController.getPoint();
    x = p.x;
    y = p.y;
    return true;
  }

  // Returns false and leaves x/y untouched when the screen is not pressed.
  bool getTouch(uint16_t *x, uint16_t *y) {
    touchController.setRotation(rotation);
    if (!touchController.touched()) return false;
    TS_Point p = touchController.getPoint();
    // In portrait the library swaps the axes (x = 4095 - landscape y, y = landscape x).
    bool landscape = rotation & 1;
    long sx = landscape ? map(p.x, calibration.xMin, calibration.xMax, 0, width() - 1)
                        : map(p.x, 4095 - calibration.yMax, 4095 - calibration.yMin, 0, width() - 1);
    long sy = landscape ? map(p.y, calibration.yMin, calibration.yMax, 0, height() - 1)
                        : map(p.y, calibration.xMin, calibration.xMax, 0, height() - 1);
    *x = constrain(sx, 0, width() - 1);
    *y = constrain(sy, 0, height() - 1);
    return true;
  }

 private:
#ifndef BOARD_ORIGINAL
  SPIClass touchSpi{VSPI};
#endif
  XPT2046_Touchscreen touchController{PIN_TOUCH_CS, PIN_TOUCH_IRQ};
  uint8_t rotation = 1;
  TouchCalibration calibration = TOUCH_DEFAULTS;
};
