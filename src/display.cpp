// The display module: renders a UiState. Reads only it, the scope columns and const tables.
//
// Every widget formats what it shows into a string; it is drawn again only when that string changes,
// so a field that reaches a widget cannot be left stale.

#include <Arduino.h>
#include <stdarg.h>
#include "display.h"
#include "logo.h"
#include "ui_layout.h"
#include "ui_widgets.h"
#include "uitest.h"

static TFT_eSPI tft;

namespace {

enum Widget {
  W_BAND, W_MODE, W_UNIT, W_FREQ, W_FILTER, W_BATTERY, W_PRESET, W_RDS_NAME, W_STEREO,
  W_LOW_KIND, W_LOW_1, W_LOW_2, W_LOW_3, W_KNOB, W_TITLE, W_ENTRY, W_CELLS, W_CURSOR,
  W_FRAME, W_BAND_LABELS, W_STATUS, W_BFO,
  W_READOUT, W_ROW = W_READOUT + 4, W_KEY = W_ROW + 4, W_COUNT = W_KEY + 24
};

uint32_t drawn[W_COUNT];     // hash of what each widget shows; 0: nothing
uint16_t drawnColumn[320];   // packed scope column; 0xFFFF: nothing
int meterSegments;

// True if the widget must be drawn again
bool stale(int widget, const char *format, ...) __attribute__((format(printf, 2, 3)));
bool stale(int widget, const char *format, ...) {
  char text[120];
  va_list arguments;
  va_start(arguments, format);
  vsnprintf(text, sizeof(text), format, arguments);
  va_end(arguments);
  uint32_t hash = 2166136261u;
  for (const char *c = text; *c; c++) hash = (hash ^ uint8_t(*c)) * 16777619u;
  if (!hash) hash = 1;
  if (drawn[widget] == hash) return false;
  drawn[widget] = hash;
  return true;
}

int screenWidth(const UiState &s) { return s.isVertical ? 240 : 320; }
int screenHeight(const UiState &s) { return s.isVertical ? 320 : 240; }
bool isSsb(uint8_t mode) { return mode == MODE_LSB || mode == MODE_USB || mode == MODE_CW; }

void glcd(int x, int y, const char *text, uint16_t color, uint8_t datum = TL_DATUM) {
  tft.setTextFont(1);
  tft.setTextSize(1);
  tft.setTextColor(color, UI_BG);
  tft.setTextDatum(datum);
  tft.drawString(text, x, y);
  tft.setTextDatum(TL_DATUM);
}

// Returns the unit
const char *formatFrequency(char (&text)[16], float frequency, uint8_t bandType, uint8_t mode, int bfoHz) {
  if (mode == MODE_FM) {
    snprintf(text, sizeof(text), "%.2f", frequency / 100);
    return "MHz";
  }
  if (isSsb(mode)) {
    long hz = lroundf(frequency) * 1000L - bfoHz;
    long mhz = hz / 1000000, khz = hz % 1000000 / 1000, rest = hz % 1000;
    if (mhz > 0) snprintf(text, sizeof(text), "%ld.%03ld.%02ld", mhz, khz, rest / 10);
    else snprintf(text, sizeof(text), "%ld.%02ld", khz, rest / 10);
    return mhz > 0 ? "MHz" : "kHz";
  }
  if (bandType == MW_BAND_TYPE || bandType == LW_BAND_TYPE) {
    snprintf(text, sizeof(text), "%.0f", frequency);
    return "kHz";
  }
  snprintf(text, sizeof(text), "%.3f", frequency / 1000);
  return "MHz";
}

// ---------------------------------------------------------------------------------------- keys

bool isPopLayout(uint8_t layout) { return layout >= LAYOUT_HAM_BANDS && layout <= LAYOUT_MODES; }

void keyValue(const UiState &s, uint8_t layout, uint8_t id, char (&value)[12]) {
  value[0] = 0;
  if (layout == LAYOUT_MAIN_PAGE) {
    if (id == BUTTON_MAIN_ATTENUATOR) {
      if (s.agcMode > 1 || s.adjust == ADJUST_ATTENUATOR) snprintf(value, sizeof(value), "%u", s.attenuator);
      else strcpy(value, s.agcMode ? "AUTO" : "0");
    }
    if (id == BUTTON_MAIN_AGC) strcpy(value, s.agcMode == 1 ? "ON" : "OFF");
    if (id == BUTTON_MAIN_BANDWIDTH) snprintf(value, sizeof(value), strcmp(s.bandwidthName, "AUTO") ? "%sk" : "%s", s.bandwidthName);
    if (id == BUTTON_MAIN_STEP)
      snprintf(value, sizeof(value), "%ukHz", isSsb(s.mode) ? 1 : s.mode == MODE_FM ? s.stepKHz10 * 10 : s.stepKHz10);
    if (id == BUTTON_MAIN_MODE) strlcpy(value, s.modeName, sizeof(value));
    if (id == BUTTON_MAIN_VOLUME) snprintf(value, sizeof(value), "%u", s.volume);
  }
  if (layout == LAYOUT_SECOND_PAGE) {
    if (id == BUTTON_PAGE2_RDS || id == BUTTON_PAGE2_MONO) strcpy(value, (s.onKeys >> id) & 1 ? "ON" : "OFF");
    if (id == BUTTON_PAGE2_FM) strcpy(value, s.isFmPresetMode ? "ON" : "OFF");
    if (id == BUTTON_PAGE2_SQUELCH) snprintf(value, sizeof(value), "%u", s.squelch);
    if (id == BUTTON_PAGE2_LIGHT) snprintf(value, sizeof(value), "%u%%", s.dimmerPercent);
  }
}

void drawKeys(const UiState &s, uint8_t layout, int widget) {
  for (int n = 0; n <= LAST_BUTTON_INDEX; n++) {
    const ButtonDef &button = buttons[n];
    if (button.layout != layout) continue;
    UiRect r = buttonRect(button, s.isVertical);
    if (r.x >= screenWidth(s)) continue;
    int slot = widget++;
    uint32_t bit = 1u << button.id;
    const char *label = button.caption;
    if (layout == LAYOUT_MEMORY && (s.isMemoryEdit || s.isMemoryDelete)) {
      if (button.id == 0) label = "OK";
      if (button.id == 3) label = "CANCEL";
    }
    char stepLabel[8];
    if (layout == LAYOUT_BFO && button.id == BUTTON_BFO_STEP) {
      snprintf(stepLabel, sizeof(stepLabel), "%uHz", s.manualBfoStepHz);
      label = stepLabel;
    }
    bool isPressed = *label && s.pressedKey == button.id && (!s.dialog || layout == LAYOUT_CONFIRM);
    if (isPopLayout(layout) || layout == LAYOUT_CONFIRM || layout == LAYOUT_BFO) {
      bool isSelected = isPressed || (isPopLayout(layout) && s.selectedKey == button.id);
      if (stale(slot, "%s|%d", label, isSelected)) uiDrawPopKey(tft, r.x, r.y, r.w, r.h, label, isSelected);
      continue;
    }
    char value[12];
    keyValue(s, layout, button.id, value);
    UiKeyState state = isPressed                      ? UI_KEY_PRESSED
                       : !*label || (s.blockedKeys & bit) ? UI_KEY_BLOCKED
                       : s.encoderKeys & bit          ? UI_KEY_ENCODER
                       : s.onKeys & bit               ? UI_KEY_ON
                                                      : UI_KEY_NORMAL;
    if (stale(slot, "%s|%s|%d", label, value, state))
      uiDrawKey(tft, r.x, r.y, r.w, r.h, label, *value ? value : nullptr, state);
  }
}

// ---------------------------------------------------------------------------------------- main pages

void drawBadges(int x, int y, int x2, int y2, const char *band, const char *mode, uint16_t modeColor) {
  if (stale(W_BAND, "%s", band)) uiDrawBadge(tft, x, y, 44, 18, band, UI_BADGE_GREY);
  if (stale(W_MODE, "%s|%u", mode, modeColor)) uiDrawBadge(tft, x2, y2, 44, 18, mode, modeColor);
}

void drawBattery(const UiState &s, int x, int y) {
  if (!s.isBatteryShown) return;
  char text[8];
  if (s.isBatteryInVolts) snprintf(text, sizeof(text), "%u.%02uV", s.batteryCentivolts / 100, s.batteryCentivolts % 100);
  else snprintf(text, sizeof(text), "%u%%", s.batteryPercent);
  uint16_t color = s.batteryPercent < 5 ? UI_RED : s.batteryPercent < 15 ? UI_ORANGE : UI_WHITE;
  if (stale(W_BATTERY, "%s|%u", text, color)) uiDrawBattery(tft, x, y, text, color);
}

void drawFilter(const UiState &s, int x, int y) {
  float width = atof(s.bandwidthName), edge = width, axis = 6;
  UiSide side = UI_SIDE_BOTH;
  int bfoHz = UI_NO_BFO;
  if (s.mode == MODE_FM) {
    edge = width / 2;  // 0 for AUTO: the chip picks the filter
    axis = 150;
  } else if (isSsb(s.mode)) {
    axis = 4;
    side = s.mode == MODE_LSB ? UI_SIDE_LOWER : UI_SIDE_UPPER;
    bfoHz = s.manualBfoHz;
  }
  char label[8];
  snprintf(label, sizeof(label), width > 0 ? "%sk" : "%s", s.bandwidthName);
  if (stale(W_FILTER, "%s|%u|%d", label, s.mode, bfoHz))
    uiDrawFilterShape(tft, x, y, 80, 32, edge, axis, side, bfoHz, label);
}

// Longest part of the preset name that fits, scrolled when the name is longer
void drawPresetName(const UiState &s, int x, int baseline, int width) {
  static char name[sizeof(s.presetName)];
  static int offset, direction;
  static uint32_t nextMs;
  uint32_t now = millis();
  if (strcmp(name, s.presetName) || !drawn[W_PRESET]) {
    strlcpy(name, s.presetName, sizeof(name));
    offset = 0;
    direction = 1;
    nextMs = now + 3000;
  }
  bool fits = uiTextWidth(name + offset, UI_FONT_KEY) <= width;
  if (int32_t(now - nextMs) >= 0 && (offset || !fits)) {
    offset += direction;
    fits = uiTextWidth(name + offset, UI_FONT_KEY) <= width;
    nextMs = now + 200;
    if ((direction > 0 && fits) || (direction < 0 && !offset)) {
      direction = -direction;
      nextMs = now + 3000;
    }
  }
  char visible[sizeof(name)];
  strlcpy(visible, name + offset, sizeof(visible));
  while (*visible && uiTextWidth(visible, UI_FONT_KEY) > width) visible[strlen(visible) - 1] = 0;
  if (stale(W_PRESET, "%s", visible)) {
    tft.fillRect(x, baseline - 14, width, 19, UI_BG);
    uiDrawText(tft, x, baseline, visible, UI_FONT_KEY, UI_WHITE);
  }
}

// The BFO offset shown beside the TUNE box, in place of the recall in landscape
bool isBfoShown(const UiState &s) { return isSsb(s.mode) && s.manualBfoHz && !s.adjust; }

// Text column below the meter: signal and recall, or the adjust bar, or the radio text
void drawLowerText(const UiState &s, const char *recall) {
  bool isVertical = s.isVertical;
  bool hasRadioText = s.mode == MODE_FM && s.rdsText[0];
  // portrait preset mode: the radio text takes the knob box's place
  bool isKnobShown = !hasRadioText || s.adjust || (isVertical ? !s.isFmPresetMode && s.seek : s.seek || s.isFmPresetMode);
  int kind = s.adjust ? 1 : hasRadioText ? 2 : 0;
  if (stale(W_LOW_KIND, "%d|%d", kind, isKnobShown)) {
    if (isVertical) tft.fillRect(56, 88, 102, 56, UI_BG); // the keys start at 144
    else tft.fillRect(0, 84, 240, 22, UI_BG);
    drawn[W_LOW_1] = drawn[W_LOW_2] = drawn[W_LOW_3] = drawn[W_KNOB] = drawn[W_BFO] = 0;
    if (isVertical) drawn[W_UNIT] = drawn[W_PRESET] = drawn[W_RDS_NAME] = 0;
  }

  if (kind == 1) {
    static const char *const NAMES[] = {"", "AF", "SQL", "ATT", "DIMMER"};
    int value = s.adjust == ADJUST_VOLUME ? s.volume : s.adjust == ADJUST_SQUELCH ? s.squelch
                : s.adjust == ADJUST_ATTENUATOR ? s.attenuator : s.dimmerPercent;
    char text[8];
    snprintf(text, sizeof(text), s.adjust == ADJUST_DIMMER ? "%d%%" : "%d", value);
    int x = isVertical ? 56 : 104, y = isVertical ? 118 : 94, w = isVertical ? 98 : 80;
    if (stale(W_LOW_1, "%s", NAMES[s.adjust])) uiDrawInfo(tft, isVertical ? 56 : 3, isVertical ? 99 : 101, 58, NAMES[s.adjust], UI_ORANGE);
    if (stale(W_LOW_2, "%s", text)) {
      if (isVertical) uiDrawInfo(tft, 56, 113, 60, text, UI_WHITE);
      else uiDrawInfo(tft, 62, 101, 38, text, UI_WHITE);
    }
    if (stale(W_LOW_3, "%u", s.adjustPercent)) {
      int filled = (w - 2) * s.adjustPercent / 100;
      tft.drawRect(x, y, w, 8, UI_DIVIDER);
      tft.fillRect(x + 1, y + 1, filled, 6, UI_ORANGE);
      tft.fillRect(x + 1 + filled, y + 1, w - 2 - filled, 6, UI_BG);
    }
  } else if (kind == 2) {
    int y = isVertical ? (s.isFmPresetMode ? 124 : 104) : 88;
    int chars = isVertical ? 16 : isKnobShown ? 30 : 39;
    int lines = isVertical ? (s.isFmPresetMode ? 2 : isKnobShown ? 2 : 4) : 2;
    if (stale(W_LOW_1, "%s|%d|%d", s.rdsText, chars, lines))
      uiDrawRadioText(tft, isVertical ? 56 : 3, y, chars, lines, s.rdsText);
  } else {
    char rssi[24] = "", snr[12] = "";
    if (s.mode != MODE_FM && !s.isFmPresetMode) {
      if (isVertical) {
        snprintf(rssi, sizeof(rssi), "RSSI %u dBuV", s.rssi);
        snprintf(snr, sizeof(snr), "SNR %u dB", s.snr);
      } else {
        snprintf(rssi, sizeof(rssi), "RSSI %u SNR %u", s.rssi, s.snr);
      }
    }
    // portrait FM: the station name and the unit have the first line, so the recall goes below them
    bool isPortraitFm = isVertical && s.mode == MODE_FM;
    bool isTopFree = !(isVertical && (s.mode == MODE_FM) && (s.rdsName[0] || s.isFmPresetMode));
    // one widget: the line boxes overlap, so a redrawn line would cut its neighbours
    if (stale(W_LOW_1, "%s|%s|%s|%d", isTopFree ? recall : "", rssi, snr, isTopFree)) {
      // the preset name is down there too
      if (!(isPortraitFm && s.isFmPresetMode) && !(!isVertical && isBfoShown(s)))
        uiDrawInfo(tft, isVertical ? 56 : 100, !isVertical ? 101 : isPortraitFm ? 114 : 98, isVertical ? 100 : 86, isTopFree ? recall : "", UI_GREY);
      if (s.mode != MODE_FM) {
        uiDrawInfo(tft, isVertical ? 56 : 3, isVertical ? 111 : 101, isVertical ? 100 : 96, rssi, UI_BLUE);
        if (isVertical) uiDrawInfo(tft, 56, 124, 100, snr, UI_BLUE);
      }
    }
  }

  if (isKnobShown) {
    const char *knob = s.adjust == ADJUST_VOLUME     ? "AF"
                       : s.adjust == ADJUST_SQUELCH  ? "SQL"
                       : s.adjust == ADJUST_ATTENUATOR ? "ATT"
                       : s.adjust == ADJUST_DIMMER   ? "DIM"
                       : s.seek == SEEK_SHOWN_UP     ? "SEEK>"
                       : s.seek == SEEK_SHOWN_DOWN   ? "<SEEK"
                                                     : "TUNE";
    if (stale(W_KNOB, "%s", knob)) uiDrawKnobBox(tft, isVertical ? 56 : 188, isVertical ? 128 : 90, knob);
  }

  char bfo[16] = "";
  if (isBfoShown(s)) snprintf(bfo, sizeof(bfo), "BFO %+d Hz", s.manualBfoHz);
  if (stale(W_BFO, "%s", bfo)) {
    // portrait: right of the box; landscape: ending at its left
    if (isVertical) {
      if (s.mode != MODE_FM) uiDrawInfo(tft, 104, 140, 76, bfo, UI_ORANGE);
    } else if (*bfo) {
      int textWidth = uiTextWidth(bfo, UI_FONT_SMALL);
      uiDrawInfo(tft, 100, 101, 86 - textWidth, "", UI_GREY);
      uiDrawInfo(tft, 186 - textWidth, 101, textWidth, bfo, UI_ORANGE);
    } else {
      drawn[W_LOW_1] = 0; // the recall takes the place back, at the next pass
    }
  }
}

void drawRadio(const UiState &s, bool full) {
  bool isVertical = s.isVertical, isFm = s.mode == MODE_FM, isPreset = s.isFmPresetMode;
  if (full) {
    uiDrawSMeterScale(tft, 0, isVertical ? 41 : 40);
    meterSegments = -1;
  }

  char frequency[16], recall[24] = "", text[16];
  const char *unit = formatFrequency(frequency, s.frequency, s.bandType, s.mode, s.tuneBfoHz);
  uint16_t color = s.isRecallPending ? UI_BLUE : UI_WHITE;
  if (s.hasRecall) {
    formatFrequency(text, s.recallFrequency, s.recallBandType, s.recallMode, 0);
    snprintf(recall, sizeof(recall), "RCL %s", text);
  }
  int mark = -1;
  if (isSsb(s.mode)) mark = s.tuneDigit == 0 ? 3 : s.tuneDigit == 1 ? 1 : 0;

  // FM: the station name, preset name and STEREO badge take the left of the frequency
  int freqX = isVertical ? 0 : isFm ? 150 : 80;
  int freqW = isVertical ? 240 : isFm ? 170 : 240;
  if (stale(W_FREQ, "%s|%u|%d", frequency, color, mark))
    uiDrawFrequency(tft, freqX, freqW, isVertical ? 233 : 313, 43, frequency, color, mark);

  const char *band = isFm && s.rdsClock[0] ? s.rdsClock : s.bandName;
  if (isPreset) drawBadges(isVertical ? 4 : 2, isVertical ? 88 : 4, isVertical ? 4 : 2, isVertical ? 110 : 26, band,
                           s.isStereo ? "ST" : "MONO", UI_RED);
  else drawBadges(isVertical ? 4 : 2, isVertical ? 88 : 4, isVertical ? 4 : 2, isVertical ? 110 : 26, band, s.modeName, UI_BADGE);

  drawLowerText(s, recall);

  if (!isPreset) {
    bool isUnitHidden = isVertical && isFm && s.rdsText[0] && s.adjust;
    // portrait: the BFO offset takes the unit's place
    int x = !isVertical ? (isFm ? 116 : 50) : isFm ? 130 : isBfoShown(s) ? 14 : 110;
    int baseline = !isVertical ? 39 : isFm ? 98 : 140;
    if (stale(W_UNIT, "%s|%d|%d", unit, isUnitHidden, x)) {
      tft.fillRect(x, baseline - 11, 28, 15, UI_BG); // the filter starts at 160
      if (!isUnitHidden) uiDrawText(tft, x, baseline, unit, UI_FONT_SMALL, UI_GREY);
    }
  }
  if (isFm) {
    if (isPreset) drawPresetName(s, isVertical ? 56 : 52, isVertical ? 104 : 39, isVertical ? 100 : 96);
    else if (stale(W_STEREO, "%d", s.isStereo))
      uiDrawBadge(tft, isVertical ? 2 : 52, isVertical ? 130 : 26, isVertical ? 50 : 58, isVertical ? 14 : 18,
                  s.isStereo ? "STEREO" : "MONO", UI_RED);
    int x = isVertical ? 56 : 52, baseline = !isVertical ? 17 : isPreset ? 119 : 99;
    if (stale(W_RDS_NAME, "%s", s.rdsName) && !(isVertical && s.adjust)) uiDrawInfo(tft, x, baseline, isVertical ? 76 : 96, s.rdsName, UI_ORANGE);
  }

  drawFilter(s, isVertical ? 160 : 240, isVertical ? 86 : 48);
  drawBattery(s, isVertical ? 184 : 254, isVertical ? 122 : 86); // portrait: clear of the BFO text
  meterSegments = uiDrawSMeter(tft, 0, isVertical ? 41 : 40, s.meterRssi, isFm, meterSegments);
}

// ---------------------------------------------------------------------------------------- dialogs over the pages

void drawBfo(const UiState &s, bool full) {
  UiRect box = bfoDialog(s.isVertical);
  if (full) uiDrawPopup(tft, box.x, box.y, box.w, box.h, "BFO");
  char offset[8], frequency[16], received[24];
  snprintf(offset, sizeof(offset), "%d", s.manualBfoHz);
  if (stale(W_ENTRY, "%s", offset)) uiDrawEntryField(tft, box.x + 4, box.y + 30, box.w - 8, 48, offset, "Hz", false);
  formatFrequency(frequency, s.frequency, s.bandType, s.mode, s.tuneBfoHz);
  snprintf(received, sizeof(received), "RX %s", frequency);
  if (stale(W_LOW_1, "%s", received)) uiDrawInfo(tft, box.x + 4, box.y + 92, box.w - 8, received, UI_GREY);
  drawKeys(s, LAYOUT_BFO, W_KEY);
}

void drawCalibration(const UiState &s) {
  if (!stale(W_TITLE, "%u", s.calibrationStep)) return;
  tft.fillScreen(UI_BG);
  char text[32];
  snprintf(text, sizeof(text), "Touch the cross  %u/%u", s.calibrationStep + 1, CALIBRATION_POINTS);
  uiDrawText(tft, 160, 110, text, UI_FONT_KEY, UI_WHITE, UI_CENTER);
  uiDrawText(tft, 160, 140, "Encoder: cancel", UI_FONT_SMALL, UI_GREY, UI_CENTER);
  int x, y;
  calibrationTarget(s.calibrationStep, x, y);
  tft.drawFastHLine(x - 12, y, 25, UI_ORANGE);
  tft.drawFastVLine(x, y - 12, 25, UI_ORANGE);
  tft.drawCircle(x, y, 7, UI_ORANGE);
}

// ---------------------------------------------------------------------------------------- lists and keypad

const char *listTitle(uint8_t layout) {
  switch (layout) {
    case LAYOUT_HAM_BANDS: return "HAM RADIO BAND";
    case LAYOUT_BANDS: return "BAND";
    case LAYOUT_MODES: return "MODE";
    case LAYOUT_BANDWIDTH_AM: return "AM WIDTH in kHz";
    case LAYOUT_BANDWIDTH_FM: return "FM WIDTH in kHz";
    case LAYOUT_BANDWIDTH_SSB: return "SSB WIDTH in kHz";
    case LAYOUT_STEP_AM: return "AM CH STEP";
    case LAYOUT_STEP_FM: return "FM CH STEP";
  }
  return "";
}

void drawListScreen(const UiState &s, bool full) {
  bool isVertical = s.isVertical;
  bool isBandList = s.layout == LAYOUT_BANDS || s.layout == LAYOUT_HAM_BANDS;
  bool hasTopKeys = s.layout == LAYOUT_BANDS && !isVertical; // CB and GEN, top right
  if (full) {
    if (isBandList) uiDrawPopup(tft, 0, 46, screenWidth(s), screenHeight(s) - 46, nullptr);
    else uiDrawPopup(tft, isVertical ? 8 : 20, 62, isVertical ? 224 : 280, isVertical ? 240 : 176, nullptr);
    uiDrawTitleBar(tft, isBandList ? 4 : isVertical ? 12 : 24, isBandList ? 50 : 66,
                   hasTopKeys ? 232 : isBandList ? screenWidth(s) - 8 : isVertical ? 216 : 272, 22, listTitle(s.layout));
  }
  char frequency[16];
  const char *unit = formatFrequency(frequency, s.frequency, s.bandType, s.mode, s.tuneBfoHz);
  if (stale(W_FREQ, "%s", frequency)) {
    uiDrawFrequency(tft, isVertical || hasTopKeys ? 0 : 80, hasTopKeys ? 236 : 240, isVertical || hasTopKeys ? 233 : 313, 43,
                    frequency, UI_WHITE);
    drawn[W_BAND] = drawn[W_MODE] = drawn[W_UNIT] = 0; // portrait: the badges are just below
  }
  // BAND and HAM keys start too high for the badges
  if (!isBandList) {
    drawBadges(isVertical ? 4 : 2, isVertical ? 44 : 4, isVertical ? 52 : 2, isVertical ? 44 : 26, s.bandName, s.modeName,
               UI_BADGE);
    if (stale(W_UNIT, "%s", unit)) {
      int x = isVertical ? 200 : 50, baseline = isVertical ? 57 : 39;
      tft.fillRect(x, baseline - 11, 28, 15, UI_BG);
      uiDrawText(tft, x, baseline, unit, UI_FONT_SMALL, UI_GREY);
    }
  }
  drawKeys(s, s.layout, W_KEY);
}

void drawKeypad(const UiState &s, bool full) {
  int width = screenWidth(s);
  if (full) uiDrawPopup(tft, 0, s.isVertical ? 118 : 78, width, screenHeight(s) - (s.isVertical ? 118 : 78), nullptr);
  if (stale(W_TITLE, "%d", s.isKeypadRejected)) {
    tft.drawFastHLine(0, 20, width, UI_BG); // descenders of the rejection text
    uiDrawTitleBar(tft, 0, 0, width, 20, s.isKeypadRejected ? "Freq. not supported" : "FREQUENCY");
    if (s.isKeypadRejected) tft.drawRect(0, 0, width, 20, UI_RED);
  }

  char text[16] = "0";
  const char *unit = "";
  float entry = s.keypadEntry, value = entry / 10 + s.keypadFraction;
  bool isValid = (value > 0 && value < 31) || (value >= 64 && value <= 108) || (value > 152 && value <= 30000);
  if (entry > 0) {
    if (s.hasDecimalPoint) {
      unit = "MHz";
      if (s.keypadDivisor == 10) snprintf(text, sizeof(text), "%.0f.", entry / 10);
      else snprintf(text, sizeof(text), "%.*f", s.keypadDivisor == 100 ? 1 : 2, value);
    } else {
      int thousands = entry / 10000;
      int remainder = (entry - thousands * 10000) / 10;
      if (value < 153) {
        snprintf(text, sizeof(text), "%d", remainder);
        if ((value > 0 && value < 31) || (value >= 64 && value <= 108)) unit = "MHz";
      } else {
        unit = "kHz";
        if (value < 1000) snprintf(text, sizeof(text), "%d", remainder);
        else snprintf(text, sizeof(text), "%d %03d", thousands, remainder);
      }
    }
  }
  if (stale(W_ENTRY, "%s|%s|%d", text, unit, isValid))
    uiDrawEntryField(tft, 2, 26, width - 4, 48, text, unit, !isValid);
  drawKeys(s, LAYOUT_KEYPAD, W_KEY);
}

// ---------------------------------------------------------------------------------------- memory list

const int CELL_W = 12;  // the name being edited keeps fixed cells

void drawMemory(const UiState &s, bool full) {
  int width = screenWidth(s);
  if (stale(W_TITLE, "%d", s.isPresetBank)) {
    uiDrawTitleBar(tft, 0, 0, width, 20, s.isPresetBank ? "PRESETS" : s.isVertical ? "MEMORY" : "MEMORY CH LIST");
    drawn[W_BAND] = drawn[W_MODE] = 0;  // in portrait the badges are on the title bar
  }

  char frequency[16];
  const char *unit = formatFrequency(frequency, s.frequency, s.bandType, s.mode, s.tuneBfoHz);
  if (stale(W_FREQ, "%s", frequency))
    uiDrawFrequency(tft, s.isVertical ? 0 : 80, 240, s.isVertical ? 233 : 313, 69, frequency, UI_WHITE);
  if (s.isVertical) {
    drawBadges(2, 1, 194, 1, s.bandName, s.modeName, UI_BADGE);
  } else {
    drawBadges(2, 30, 2, 52, s.bandName, s.modeName, UI_BADGE);
    if (stale(W_UNIT, "%s", unit)) {
      tft.fillRect(50, 54, 28, 15, UI_BG);
      uiDrawText(tft, 50, 65, unit, UI_FONT_SMALL, UI_GREY);
    }
  }

  int rows = s.isVertical ? 4 : 3;
  for (int k = 0; k < rows; k++) {
    const UiMemoryRow &row = s.rows[k];
    int y = MEMORY_ROWS_Y + k * 40;
    bool isCurrent = k == 1, isEdited = isCurrent && s.isMemoryEdit;
    UiRowState state = isCurrent && s.isMemoryDelete ? UI_ROW_DELETE
                       : isCurrent || s.tappedRow == k ? UI_ROW_CURRENT
                                                       : UI_ROW_NORMAL;
    char number[8] = "", text[20] = "", name[21] = "";
    if (row.number) {
      snprintf(number, sizeof(number), "%u", row.number);
      if (row.frequency > 0) {
        if (row.isFm || row.frequency < 109) snprintf(text, sizeof(text), "%.2f MHz", row.frequency);
        else snprintf(text, sizeof(text), "%.0f kHz", row.frequency);
        strlcpy(name, row.name, sizeof(name));
      } else {
        strcpy(name, "empty");
      }
    }
    if (isEdited) name[0] = 0;
    const char *band = row.number && row.frequency > 0 ? row.band : "";
    // portrait cells start at x 0, under the number
    if (isEdited && s.isVertical) number[0] = 0;
    if (stale(W_ROW + k, "%s|%s|%s|%s|%s|%d|%d", number, text, name, band, row.number ? row.mode : "", state, isEdited)) {
      uiDrawMemoryRow(tft, y, width, number, text, name, band, row.number ? row.mode : "", state);
      if (isEdited) drawn[W_CELLS] = 0;
    }
  }

  if (s.isMemoryEdit) {
    const UiMemoryRow &row = s.rows[1];
    int x = s.isVertical ? 0 : 40, y = MEMORY_ROWS_Y + 40;
    if (stale(W_CELLS, "%s|%u", row.name, s.editCursor)) {
      tft.fillRect(x, y + 21, 20 * CELL_W + 1, 18, UI_ROW_SEL);
      for (int i = 0; i < 20 && row.name[i]; i++) {
        char letter[2] = {row.name[i], 0};
        uiDrawText(tft, x + i * CELL_W + CELL_W / 2, y + 33, letter, UI_FONT_SMALL, UI_WHITE, UI_CENTER, UI_ROW_SEL);
      }
      drawn[W_CURSOR] = 0;
    }
    bool isLit = millis() % 400 < 200;
    if (stale(W_CURSOR, "%d", isLit))
      tft.fillRect(x + s.editCursor * CELL_W + 1, y + 36, CELL_W - 2, 3, isLit ? UI_WHITE : UI_ROW_SEL);
  }
  drawKeys(s, LAYOUT_MEMORY, W_KEY);
}

// ---------------------------------------------------------------------------------------- setup

// True if a row changed
bool drawSetup(const UiState &s) {
  static const char *const PAGES[] = {"SI473X", "USAGE", "DISPLAY", "SCOPE", "HARDWARE", "TUNING", "AUDIO", "SEEK", "STEPS/ANT", "RESET"};
  int width = screenWidth(s);
  bool isChanged = false;
  char title[24];
  snprintf(title, sizeof(title), "%s %u/%u", PAGES[s.setupPage], s.setupPage + 1, s.lastSetupPage + 1);
  // a capacitor is being peaked: the signal is the thing to watch
  for (const UiSetupRow &row : s.setup)
    if (row.isSelected) snprintf(title, sizeof(title), "RSSI %u  SNR %u", s.rssi, s.snr);
  if (stale(W_TITLE, "%s", title)) {
    uiDrawTitleBar(tft, 0, 0, width, 20, title);
  }
  for (int r = 0; r < SETUP_ROWS; r++) {
    const UiSetupRow &row = s.setup[r];
    int y = SETUP_ROWS_Y + r * 40;
    if (!stale(W_ROW + r, "%s|%s|%d", row.name ? row.name : "", row.value, row.isSelected))
      continue;
    isChanged = true;
    tft.fillRect(0, y, width, 40, UI_BG);
    if (!row.name) continue;
    uint16_t back = row.isSelected ? UI_ROW_SEL : UI_KEY_MID;
    tft.fillRect(1, y + 1, width - 2, 38, back);
    uiDrawText(tft, 8, y + 26, row.name, UI_FONT_KEY, UI_WHITE, UI_LEFT, back);
    uiDrawText(tft, width - 9, y + 26, row.value, UI_FONT_KEY, UI_ORANGE, UI_RIGHT, back);
  }
  drawKeys(s, LAYOUT_SETUP, W_KEY);
  return isChanged;
}

void drawDialog(const UiState &s, bool full) {
  static const char *const TITLES[] = {"", "MENU CLEAR?", "LOAD MEMORIES?", "FACTORY RESET?", "REBOOTING..."};
  int x = s.isVertical ? 0 : 40;
  if (full) uiDrawPopup(tft, x, 40, 240, 120, TITLES[s.dialog]);
  if (s.dialog == DIALOG_REBOOTING) return;
  drawKeys(s, LAYOUT_CONFIRM, W_KEY + 8);
}

// ---------------------------------------------------------------------------------------- scope

// 1, 2 or 5 times a power of ten, at least 40 columns apart
int tickSpacing(float unitsPerColumn) {
  for (int decade = 1;; decade *= 10)
    for (int factor : {1, 2, 5})
      if (factor * decade >= 40 * unitsPerColumn) return factor * decade;
}

void drawScope(const UiState &s, bool full) {
  bool isVertical = s.isVertical;
  int width = screenWidth(s), shift = isVertical ? 40 : 0, base = scanBaseY(isVertical);

  char title[24];
  snprintf(title, sizeof(title), isVertical ? "%s" : "%s BAND SCOPE", s.bandName);
  if (stale(W_TITLE, "%s", title)) {
    tft.fillRect(0, 2, isVertical ? 70 : 156, 22, UI_BG);
    uiDrawText(tft, 4, 18, title, UI_FONT_KEY, UI_WHITE);
  }
  char frequency[16];
  // the sweep zeroes the BFO, so SSB is shown like AM
  const char *unit = formatFrequency(frequency, s.frequency, s.bandType, s.mode == MODE_FM ? MODE_FM : MODE_AM, 0);
  if (stale(W_FREQ, "%s", frequency))
    uiDrawFrequency(tft, isVertical ? 70 : 156, isVertical ? 170 : 164, isVertical ? 233 : 313, isVertical ? 40 : 41, frequency, UI_WHITE);
  if (stale(W_UNIT, "%s", unit)) {
    tft.fillRect(42, 26, 28, 15, UI_BG);
    uiDrawText(tft, 42, 37, unit, UI_FONT_SMALL, UI_GREY);
  }
  if (stale(W_MODE, "%s", s.modeName)) uiDrawBadge(tft, 4, 25, 36, 16, s.modeName, UI_BADGE);

  static const char *const LABELS[] = {"STEP", "MODE", "RSSI", "SNR"};
  char values[4][12];
  int stepKHz = s.mode == MODE_FM ? s.stepKHz10 * 10 : s.stepKHz10;
  snprintf(values[0], 12, isVertical ? "%dk" : "%dkHz", stepKHz);
  strlcpy(values[1], s.modeName, 12);
  snprintf(values[2], 12, "%d", s.scanRssi);
  snprintf(values[3], 12, "%udB", s.scanSnr);
  for (int i = 0; i < 4; i++)
    if (stale(W_READOUT + i, "%s", values[i])) uiDrawReadout(tft, i * width / 4, 44, width / 4, LABELS[i], values[i]);

  float step = s.scanStepPerColumn;
  float left = s.scanOrigin + (shift - 159 + s.scanOffsetColumns) * step;  // frequency of column 0
  int spacing = tickSpacing(step);
  UiScopeTick ticks[16];
  char tickText[16][8];
  int tickCount = 0;
  bool isLine[320];
  for (int x = 0; x < width; x++) {
    float at = left + x * step;
    isLine[x] = floorf(at / spacing) != floorf((at - step) / spacing);
    if (!isLine[x] || x < 16 || x > width - 17 || tickCount == 16) continue;
    int value = int(floorf(at / spacing)) * spacing;
    if (s.mode == MODE_FM) snprintf(tickText[tickCount], 8, "%.*f", spacing % 10 ? 2 : 1, value / 100.0f);
    else snprintf(tickText[tickCount], 8, "%d", value);
    ticks[tickCount] = {int16_t(x), tickText[tickCount]};
    tickCount++;
  }

  char grid[20], span[32];
  snprintf(grid, sizeof(grid), "GRID %ld dBuV", lroundf(30 / s.scanPixelsPerDbuv));
  float spanUnits = width * step;
  char ratio[8];
  if (step >= 1) snprintf(ratio, sizeof(ratio), "1:%d", int(step));
  else snprintf(ratio, sizeof(ratio), "x%d", int(1 / step));
  if (s.mode == MODE_FM) snprintf(span, sizeof(span), "SPAN %.1fMHz  %s", spanUnits / 100, ratio);
  else snprintf(span, sizeof(span), "SPAN %.0fkHz  %s", spanUnits, ratio);
  if (stale(W_FRAME, "%d|%s|%s|%.3f|%d", s.scanCursor, grid, span, left, spacing))
    uiDrawScopeFrame(tft, width, SCAN_TOP_Y, base, s.scanCursor, grid, span, ticks, tickCount);

  // the sweep runs on the other core: copy the columns, then draw from the copy
  static int16_t rssiY[320];
  static uint8_t snrDb[320];
  static bool isColumnMarked[320];
  portENTER_CRITICAL(&g_scanMux);
  memcpy(rssiY, g_scanRssiY, sizeof(rssiY));
  memcpy(snrDb, g_scanSnr, sizeof(snrDb));
  memcpy(isColumnMarked, g_isScanColumnMarked, sizeof(isColumnMarked));
  portEXIT_CRITICAL(&g_scanMux);

  bool isEndShown = s.scanBandEnd < width - 5, isBeginShown = s.scanBandStart > 5;
  bool isEndDirty = false, isBeginDirty = false;
  if (stale(W_BAND_LABELS, "%d|%d|%s", s.scanBandStart, s.scanBandEnd, s.bandName))
    memset(drawnColumn, 0xFF, sizeof(drawnColumn)); // a band label that moved leaves no other trace
  for (int x = 0; x < width; x++) {
    bool isOutside = x <= s.scanBandStart || x >= s.scanBandEnd;
    int height = isOutside ? 0 : constrain(base - rssiY[x], 0, base - SCAN_TOP_Y);
    int snr = isOutside ? 0 : min<int>(snrDb[x], 31);
    bool isMarked = isColumnMarked[x];
    bool isCursor = x == s.scanCursor;
    uint16_t packed = height | snr << 8 | isLine[x] << 13 | isCursor << 14 | isMarked << 15;
    if (drawnColumn[x] == packed) continue;
    drawnColumn[x] = packed;
    UiScopeColumn column = {int16_t(height), uint8_t(snr), isLine[x], isCursor};
    uiDrawScopeColumn(tft, x, SCAN_TOP_Y, base, column);
    if (isMarked && !isCursor) {
      tft.drawPixel(x, SCAN_TOP_Y + 2, UI_ORANGE);
      tft.drawPixel(x, SCAN_TOP_Y + 4, UI_ORANGE);
    }
    if (x >= s.scanBandEnd && x < s.scanBandEnd + 50) isEndDirty = true;
    if (x <= s.scanBandStart && x > s.scanBandStart - 50) isBeginDirty = true;
  }
  // the labels sit on the columns: draw them again after those
  if (isEndShown && isEndDirty) {
    glcd(s.scanBandEnd + 5, 105, "END OF", UI_GREY);
    glcd(s.scanBandEnd + 5, 115, "BAND", UI_GREY);
    glcd(s.scanBandEnd + 5, 125, s.bandName, UI_GREY);
  }
  if (isBeginShown && isBeginDirty) {
    glcd(s.scanBandStart - 5, 105, "BEGIN", UI_GREY, TR_DATUM);
    glcd(s.scanBandStart - 5, 115, "BAND", UI_GREY, TR_DATUM);
    glcd(s.scanBandStart - 5, 125, s.bandName, UI_GREY, TR_DATUM);
  }
  drawKeys(s, LAYOUT_SCAN, W_KEY);
}

// ---------------------------------------------------------------------------------------- info, splash, saver

void drawLogo(int x, int y) { tft.pushImage(x, y, LOGO_WIDTH, LOGO_HEIGHT, logo); }

// Static: the values were gathered when the screen was opened
void drawInfo(const UiState &s, bool full) {
  if (!full) return;
  int width = screenWidth(s);
  uiDrawTitleBar(tft, 0, 0, width, 20, "INFO");
  glcd(width / 2, 24, "Software V" FW_VERSION " " FW_DATE, UI_WHITE, TC_DATUM);
  int item = 0;
  auto add = [&](const char *caption, const char *format, ...) {
    char value[24];
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(value, sizeof(value), format, arguments);
    va_end(arguments);
    int x = item % 2 ? width / 2 + 2 : 3, y = 38 + item / 2 * 10;
    glcd(x, y, caption, UI_ORANGE);
    glcd(x + (s.isVertical ? 54 : 72), y, value, UI_WHITE);
    item++;
  };
  add("Mode", "%s", s.preferredModeName);
  if (s.mode == MODE_FM) add("Freq", "%.1f MHz", s.frequency / 100);
  else add("Freq", "%.0f kHz", s.frequency);
  add("RSSI", "%u dBuV", s.rssi);
  add("SNR", "%u dB", s.snr);
  add("Audio", "%s", s.mode != MODE_FM ? "-" : s.isStereo ? "STEREO" : "MONO");
  add("Band", "%u %s", s.bandIndex, s.bandName);
  add("LNA gain", "%u/%u", s.lnaGain, s.attenuator);
  add("AF gain", "%u", s.volume);
  add("AGC", "%s", s.isAgcEnabled ? "ON" : "OFF");
  add("BFO", "%s", s.isBfoActive ? "ON" : "OFF");
  add("AVC max", "%u", s.avcMaxGain);
  add("Ant cap", "%u", s.antennaCapacitor);
  add("W SSB", "%s kHz", s.ssbBandwidthName);
  add("W AM", "%s kHz", s.amBandwidthName);
  add("W FM", "%s kHz", s.fmBandwidthName);
  add("MW step", "%u kHz", s.mwStepKHz);
  add("AM step", "%u kHz", s.swStepKHz);
  add("SSB dial", "1 kHz");
  add("FM step", "%u kHz", s.fmStep10KHz * 10);
  add("Supply", "%u.%02u V", s.batteryCentivolts / 100, s.batteryCentivolts % 100);
  add("EEPROM", "%u B", s.eepromSize);
  add("Free", "%u B", s.eepromFree);
  add("Settings", "%u@%u", s.settingsSize, s.settingsOffset);
  add("Memories", "%u@%u", s.memorySize, s.memoryOffset);
  drawLogo((width - LOGO_WIDTH) / 2, s.isVertical ? 200 : 159);
}

void drawSplash(const UiState &s, bool full) {
  if (full) {
    drawLogo(s.isVertical ? 84 : 213, s.isVertical ? 232 : 35);
    uiDrawText(tft, 7, 56, "SI4735/32 DSP Radio", UI_FONT_KEY, UI_WHITE);
    uiDrawText(tft, 7, 80, "Version " FW_VERSION, UI_FONT_SMALL, UI_WHITE);
    uiDrawText(tft, 7, 100, FW_DATE, UI_FONT_SMALL, UI_WHITE);
    uiDrawText(tft, 7, 126, "QEX Team MOD", UI_FONT_SMALL, UI_WHITE);
    if (s.isVertical) {
      glcd(0, 200, "PRESS & HOLD ENCODER TO", UI_BLUE);
      glcd(0, 210, "LOAD DEFAULT SETTINGS", UI_BLUE);
      glcd(0, 222, "TAP & HOLD ON DISPLAY TO ROTATE", UI_BLUE);
    } else {
      glcd(0, 220, "PRESS & HOLD ENCODER TO LOAD DEFAULT SETTINGS", UI_BLUE);
      glcd(0, 230, "TAP & HOLD ON DISPLAY TO ROTATE SCREEN", UI_BLUE);
    }
  }
  if (!stale(W_STATUS, "%u|%u", s.splash, s.chipAddress)) return;
  char text[32];
  if (s.splash == SPLASH_DEMO) {
    uiDrawText(tft, 7, 170, "Si4735/32 not detected", UI_FONT_SMALL, UI_RED);
    uiDrawText(tft, 7, 190, "DEMO MODE", UI_FONT_SMALL, UI_RED);
  } else if (s.splash == SPLASH_CHIP) {
    snprintf(text, sizeof(text), "Si473X addr : %X", s.chipAddress);
    uiDrawText(tft, 7, 170, text, UI_FONT_SMALL, UI_BLUE);
  } else if (s.splash == SPLASH_EEPROM_FAILED) {
    uiDrawText(tft, 7, 170, "failed to initialise EEPROM", UI_FONT_SMALL, UI_RED);
  }
}

// The box that the sweep runs around
const int SAVER_W = 236;
const int SAVER_H = 64;

void drawSaver(const UiState &s, bool full) {
  static uint32_t movedMs, sweptMs;
  static int x, y, phase;
  if (s.isSaverBlank) return;
  uint32_t now = millis();
  if (full || now - movedMs > 15000) {
    movedMs = now;
    tft.fillScreen(UI_BG);
    x = random(screenWidth(s) - SAVER_W + 1);
    y = random(screenHeight(s) - SAVER_H + 1);
    char frequency[16];
    const char *unit = formatFrequency(frequency, s.frequency, s.bandType, s.mode == MODE_FM ? MODE_FM : MODE_AM, 0);
    uiDrawFrequency(tft, x + 1, SAVER_W - 2, x + SAVER_W - 4, y + 44, frequency, UI_GREY);
    uiDrawText(tft, x + SAVER_W - 6, y + 59, unit, UI_FONT_SMALL, UI_DIM, UI_RIGHT);
    if (s.isBatteryShown) {
      char text[8];
      snprintf(text, sizeof(text), "%u%%", s.batteryPercent);
      uiDrawBattery(tft, x + 4, y + 47, text, s.batteryPercent < 5 ? UI_RED : s.batteryPercent < 15 ? UI_ORANGE : UI_GREY);
    }
  }
  if (now - sweptMs < 5) return;
  sweptMs = now;
  const int length = 2 * (SAVER_W + SAVER_H);
  phase = (phase + 1) % length;
  for (int i = 0; i < 63; i++) {
    int shade = 31 - abs(i - 31);
    int at = (phase + 3 * i) % length;
    int px = at < SAVER_W ? at : at < SAVER_W + SAVER_H ? SAVER_W - 1 : at < 2 * SAVER_W + SAVER_H ? 2 * SAVER_W + SAVER_H - 1 - at : 0;
    int py = at < SAVER_W ? 0 : at < SAVER_W + SAVER_H ? at - SAVER_W : at < 2 * SAVER_W + SAVER_H ? SAVER_H - 1 : length - 1 - at;
    tft.drawPixel(x + px, y + py, tft.alphaBlend(shade * 8, UI_GREY, UI_BG));
  }
}

}  // namespace

