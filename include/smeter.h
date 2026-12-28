#pragma once

// Bar length for the S-meter drawn by uiDrawSMeterScale(): 12 px per S unit up to S9, 16 px per 10 dB above.
// S9 is 34 dBuV below 30 MHz and 14 dBuV above it (IARU Region 1 R.1), 6 dB per S unit.
inline int sMeterBarPixels(int rssiDbuv, bool isVhf) {
  if (rssiDbuv <= 0) return 0;  // the chip's floor, not a measurement: show an empty meter
  int overS9Db = rssiDbuv - (isVhf ? 14 : 34);
  if (overS9Db <= 0) return 108 + 2 * overS9Db;
  int barPixels = 108 + overS9Db * 8 / 5;
  return barPixels < 208 ? barPixels : 208;
}
