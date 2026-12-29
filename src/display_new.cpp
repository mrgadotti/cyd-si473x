// The NEW screen of the display module, after the top of the Yaesu FT-DX10's: needle S-meter, the two VFOs, status
// boxes with the passband shape, and two pages of function keys where that radio has its scopes.

#include <Arduino.h>
#include "display_pages.h"
#include "smeter.h"

namespace {

struct {
  UiNeedle meter;
  UiPopup popup;
  lv_obj_t *vfo, *vfoOther, *mode, *name, *frequency, *mark, *unit, *modeB, *frequencyB, *value[4], *filter, *info, *rssi, *snr;
} w;

}  // namespace

void newScreenBuild(lv_obj_t *p, const UiState &s) {
  bool v = s.isVertical;
  int width = v ? 240 : 320;
  w = {};
  largeMeter(p, w.meter, v);
  w.rssi = uiLabel(p, uiFontSmall, UI_DX_CYAN, 2, 87, 88);
  w.snr = uiLabel(p, uiFontSmall, UI_ORANGE, width - 72, 87, 70, UI_RIGHT);
  w.name = uiLabel(p, uiFontSmall, UI_GREY, 90, 87, width - 164, UI_CENTER);

  // the active VFO: badges beside (landscape) or over (portrait) the large frequency
  int rightX = v ? 208 : 206, baseline = v ? 141 : 123;
  w.vfo = uiBadge(p, 2, 94, 44, 15, UI_BADGE_GREY);
  w.mode = uiBadge(p, v ? 50 : 2, v ? 94 : 110, 44, 15, UI_DX_BADGE);
  w.frequency = uiLabel(p, uiFontFreqNew, UI_WHITE, rightX - 158, baseline, 158, UI_RIGHT);
  lv_label_set_long_mode(w.frequency, LV_LABEL_LONG_MODE_WRAP);  // CLIP would cut the slant past the last cell
  w.mark = uiRect(p, 0, baseline + 2, 16, 2, UI_ORANGE);
  w.unit = uiLabel(p, uiFontSmall, UI_GREY, rightX + 2, baseline, 28);

  // the other one, which A/B brings
  w.vfoOther = uiBadge(p, v ? 2 : 232, v ? 147 : 94, 42, 15, UI_BADGE_GREY);
  w.modeB = uiBadge(p, v ? 48 : 276, v ? 147 : 94, v ? 40 : 42, 15, UI_DX_BADGE);
  w.frequencyB = uiLabel(p, v ? uiFontLarge : uiFontKey, UI_GREY, v ? 92 : 230, v ? 162 : 123, v ? 116 : 88, UI_RIGHT);

  int boxY = v ? 168 : 128, boxW = v ? 60 : 50;
  statusBoxesBuild(p, w.value, boxY, boxW);
  w.filter = uiFilter(p, v ? 120 : 202, v ? 201 : 128, 118, 30);
  w.info = uiLabel(p, uiFontSmall, UI_ORANGE, 2, v ? 221 : 171, v ? 116 : 316);
  w.popup = uiPopup(p, 0, v ? 168 : 128, width, 30);  // last: over the status boxes
}

void newScreenUpdate(lv_obj_t *p, const UiState &s) {
  bool v = s.isVertical;
  uiSetNeedle(w.meter, sMeterBarPixels(s.meterRssi, s.mode == MODE_FM), s.isNeedleSlow);

  char frequency[16], text[32];
  const char *unit = formatReadout(frequency, s);
  uiSetText(w.frequency, frequency);
  uiSetText(w.unit, unit);
  uiSetText(w.mode, s.modeName);
  uiSetText(w.vfo, s.isVfoB ? "VFO-B" : "VFO-A");
  uiSetText(w.vfoOther, s.isVfoB ? "VFO-A" : "VFO-B");
  showDigitMark(w.mark, s, frequency, v ? 208 : 206, uiFontFreqNew);
  uiSetText(w.name, s.mode == MODE_FM && s.rdsName[0] ? s.rdsName : s.bandName);

  formatFrequency(frequency, s.bFrequency, s.bBandType, s.bMode, s.bBfoHz);
  uiSetText(w.frequencyB, frequency);
  uiSetText(w.modeB, s.bModeName);

  statusBoxesUpdate(w.value, s);
  uiSetFilter(w.filter, filterShape(s));

  snprintf(text, sizeof(text), "RSSI %u dBuV", s.rssi);
  uiSetText(w.rssi, text);
  snprintf(text, sizeof(text), "SNR %u dB", s.snr);
  uiSetText(w.snr, text);

  showAdjust(w.popup, s);
  // the seek or the manual BFO
  text[0] = 0;
  if (s.seek) strcpy(text, "SEEK");
  else if (isSsbMode(s.mode) && s.manualBfoHz) snprintf(text, sizeof(text), "BFO %+d Hz", s.manualBfoHz);
  uiSetText(w.info, text);

  pageKeys(p, s, s.layout);
}
