// The NEW screen of the display module, after the top of the Yaesu FT-DX10's: needle S-meter, the two VFOs, status
// boxes with the passband shape, and two pages of function keys where that radio has its scopes.

#include <Arduino.h>
#include "display_pages.h"
#include "smeter.h"

namespace {

struct {
  UiNeedle meter;
  lv_obj_t *vfo, *vfoOther, *mode, *name, *frequency, *mark, *unit, *modeB, *frequencyB, *value[4], *filter, *info, *rssi, *snr;
} w;

}  // namespace

void newScreenBuild(lv_obj_t *p, const UiState &s) {
  bool v = s.isVertical;
  int width = v ? 240 : 320;
  w = {};
  largeMeter(p, w.meter, v);
  w.rssi = uiLabel(p, uiFontSmall, UI_DX_CYAN, 2, 87, 70);
  w.snr = uiLabel(p, uiFontSmall, UI_ORANGE, width - 72, 87, 70, UI_RIGHT);
  w.name = uiLabel(p, uiFontSmall, UI_GREY, 74, 87, width - 148, UI_CENTER);

  // the active VFO: badges beside (landscape) or over (portrait) the large frequency
  int rightX = v ? 208 : 206, baseline = v ? 141 : 123;
  w.vfo = uiBadge(p, 2, 94, 44, 15, UI_BADGE_GREY);
  w.mode = uiBadge(p, v ? 50 : 2, v ? 94 : 110, 44, 15, UI_DX_RED);
  w.frequency = uiLabel(p, uiFontFreqNew, UI_WHITE, rightX - 158, baseline, 158, UI_RIGHT);
  w.mark = uiRect(p, 0, baseline + 2, 16, 2, UI_ORANGE);
  w.unit = uiLabel(p, uiFontSmall, UI_GREY, rightX + 2, baseline, 28);

  // the other one, which A/B brings
  w.vfoOther = uiBadge(p, v ? 2 : 232, v ? 147 : 94, 42, 15, UI_BADGE_GREY);
  w.modeB = uiBadge(p, v ? 48 : 276, v ? 147 : 94, v ? 40 : 42, 15, UI_DX_RED);
  w.frequencyB = uiLabel(p, v ? uiFontLarge : uiFontKey, UI_GREY, v ? 92 : 230, v ? 162 : 123, v ? 116 : 88, UI_RIGHT);

  static const char *const CAPTIONS[] = {"ATT", "AGC", "WIDTH", "STEP"};
  int boxY = v ? 168 : 128, boxW = v ? 60 : 50;
  for (int i = 0; i < 4; i++) w.value[i] = uiStatusBox(p, i * boxW, boxY, boxW - 1, CAPTIONS[i]);
  w.filter = uiFilter(p, v ? 120 : 202, v ? 201 : 128, 118, 30);
  w.info = uiLabel(p, uiFontSmall, UI_ORANGE, 2, v ? 221 : 171, v ? 116 : 316);
}

void newScreenUpdate(lv_obj_t *p, const UiState &s) {
  bool v = s.isVertical;
  uiSetNeedle(w.meter, sMeterBarPixels(s.meterRssi, s.mode == MODE_FM), s.isNeedleSlow);

  char frequency[16], text[32];
  const char *unit = formatFrequency(frequency, s.frequency, s.bandType, s.mode, s.tuneBfoHz);
  uiSetText(w.frequency, frequency);
  uiSetText(w.unit, unit);
  uiSetText(w.mode, s.modeName);
  uiSetText(w.vfo, s.isVfoB ? "VFO-B" : "VFO-A");
  uiSetText(w.vfoOther, s.isVfoB ? "VFO-A" : "VFO-B");
  uiSetShown(w.mark, isSsbMode(s.mode));
  if (isSsbMode(s.mode)) { // underline of the digit the encoder steps
    int fromRight = s.tuneDigit == 0 ? 3 : s.tuneDigit == 1 ? 1 : 0;
    int x = v ? 208 : 206, length = strlen(frequency);
    for (int i = 0; i <= fromRight && i < length; i++)
      x -= lv_font_get_glyph_width(&uiFontFreqNew, frequency[length - 1 - i], 0);
    if (lv_obj_get_style_x(w.mark, LV_PART_MAIN) != x + 2) lv_obj_set_x(w.mark, x + 2);
  }
  char band[8];
  uiSetText(w.name, s.mode == MODE_FM && s.rdsName[0] ? s.rdsName : formatBand(band, s));

  formatFrequency(frequency, s.bFrequency, s.bBandType, s.bMode, s.bBfoHz);
  uiSetText(w.frequencyB, frequency);
  uiSetText(w.modeB, s.bModeName);

  char value[12];
  formatAttenuator(value, s);
  uiSetText(w.value[0], value);
  uiSetText(w.value[1], s.agcMode == 1 ? "ON" : "OFF");
  formatBandwidth(value, s);
  uiSetText(w.value[2], value);
  if (s.cbChannel) strcpy(value, "CH");
  else if (isSsbMode(s.mode)) strcpy(value, s.tuneDigit == 0 ? "1k" : s.tuneDigit == 1 ? "100" : "10");
  else snprintf(value, sizeof(value), "%uk", s.mode == MODE_FM ? s.stepKHz10 * 10 : s.stepKHz10);
  uiSetText(w.value[3], value);
  uiSetFilter(w.filter, filterShape(s));

  snprintf(text, sizeof(text), "RSSI %u", s.rssi);
  uiSetText(w.rssi, text);
  snprintf(text, sizeof(text), "SNR %u", s.snr);
  uiSetText(w.snr, text);

  // what the encoder is on, the seek, or the manual BFO
  text[0] = 0;
  if (s.adjust) {
    const char *name = formatAdjust(value, s);
    snprintf(text, sizeof(text), "%s %s", name, value);
  } else if (s.seek) strcpy(text, "SEEK");
  else if (isSsbMode(s.mode) && s.manualBfoHz) snprintf(text, sizeof(text), "BFO %+d Hz", s.manualBfoHz);
  uiSetText(w.info, text);

  pageKeys(p, s, s.layout);
}
