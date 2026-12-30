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

void openDigiScreen(uint8_t screen) {
  g_digiScreen = screen;
  g_isThirdPageShown = false;
  g_isSubScreenShown = true;
  g_isEncoderScroll = screen == SCREEN_DIGI;  // CW: the encoder tunes the tone onto the red mark
  digiStart(screen == SCREEN_CW ? DIGI_CW : DigiMode(g_digiMode), g_si4735.isDemo, audioSpanHz());
}

void handleDigiScreen() {
  bool isCw = g_digiScreen == SCREEN_CW;
  if (digiScrollZone(g_isScreenVertical).contains(g_touchX, g_touchY)) {
    forwardTouch(g_touchX, g_touchY);
    g_touchX = g_touchY = 0;
    return;
  }
  int n = pressTouchedButton(isCw ? LAYOUT_CW : LAYOUT_DIGI);
  if (n == BUTTON_DIGI_MODE) {
    g_digiMode = g_digiMode == DIGI_FT8 ? DIGI_FT4 : DIGI_FT8;
    publish();
    digiStart(DigiMode(g_digiMode), g_si4735.isDemo, audioSpanHz());
  }
  if (n == BUTTON_DIGI_SCROLL) g_isEncoderScroll = !g_isEncoderScroll;
  if (n == BUTTON_DIGI_CLEAR) digiClear();
  if (n == BUTTON_DIGI_BACK) {
    g_digiScreen = 0;
    g_isSubScreenShown = false;
    g_isThirdPageShown = true;
    publish();
    digiStop();
    netSleep(false);  // Wi-Fi and the web server again, if they were on
  }
}

