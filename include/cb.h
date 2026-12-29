// CB channel grids in kHz. No hardware access.
#pragma once

#include <stdint.h>

// Stored in NVS: append only.
enum CbGrid : uint8_t { CB_40, CB_EU, CB_BR, CB_GRID_COUNT };

const char *const CB_GRID_NAMES[CB_GRID_COUNT] = {"40", "EU", "BR"};

inline int cbCount(uint8_t grid) { return grid == CB_40 ? 40 : grid < CB_GRID_COUNT ? 80 : 0; }

// Channel 1..cbCount(grid).
// 40: the FCC and CEPT channels. EU: those plus the German channels 41 to 80, below them.
// BR: ANATEL Resolucao 444/2006, table 1 (the telecommand channels 1T to 5T are left out).
inline uint16_t cbFrequency(uint8_t grid, int channel) {
  // 1..40 are the same in every grid: note the gaps and that 23 is above 24 and 25
  static const uint16_t FIRST[40] = {
      26965, 26975, 26985, 27005, 27015, 27025, 27035, 27055, 27065, 27075, 27085, 27105, 27115, 27125,
      27135, 27155, 27165, 27175, 27185, 27205, 27215, 27225, 27255, 27235, 27245, 27265, 27275, 27285,
      27295, 27305, 27315, 27325, 27335, 27345, 27355, 27365, 27375, 27385, 27395, 27405};
  static const uint16_t BRAZIL_UPPER[40] = {
      27415, 27425, 27435, 27455, 27465, 27475, 27485, 27505, 27515, 27525, 27535, 27555, 27565, 27575,
      27585, 27605, 27615, 27625, 27635, 27655, 27665, 27675, 27705, 27685, 27695, 27715, 27725, 27735,
      27745, 27755, 27765, 27775, 27785, 27795, 27805, 27815, 27825, 27835, 27845, 27855};
  if (channel <= 40) return FIRST[channel - 1];
  return grid == CB_EU ? 26565 + (channel - 41) * 10 : BRAZIL_UPPER[channel - 41];
}

// 0: not on a channel of the grid
inline int cbChannel(uint8_t grid, int kHz) {
  for (int channel = 1; channel <= cbCount(grid); channel++)
    if (cbFrequency(grid, channel) == kHz) return channel;
  return 0;
}

// The kHz to step from. In SSB the dial has Hz (the BFO): rounded away from the turn, so no channel is skipped.
inline int cbDialKHz(long hz, int steps) { return (hz + (steps > 0 ? 0 : 999)) / 1000; }

// The channel closest to a frequency
inline int cbNearest(uint8_t grid, int kHz) {
  int best = 1, bestGap = INT32_MAX;
  for (int channel = 1; channel <= cbCount(grid); channel++) {
    int gap = cbFrequency(grid, channel) - kHz;
    if (gap < 0) gap = -gap;
    if (gap < bestGap) {
      best = channel;
      bestGap = gap;
    }
  }
  return best;
}

// Frequency after `steps` channels, by number and wrapping. From between channels the first step goes to the
// neighbour in the direction of the turn.
inline uint16_t cbStepped(uint8_t grid, int kHz, int steps) {
  int count = cbCount(grid), channel = cbChannel(grid, kHz), direction = steps > 0 ? 1 : -1;
  if (!count || !steps) return kHz;
  if (!channel) {
    int best = 0; // the closest one that way
    for (int c = 1; c <= count; c++) {
      int gap = (cbFrequency(grid, c) - kHz) * direction;
      if (gap > 0 && (!best || gap < (cbFrequency(grid, best) - kHz) * direction)) best = c;
    }
    channel = best ? best : cbNearest(grid, kHz);
    steps -= direction;
  }
  return cbFrequency(grid, ((channel - 1 + steps) % count + count) % count + 1);
}
