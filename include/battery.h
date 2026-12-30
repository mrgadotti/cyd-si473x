// Battery math: the divider ratio from a voltage measured on the battery, and the percent of each type. No hardware.
#pragma once

#include <stdint.h>
#include <stdlib.h>

enum BatteryType : uint8_t { BATTERY_LI_1, BATTERY_LI_2, BATTERY_LI_3, BATTERY_CUSTOM, BATTERY_TYPE_COUNT }; // stored in NVS
const char *const BATTERY_TYPE_NAMES[BATTERY_TYPE_COUNT] = {"1 CELL", "2 CELLS", "3 CELLS", "CUSTOM"};

const float BATTERY_RATIO_DEFAULT = 2.0f;    // two equal resistors
const int BATTERY_PIN_MIN_MV = 200;          // an open or grounded pin still reads up to about 150 mV
const int BATTERY_PIN_MAX_MV = 3000;         // above, the ADC saturates
const uint8_t BATTERY_NO_PERCENT = 255;      // CUSTOM: volts only

inline bool isBatteryRatio(float ratio) { return ratio >= 1.0f && ratio <= 16.0f; } // false for NaN

// The text typed in SETUP, in volts: millivolts, or 0 if it is not a number in 2.5..30 V
inline int parseBatteryMv(const char *text) {
  char *end;
  float volts = strtof(text, &end);
  return end != text && !*end && volts >= 2.5f && volts <= 30.0f ? int(volts * 1000 + 0.5f) : 0;
}

// 0: refused
inline float batteryRatio(int batteryMv, int pinMv) {
  if (!batteryMv || pinMv < BATTERY_PIN_MIN_MV || pinMv > BATTERY_PIN_MAX_MV) return 0;
  float ratio = float(batteryMv) / pinMv;
  return isBatteryRatio(ratio) ? ratio : 0;
}

// Linear from 3.30 to 4.15 V per cell
inline uint8_t batteryPercent(uint8_t type, int mv) {
  if (type >= BATTERY_CUSTOM) return BATTERY_NO_PERCENT;
  int cells = type + 1, percent = (mv - 3300 * cells) * 100 / (850 * cells);
  return percent < 0 ? 0 : percent > 100 ? 100 : percent;
}
