#ifdef UI_TEST
#include "control.h"
#include "display.h"
#include "net.h"
#include "digi.h"
#include "ui_digi.h"
#include "ui_layout.h"
#include "lv_input.h"
#include "uitest.h"

uint32_t g_testHoldMs;

// The longest gap between two polls is the worst input latency.
static uint32_t lastPollUs, maxPassUs;

static void printUiStats() {
  Serial.printf("PERF pass_max_us=%u render_max_us=%u stack_free=%u heap=%u heap_min=%u block_max=%u disp_stack_free=%u lv_mem_max=%u heap8=%u heap8_min=%u block8_max=%u digi_slots=%u decode_ms=%u decode_max_ms=%u decodes=%u digi_stack_free=%u storage_writes=%u\n",
                maxPassUs, g_maxRenderUs.exchange(0), uxTaskGetStackHighWaterMark(NULL),
                ESP.getFreeHeap(), ESP.getMinFreeHeap(), ESP.getMaxAllocHeap(), uxTaskGetStackHighWaterMark(g_displayTask),
                unsigned(g_lvglPeakBytes),
                heap_caps_get_free_size(MALLOC_CAP_8BIT), heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT),
                heap_caps_get_largest_free_block(MALLOC_CAP_8BIT),
                g_digiSlots, g_digiDecodeMs, g_digiDecodeMaxMs, g_digi.decodeCount, g_digiStackFree, g_testStorageWrites);
  maxPassUs = 0;
}

// Serial line commands (see tools/uitest.py):
// "T x y" one touch, "L x y" one touch held long, "S" screen dump, "E n" n encoder detents (negative: CCW), "P" stats,
// "R" full repaint, "C epoch" sets the clock, "Q" which screen is up, "G x y1 y2" a drag on the decode list or the CW text, "H request" HTTP to our own server (0x01 stands for CR LF).
bool uiTestPoll(uint16_t *x, uint16_t *y, bool isScreenReady) {
  const size_t LINE_SIZE = 8192;  // a whole HTTP request for "H"; on the heap: static RAM is nearly full
  static char *commandLine = (char *)malloc(LINE_SIZE);
  static uint16_t commandLength = 0;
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
      if (commandLength < LINE_SIZE - 1) commandLine[commandLength++] = c;
      continue;
    }
    commandLine[commandLength] = 0;
    commandLength = 0;
    int a, b, to;
    bool isLong = sscanf(commandLine, "L %d %d", &a, &b) == 2;
    if (isLong or sscanf(commandLine, "T %d %d", &a, &b) == 2) {
      g_testHoldMs = isLong ? 1500 : 0;
      isTouchHeld = true;
      touchX = a;
      touchY = b;
    }
    else if (commandLine[0] == 'S') {
      publishShown(); // the dump shows the newest state
      g_isDumpRequested = true;
    }
    else if (commandLine[0] == 'Q') reportScreen();
    else if (sscanf(commandLine, "G %d %d %d", &a, &b, &to) == 3) { // a drag at x a, from y b to y to
      for (int i = 0; i <= 10; i++) {
        g_pointer = POINTER_DOWN | uint32_t(a) << 16 | uint32_t(b + (to - b) * i / 10);
        delay(40);
      }
      g_pointer = uint32_t(a) << 16 | uint32_t(to);
      // the decode list is scrolled by loopTask, not by LVGL
      if (g_digiScreen == SCREEN_DIGI) digiScrollBy((to - b) / DIGI_ROW_H);
    }
    else if (commandLine[0] == 'H') {
      String request(commandLine + 2);
      request.replace("\x01", "\r\n");
      netTestRequest(request.c_str());
    }
    else if (commandLine[0] == 'R') { g_repaintSeq++; publish(); }
    else if (commandLine[0] == 'P') printUiStats();
    else if (sscanf(commandLine, "C %d", &a) == 1) {  // a clock without a network
      timeval now = {a, 0};
      settimeofday(&now, nullptr);
    }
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
