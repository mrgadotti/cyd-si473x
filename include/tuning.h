// Arithmetic for several encoder detents applied in one retune. No hardware access.
#pragma once

#include <stdint.h>

// The library's frequencyUp()/frequencyDown() rule, once per detent: past a limit, wrap to the other one.
inline uint16_t steppedFrequency(uint16_t frequency, int steps, uint16_t step, uint16_t minimum, uint16_t maximum) {
  for (; steps > 0; steps--) frequency = frequency >= maximum ? minimum : frequency + step;
  for (; steps < 0; steps++) frequency = frequency <= minimum ? maximum : frequency - step;
  return frequency;
}

// SSB dial, one detent per iteration: the offset runs against the knob, stops at the band
// limits and carries into the tuned frequency every 16 kHz. Returns true if it carried.
inline bool turnSsbDial(int steps, int stepHz, int minimumKHz, int maximumKHz, int &kHz, int &offsetHz) {
  bool hasCarried = false;
  for (; steps > 0; steps--) {
    offsetHz -= stepHz;
    if (kHz * 1000 - offsetHz > maximumKHz * 1000) { kHz = maximumKHz; offsetHz = 0; }
    if (offsetHz <= -16000) { offsetHz += 16000; kHz += 16; hasCarried = true; }
  }
  for (; steps < 0; steps++) {
    offsetHz += stepHz;
    if (kHz * 1000 - offsetHz < minimumKHz * 1000) { kHz = minimumKHz; offsetHz = 0; }
    if (offsetHz >= 16000) { offsetHz -= 16000; kHz -= 16; hasCarried = true; }
  }
  return hasCarried;
}
