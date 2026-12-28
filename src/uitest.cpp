#ifdef UI_TEST
#include "state.h"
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

static void dumpScreen() {
  uint16_t row[320];
  Serial.printf("SCREEN %d %d\n", g_tft.width(), g_tft.height());
  for (int32_t line = 0; line < g_tft.height(); line++) {
    g_tft.readRect(0, line, g_tft.width(), 1, row);
    // readRect returns byte-swapped words, so the bytes sent are big-endian RGB565.
    Serial.write((const uint8_t *)row, g_tft.width() * 2);
  }
  Serial.print("\nEND\n");
  lastPollUs = 0; // the dump itself is not input latency
}

// Serial line commands (see tools/uitest.py):
// "T x y" one touch, "S" screen dump, "E n" n encoder detents (negative: CCW), "P" stats.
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
    if (commandLine[0] == 'S') dumpScreen();
    else if (commandLine[0] == 'P') printUiStats();
    else if (sscanf(commandLine, "E %d", &a) == 1) g_encoderSteps += a;
    break;
  }
  return false;
}
#endif
