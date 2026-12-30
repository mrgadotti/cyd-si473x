// The display module: builds the screens out of LVGL widgets from a UiState. Reads only it, the scope columns and
// const tables. TFT_eSPI only pushes what LVGL rendered (and reads the panel back for the UI test).
//
// A screen is rebuilt when its kind changes; otherwise each widget is set from the state and LVGL redraws what differs.

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <stdarg.h>
#include "chip_settings.h"
#include "display.h"
#include "display_pages.h"
#include "logo.h"
#include "lv_input.h"
#include "smeter.h"
#include "battery.h"
#include "uitest.h"

static TFT_eSPI tft;

#ifdef BOARD_ORIGINAL
SPIClass &displaySpi() { return tft.getSPIinstance(); }
#endif

std::atomic<uint32_t> g_pointer{0};
const char *g_keyboardTitle = "";
bool g_keyboardSecret;
bool g_keyboardNumeric;
char g_keyboardText[KEYBOARD_TEXT_SIZE];
int g_keyboardLength;
std::atomic<int> g_keyboardResult{0};

const char *formatFrequency(char (&text)[16], float frequency, uint8_t bandType, uint8_t mode, int bfoHz) {
  if (mode == MODE_FM) {
    snprintf(text, sizeof(text), "%.2f", frequency / 100);
    return "MHz";
  }
  if (isSsbMode(mode)) {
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

UiFilter filterShape(const UiState &s) {
  float width = atof(s.bandwidthName);
  UiFilter f = {width, 6, UI_SIDE_BOTH, UI_NO_BFO};
  if (s.mode == MODE_FM) {
    f.edgeKHz = width / 2;  // 0 for AUTO: the chip picks the filter
    f.axisKHz = 150;
  } else if (isSsbMode(s.mode)) {
    f.axisKHz = 4;
    f.side = s.mode == MODE_LSB ? UI_SIDE_LOWER : UI_SIDE_UPPER;
    f.bfoHz = s.manualBfoHz;
  }
  return f;
}

void formatBandwidth(char (&text)[12], const UiState &s) {
  snprintf(text, sizeof(text), atof(s.bandwidthName) > 0 ? "%sk" : "%s", s.bandwidthName);
}

void formatAttenuator(char (&text)[12], const UiState &s) {
  if (s.agcMode > 1 || s.adjust == ADJUST_ATTENUATOR) snprintf(text, sizeof(text), "%u", s.attenuator);
  else strcpy(text, s.agcMode ? "AUTO" : "0");
}

void formatStep(char (&text)[12], const UiState &s, const char *kilo) {
  if (!isSsbMode(s.mode)) snprintf(text, sizeof(text), "%u%s", s.mode == MODE_FM ? s.stepKHz10 * 10 : s.stepKHz10, kilo);
  else if (s.tuneDigit == 0) snprintf(text, sizeof(text), "1%s", kilo);
  else strcpy(text, s.tuneDigit == 1 ? "100Hz" : "10Hz");
}

void formatRecall(char (&text)[24], const UiState &s) {
  text[0] = 0;
  if (!s.hasRecall) return;
  char frequency[16];
  formatFrequency(frequency, s.recallFrequency, s.recallBandType, s.recallMode, 0);
  snprintf(text, sizeof(text), "RCL %s", frequency);
}

void showDigitMark(lv_obj_t *mark, const UiState &s, const char *frequency, int rightX, const lv_font_t &font) {
  uiSetShown(mark, isSsbMode(s.mode) && !s.cbChannel);
  if (!isSsbMode(s.mode)) return;
  int fromRight = s.tuneDigit == 0 ? 3 : s.tuneDigit == 1 ? 1 : 0;
  int x = rightX, length = strlen(frequency);
  for (int i = 0; i <= fromRight && i < length; i++) x -= lv_font_get_glyph_width(&font, frequency[length - 1 - i], 0);
  if (lv_obj_get_style_x(mark, LV_PART_MAIN) != x + 2) lv_obj_set_x(mark, x + 2);
}

void statusBoxesBuild(lv_obj_t *p, lv_obj_t *(&value)[4], int y, int width) {
  static const char *const CAPTIONS[] = {"ATT", "AGC", "WIDTH", "STEP"};
  for (int i = 0; i < 4; i++) value[i] = uiStatusBox(p, i * width, y, width - 1, CAPTIONS[i]);
}

void statusBoxesUpdate(lv_obj_t *(&value)[4], const UiState &s) {
  char text[12];
  formatAttenuator(text, s);
  uiSetText(value[0], text);
  uiSetText(value[1], s.agcMode == 1 ? "ON" : "OFF");
  formatBandwidth(text, s);
  uiSetText(value[2], text);
  formatStep(text, s, "k");
  uiSetText(value[3], text);
}

// The frequency readout of the active VFO: the channel number while CB is on
const char *formatReadout(char (&text)[16], const UiState &s) {
  if (!s.cbChannel) return formatFrequency(text, s.frequency, s.bandType, s.mode, s.tuneBfoHz);
  if (s.cbChannel == CB_BETWEEN) strcpy(text, "--");
  else snprintf(text, sizeof(text), "%u", s.cbChannel);
  return "CH";
}

const char *formatAdjust(char (&value)[12], const UiState &s) {
  static const char *const NAMES[] = {"", "AF", "SQL", "ATT", "DIMMER"};
  int n = s.adjust == ADJUST_VOLUME ? s.volume : s.adjust == ADJUST_SQUELCH ? s.squelch
          : s.adjust == ADJUST_ATTENUATOR ? s.attenuator : s.dimmerPercent;
  snprintf(value, sizeof(value), s.adjust == ADJUST_DIMMER ? "%d%%" : "%d", n);
  return NAMES[s.adjust];
}

void showAdjust(UiPopup &popup, const UiState &s) {
  char value[12] = "";
  const char *name = s.adjust ? formatAdjust(value, s) : nullptr;
  uiSetPopup(popup, name, value, s.adjustPercent);
}

namespace {

// One strip of the screen is rendered at a time. shortcut: blocking SPI, one buffer; add DMA and a second
// buffer (another 15 kB) if the control side ever has to wait for the display.
const int BUFFER_LINES = 24;
uint16_t drawBuffer[320 * BUFFER_LINES];

lv_display_t *display;
lv_obj_t *overlay;  // BFO dialog over a page

void flush(lv_display_t *d, const lv_area_t *area, uint8_t *pixels) {
  tft.startWrite();
  tft.setAddrWindow(area->x1, area->y1, lv_area_get_width(area), lv_area_get_height(area));
  tft.pushPixels(pixels, lv_area_get_size(area));
  tft.endWrite();
  lv_display_flush_ready(d);
}

int screenWidth(const UiState &s) { return s.isVertical ? 240 : 320; }
int screenHeight(const UiState &s) { return s.isVertical ? 320 : 240; }

// The widgets of the current screen; cleared when it is rebuilt
struct Widgets {
  UiKeyWidget keys[24];
  UiPopup popup;  // the setting the encoder is on
  lv_obj_t *frequency, *mark, *unit, *band, *mode, *title, *vfo, *clock;
  // main pages
  UiMeter meter;
  lv_obj_t *filter, *filterLabel, *battery, *batteryNub, *preset, *stereo, *rdsName;
  lv_obj_t *radioText, *recall, *rssi, *snr, *knob, *bfo;
  // lists
  lv_obj_t *entry, *entryUnit, *entryFrame, *received, *scale;
  lv_obj_t *rows[4], *number[4], *rowFrequency[4], *name[4], *rowBand[4], *rowMode[4];
  lv_obj_t *cells[20], *cursor;
  // scope
  lv_obj_t *scope, *grid, *span, *marker, *readout[4], *ticks[8], *tickMarks[8], *endLabel, *beginLabel;
  lv_obj_t *status, *cross, *saver;
  // Wi-Fi: status window lines, keyboard
  lv_obj_t *net[5], *input, *show;
} w;

// ---------------------------------------------------------------------------------------- keys

bool isPopLayout(uint8_t layout) { return layout >= LAYOUT_HAM_BANDS && layout <= LAYOUT_MODES; }

bool isDialogLayout(uint8_t layout) { return layout == LAYOUT_CONFIRM || layout == LAYOUT_WIFI || layout == LAYOUT_THEME; }

// Keys of the dark windows: WIDTH, STEP, BFO and dialogs
bool isTabLayout(uint8_t layout) {
  return (layout >= LAYOUT_BANDWIDTH_SSB && layout <= LAYOUT_STEP_FM) || layout == LAYOUT_BFO || isDialogLayout(layout);
}

bool isDarkLayout(uint8_t layout) { return !isPopLayout(layout) && !isDialogLayout(layout) && layout != LAYOUT_BFO; }

bool isTwoLineKey(uint8_t layout, uint8_t id) {
  if (layout == LAYOUT_MAIN_PAGE)
    return id == BUTTON_MAIN_ATTENUATOR || id == BUTTON_MAIN_AGC || id == BUTTON_MAIN_BANDWIDTH || id == BUTTON_MAIN_STEP ||
           id == BUTTON_MAIN_MODE || id == BUTTON_MAIN_VOLUME;
  if (layout == LAYOUT_THIRD_PAGE) return id == BUTTON_PAGE3_SWAP;
  if (layout == LAYOUT_SECOND_PAGE)
    return id == BUTTON_PAGE2_RDS || id == BUTTON_PAGE2_FM || id == BUTTON_PAGE2_SQUELCH ||
           id == BUTTON_PAGE2_LIGHT || id == BUTTON_PAGE2_LOCK;
  return false;
}

// The MODE key shows the mode, in FM the stereo/mono setting
const char *modeKeyText(const UiState &s) {
  if (s.mode != MODE_FM) return s.modeName;
  return (s.onKeys >> BUTTON_MAIN_MODE) & 1 ? "MONO" : "STEREO";
}

void keyValue(const UiState &s, uint8_t layout, uint8_t id, char (&value)[12]) {
  value[0] = 0;
  if (layout == LAYOUT_THIRD_PAGE && id == BUTTON_PAGE3_SWAP) strcpy(value, s.isVfoB ? "VFO-B" : "VFO-A");
  if (layout == LAYOUT_MAIN_PAGE) {
    if (id == BUTTON_MAIN_ATTENUATOR) formatAttenuator(value, s);
    if (id == BUTTON_MAIN_AGC) strcpy(value, s.agcMode == 1 ? "ON" : "OFF");
    if (id == BUTTON_MAIN_BANDWIDTH) formatBandwidth(value, s);
    else if (id == BUTTON_MAIN_STEP) formatStep(value, s, "kHz");
    if (id == BUTTON_MAIN_MODE) strlcpy(value, modeKeyText(s), sizeof(value));
    if (id == BUTTON_MAIN_VOLUME) snprintf(value, sizeof(value), "%u", s.volume);
  }
  if (layout == LAYOUT_SECOND_PAGE) {
    if (id == BUTTON_PAGE2_RDS || id == BUTTON_PAGE2_LOCK) strcpy(value, (s.onKeys >> id) & 1 ? "ON" : "OFF");
    if (id == BUTTON_PAGE2_FM) strcpy(value, s.isFmPresetMode ? "ON" : "OFF");
    if (id == BUTTON_PAGE2_SQUELCH) snprintf(value, sizeof(value), "%u", s.squelch);
    if (id == BUTTON_PAGE2_LIGHT) snprintf(value, sizeof(value), "%u%%", s.dimmerPercent);
  }
}

// Creates the keys of a layout at first call, then only updates them
void updateKeys(lv_obj_t *parent, const UiState &s, uint8_t layout, int slot = 0) {
  for (int n = 0; n <= LAST_BUTTON_INDEX; n++) {
    const ButtonDef &button = buttons[n];
    if (button.layout != layout) continue;
    UiRect r = buttonRect(button, s.isVertical);
    if (r.x >= screenWidth(s)) continue;
    UiKeyWidget &key = w.keys[slot++];
    uint32_t bit = 1u << button.id;
    const char *label = button.caption;
    if (!key.button) {
      key = isDarkLayout(layout) ? uiKey(parent, r.x, r.y, r.w, r.h, isTwoLineKey(layout, button.id))
                                 : uiPopKey(parent, r.x, r.y, r.w, r.h, isTabLayout(layout));
      // "STEREO" is as wide as a portrait key of the NEW screen
      if (layout == LAYOUT_NEW2 && button.id == BUTTON_MAIN_MODE) lv_obj_set_style_text_letter_space(key.caption, -1, 0);
    }
    // the keys of the NEW screen have no value line
    if (layout == LAYOUT_NEW2 && button.id == BUTTON_MAIN_MODE && s.mode == MODE_FM) label = modeKeyText(s);
    if (layout == LAYOUT_MEMORY && (s.isMemoryEdit || s.isMemoryDelete)) {
      if (button.id == 0) label = "OK";
      if (button.id == 3) label = "CANCEL";
    }
    char stepLabel[8];
    if (layout == LAYOUT_BFO && button.id == BUTTON_BFO_STEP) {
      snprintf(stepLabel, sizeof(stepLabel), "%uHz", s.manualBfoStepHz);
      label = stepLabel;
    }
    if (layout == LAYOUT_CONFIRM) label = button.id ? "OK" : "CANCEL";  // the FT-710's
    bool isPressed = *label && s.pressedKey == button.id && (!s.dialog || isDialogLayout(layout));
    if (!isDarkLayout(layout)) {
      bool isCurrent = (isPopLayout(layout) && s.selectedKey == button.id) || (layout == LAYOUT_THEME && s.theme == button.id);
      // one font for the theme names, which do not all fit the large one
      uiSetPopKey(key, label, isPressed || isCurrent, layout == LAYOUT_THEME ? &uiFontKey : nullptr);
      continue;
    }
    char value[12];
    keyValue(s, layout, button.id, value);
    UiKeyState state = isPressed                           ? UI_KEY_PRESSED
                       : !*label || (s.blockedKeys & bit)  ? UI_KEY_BLOCKED
                       : s.encoderKeys & bit               ? UI_KEY_ENCODER
                       : s.onKeys & bit                    ? UI_KEY_ON
                                                           : UI_KEY_NORMAL;
    uiSetKey(key, label, value, state);
  }
}

// ---------------------------------------------------------------------------------------- shared pieces

}  // namespace

// Fixed cells ending at rightX
lv_obj_t *frequencyLabel(lv_obj_t *parent, int x, int rightX, int baseline) {
  return uiLabel(parent, uiFontFreq, UI_WHITE, x, baseline, rightX - x, UI_RIGHT);
}

namespace {

lv_obj_t *batteryLabel(lv_obj_t *parent, int x, int y, lv_obj_t **nub) {
  lv_obj_t *label = uiBadge(parent, x, y, 46, 16, UI_BG);
  lv_obj_set_style_border_width(label, 1, 0);
  lv_obj_set_style_pad_top(label, 3, 0);
  *nub = uiRect(parent, x + 46, y + 4, 3, 8, UI_WHITE);
  return label;
}

void setBattery(lv_obj_t *label, lv_obj_t *nub, const char *text, uint16_t color) {
  uiSetText(label, text);
  uiSetTextColor(label, color);
  if (!lv_color_eq(lv_obj_get_style_border_color(label, LV_PART_MAIN), uiColor(color)))
    lv_obj_set_style_border_color(label, uiColor(color), 0);
  uiSetBg(nub, color);
}

// The badge holds five characters: one decimal from 10 V on
void formatVolts(char *text, size_t size, unsigned centivolts) {
  if (centivolts < 1000) snprintf(text, size, "%u.%02uV", centivolts / 100, centivolts % 100);
  else snprintf(text, size, "%u.%uV", centivolts / 100, centivolts / 10 % 10);
}

uint16_t batteryColor(const UiState &s, uint16_t normal) {
  return s.batteryPercent < 5 ? UI_RED : s.batteryPercent < 15 ? UI_WARN : normal;
}

// ---------------------------------------------------------------------------------------- main pages

// The BFO offset shown beside the TUNE box, in place of the recall in landscape
bool isBfoShown(const UiState &s) { return isSsbMode(s.mode) && s.manualBfoHz && !s.adjust; }

void buildRadio(lv_obj_t *p, const UiState &s) {
  bool v = s.isVertical, isFm = s.mode == MODE_FM, isPreset = s.isFmPresetMode;
  uiSMeter(p, w.meter, v ? 41 : 40);
  w.vfo = uiBadge(p, 0, v ? 59 : 58, 11, 16, UI_BADGE_GREY);  // the active VFO, left of the meter

  // FM: the station name, preset name and STEREO badge take the left of the frequency
  w.frequency = frequencyLabel(p, v ? 0 : isFm ? 150 : 80, v ? 233 : 313, 43);
  w.mark = uiRect(p, 0, 44, UI_FREQ_DIGIT_CELL - 4, 2, UI_ORANGE);
  w.band = uiBadge(p, v ? 4 : 2, v ? 88 : 4, 44, 18, UI_BADGE_GREY);
  w.mode = uiBadge(p, v ? 4 : 2, v ? 110 : 26, 44, 18, isPreset ? UI_RED : UI_BADGE);
  w.unit = uiLabel(p, uiFontSmall, UI_GREY, 0, !v ? 39 : isFm ? 98 : 140, 28);
  if (isFm) {
    if (isPreset) {
      w.preset = uiLabel(p, uiFontKey, UI_WHITE, v ? 56 : 52, v ? 104 : 39, v ? 100 : 96);
      lv_label_set_long_mode(w.preset, LV_LABEL_LONG_MODE_SCROLL);
      lv_obj_set_style_anim_duration(w.preset, lv_anim_speed(30), 0);
    } else {
      // with the battery readout shown it has that place, and STEREO moves right
      bool isMoved = s.isBatteryShown;
      w.stereo = uiBadge(p, v ? (isMoved ? 106 : 2) : (isMoved ? 102 : 52), v ? 128 : 26, v ? 50 : isMoved ? 52 : 58, v ? 15 : 18, UI_RED);
      if (v) lv_obj_set_style_pad_top(w.stereo, 2, 0);  // like the TUNE box beside it
    }
    w.rdsName = uiLabel(p, uiFontSmall, UI_ORANGE, v ? 56 : 52, !v ? 17 : isPreset ? 119 : 99, v ? 76 : 96);
  }
  w.filter = uiFilter(p, v ? 160 : 240, v ? 86 : 48, 80, 32);
  w.filterLabel = uiLabel(p, uiFontGlcd, UI_BLUE, v ? 160 : 240, (v ? 86 : 48) + 31, 80, UI_CENTER);
  // portrait: the badge column, left of TUNE; landscape: above "MHz", or the STEREO place under a station name
  w.battery = batteryLabel(p, v ? 2 : 51, v ? 128 : isFm && !isPreset ? 27 : 6, &w.batteryNub);

  // text column below the meter: signal and recall, or the radio text
  w.radioText = uiLabel(p, uiFontGlcd, UI_WHITE, v ? 56 : 3, 95, 96);
  lv_label_set_long_mode(w.radioText, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_style_text_line_space(w.radioText, 2, 0);
  w.recall = uiLabel(p, uiFontSmall, UI_GREY, v ? 56 : 100, !v ? 101 : isFm ? 114 : 98, v ? 100 : 86);
  w.rssi = uiLabel(p, uiFontSmall, UI_BLUE, v ? 56 : 3, v ? 111 : 95, v ? 100 : 96);
  w.snr = uiLabel(p, uiFontSmall, UI_BLUE, v ? 56 : 3, v ? 124 : 106, v ? 100 : 96);
  w.bfo = uiLabel(p, uiFontSmall, UI_ORANGE, v ? 104 : 100, v ? 140 : 101, v ? 76 : 86, v ? UI_LEFT : UI_RIGHT);
  w.knob = uiBadge(p, v ? 56 : 188, v ? 128 : 90, 46, 15, UI_BG);
  lv_obj_set_style_border_width(w.knob, 1, 0);
  lv_obj_set_style_border_color(w.knob, uiColor(UI_DIVIDER), 0);
  lv_obj_set_style_text_color(w.knob, uiColor(UI_ORANGE), 0);
  lv_obj_set_style_pad_top(w.knob, 2, 0);
  // right of TUNE; portrait has the BFO offset there, so it takes less
  w.clock = uiLabel(p, v ? uiFontKey : uiFontLarge, UI_WHITE, v ? 182 : 236, v ? 141 : 105, v ? 58 : 84, UI_CENTER);
  w.popup = uiPopup(p, 0, v ? 108 : 84, v ? 240 : 320, v ? 35 : 25);  // last: over the text column
}

void updateFilter(const UiState &s) {
  uiSetFilter(w.filter, filterShape(s));
  char label[12];
  formatBandwidth(label, s);
  uiSetText(w.filterLabel, label);
}

void updateLowerText(const UiState &s, const char *recall) {
  bool v = s.isVertical;
  bool hasRadioText = s.mode == MODE_FM && s.rdsText[0];
  // portrait preset mode: the radio text takes the knob box's place
  bool isKnobShown = !hasRadioText || s.adjust || (v ? !s.isFmPresetMode && s.seek : s.seek || s.isFmPresetMode);
  int kind = s.adjust ? 1 : hasRadioText ? 2 : 0;

  showAdjust(w.popup, s);

  uiSetShown(w.radioText, kind == 2);
  if (kind == 2) {
    int y = v ? (s.isFmPresetMode ? 124 : 104) : 88;
    int chars = v ? 16 : isKnobShown ? 30 : 39;
    int lines = v ? (s.isFmPresetMode || isKnobShown ? 2 : 4) : 2;
    if (lv_obj_get_style_width(w.radioText, LV_PART_MAIN) != chars * 6 || lv_obj_get_style_y(w.radioText, LV_PART_MAIN) != y ||
        lv_obj_get_style_height(w.radioText, LV_PART_MAIN) != lines * 10) {
      lv_obj_set_y(w.radioText, y);
      lv_obj_set_size(w.radioText, chars * 6, lines * 10);
    }
    uiSetText(w.radioText, s.rdsText);
  }

  char rssi[24] = "", snr[12] = "";
  if (kind == 0 && s.mode != MODE_FM && !s.isFmPresetMode) {
    snprintf(rssi, sizeof(rssi), "RSSI %u dBuV", s.rssi);
    snprintf(snr, sizeof(snr), "SNR %u dB", s.snr);
  }
  // portrait FM: the station name and the unit have the first line, so the recall goes below them
  bool isPortraitFm = v && s.mode == MODE_FM;
  bool isTopFree = !(isPortraitFm && (s.rdsName[0] || s.isFmPresetMode));
  bool isRecallShown = kind == 0 && isTopFree && !(isPortraitFm && s.isFmPresetMode) && !(!v && isBfoShown(s));
  uiSetText(w.recall, isRecallShown ? recall : "");
  uiSetText(w.rssi, rssi);
  uiSetText(w.snr, snr);

  const char *knob = s.adjust == ADJUST_VOLUME       ? "AF"
                     : s.adjust == ADJUST_SQUELCH    ? "SQL"
                     : s.adjust == ADJUST_ATTENUATOR ? "ATT"
                     : s.adjust == ADJUST_DIMMER     ? "DIM"
                     : s.seek == SEEK_SHOWN_UP       ? "SEEK>"
                     : s.seek == SEEK_SHOWN_DOWN     ? "<SEEK"
                                                     : "TUNE";
  uiSetShown(w.knob, isKnobShown);
  uiSetText(w.knob, knob);

  char bfo[16] = "";
  // portrait FM has no BFO; landscape: ending at the left of the box
  if (isBfoShown(s)) snprintf(bfo, sizeof(bfo), "BFO %+d Hz", s.manualBfoHz);
  uiSetText(w.bfo, bfo);
}

void updateRadio(lv_obj_t *p, const UiState &s) {
  bool v = s.isVertical, isFm = s.mode == MODE_FM, isPreset = s.isFmPresetMode;
  char frequency[16], recall[24];
  const char *unit = formatReadout(frequency, s);
  uiSetText(w.frequency, frequency);
  uiSetTextColor(w.frequency, s.isRecallPending ? UI_BLUE : UI_WHITE);
  formatRecall(recall, s);

  showDigitMark(w.mark, s, frequency, v ? 233 : 313, uiFontFreq);

  uiSetText(w.band, isFm && s.rdsClock[0] ? s.rdsClock : s.bandName);
  uiSetText(w.mode, isPreset ? (s.isStereo ? "ST" : "MONO") : s.modeName);

  updateLowerText(s, recall);

  // portrait: the BFO offset takes the unit's place
  bool isUnitHidden = isPreset || (v && isFm && s.rdsText[0] && s.adjust);
  int unitX = !v ? (isFm ? 116 : 50) : isFm ? 130 : isBfoShown(s) ? 14 : 110;
  // "MHz" gives way to the battery readout: under the badges instead
  bool isUnitMoved = s.isBatteryShown && (v ? !isFm && isBfoShown(s) : isFm && !isPreset);
  if (isUnitMoved) unitX = 4;
  int unitBaseline = isUnitMoved ? 55 : !v ? 39 : isFm ? 98 : 140;
  int unitY = unitBaseline - (uiFontSmall.line_height - uiFontSmall.base_line);
  if (lv_obj_get_style_x(w.unit, LV_PART_MAIN) != unitX || lv_obj_get_style_y(w.unit, LV_PART_MAIN) != unitY) lv_obj_set_pos(w.unit, unitX, unitY);
  uiSetText(w.unit, isUnitHidden ? "" : unit);

  if (isFm) {
    if (isPreset) uiSetText(w.preset, s.presetName);
    else uiSetText(w.stereo, s.isStereo ? "STEREO" : "MONO");
    uiSetShown(w.rdsName, !(v && s.adjust));
    uiSetText(w.rdsName, s.rdsName);
  }

  updateFilter(s);

  uiSetShown(w.battery, s.isBatteryShown);
  uiSetShown(w.batteryNub, s.isBatteryShown);
  char battery[8];
  if (s.isBatteryInVolts) formatVolts(battery, sizeof(battery), s.batteryCentivolts);
  else snprintf(battery, sizeof(battery), "%u%%", s.batteryPercent);
  setBattery(w.battery, w.batteryNub, battery, batteryColor(s, UI_WHITE));

  uiSetSMeter(w.meter, sMeterBarPixels(s.meterRssi, isFm));
  uiSetText(w.vfo, s.isVfoB ? "B" : "A");
  uiSetText(w.clock, s.clock);
  updateKeys(p, s, s.layout);
}

// ---------------------------------------------------------------------------------------- dialogs

// A light frequency field: number and unit
void entryField(lv_obj_t *p, int x, int y, int width, int height) {
  w.entryFrame = uiBox(p, x, y, width, height);
  lv_obj_set_style_border_width(w.entryFrame, 1, 0);
  lv_obj_set_style_border_color(w.entryFrame, uiColor(UI_DIVIDER), 0);
  w.entry = frequencyLabel(p, x + 2, x + width - 56, y + height - 5);
  w.entryUnit = uiLabel(p, uiFontKey, UI_ORANGE, x + width - 46, y + height - 12, 44);
}

void buildBfo(lv_obj_t *p, const UiState &s) {
  UiRect box = bfoDialog(s.isVertical);
  memset(w.keys, 0, sizeof(w.keys));
  uiWindow(p, box.x, box.y, box.w, box.h);
  uiLabel(p, uiFontLarge, UI_ORANGE, box.x + 12, box.y + 48, 60, UI_LEFT, "BFO");
  w.entry = frequencyLabel(p, box.x + 70, box.x + box.w - 48, box.y + 52);
  w.entryUnit = uiLabel(p, uiFontKey, UI_WHITE, box.x + box.w - 42, box.y + 50, 30);
  w.scale = lv_slider_create(p);  // the offset, from the centre
  lv_obj_set_pos(w.scale, box.x + 16, box.y + 60);
  lv_obj_set_size(w.scale, box.w - 32, 8);
  lv_slider_set_mode(w.scale, LV_SLIDER_MODE_SYMMETRICAL);
  lv_slider_set_range(w.scale, -999, 999);
  lv_obj_set_style_bg_opa(w.scale, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_bg_color(w.scale, uiColor(UI_DIVIDER), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(w.scale, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(w.scale, uiColor(UI_ORANGE), LV_PART_INDICATOR);
  uiRect(p, box.x + box.w / 2, box.y + 56, 1, 16, UI_WHITE);
  uiLabel(p, uiFontGlcd, UI_GREY, box.x + 16, box.y + 82, 40, UI_LEFT, "-999");
  uiLabel(p, uiFontGlcd, UI_GREY, box.x + box.w - 56, box.y + 82, 40, UI_RIGHT, "+999");
  w.received = uiLabel(p, uiFontSmall, UI_GREY, box.x + 60, box.y + 90, box.w - 120, UI_CENTER);
}

void updateBfo(lv_obj_t *p, const UiState &s) {
  char offset[8], frequency[16], received[24];
  snprintf(offset, sizeof(offset), "%d", s.manualBfoHz);
  uiSetText(w.entry, offset);
  uiSetText(w.entryUnit, "Hz");
  if (lv_slider_get_value(w.scale) != s.manualBfoHz) lv_slider_set_value(w.scale, s.manualBfoHz, LV_ANIM_OFF);
  formatFrequency(frequency, s.frequency, s.bandType, s.mode, s.tuneBfoHz);
  snprintf(received, sizeof(received), "RX %s", frequency);
  uiSetText(w.received, received);
  updateKeys(p, s, LAYOUT_BFO);
}

void buildCalibration(lv_obj_t *p, const UiState &s) {
  char text[32];
  snprintf(text, sizeof(text), "Touch the cross  %u/%u", s.calibrationStep + 1, CALIBRATION_POINTS);
  w.status = uiLabel(p, uiFontKey, UI_WHITE, 0, 110, 320, UI_CENTER, text);
  uiLabel(p, uiFontSmall, UI_GREY, 0, 140, 320, UI_CENTER, "Encoder: cancel");
  w.cross = uiBox(p, 0, 0, 25, 25);
  uiRect(w.cross, 0, 12, 25, 1, UI_ORANGE);
  uiRect(w.cross, 12, 0, 1, 25, UI_ORANGE);
  lv_obj_t *circle = uiBox(w.cross, 5, 5, 15, 15);
  lv_obj_set_style_radius(circle, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_border_width(circle, 1, 0);
  lv_obj_set_style_border_color(circle, uiColor(UI_ORANGE), 0);
}

void updateCalibration(const UiState &s) {
  char text[32];
  snprintf(text, sizeof(text), "Touch the cross  %u/%u", s.calibrationStep + 1, CALIBRATION_POINTS);
  uiSetText(w.status, text);
  int x, y;
  calibrationTarget(s.calibrationStep, x, y);
  lv_obj_set_pos(w.cross, x - 12, y - 12);
}

// ---------------------------------------------------------------------------------------- lists and keypad

const char *listTitle(uint8_t layout) {
  switch (layout) {
    case LAYOUT_HAM_BANDS: return "HAM RADIO BAND";
    case LAYOUT_BANDS: return "BAND";
    case LAYOUT_MODES: return "MODE";
  }
  return "";
}

// The WIDTH and STEP windows show the setting's name and value, as the FT-710's popups do
bool isValueList(uint8_t layout) { return layout >= LAYOUT_BANDWIDTH_SSB && layout <= LAYOUT_STEP_FM; }

// The window of WIDTH, STEP and THEME; returns the label of the current value
lv_obj_t *valueWindow(lv_obj_t *p, bool v, const char *name) {
  int x = v ? 8 : 16, width = v ? 224 : 288;
  uiWindow(p, x, 62, width, v ? 240 : 176);
  uiLabel(p, uiFontLarge, UI_ORANGE, x + 12, 87, 90, UI_LEFT, name);
  return uiLabel(p, uiFontLarge, UI_WHITE, x + 110, 87, width - 122, UI_RIGHT);
}

void buildList(lv_obj_t *p, const UiState &s) {
  bool v = s.isVertical;
  bool isBandList = s.layout == LAYOUT_BANDS || s.layout == LAYOUT_HAM_BANDS;
  bool hasTopKeys = s.layout == LAYOUT_BANDS && !v;  // CB and GEN, top right
  if (isValueList(s.layout)) {
    w.title = valueWindow(p, v, s.layout == LAYOUT_STEP_AM || s.layout == LAYOUT_STEP_FM ? "STEP" : "WIDTH");
  } else {
    if (isBandList) uiRect(p, 0, 46, screenWidth(s), screenHeight(s) - 46, UI_POP_BG);
    else uiRect(p, v ? 8 : 20, 62, v ? 224 : 280, v ? 240 : 176, UI_POP_BG);
    uiTitleBar(p, isBandList ? 4 : v ? 12 : 24, isBandList ? 50 : 66,
               hasTopKeys ? 232 : isBandList ? screenWidth(s) - 8 : v ? 216 : 272, 22, listTitle(s.layout));
  }
  w.frequency = frequencyLabel(p, v || hasTopKeys ? 0 : 80, v || hasTopKeys ? 233 : 313, 43);
  // BAND and HAM keys start too high for the badges
  if (!isBandList) {
    w.band = uiBadge(p, v ? 4 : 2, v ? 44 : 4, 44, 18, UI_BADGE_GREY);
    w.mode = uiBadge(p, v ? 52 : 2, v ? 44 : 26, 44, 18, UI_BADGE);
    w.unit = uiLabel(p, uiFontSmall, UI_GREY, v ? 200 : 50, v ? 57 : 39, 28);
  }
}

void updateList(lv_obj_t *p, const UiState &s) {
  char frequency[16];
  const char *unit = formatReadout(frequency, s);
  uiSetText(w.frequency, frequency);
  if (w.band) {
    uiSetText(w.band, s.bandName);
    uiSetText(w.mode, s.modeName);
    uiSetText(w.unit, unit);
  }
  if (isValueList(s.layout)) {
    char value[12];
    if (s.layout == LAYOUT_STEP_AM || s.layout == LAYOUT_STEP_FM) formatStep(value, s, "kHz");
    else snprintf(value, sizeof(value), atof(s.bandwidthName) > 0 ? "%skHz" : "%s", s.bandwidthName);
    uiSetText(w.title, value);
  }
  updateKeys(p, s, s.layout);
}

void buildKeypad(lv_obj_t *p, const UiState &s) {
  int width = screenWidth(s), top = s.isVertical ? 118 : 78;
  uiRect(p, 0, top, width, screenHeight(s) - top, UI_POP_BG);
  w.title = uiTitleBar(p, 0, 0, width, 20, "");
  entryField(p, 2, 26, width - 4, 48);
}

void updateKeypad(lv_obj_t *p, const UiState &s) {
  uiSetText(w.title, s.isKeypadRejected ? "Freq. not supported" : "FREQUENCY");
  lv_obj_t *bar = lv_obj_get_parent(w.title);
  if (lv_obj_get_style_border_width(bar, LV_PART_MAIN) != s.isKeypadRejected) {  // red frame
    lv_obj_set_style_border_color(bar, uiColor(UI_RED), 0);
    lv_obj_set_style_border_width(bar, s.isKeypadRejected, 0);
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
  uiSetText(w.entry, text);
  uiSetTextColor(w.entry, isValid ? UI_WHITE : UI_RED);
  uiSetText(w.entryUnit, unit);
  updateKeys(p, s, LAYOUT_KEYPAD);
}

// ---------------------------------------------------------------------------------------- memory list and setup

const int CELL_W = 12;  // the name being edited keeps fixed cells

// lv_list of 40 px rows, no scrolling: the hit tests work on fixed positions
lv_obj_t *rowList(lv_obj_t *p, int y, int width, int rows, lv_obj_t *(&row)[4]) {
  lv_obj_t *list = lv_list_create(p);
  lv_obj_set_pos(list, 0, y);
  lv_obj_set_size(list, width, rows * 40);
  lv_obj_remove_flag(list, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
  for (int i = 0; i < rows; i++) {
    row[i] = lv_list_add_button(list, nullptr, nullptr);
    lv_obj_set_layout(row[i], LV_LAYOUT_NONE);
    lv_obj_set_size(row[i], width, 40);
    lv_obj_set_style_bg_opa(row[i], LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(row[i], uiColor(UI_BG), 0);
  }
  return list;
}

void buildMemory(lv_obj_t *p, const UiState &s) {
  bool v = s.isVertical;
  int width = screenWidth(s), rows = v ? 4 : 3;
  w.title = uiTitleBar(p, 0, 0, width, 20, "");
  w.frequency = frequencyLabel(p, v ? 0 : 80, v ? 233 : 313, 69);
  // in portrait the badges are on the title bar
  w.band = uiBadge(p, 2, v ? 1 : 30, 44, 18, UI_BADGE_GREY);
  w.mode = uiBadge(p, v ? 194 : 2, v ? 1 : 52, 44, 18, UI_BADGE);
  if (!v) w.unit = uiLabel(p, uiFontSmall, UI_GREY, 50, 65, 28);
  rowList(p, MEMORY_ROWS_Y, width, rows, w.rows);
  for (int k = 0; k < rows; k++) {
    lv_obj_t *row = w.rows[k];
    lv_obj_set_style_border_width(row, 1, 0);
    lv_obj_set_style_border_side(row, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(row, uiColor(UI_DIVIDER), 0);
    w.number[k] = uiLabel(row, uiFontKey, UI_ORANGE, 6, 27, 34);
    w.rowFrequency[k] = uiLabel(row, uiFontSmall, UI_BLUE, 40, 16, 110);
    w.name[k] = uiLabel(row, uiFontSmall, UI_WHITE, 40, 33, width - 44);
    w.rowBand[k] = uiBadge(row, width - 94, 3, 42, 16, UI_BADGE_GREY);
    w.rowMode[k] = uiBadge(row, width - 48, 3, 42, 16, UI_BADGE);
  }
  for (int i = 0; i < 20; i++)
    w.cells[i] = uiLabel(p, uiFontSmall, UI_WHITE, (v ? 0 : 40) + i * CELL_W, MEMORY_ROWS_Y + 73, CELL_W, UI_CENTER);
  w.cursor = uiRect(p, 0, MEMORY_ROWS_Y + 76, CELL_W - 2, 3, UI_WHITE);
}

void updateMemory(lv_obj_t *p, const UiState &s) {
  uiSetText(w.title, s.isPresetBank ? "PRESETS" : s.isVertical ? "MEMORY" : "MEMORY CH LIST");
  char frequency[16];
  const char *unit = formatReadout(frequency, s);
  uiSetText(w.frequency, frequency);
  uiSetText(w.band, s.bandName);
  uiSetText(w.mode, s.modeName);
  if (w.unit) uiSetText(w.unit, unit);

  int rows = s.isVertical ? 4 : 3;
  for (int k = 0; k < rows; k++) {
    const UiMemoryRow &row = s.rows[k];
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
    // portrait cells start at x 0, under the number
    if (isEdited && s.isVertical) number[0] = 0;
    uiSetBg(w.rows[k], state == UI_ROW_CURRENT ? UI_ROW_SEL : state == UI_ROW_DELETE ? UI_RED : UI_BG);
    uiSetText(w.number[k], number);
    uiSetTextColor(w.number[k], state == UI_ROW_DELETE ? UI_ON_FILL : UI_ORANGE);
    uiSetText(w.rowFrequency[k], text);
    uiSetTextColor(w.rowFrequency[k], state == UI_ROW_DELETE ? UI_ON_FILL : state == UI_ROW_CURRENT ? UI_WHITE : UI_BLUE);
    uiSetText(w.name[k], name);
    uiSetTextColor(w.name[k], state == UI_ROW_DELETE ? UI_ON_FILL : UI_WHITE);
    bool hasBadges = row.number && row.frequency > 0;
    uiSetShown(w.rowBand[k], hasBadges);
    uiSetShown(w.rowMode[k], hasBadges);
    if (hasBadges) {
      uiSetText(w.rowBand[k], row.band);
      uiSetText(w.rowMode[k], row.mode);
    }
  }

  const char *name = s.rows[1].name;
  int length = strlen(name);
  for (int i = 0; i < 20; i++) {
    char letter[2] = {s.isMemoryEdit && i < length ? name[i] : '\0', 0};
    uiSetText(w.cells[i], letter);
  }
  uiSetShown(w.cursor, s.isMemoryEdit && millis() % 400 < 200);
  int x = (s.isVertical ? 0 : 40) + s.editCursor * CELL_W + 1;
  if (lv_obj_get_style_x(w.cursor, LV_PART_MAIN) != x) lv_obj_set_x(w.cursor, x);
  updateKeys(p, s, LAYOUT_MEMORY);
}

void buildSetup(lv_obj_t *p, const UiState &s) {
  int width = screenWidth(s);
  w.title = uiTitleBar(p, 0, 0, width, 20, "");
  rowList(p, SETUP_ROWS_Y, width, SETUP_ROWS, w.rows);
  for (int r = 0; r < SETUP_ROWS; r++) {
    // a 1 px black frame around each row
    lv_obj_set_style_border_width(w.rows[r], 1, 0);
    lv_obj_set_style_border_color(w.rows[r], uiColor(UI_BG), 0);
    w.name[r] = uiLabel(w.rows[r], uiFontKey, UI_WHITE, 7, 25, width - 14);  // long names run under the short values
    w.number[r] = uiLabel(w.rows[r], uiFontKey, UI_ORANGE, width - 90, 25, 80, UI_RIGHT);
  }
}

void updateSetup(lv_obj_t *p, const UiState &s) {
  static const char *const PAGES[] = {"SI473X", "USAGE", "DISPLAY", "SCOPE", "HARDWARE", "TUNING", "AUDIO", "SEEK", "STEPS/ANT", "WI-FI", "WI-FI NAME", "BATTERY", "RESET"};
  char title[32];
  snprintf(title, sizeof(title), "%s %u/%u", PAGES[s.setupPage], s.setupPage + 1, s.lastSetupPage + 1);
  // a capacitor is being peaked: the signal is the thing to watch
  for (const UiSetupRow &row : s.setup)
    if (row.isSelected) snprintf(title, sizeof(title), "RSSI %u dBuV  SNR %u dB", s.rssi, s.snr);
  uiSetText(w.title, title);
  for (int r = 0; r < SETUP_ROWS; r++) {
    const UiSetupRow &row = s.setup[r];
    // transparent rather than hidden: it keeps its place in the list
    lv_opa_t opa = row.name ? LV_OPA_COVER : LV_OPA_TRANSP;
    if (lv_obj_get_style_opa(w.rows[r], LV_PART_MAIN) != opa) lv_obj_set_style_opa(w.rows[r], opa, 0);
    uiSetBg(w.rows[r], row.isSelected ? UI_ROW_SEL : UI_KEY_MID);
    bool isNetRow = s.setupPage == WIFI_SETUP_PAGE && (r == 1 || r == 2);
    bool isNameRow = s.setupPage == WIFI_NAME_SETUP_PAGE && r == 0;
    uiSetText(w.name[r], isNetRow ? s.netRows[r - 1] : isNameRow ? s.netRows[0] : row.name ? row.name : "");
    uiSetText(w.number[r], row.name ? row.value : "");
  }
  updateKeys(p, s, LAYOUT_SETUP);
}

void buildDialog(lv_obj_t *p, const UiState &s) {
  static const char *const TITLES[] = {"", "MENU CLEAR?", "DEFAULT MEMORIES?", "FACTORY RESET?", "REBOOTING..."};
  int x = s.isVertical ? 0 : 40;
  if (s.dialog == DIALOG_THEME) {
    lv_label_set_text(valueWindow(p, s.isVertical, "THEME"), THEME_NAMES[s.theme]);
    return;
  }
  if (s.dialog == DIALOG_WIFI) {
    uiWindow(p, x, 40, 240, 182);
    uiLabel(p, uiFontKey, UI_ORANGE, x, 62, 240, UI_CENTER, "WI-FI");
    for (int i = 0; i < 5; i++)
      w.net[i] = uiLabel(p, i ? uiFontSmall : uiFontKey, UI_WHITE, x + 6, i ? 92 + 17 * i : 87, 228, UI_CENTER);
    return;
  }
  uiWindow(p, x, 40, 240, 120);
  const char *title = s.dialog != DIALOG_ROTATE ? TITLES[s.dialog] : s.isVertical ? "SWITCH TO LANDSCAPE?" : "SWITCH TO PORTRAIT?";
  uiLabel(p, uiFontKey, UI_WHITE, x, 74, 240, UI_CENTER, title);
}

// ---------------------------------------------------------------------------------------- keyboard

void keyboardEvent(lv_event_t *e) {
  if (lv_event_get_code(e) == LV_EVENT_READY) {
    strlcpy(g_keyboardText, lv_textarea_get_text(w.input), sizeof(g_keyboardText));
    g_keyboardResult = 1;
  } else if (lv_event_get_code(e) == LV_EVENT_CANCEL) {
    g_keyboardResult = -1;
  }
}

void togglePassword(lv_event_t *) {
  bool isMasked = !lv_textarea_get_password_mode(w.input);
  lv_textarea_set_password_mode(w.input, isMasked);
  uiSetText(w.show, isMasked ? "SHOW" : "HIDE");
}

void keyboardBuild(lv_obj_t *p, const UiState &s) {
  int width = screenWidth(s), height = screenHeight(s), inputWidth = width - (g_keyboardSecret ? 70 : 8);
  uiTitleBar(p, 0, 0, width, 22, g_keyboardTitle);
  w.input = lv_textarea_create(p);
  lv_textarea_set_one_line(w.input, true);
  lv_textarea_set_max_length(w.input, g_keyboardLength);
  lv_obj_set_pos(w.input, 4, 30);
  lv_obj_set_size(w.input, inputWidth, 34);
  lv_obj_set_style_bg_opa(w.input, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(w.input, uiColor(UI_KEY_MID), 0);
  lv_obj_set_style_text_color(w.input, uiColor(UI_WHITE), 0);
  lv_obj_set_style_text_font(w.input, &uiFontKey, 0);
  lv_obj_set_style_pad_all(w.input, 5, 0);
  lv_obj_set_style_border_width(w.input, 2, LV_PART_CURSOR);
  lv_obj_set_style_border_side(w.input, LV_BORDER_SIDE_LEFT, LV_PART_CURSOR);
  lv_obj_set_style_border_color(w.input, uiColor(UI_ORANGE), LV_PART_CURSOR);
  if (g_keyboardSecret) {
    lv_textarea_set_password_bullet(w.input, "*");
    lv_textarea_set_password_mode(w.input, true);
    lv_obj_t *key = uiRect(p, width - 62, 30, 58, 34, UI_KEY_TOP);
    lv_obj_add_flag(key, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(key, togglePassword, LV_EVENT_CLICKED, nullptr);
    w.show = uiLabel(p, uiFontSmall, UI_WHITE, width - 62, 52, 58, UI_CENTER, "SHOW");
  }
  lv_textarea_set_text(w.input, g_keyboardText);
  lv_obj_add_state(w.input, LV_STATE_FOCUSED);

  lv_obj_t *keyboard = lv_keyboard_create(p);
  lv_obj_set_align(keyboard, LV_ALIGN_TOP_LEFT);  // it docks itself to the bottom
  lv_obj_set_pos(keyboard, 0, height - 170);
  lv_obj_set_size(keyboard, width, 170);
  lv_obj_set_style_bg_opa(keyboard, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(keyboard, uiColor(UI_BG), 0);
  lv_obj_set_style_pad_all(keyboard, 1, 0);
  lv_obj_set_style_pad_gap(keyboard, 2, 0);
  lv_obj_set_style_text_font(keyboard, s.isVertical ? &uiFontSmall : &uiFontKey, LV_PART_ITEMS);
  lv_obj_set_style_text_color(keyboard, uiColor(UI_WHITE), LV_PART_ITEMS);
  lv_obj_set_style_bg_opa(keyboard, LV_OPA_COVER, LV_PART_ITEMS);
  lv_obj_set_style_bg_color(keyboard, uiColor(UI_KEY_TOP), LV_PART_ITEMS);
  lv_obj_set_style_radius(keyboard, 3, LV_PART_ITEMS);
  lv_obj_set_style_bg_color(keyboard, uiColor(UI_PRESS_TOP), lv_style_selector_t(LV_PART_ITEMS) | LV_STATE_PRESSED);
  lv_keyboard_set_textarea(keyboard, w.input);
  if (g_keyboardNumeric) lv_keyboard_set_mode(keyboard, LV_KEYBOARD_MODE_NUMBER);
  lv_obj_add_event_cb(keyboard, keyboardEvent, LV_EVENT_READY, nullptr);
  lv_obj_add_event_cb(keyboard, keyboardEvent, LV_EVENT_CANCEL, nullptr);
}

// ---------------------------------------------------------------------------------------- scope

// 1, 2 or 5 times a power of ten, at least 40 columns apart
int tickSpacing(float unitsPerColumn) {
  for (int decade = 1;; decade *= 10)
    for (int factor : {1, 2, 5})
      if (factor * decade >= 40 * unitsPerColumn) return factor * decade;
}

void drawMarker(lv_event_t *e) {
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  lv_draw_triangle_dsc_t dsc;
  lv_draw_triangle_dsc_init(&dsc);
  dsc.color = uiColor(UI_RED);
  dsc.p[0] = {lv_value_precise_t(a.x1), lv_value_precise_t(a.y1)};
  dsc.p[1] = {lv_value_precise_t(a.x2 + 1), lv_value_precise_t(a.y1)};
  dsc.p[2] = {lv_value_precise_t(a.x1 + 5), lv_value_precise_t(a.y2 + 1)};
  lv_draw_triangle(lv_event_get_layer(e), &dsc);
}

void buildScope(lv_obj_t *p, const UiState &s) {
  bool v = s.isVertical;
  int width = screenWidth(s), base = scanBaseY(v);
  w.title = uiLabel(p, uiFontKey, UI_WHITE, 4, 18, v ? 66 : 150);
  w.frequency = frequencyLabel(p, v ? 70 : 156, v ? 233 : 313, v ? 40 : 41);
  w.unit = uiLabel(p, uiFontSmall, UI_GREY, 42, 37, 28);
  w.mode = uiBadge(p, 4, 25, 36, 16, UI_BADGE);
  static const char *const LABELS[] = {"STEP", "MODE", "RSSI", "SNR"};
  for (int i = 0; i < 4; i++) {
    lv_obj_t *box = uiGradient(p, i * width / 4 + 1, 44, width / 4 - 2, 36, UI_KEY_TOP, UI_KEY_BOT);
    uiLabel(box, uiFontSmall, UI_ORANGE, 0, 14, width / 4 - 2, UI_CENTER, LABELS[i]);
    w.readout[i] = uiLabel(box, uiFontKey, UI_WHITE, 0, 32, width / 4 - 2, UI_CENTER);
  }
  w.grid = uiLabel(p, uiFontSmall, UI_GREY, 3, SCAN_TOP_Y - 2, 120);
  w.span = uiLabel(p, uiFontSmall, UI_BLUE, width - 164, SCAN_TOP_Y - 2, 160, UI_RIGHT);
  w.scope = uiScope(p, width, SCAN_TOP_Y, base);
  w.marker = uiBox(p, 0, SCAN_TOP_Y - 7, 11, 6);
  lv_obj_add_event_cb(w.marker, drawMarker, LV_EVENT_DRAW_MAIN, nullptr);
  for (int i = 0; i < 8; i++) {
    w.tickMarks[i] = uiRect(p, 0, base + 1, 1, 2, UI_WHITE);
    w.ticks[i] = uiLabel(p, uiFontGlcd, UI_WHITE, 0, base + 10, 48, UI_CENTER);
  }
  // on the graph, so after it
  w.endLabel = uiLabel(p, uiFontGlcd, UI_GREY, 0, 112, 48);
  w.beginLabel = uiLabel(p, uiFontGlcd, UI_GREY, 0, 112, 48, UI_RIGHT);
  for (lv_obj_t *label : {w.endLabel, w.beginLabel}) {
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_height(label, 30);
    lv_obj_set_style_text_line_space(label, 2, 0);
  }
}

void setX(lv_obj_t *obj, int x) {
  if (lv_obj_get_style_x(obj, LV_PART_MAIN) != x) lv_obj_set_x(obj, x);
}

void updateScope(lv_obj_t *p, const UiState &s) {
  bool v = s.isVertical;
  int width = screenWidth(s), shift = v ? 40 : 0, base = scanBaseY(v);

  char title[24];
  snprintf(title, sizeof(title), v ? "%s" : "%s BAND SCOPE", s.bandName);
  uiSetText(w.title, title);
  char frequency[16];
  // the sweep zeroes the BFO, so SSB is shown like AM
  const char *unit = formatFrequency(frequency, s.frequency, s.bandType, s.mode == MODE_FM ? MODE_FM : MODE_AM, 0);
  uiSetText(w.frequency, frequency);
  uiSetText(w.unit, unit);
  uiSetText(w.mode, s.modeName);

  char values[4][12];
  int stepKHz = s.mode == MODE_FM ? s.stepKHz10 * 10 : s.stepKHz10;
  snprintf(values[0], 12, v ? "%dk" : "%dkHz", stepKHz);
  strlcpy(values[1], s.modeName, 12);
  snprintf(values[2], 12, "%d dBuV", s.scanRssi);
  snprintf(values[3], 12, "%u dB", s.scanSnr);
  for (int i = 0; i < 4; i++) {
    // a portrait box is too narrow for a long value in the key font
    const lv_font_t *font = uiTextWidth(values[i], uiFontKey) > width / 4 - 2 ? &uiFontSmall : &uiFontKey;
    if (lv_obj_get_style_text_font(w.readout[i], LV_PART_MAIN) != font) lv_obj_set_style_text_font(w.readout[i], font, 0);
    uiSetText(w.readout[i], values[i]);
  }

  float step = s.scanStepPerColumn;
  float left = s.scanOrigin + (shift - 159 + s.scanOffsetColumns) * step;  // frequency of column 0
  int spacing = tickSpacing(step);
  int tickCount = 0;
  bool isLine[320];
  for (int x = 0; x < width; x++) {
    float at = left + x * step;
    isLine[x] = floorf(at / spacing) != floorf((at - step) / spacing);
    if (!isLine[x] || x < 16 || x > width - 17 || tickCount == 8) continue;
    int value = int(floorf(at / spacing)) * spacing;
    char text[8];
    if (s.mode == MODE_FM) snprintf(text, 8, "%.*f", spacing % 10 ? 2 : 1, value / 100.0f);
    else snprintf(text, 8, "%d", value);
    uiSetText(w.ticks[tickCount], text);
    setX(w.ticks[tickCount], x - 24);
    setX(w.tickMarks[tickCount], x);
    uiSetShown(w.ticks[tickCount], true);
    uiSetShown(w.tickMarks[tickCount], true);
    tickCount++;
  }
  for (int i = tickCount; i < 8; i++) {
    uiSetShown(w.ticks[i], false);
    uiSetShown(w.tickMarks[i], false);
  }

  char grid[20], span[32], ratio[8];
  snprintf(grid, sizeof(grid), "GRID %ld dBuV", lroundf(30 / s.scanPixelsPerDbuv));
  float spanUnits = width * step;
  if (step >= 1) snprintf(ratio, sizeof(ratio), "1:%d", int(step));
  else snprintf(ratio, sizeof(ratio), "x%d", int(1 / step));
  if (s.mode == MODE_FM) snprintf(span, sizeof(span), "SPAN %.1fMHz  %s", spanUnits / 100, ratio);
  else snprintf(span, sizeof(span), "SPAN %.0fkHz  %s", spanUnits, ratio);
  uiSetText(w.grid, grid);
  uiSetText(w.span, span);
  setX(w.marker, s.scanCursor - 5);

  // the sweep runs on the other core: copy the columns, then draw from the copy
  static int16_t rssiY[320];
  static uint8_t snrDb[320];
  static bool isColumnMarked[320];
  portENTER_CRITICAL(&g_scanMux);
  memcpy(rssiY, g_scanRssiY, sizeof(rssiY));
  memcpy(snrDb, g_scanSnr, sizeof(snrDb));
  memcpy(isColumnMarked, g_isScanColumnMarked, sizeof(isColumnMarked));
  portEXIT_CRITICAL(&g_scanMux);

  for (int x = 0; x < width; x++) {
    bool isOutside = x <= s.scanBandStart || x >= s.scanBandEnd;
    int height = isOutside ? 0 : constrain(base - rssiY[x], 0, base - SCAN_TOP_Y);
    int snr = isOutside ? 0 : min<int>(snrDb[x], 31);
    uiSetScopeColumn(x, {int16_t(height), uint8_t(snr), isLine[x], x == s.scanCursor, isColumnMarked[x]});
  }
  uiFlushScope(w.scope);

  char label[24];
  uiSetShown(w.endLabel, s.scanBandEnd < width - 5);
  snprintf(label, sizeof(label), "END OF\nBAND\n%s", s.bandName);
  uiSetText(w.endLabel, label);
  setX(w.endLabel, s.scanBandEnd + 5);
  uiSetShown(w.beginLabel, s.scanBandStart > 5);
  snprintf(label, sizeof(label), "BEGIN\nBAND\n%s", s.bandName);
  uiSetText(w.beginLabel, label);
  setX(w.beginLabel, s.scanBandStart - 53);
  updateKeys(p, s, LAYOUT_SCAN);
}

// ---------------------------------------------------------------------------------------- info, splash, saver

void logoImage(lv_obj_t *p, int x, int y) {
  static const lv_image_dsc_t image = {
      {LV_IMAGE_HEADER_MAGIC, LV_COLOR_FORMAT_A8, 0, LOGO_WIDTH, LOGO_HEIGHT, LOGO_WIDTH, 0},
      sizeof(logo), logo, nullptr, nullptr};
  lv_obj_t *obj = lv_image_create(p);
  lv_image_set_src(obj, &image);
  lv_obj_set_style_image_recolor(obj, uiColor(UI_WHITE), 0);
  lv_obj_set_pos(obj, x, y);
}

lv_obj_t *textColumn(lv_obj_t *p, uint16_t color, int x, int y, int width, int height) {
  lv_obj_t *label = uiLabel(p, uiFontGlcd, color, x, y + 7, width);
  lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_CLIP);
  lv_obj_set_height(label, height);
  lv_obj_set_style_text_line_space(label, 2, 0);
  return label;
}

// Static: the values were gathered when the screen was opened
void buildInfo(lv_obj_t *p, const UiState &s) {
  int width = screenWidth(s);
  uiTitleBar(p, 0, 0, width, 20, "INFO");
  uiLabel(p, uiFontGlcd, UI_WHITE, 0, 31, width, UI_CENTER, "Software V" FW_VERSION " " FW_DATE);
  char captions[2][160] = {"", ""}, values[2][240] = {"", ""};
  int item = 0;
  auto add = [&](const char *caption, const char *format, ...) {
    char value[24];
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(value, sizeof(value), format, arguments);
    va_end(arguments);
    int column = item++ % 2;
    strlcat(captions[column], caption, sizeof(captions[0]));
    strlcat(captions[column], "\n", sizeof(captions[0]));
    strlcat(values[column], value, sizeof(values[0]));
    strlcat(values[column], "\n", sizeof(values[0]));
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
  add("SSB dial", "%s", s.tuneDigit == 0 ? "1 kHz" : s.tuneDigit == 1 ? "100 Hz" : "10 Hz");
  add("FM step", "%u kHz", s.fmStep10KHz * 10);
  if (s.batteryCentivolts) add("Supply", "%u.%02u V", s.batteryCentivolts / 100, s.batteryCentivolts % 100);
  add("NVS used", "%u", s.nvsUsed);
  add("NVS free", "%u", s.nvsFree);
  add("Settings", "%u B", s.settingsSize);
  add("Memories", "%u B", s.memorySize);
  int offset = s.isVertical ? 52 : 72;
  for (int column = 0; column < 2; column++) {
    int x = column ? width / 2 + 2 : 3;
    lv_label_set_text(textColumn(p, UI_ORANGE, x, 38, offset, 120), captions[column]);
    lv_label_set_text(textColumn(p, UI_WHITE, x + offset, 38, width / 2 - offset - 2, 120), values[column]);
  }
  logoImage(p, (width - LOGO_WIDTH) / 2, s.isVertical ? 200 : 159);
}

void buildSplash(lv_obj_t *p, const UiState &s) {
  logoImage(p, s.isVertical ? 84 : 213, s.isVertical ? 232 : 35);
  uiLabel(p, uiFontKey, UI_WHITE, 7, 56, 220, UI_LEFT, "SI4735/32 DSP Radio");
  uiLabel(p, uiFontSmall, UI_WHITE, 7, 80, 200, UI_LEFT, "Version " FW_VERSION);
  uiLabel(p, uiFontSmall, UI_WHITE, 7, 100, 200, UI_LEFT, FW_DATE);
  uiLabel(p, uiFontSmall, UI_WHITE, 7, 126, 200, UI_LEFT, "QEX Team MOD");
  uiLabel(p, uiFontSmall, UI_WHITE, 7, 146, 200, UI_LEFT, "PP5MGT - Marcelo Gadotti");
  uiLabel(p, uiFontGlcd, UI_WHITE, 7, 159, 200, UI_LEFT, "pp5mgt@outlook.com");
  if (s.isVertical) {
    uiLabel(p, uiFontGlcd, UI_BLUE, 0, 207, 240, UI_LEFT, "PRESS & HOLD ENCODER TO");
    uiLabel(p, uiFontGlcd, UI_BLUE, 0, 217, 240, UI_LEFT, "LOAD DEFAULT SETTINGS");
    uiLabel(p, uiFontGlcd, UI_BLUE, 0, 229, 240, UI_LEFT, "TAP & HOLD ON DISPLAY TO ROTATE");
  } else {
    uiLabel(p, uiFontGlcd, UI_BLUE, 0, 227, 320, UI_LEFT, "PRESS & HOLD ENCODER TO LOAD DEFAULT SETTINGS");
    uiLabel(p, uiFontGlcd, UI_BLUE, 0, 237, 320, UI_LEFT, "TAP & HOLD ON DISPLAY TO ROTATE SCREEN");
  }
  w.status = uiLabel(p, uiFontSmall, UI_RED, 7, 175, 200);
  w.received = uiLabel(p, uiFontSmall, UI_RED, 7, 193, 200);
}

void updateSplash(const UiState &s) {
  char text[32] = "";
  if (s.splash == SPLASH_DEMO) strcpy(text, "Si4735/32 not detected");
  else if (s.splash == SPLASH_CHIP) snprintf(text, sizeof(text), "Si473X addr : %X", s.chipAddress);
  else if (s.splash == SPLASH_STORAGE_FAILED) strcpy(text, "failed to initialise storage");
  uiSetText(w.status, text);
  uiSetTextColor(w.status, s.splash == SPLASH_CHIP ? UI_BLUE : UI_RED);
  uiSetText(w.received, s.splash == SPLASH_DEMO ? "DEMO MODE" : "");
}

// The box that the sweep runs around
const int SAVER_W = 236;
const int SAVER_H = 64;
int saverPhase;

void drawSweep(lv_event_t *e) {
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  lv_draw_rect_dsc_t dsc;
  lv_draw_rect_dsc_init(&dsc);
  const int length = 2 * (SAVER_W + SAVER_H);
  for (int i = 0; i < 63; i++) {
    int shade = 31 - abs(i - 31);
    int at = (saverPhase + 3 * i) % length;
    int x = at < SAVER_W ? at : at < SAVER_W + SAVER_H ? SAVER_W - 1 : at < 2 * SAVER_W + SAVER_H ? 2 * SAVER_W + SAVER_H - 1 - at : 0;
    int y = at < SAVER_W ? 0 : at < SAVER_W + SAVER_H ? at - SAVER_W : at < 2 * SAVER_W + SAVER_H ? SAVER_H - 1 : length - 1 - at;
    dsc.bg_color = lv_color_mix(uiColor(UI_GREY), uiColor(UI_BG), shade * 8);
    lv_area_t dot = {a.x1 + x, a.y1 + y, a.x1 + x, a.y1 + y};
    lv_draw_rect(lv_event_get_layer(e), &dsc, &dot);
  }
}

void buildSaver(lv_obj_t *p, const UiState &s) {
  if (s.isSaverBlank) return;
  w.saver = uiBox(p, 0, 0, SAVER_W, SAVER_H);
  lv_obj_add_event_cb(w.saver, drawSweep, LV_EVENT_DRAW_MAIN, nullptr);
  char frequency[16];
  const char *unit = formatFrequency(frequency, s.frequency, s.bandType, s.mode == MODE_FM ? MODE_FM : MODE_AM, 0);
  lv_obj_t *label = frequencyLabel(w.saver, 1, SAVER_W - 4, 44);
  lv_label_set_text(label, frequency);
  uiSetTextColor(label, UI_GREY);
  uiLabel(w.saver, uiFontSmall, UI_DIM, SAVER_W - 56, 59, 50, UI_RIGHT, unit);
  if (s.isBatteryShown) {
    lv_obj_t *nub;
    lv_obj_t *battery = batteryLabel(w.saver, 4, 47, &nub);
    char text[8];
    if (s.batteryPercent == BATTERY_NO_PERCENT) formatVolts(text, sizeof(text), s.batteryCentivolts);
    else snprintf(text, sizeof(text), "%u%%", s.batteryPercent);
    setBattery(battery, nub, text, batteryColor(s, UI_GREY));
  }
}

void updateSaver(const UiState &s, bool full) {
  static uint32_t movedMs, sweptMs;
  if (!w.saver) return;
  uint32_t now = millis();
  if (full || now - movedMs > 15000) {
    movedMs = now;
    lv_obj_set_pos(w.saver, random(screenWidth(s) - SAVER_W + 1), random(screenHeight(s) - SAVER_H + 1));
  }
  if (now - sweptMs < 20) return;
  sweptMs = now;
  saverPhase = (saverPhase + 4) % (2 * (SAVER_W + SAVER_H));
  // the four edges, so that the middle is not redrawn
  lv_area_t a;
  lv_obj_update_layout(w.saver);
  lv_obj_get_coords(w.saver, &a);
  lv_area_t edges[4] = {{a.x1, a.y1, a.x2, a.y1}, {a.x1, a.y2, a.x2, a.y2}, {a.x1, a.y1, a.x1, a.y2}, {a.x2, a.y1, a.x2, a.y2}};
  for (const lv_area_t &edge : edges) lv_obj_invalidate_area(w.saver, &edge);
}

// ---------------------------------------------------------------------------------------- the screens

bool isDigiScreen(uint8_t screen) { return screen == SCREEN_DIGI || screen == SCREEN_CW; }

bool isPage(uint8_t screen) { return screen == SCREEN_MAIN || screen == SCREEN_SECOND || screen == SCREEN_THIRD; }

void build(lv_obj_t *p, const UiState &s) {
  switch (s.screen) {
    case SCREEN_SPLASH: buildSplash(p, s); break;
    case SCREEN_MAIN:
    case SCREEN_SECOND:
    case SCREEN_THIRD: buildRadio(p, s); break;
    case SCREEN_RSSI:
    case SCREEN_FM: rssiScreenBuild(p, s); break;
    case SCREEN_NEW: newScreenBuild(p, s); break;
    case SCREEN_DIGI:
    case SCREEN_CW: digiScreenBuild(p, s); break;
    case SCREEN_LIST: buildList(p, s); break;
    case SCREEN_KEYPAD: buildKeypad(p, s); break;
    case SCREEN_MEMORY: buildMemory(p, s); break;
    case SCREEN_SETUP: buildSetup(p, s); break;
    case SCREEN_SCOPE: buildScope(p, s); break;
    case SCREEN_INFO: buildInfo(p, s); break;
    case SCREEN_SAVER: buildSaver(p, s); break;
    case SCREEN_CALIBRATE: buildCalibration(p, s); break;
    case SCREEN_KEYBOARD: keyboardBuild(p, s); break;
  }
}

void update(lv_obj_t *p, const UiState &s, bool full) {
  switch (s.screen) {
    case SCREEN_SPLASH: updateSplash(s); break;
    case SCREEN_MAIN:
    case SCREEN_SECOND:
    case SCREEN_THIRD: updateRadio(p, s); break;
    case SCREEN_RSSI:
    case SCREEN_FM: rssiScreenUpdate(s); break;
    case SCREEN_NEW: newScreenUpdate(p, s); break;
    case SCREEN_DIGI:
    case SCREEN_CW: digiScreenUpdate(p, s); break;
    case SCREEN_LIST: updateList(p, s); break;
    case SCREEN_KEYPAD: updateKeypad(p, s); break;
    case SCREEN_MEMORY: updateMemory(p, s); break;
    case SCREEN_SETUP: updateSetup(p, s); break;
    case SCREEN_SCOPE: updateScope(p, s); break;
    case SCREEN_SAVER: updateSaver(s, full); break;
    case SCREEN_CALIBRATE: updateCalibration(s); break;
  }
}

}  // namespace

void pageKeys(lv_obj_t *parent, const UiState &s, uint8_t layout) { updateKeys(parent, s, layout); }

void displayPushRow(int x, int y, int width, const uint16_t *pixels) {
  tft.pushImage(x, y, width, 1, const_cast<uint16_t *>(pixels));
}

void displayInit() {
  tft.init();
  tft.setRotation(1);
  tft.fillScreen(UI_BG);
  tft.setSwapBytes(true);  // LVGL renders native RGB565

  lv_init();
  lv_tick_set_cb([]() -> uint32_t { return millis(); });
  display = lv_display_create(320, 240);
  lv_display_set_flush_cb(display, flush);
  lv_display_set_buffers(display, drawBuffer, nullptr, sizeof(drawBuffer), LV_DISPLAY_RENDER_MODE_PARTIAL);
  uiWidgetsInit();
  lv_indev_t *pointer = lv_indev_create();  // the touches loopTask forwards
  lv_indev_set_type(pointer, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(pointer, [](lv_indev_t *, lv_indev_data_t *data) {
    uint32_t at = g_pointer;
    data->point = {int32_t(at >> 16 & 0x7FFF), int32_t(at & 0xFFFF)};
    data->state = at & POINTER_DOWN ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
  });
  lv_obj_t *screen = lv_screen_active();
  lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(screen, uiColor(UI_BG), 0);
  lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
}

void render(const UiState &s) {
#ifdef UI_TEST
  configASSERT(xTaskGetCurrentTaskHandle() == g_displayTask);
#endif
  static uint64_t shown = ~0ull;
  static lv_obj_t *page;  // what the current screen was built in
  rssiScreenSample(s);

  // FM and the preset mode move the widgets of the main pages
  uint64_t wanted = s.screen | s.layout << 8 | s.dialog << 16 | uint32_t(s.isBatteryShown) << 20 | uint32_t(s.isVertical) << 21 |
                    uint32_t(s.isSaverBlank) << 22 |
                    uint32_t(s.theme) << 25 | uint64_t(s.repaintSeq) << 32;
  if (isPage(s.screen)) wanted |= uint32_t(s.mode == MODE_FM) << 23 | uint32_t(s.isFmPresetMode) << 24;
  bool full = wanted != shown;
  if (full) {
    // the BFO dialog opens over the page: its widgets stay
    bool isOverPage = s.screen == SCREEN_BFO && (isPage(shown & 255) || (shown & 255) == SCREEN_RSSI || (shown & 255) == SCREEN_NEW ||
                                                 isDigiScreen(shown & 255)) &&
                      bool(shown >> 21 & 1) == s.isVertical;
    shown = wanted;
    lv_obj_t *screen = lv_screen_active();
    g_pointer = 0;  // a finger on the old screen is not on the new one
    if (!isOverPage) {
      // rebuilding is faster without it; the whole screen is invalidated once the widgets are set
      lv_display_enable_invalidation(display, false);
      lv_obj_clean(screen);
      memset(&w, 0, sizeof(w));
      uiSetTheme(s.theme);  // with nothing left that uses the old styles
      lv_obj_set_style_bg_color(screen, uiColor(UI_BG), 0);
      tft.setRotation(s.isVertical ? 0 : 1);
      lv_display_set_resolution(display, screenWidth(s), screenHeight(s));
    }
    page = uiBox(screen, 0, 0, screenWidth(s), screenHeight(s));
    if (s.screen == SCREEN_BFO) {
      overlay = page;
      buildBfo(overlay, s);
    } else {
      build(page, s);
    }
  }

  if (s.screen == SCREEN_BFO) updateBfo(page, s);
  else update(page, s, full);
  if (s.screen == SCREEN_SETUP && s.dialog) {
    if (full) {
      overlay = uiBox(lv_screen_active(), 0, 0, screenWidth(s), screenHeight(s));
      buildDialog(overlay, s);
    }
    // the confirmation keys, over the message box
    if (s.dialog == DIALOG_WIFI)
      for (int i = 0; i < 5; i++) uiSetText(w.net[i], s.netLines[i]);
    if (s.dialog != DIALOG_REBOOTING) updateKeys(overlay, s, s.dialog == DIALOG_WIFI ? LAYOUT_WIFI : s.dialog == DIALOG_THEME ? LAYOUT_THEME : LAYOUT_CONFIRM, 8);
  }

  if (!lv_display_is_invalidation_enabled(display)) {
    lv_display_enable_invalidation(display, true);
    lv_obj_invalidate(lv_screen_active());
  }

  lv_timer_handler();  // animations (the scrolling preset name)
  lv_refr_now(display);
  if (isDigiScreen(s.screen)) digiScreenPushWaterfall(s, full);
#ifdef UI_TEST
  static uint32_t checkedMs;
  if (full || millis() - checkedMs > 1000) {
    checkedMs = millis();
    lv_mem_monitor_t memory;
    lv_mem_monitor(&memory);
    g_lvglPeakBytes = memory.max_used;
  }
#endif
}

#ifdef UI_TEST
void dumpScreen() {
  configASSERT(xTaskGetCurrentTaskHandle() == g_displayTask);
#ifdef BOARD_ORIGINAL
  // SDO is not wired, and readRect() leaves the shared bus write only: the touch would then read as pressed
  Serial.println("NO SCREEN: this board cannot read its display back");
  return;
#endif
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
