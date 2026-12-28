// CYD resistive touch (XPT2046), on its own SPI bus and independent of the display object.
#pragma once

#include <Arduino.h>
#include <SPI.h>
#include <XPT2046_Touchscreen.h>

#define PIN_TOUCH_CLK   25
#define PIN_TOUCH_MISO  39
#define PIN_TOUCH_MOSI  32
#define PIN_TOUCH_CS 33  // not TOUCH_CS: that name would enable the TFT_eSPI touch driver
#define PIN_TOUCH_IRQ   36

// Raw readings at the screen edges in landscape (rotation 1).
// Resistive panels differ from unit to unit: calibrate here.
#define TOUCH_RAW_X_MIN  200
#define TOUCH_RAW_X_MAX 3700
#define TOUCH_RAW_Y_MIN  240
#define TOUCH_RAW_Y_MAX 3800

class CydTouch {
 public:
  void begin() {
    touchSpi.begin(PIN_TOUCH_CLK, PIN_TOUCH_MISO, PIN_TOUCH_MOSI, -1);
    touchController.begin(touchSpi);
  }

  // Same numbering as the display rotation.
  void setRotation(uint8_t value) { rotation = value; }
  int width() const { return (rotation & 1) ? TFT_HEIGHT : TFT_WIDTH; }
  int height() const { return (rotation & 1) ? TFT_WIDTH : TFT_HEIGHT; }

  // Returns false and leaves x/y untouched when the screen is not pressed.
  bool getTouch(uint16_t *x, uint16_t *y) {
    touchController.setRotation(rotation);
    if (!touchController.touched()) return false;
    TS_Point p = touchController.getPoint();
    // In portrait the library swaps the axes (x = 4095 - landscape y, y = landscape x).
    bool landscape = rotation & 1;
    long sx = landscape ? map(p.x, TOUCH_RAW_X_MIN, TOUCH_RAW_X_MAX, 0, width() - 1)
                        : map(p.x, 4095 - TOUCH_RAW_Y_MAX, 4095 - TOUCH_RAW_Y_MIN, 0, width() - 1);
    long sy = landscape ? map(p.y, TOUCH_RAW_Y_MIN, TOUCH_RAW_Y_MAX, 0, height() - 1)
                        : map(p.y, TOUCH_RAW_X_MIN, TOUCH_RAW_X_MAX, 0, height() - 1);
    *x = constrain(sx, 0, width() - 1);
    *y = constrain(sy, 0, height() - 1);
    return true;
  }

 private:
  SPIClass touchSpi{VSPI};
  XPT2046_Touchscreen touchController{PIN_TOUCH_CS, PIN_TOUCH_IRQ};
  uint8_t rotation = 1;
};
