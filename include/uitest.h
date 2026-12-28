// Serial test hook and timing stats of the cyd-uitest build (see tools/uitest.py).
#pragma once

#include <Arduino.h>

#ifdef UI_TEST
// Runs at most one serial command. Call once per touch poll: true means an injected touch in x/y.
bool uiTestPoll(uint16_t *x, uint16_t *y);

struct RenderTimer {  // times a full-screen repaint
  uint32_t startUs = micros();
  ~RenderTimer();
};
#define MEASURE_RENDER RenderTimer renderTimer
#else
#define MEASURE_RENDER
#endif
