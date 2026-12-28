// Host self-check of include/tuning.h:
//     g++ -Wall -I include tools/test_tuning.cpp -o /tmp/test_tuning && /tmp/test_tuning
#include <assert.h>
#include <stdio.h>
#include "tuning.h"

int main() {
  // off, slow turns and reversals count once
  assert(encoderMultiplier(1000, true, 0) == 1);
  assert(encoderMultiplier(60000, true, 3) == 1);
  assert(encoderMultiplier(1000, false, 3) == 1);
  // low, medium, high
  assert(encoderMultiplier(40000, true, 1) == 2 && encoderMultiplier(10000, true, 1) == 4);
  assert(encoderMultiplier(40000, true, 2) == 3 && encoderMultiplier(10000, true, 2) == 8);
  assert(encoderMultiplier(40000, true, 3) == 4 && encoderMultiplier(10000, true, 3) == 16);

  // an accelerated turn stops on the limit; from the limit it takes one step, the wrap
  assert(stepsToLimit(1690, 64, 10, 520, 1710) == 2);
  assert(stepsToLimit(1710, 64, 10, 520, 1710) == 1);
  assert(stepsToLimit(525, -64, 10, 520, 1710) == -1);
  assert(stepsToLimit(1000, -8, 10, 520, 1710) == -8);

  // a step never leaves the band, also from a frequency off the raster
  assert(steppedFrequency(1705, 1, 10, 520, 1710) == 1710);
  assert(steppedFrequency(1710, 1, 10, 520, 1710) == 520);
  assert(steppedFrequency(525, -1, 10, 520, 1710) == 520);
  assert(steppedFrequency(520, -1, 10, 520, 1710) == 1710);
  assert(steppedFrequency(1182, -8, 10, 520, 1710) == 1102);

  // the SSB dial stops at the band limit
  int kHz = 7290, offsetHz = 0;
  turnSsbDial(128, 1000, 6900, 7300, kHz, offsetHz);
  assert(kHz * 1000 - offsetHz == 7300000);

  puts("tuning OK");
}
