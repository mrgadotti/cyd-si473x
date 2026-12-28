#ifdef UI_TEST
#include "control.h"
#include "display.h"
#include "uitest.h"

// The longest gap between two polls is the worst input latency.
static uint32_t lastPollUs, maxPassUs;

static void printUiStats() {
  Serial.printf("PERF pass_max_us=%u render_max_us=%u stack_free=%u heap=%u heap_min=%u block_max=%u disp_stack_free=%u lv_mem_max=%u\n",
                maxPassUs, g_maxRenderUs.exchange(0), uxTaskGetStackHighWaterMark(NULL),
                ESP.getFreeHeap(), ESP.getMinFreeHeap(), ESP.getMaxAllocHeap(), uxTaskGetStackHighWaterMark(g_displayTask),
                unsigned(g_lvglPeakBytes));
  maxPassUs = 0;
}

// Serial line commands (see tools/uitest.py):
// "T x y" one touch, "S" screen dump, "E n" n encoder detents (negative: CCW), "P" stats,
// "R" full repaint, "Q" which screen is up.
bool uiTestPoll(uint16_t *x, uint16_t *y, bool isScreenReady) {
  static char commandLine[32];
  static uint8_t commandLength = 0;
  static bool isTouchHeld;
  static int touchX, touchY;

  uint32_t now = micros();
  if (lastPollUs) maxPassUs = max(maxPassUs, uint32_t(now - lastPollUs));
  lastPollUs = now;

  // the display task is writing a dump: nothing else may be printed until it ends
  if (g_isDumpRequested) return false;

  while (!isTouchHeld and Serial.available()) {
    char c = Serial.read();
    if (c != '\n') {
      if (commandLength < sizeof(commandLine) - 1) commandLine[commandLength++] = c;
      continue;
    }
    commandLine[commandLength] = 0;
    commandLength = 0;
    int a, b;
    if (sscanf(commandLine, "T %d %d", &a, &b) == 2) {
      isTouchHeld = true;
      touchX = a;
      touchY = b;
    }
    else if (commandLine[0] == 'S') {
      publishShown(); // the dump shows the newest state
      g_isDumpRequested = true;
    }
    else if (commandLine[0] == 'Q') reportScreen();
    else if (commandLine[0] == 'R') { g_repaintSeq++; publish(); }
    else if (commandLine[0] == 'P') printUiStats();
    else if (sscanf(commandLine, "E %d", &a) == 1) g_encoderSteps += a;
    break;
  }
  if (isTouchHeld and isScreenReady) {
    isTouchHeld = false;
    *x = constrain(touchX, 0, g_touch.width() - 1);
    *y = constrain(touchY, 0, g_touch.height() - 1);
    return true;
  }
  return false;
}
#endif
