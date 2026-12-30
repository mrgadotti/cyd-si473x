#include "ui_digi.h"

#include "control.h"
#include "digi.h"
#include "input.h"
#include "net.h"
#include "ui_buttons.h"
#include "ui_layout.h"
#include "ui_setup.h"

// The audio filter selected for the mode, up to the end of the waterfall's axis; FM has none to select
static int audioSpanHz() {
  if (g_currentMode == MODE_FM) return DIGI_SPAN_MAX_HZ;
  const char *kHz = g_currentMode == MODE_AM ? amBandwidthLabels[g_amBandwidthIndex] : ssbBandwidthLabels[g_ssbBandwidthIndex];
  return min(int(lroundf(atof(kHz) * 1000)), DIGI_SPAN_MAX_HZ);
}

// The view holds on to a decode, so what arrives while scrolled back does not move it
void digiScrollBy(int rows) {
  g_digiEnd = digiViewEnd(g_digiEnd, g_digi.decodeCount, DIGI_ROWS, digiListRows(g_isScreenVertical), rows);
}

// Follows a finger on the decode list until it leaves: down goes back in time
static void dragList(uint16_t y) {
  uint32_t lastMs = millis();
  int anchor = y;
  while (millis() - lastMs < 50) {
    uint16_t x, next;
    if (g_touch.getTouch(&x, &next)) {
      lastMs = millis();
      int rows = (int(next) - anchor) / DIGI_ROW_H;
      if (rows) {
        anchor += rows * DIGI_ROW_H;
        digiScrollBy(rows);
      }
    }
    publish();
    delay(10);
  }
  g_lastActivityMs = millis();
}

void cwToneBy(int detents) { digiSetCwTone(cwToneClamp(digiCwTone() + detents * CW_TONE_STEP_HZ, audioSpanHz())); }

void openDigiScreen(uint8_t screen) {
  g_digiScreen = screen;
  g_isThirdPageShown = false;
  g_isSubScreenShown = true;
  g_digiEnd = 0;
  g_isEncoderTone = false;
  cwToneBy(0);  // the filter may have narrowed since
  g_isEncoderScroll = screen == SCREEN_DIGI;  // CW: the encoder tunes the tone onto the red mark
  digiStart(screen == SCREEN_CW ? DIGI_CW : DigiMode(g_digiMode), g_si4735.isDemo, audioSpanHz());
}

void handleDigiScreen() {
  bool isCw = g_digiScreen == SCREEN_CW;
  if ((isCw ? cwTextZone(g_isScreenVertical) : digiListZone(g_isScreenVertical)).contains(g_touchX, g_touchY)) {
    if (isCw) forwardTouch(g_touchX, g_touchY);
    else dragList(g_touchY);
    g_touchX = g_touchY = 0;
    return;
  }
  int n = pressTouchedButton(isCw ? LAYOUT_CW : LAYOUT_DIGI);
  if (n == BUTTON_DIGI_MODE) {
    g_digiMode = g_digiMode == DIGI_FT8 ? DIGI_FT4 : DIGI_FT8;
    g_digiEnd = 0;
    publish();
    digiStart(DigiMode(g_digiMode), g_si4735.isDemo, audioSpanHz());
  }
  if (n == BUTTON_DIGI_SCROLL) {
    g_isEncoderScroll = !g_isEncoderScroll;
    g_isEncoderTone = false;
  }
  if (isCw and n == BUTTON_CW_TONE) {
    g_isEncoderTone = !g_isEncoderTone;
    g_isEncoderScroll = false;
  }
  if (n == BUTTON_DIGI_CLEAR) {
    digiClear();
    g_digiEnd = 0;
  }
  if (n == BUTTON_DIGI_BACK) {
    g_digiScreen = 0;
    g_isSubScreenShown = false;
    g_isThirdPageShown = true;
    publish();
    digiStop();
    netSleep(false);  // Wi-Fi and the web server again, if they were on
  }
}

