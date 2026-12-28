#ifdef UI_TEST
#include "control.h"
#include "display.h"
#include "uitest.h"

// The longest gap between two polls is the worst input latency.
static uint32_t lastPollUs, maxPassUs, maxRenderUs;

RenderTimer::~RenderTimer() {
  maxRenderUs = max(maxRenderUs, uint32_t(micros() - startUs));
}

static void printUiStats() {
  Serial.printf("PERF pass_max_us=%u render_max_us=%u stack_free=%u heap=%u heap_min=%u block_max=%u\n",
                maxPassUs, maxRenderUs, uxTaskGetStackHighWaterMark(NULL),
                ESP.getFreeHeap(), ESP.getMinFreeHeap(), ESP.getMaxAllocHeap());
  maxPassUs = maxRenderUs = 0;
}

// Serial line commands (see tools/uitest.py):
// "T x y" one touch, "S" screen dump, "E n" n encoder detents (negative: CCW), "P" stats,
// "R" full repaint.
bool uiTestPoll(uint16_t *x, uint16_t *y) {
  static char commandLine[32];
  static uint8_t commandLength = 0;

  uint32_t now = micros();
  if (lastPollUs) maxPassUs = max(maxPassUs, uint32_t(now - lastPollUs));
  lastPollUs = now;

  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n') {
      if (commandLength < sizeof(commandLine) - 1) commandLine[commandLength++] = c;
      continue;
    }
    commandLine[commandLength] = 0;
    commandLength = 0;
    int a, b;
    if (sscanf(commandLine, "T %d %d", &a, &b) == 2) {
      *x = constrain(a, 0, g_touch.width() - 1);
      *y = constrain(b, 0, g_touch.height() - 1);
      return true;
    }
    if (commandLine[0] == 'S') {
      dumpScreen();
      lastPollUs = 0; // the dump itself is not input latency
    }
    else if (commandLine[0] == 'R') { g_repaintSeq++; publish(); }
    else if (commandLine[0] == 'P') printUiStats();
    else if (sscanf(commandLine, "E %d", &a) == 1) g_encoderSteps += a;
    break;
  }
  return false;
}
#endif
