// What it takes to restore a tuned station: the VFOs, the band stacks and the recall frequency. No hardware access.
#pragma once

#include <stdint.h>

struct Vfo { // stored in NVS as is
  uint8_t  band, mode, step, bandwidth; // mode: MODE_FM..MODE_AM; step: kHz, FM in 10 kHz
  uint16_t frequency;                   // chip units: 10 kHz on FM, else kHz
  int16_t  bfoHz;                       // SSB dial offset without the CW shift
  uint8_t  isCw;
};
static_assert(sizeof(Vfo) == 10, "Vfo layout is stored in NVS");

// A stored VFO indexes tables and drives the chip. minimum and maximum: the limits of its band; isFmBand: band 0.
inline bool isVfoValid(const Vfo &v, bool isFmBand, uint16_t minimum, uint16_t maximum) {
  bool isFm = v.mode == 0, isAm = v.mode == 3;
  if (v.mode > 3 || isFm != isFmBand || v.isCw > 1) return false;
  if (v.frequency < minimum || v.frequency > maximum) return false;
  if (isFm ? v.step != 1 && v.step != 10 : v.step != 1 && v.step != 5 && v.step != 9 && v.step != 10) return false;
  return v.bandwidth < (isFm ? 5 : isAm ? 7 : 6) && v.bfoHz > -17000 && v.bfoHz < 17000;
}

// Three registers per band: the one in use and two behind it. Moves `current` to the back and returns the next
// one, which may be empty (never stored): the caller checks it and otherwise stays where it is.
const int STACK_BEHIND = 2;
inline Vfo rotateStack(Vfo (&behind)[STACK_BEHIND], const Vfo &current) {
  Vfo next = behind[0];
  behind[0] = behind[1];
  behind[1] = current;
  return next;
}
