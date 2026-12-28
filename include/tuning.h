// Arithmetic for several encoder detents applied in one retune. No hardware access.
#pragma once

#include <stdint.h>

// Detents closer together count more. level: 0 off, 1 low, 2 medium, 3 high.
// Inlined into the encoder interrupt: arithmetic only, no tables in flash.
__attribute__((always_inline)) inline int encoderMultiplier(uint32_t gapUs, bool isSameDirection, int level) {
  if (!level || !isSameDirection || gapUs >= 60000) return 1;
  return gapUs >= 25000 ? level + 1 : 2 << level;
}

// An accelerated turn stops on the band limit; only a turn that starts there wraps, by one step.
inline int stepsToLimit(uint16_t frequency, int steps, uint16_t step, uint16_t minimum, uint16_t maximum) {
  int room = steps > 0 ? maximum - frequency : frequency - minimum;
  int most = room > 0 ? (room + step - 1) / step : 1;
  if (steps > most) return most;
  return steps < -most ? -most : steps;
}

// The library's frequencyUp()/frequencyDown() rule, once per detent, but never past a limit: a step ends on it,
// and the next one wraps to the other.
inline uint16_t steppedFrequency(uint16_t frequency, int steps, uint16_t step, uint16_t minimum, uint16_t maximum) {
  for (; steps > 0; steps--)
    frequency = frequency >= maximum ? minimum : frequency + step < maximum ? frequency + step : maximum;
  for (; steps < 0; steps++)
    frequency = frequency <= minimum ? maximum : frequency - step > minimum ? frequency - step : minimum;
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