void displayInit() {
  tft.init();
  tft.setRotation(1);
  tft.fillScreen(UI_BG);
}

void render(const UiState &s) {
#ifdef UI_TEST
  configASSERT(xTaskGetCurrentTaskHandle() == g_displayTask);
#endif
  static uint32_t shown = 0xFFFFFFFF;
  // FM and the preset mode move the widgets of the main pages
  bool isMainPage = s.screen == SCREEN_MAIN || s.screen == SCREEN_SECOND;
  uint32_t wanted = s.screen | s.layout << 4 | s.dialog << 12 | uint32_t(s.isBatteryShown) << 8 | uint32_t(s.isVertical) << 15 | uint32_t(s.repaintSeq) << 16;
  if (isMainPage) wanted |= uint32_t(s.mode == MODE_FM) << 10 | uint32_t(s.isFmPresetMode) << 11;
  bool full = wanted != shown;
  if (full) {
    // the BFO dialog opens over the page on the panel
    bool isOverPage = s.screen == SCREEN_BFO && ((shown & 15) == SCREEN_MAIN || (shown & 15) == SCREEN_SECOND) &&
                      bool(shown >> 15 & 1) == s.isVertical;
    shown = wanted;
    memset(drawn, 0, sizeof(drawn));
    memset(drawnColumn, 0xFF, sizeof(drawnColumn));
    tft.setRotation(s.isVertical ? 0 : 1);
    if (!isOverPage) tft.fillScreen(UI_BG);
  }

  switch (s.screen) {
    case SCREEN_SPLASH: drawSplash(s, full); break;
    case SCREEN_MAIN:
    case SCREEN_SECOND:
      drawRadio(s, full);
      drawKeys(s, s.layout, W_KEY);
      break;
    case SCREEN_LIST: drawListScreen(s, full); break;
    case SCREEN_KEYPAD: drawKeypad(s, full); break;
    case SCREEN_MEMORY: drawMemory(s, full); break;
    case SCREEN_SETUP: {
      bool isRowRedrawn = drawSetup(s);
      if (!s.dialog) break;
      if (isRowRedrawn) drawn[W_KEY + 8] = drawn[W_KEY + 9] = 0; // the popup lies over the rows
      drawDialog(s, full || isRowRedrawn);
      break;
    }
    case SCREEN_SCOPE: drawScope(s, full); break;
    case SCREEN_INFO: drawInfo(s, full); break;
    case SCREEN_SAVER: drawSaver(s, full); break;
    case SCREEN_BFO: drawBfo(s, full); break;
    case SCREEN_CALIBRATE: drawCalibration(s); break;
  }
}

#ifdef UI_TEST
void dumpScreen() {
  configASSERT(xTaskGetCurrentTaskHandle() == g_displayTask);
  uint16_t row[320];
  Serial.printf("SCREEN %d %d\n", tft.width(), tft.height());
  for (int32_t line = 0; line < tft.height(); line++) {
    tft.readRect(0, line, tft.width(), 1, row);
    // readRect returns byte-swapped words, so the bytes sent are big-endian RGB565.
    Serial.write((const uint8_t *)row, tft.width() * 2);
    vTaskDelay(1); // 13 s in all: the idle task of this core must run
  }
  Serial.print("\nEND\n");
}
#endif
