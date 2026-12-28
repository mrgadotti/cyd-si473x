// The display task, pinned to core 0: the only caller of the display module, so the only user of the TFT.
// The control side (loopTask, core 1) hands it the newest UiState through a one-slot mailbox.

#include <Arduino.h>
#include "display.h"

const int DISPLAY_CORE = 0;
const uint32_t DISPLAY_STACK_BYTES = 8192; // generous: trim after reading disp_stack_free on the board
const uint32_t FRAME_WAIT_MS = 20;         // paces the name scroll and the cursor blink
const uint32_t SAVER_WAIT_MS = 5;          // the saver sweep moves once per render
const uint32_t INIT_WAIT_MS = 2000;

std::atomic<uint32_t> g_shownSeq{0}, g_shownScreenSeq{0}, g_maxRenderUs{0};
TaskHandle_t g_displayTask;
#ifdef UI_TEST
std::atomic<bool> g_isDumpRequested{false};
#endif

static QueueHandle_t mailbox;
static std::atomic<bool> isReady{false};

static void displayTask(void *) {
  static UiState state;
  bool hasState = false;
  displayInit();
  isReady = true;
  for (;;) {
    uint32_t waitMs = state.screen == SCREEN_SAVER ? SAVER_WAIT_MS : FRAME_WAIT_MS;
    if (xQueueReceive(mailbox, &state, pdMS_TO_TICKS(waitMs))) hasState = true;
    if (!hasState) continue;
    uint32_t startUs = micros();
    render(state); // also without news: the animations move here
    uint32_t renderUs = micros() - startUs;
    if (renderUs > g_maxRenderUs) g_maxRenderUs = renderUs;
    g_shownScreenSeq = state.screenSeq;
    g_shownSeq = state.seq;
#ifdef UI_TEST
    if (g_isDumpRequested) {
      dumpScreen();
      g_isDumpRequested = false;
    }
#endif
    vTaskDelay(1); // the idle task of this core feeds the watchdog, even when news never stops
  }
}

void displayStart() {
  mailbox = xQueueCreate(1, sizeof(UiState));
  configASSERT(mailbox);
  BaseType_t isCreated = xTaskCreatePinnedToCore(displayTask, "display", DISPLAY_STACK_BYTES, nullptr, 1, &g_displayTask, DISPLAY_CORE);
  configASSERT(isCreated == pdPASS);
  // the caller goes on to set up pins and buses: not while tft.init() does the same on the other core
  for (uint32_t startMs = millis(); !isReady && millis() - startMs < INIT_WAIT_MS;) delay(1);
}

void displaySend(const UiState &state) {
  xQueueOverwrite(mailbox, &state); // never blocks: a state not yet drawn is replaced
}
