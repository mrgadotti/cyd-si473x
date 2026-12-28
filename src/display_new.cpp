// The NEW screen of the display module, after the Yaesu FT-DX10: needle S-meter with RSSI and SNR as numbers under it,
// large slanted frequency, status boxes with the passband shape, a graph of RSSI and SNR over time, and soft keys.
// Everything on it is measured: the graph is the history of what the radio reported.

#include <Arduino.h>
#include "display_pages.h"
#include "smeter.h"

namespace {

// ---------------------------------------------------------------------------------------- signal history

const uint32_t SAMPLE_MS = 500;
const int HISTORY = 600;  // the longest span: 300 s
const uint8_t NO_SAMPLE = 255;
const int CHART_POINTS = 150;

uint8_t rssiHistory[HISTORY], snrHistory[HISTORY];
uint32_t sampleCount;  // ever taken; sample i is at i % HISTORY

// ---------------------------------------------------------------------------------------- meter geometry

const int METER_W = 164, METER_H = 74;
const int CENTRE_X = 82, CENTRE_Y = 172;  // of the arcs, far below the panel
const int S_RADIUS = 148;
// degrees as LVGL counts them; a quarter degree per pixel of the main page's bar, so S0..S9 takes 27 and the dB 24
const int FIRST_ANGLE = 244, S9_ANGLE = FIRST_ANGLE + 27, LAST_ANGLE = FIRST_ANGLE + 51;

struct {
  lv_obj_t *needle, *mode, *name, *frequency, *mark, *unit, *recall, *value[4], *filter, *filterLabel;
  lv_obj_t *rssi, *snr, *span, *speed, *hold, *chart, *top, *from, *middle, *keys;
  lv_chart_series_t *rssiSeries, *snrSeries;
  lv_point_precise_t points[2];
  float needlePixels;
  uint32_t plotted;
  int plottedSpan;
} w;
uint32_t heldAt;  // end of the graph while held; survives a rebuild

void scaleArc(lv_obj_t *panel, int radius, int from, int to, int ticks, const char *const *text, uint16_t color) {
  lv_obj_t *scale = lv_scale_create(panel);
  lv_obj_set_pos(scale, CENTRE_X - radius, CENTRE_Y - radius);
  lv_obj_set_size(scale, 2 * radius, 2 * radius);
  lv_scale_set_mode(scale, LV_SCALE_MODE_ROUND_OUTER);
  lv_scale_set_rotation(scale, from);
  lv_scale_set_angle_range(scale, to - from);
  lv_scale_set_range(scale, 0, ticks - 1);
  lv_scale_set_total_tick_count(scale, ticks);
  lv_scale_set_major_tick_every(scale, 1);
  lv_scale_set_label_show(scale, true);
  lv_scale_set_text_src(scale, const_cast<const char **>(text));
  lv_obj_set_style_arc_color(scale, uiColor(color), LV_PART_MAIN);
  lv_obj_set_style_arc_width(scale, 2, LV_PART_MAIN);
  lv_obj_set_style_line_color(scale, uiColor(color), LV_PART_INDICATOR);
  lv_obj_set_style_line_width(scale, 1, LV_PART_INDICATOR);
  lv_obj_set_style_length(scale, 4, LV_PART_INDICATOR);
  lv_obj_set_style_text_font(scale, &uiFontSmall, LV_PART_INDICATOR);
  lv_obj_set_style_text_color(scale, uiColor(color), LV_PART_INDICATOR);
  lv_obj_set_style_pad_radial(scale, -1, LV_PART_INDICATOR);
}

void buildMeter(lv_obj_t *parent, int x) {
  static const char *const S_TEXT[] = {"", "1", "", "3", "", "5", "", "7", "", "9", nullptr};
  static const char *const DB_TEXT[] = {"", "", "+20", "", "+40", "", "+60", nullptr};
  lv_obj_t *panel = uiBox(parent, x, 0, METER_W, METER_H);
  scaleArc(panel, S_RADIUS, S9_ANGLE, LAST_ANGLE, 7, DB_TEXT, UI_DX_BLUE);
  scaleArc(panel, S_RADIUS, FIRST_ANGLE, S9_ANGLE, 10, S_TEXT, UI_WHITE);
  uiLabel(panel, uiFontKey, UI_WHITE, 1, 15, 14, UI_LEFT, "S");
  uiLabel(panel, uiFontSmall, UI_DX_BLUE, METER_W - 18, 11, 18, UI_LEFT, "dB");
  // the readings, in the colours of their traces on the graph
  uiLabel(panel, uiFontSmall, UI_GREY, 2, 55, 30, UI_LEFT, "RSSI");
  uiLabel(panel, uiFontSmall, UI_GREY, METER_W - 32, 55, 30, UI_RIGHT, "SNR");
  w.rssi = uiLabel(panel, uiFontKey, UI_DX_CYAN, 2, METER_H - 2, 90);
  w.snr = uiLabel(panel, uiFontKey, UI_ORANGE, METER_W - 70, METER_H - 2, 68, UI_RIGHT);
  w.needle = lv_line_create(panel);
  lv_obj_set_style_line_color(w.needle, uiColor(UI_DX_RED), 0);
  lv_obj_set_style_line_width(w.needle, 2, 0);
}

void setNeedle(float barPixels) {
  float angle = (FIRST_ANGLE + barPixels / 4) * DEG_TO_RAD;
  const int INNER = S_RADIUS - 22, OUTER = S_RADIUS + 9;
  lv_point_precise_t points[2];
  const int radius[2] = {INNER, OUTER};
  for (int i = 0; i < 2; i++) {
    points[i].x = lv_value_precise_t(lroundf(CENTRE_X + radius[i] * cosf(angle)));
    points[i].y = lv_value_precise_t(lroundf(CENTRE_Y + radius[i] * sinf(angle)));
  }
  if (!memcmp(points, w.points, sizeof(points))) return;
  memcpy(w.points, points, sizeof(points));
  lv_line_set_points(w.needle, w.points, 2);
}

// ---------------------------------------------------------------------------------------- graph

void buildChart(lv_obj_t *parent, int y, int width, int height) {
  w.chart = lv_chart_create(parent);
  lv_obj_set_pos(w.chart, 0, y);
  lv_obj_set_size(w.chart, width, height);
  lv_obj_remove_flag(w.chart, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_border_width(w.chart, 1, 0);
  lv_obj_set_style_border_color(w.chart, uiColor(UI_DIVIDER), 0);
  lv_obj_set_style_line_color(w.chart, uiColor(UI_DIVIDER), LV_PART_MAIN);
  lv_obj_set_style_line_width(w.chart, 1, LV_PART_MAIN);
  lv_obj_set_style_line_width(w.chart, 1, LV_PART_ITEMS);
  lv_obj_set_style_size(w.chart, 0, 0, LV_PART_INDICATOR);  // no point markers
  lv_chart_set_type(w.chart, LV_CHART_TYPE_LINE);
  lv_chart_set_div_line_count(w.chart, 4, 5);
  w.snrSeries = lv_chart_add_series(w.chart, uiColor(UI_ORANGE), LV_CHART_AXIS_PRIMARY_Y);
  w.rssiSeries = lv_chart_add_series(w.chart, uiColor(UI_DX_CYAN), LV_CHART_AXIS_PRIMARY_Y);
  w.top = uiLabel(parent, uiFontGlcd, UI_GREY, 3, y + 10, 30);
  w.from = uiLabel(parent, uiFontGlcd, UI_WHITE, 1, y + height + 9, 48);
  w.middle = uiLabel(parent, uiFontGlcd, UI_WHITE, width / 2 - 24, y + height + 9, 48, UI_CENTER);
  uiLabel(parent, uiFontGlcd, UI_WHITE, width - 49, y + height + 9, 48, UI_RIGHT, "now");
}

// The strongest sample of each chart point, so that a short signal is not lost on a long span
void plot(int samples, uint32_t end) {
  int points = min(samples, CHART_POINTS), perPoint = samples / points;
  lv_chart_set_point_count(w.chart, points);
  int top = 80;
  for (int series = 0; series < 2; series++) {
    const uint8_t *history = series ? snrHistory : rssiHistory;
    for (int i = 0; i < points; i++) {
      int32_t first = int32_t(end) - (points - i) * perPoint;
      int highest = -1;
      for (int32_t n = first; n < first + perPoint; n++) {
        // shortcut: a graph held for long loses its oldest samples when redrawn; copy them if that matters
        if (n < 0 || n < int32_t(sampleCount) - HISTORY || history[n % HISTORY] == NO_SAMPLE) continue;
        highest = max<int>(highest, history[n % HISTORY]);
      }
      top = max(top, highest);
      lv_chart_set_series_value_by_id(w.chart, series ? w.snrSeries : w.rssiSeries, i, highest < 0 ? LV_CHART_POINT_NONE : highest);
    }
  }
  top = (top + 19) / 20 * 20;
  lv_chart_set_axis_range(w.chart, LV_CHART_AXIS_PRIMARY_Y, 0, top);
  lv_chart_refresh(w.chart);
  char text[8];
  snprintf(text, sizeof(text), "%d", top);
  uiSetText(w.top, text);
}

// ---------------------------------------------------------------------------------------- soft keys

void buildSoftKeys(lv_obj_t *parent, const UiState &s) {
  static const char *const MAP[] = {"SPAN", "SPEED", "HOLD", "BACK", ""};
  const ButtonDef *first = buttons;
  while (first->layout != LAYOUT_NEW) first++;
  UiRect r = buttonRect(*first, s.isVertical);
  w.keys = lv_buttonmatrix_create(parent);
  lv_obj_set_pos(w.keys, r.x, r.y);
  lv_obj_set_size(w.keys, 4 * r.w, r.h);
  lv_buttonmatrix_set_map(w.keys, MAP);
  lv_obj_set_style_pad_column(w.keys, 0, 0);
  lv_obj_set_style_bg_opa(w.keys, LV_OPA_COVER, LV_PART_ITEMS);
  lv_obj_set_style_bg_color(w.keys, uiColor(UI_KEY_TOP), LV_PART_ITEMS);
  lv_obj_set_style_bg_grad_color(w.keys, uiColor(UI_KEY_BOT), LV_PART_ITEMS);
  lv_obj_set_style_bg_grad_dir(w.keys, LV_GRAD_DIR_VER, LV_PART_ITEMS);
  lv_obj_set_style_border_width(w.keys, 1, LV_PART_ITEMS);
  lv_obj_set_style_border_color(w.keys, uiColor(UI_BG), LV_PART_ITEMS);
  lv_obj_set_style_text_font(w.keys, &uiFontKey, LV_PART_ITEMS);
  lv_obj_set_style_text_color(w.keys, uiColor(UI_WHITE), LV_PART_ITEMS);
  lv_obj_set_style_bg_color(w.keys, uiColor(UI_PRESS_TOP), int(LV_PART_ITEMS) | int(LV_STATE_CHECKED));
  lv_obj_set_style_bg_grad_color(w.keys, uiColor(UI_PRESS_BOT), int(LV_PART_ITEMS) | int(LV_STATE_CHECKED));
}

lv_obj_t *statusBox(lv_obj_t *parent, int x, int y, int width, const char *caption) {
  lv_obj_t *box = uiRect(parent, x, y, width, 40, UI_DX_BOX);
  uiLabel(box, uiFontSmall, UI_DX_RED, 0, 14, width, UI_CENTER, caption);
  return uiLabel(box, uiFontKey, UI_WHITE, 0, 33, width, UI_CENTER);
}

}  // namespace

void newScreenSample(const UiState &s) {
  static uint32_t sampledMs;
  if (s.screen == SCREEN_SPLASH || millis() - sampledMs < SAMPLE_MS) return;
  sampledMs = millis();
  // the radio is not read, or reads other frequencies, on these screens: leave a gap
  bool isGap = s.screen == SCREEN_SCOPE || s.screen == SCREEN_SAVER || s.screen == SCREEN_INFO || s.screen == SCREEN_CALIBRATE;
  rssiHistory[sampleCount % HISTORY] = isGap ? NO_SAMPLE : min<int>(s.rssi, 254);
  snrHistory[sampleCount % HISTORY] = isGap ? NO_SAMPLE : min<int>(s.snr, 254);
  sampleCount++;
}

void newScreenBuild(lv_obj_t *p, const UiState &s) {
  bool v = s.isVertical;
  int width = v ? 240 : 320;
  w = {};
  buildMeter(p, v ? 38 : 0);

  int tagY = v ? 78 : 2;
  lv_label_set_text(uiBadge(p, v ? 2 : 168, tagY, 48, 17, UI_BADGE_GREY), "VFO-A");
  w.mode = uiBadge(p, v ? 54 : 220, tagY, 44, 17, UI_DX_RED);
  w.name = uiLabel(p, uiFontSmall, UI_GREY, v ? 102 : 268, tagY + 13, v ? 136 : 50, UI_RIGHT);
  w.frequency = uiLabel(p, uiFontFreqNew, UI_WHITE, v ? 2 : 164, v ? 122 : 49, v ? 234 : 154, UI_RIGHT);
  w.mark = uiRect(p, 0, v ? 124 : 51, 16, 2, UI_ORANGE);
  w.recall = uiLabel(p, uiFontKey, UI_GREY, v ? 2 : 166, v ? 142 : 71, v ? 196 : 114, UI_RIGHT);
  w.unit = uiLabel(p, uiFontSmall, UI_GREY, width - 34, v ? 141 : 70, 32, UI_RIGHT);

  static const char *const CAPTIONS[] = {"ATT", "AGC", "WIDTH", "STEP"};
  int boxY = v ? 146 : 76, boxW = v ? 60 : 50;
  for (int i = 0; i < 4; i++) w.value[i] = statusBox(p, i * boxW, boxY, boxW - 1, CAPTIONS[i]);
  w.filter = uiFilter(p, v ? 40 : 202, v ? 188 : 76, v ? 160 : 118, 30);
  w.filterLabel = uiLabel(p, uiFontGlcd, UI_DX_BLUE, v ? 40 : 202, v ? 216 : 108, v ? 160 : 118, UI_CENTER);

  int infoY = v ? 232 : 129;
  w.span = uiLabel(p, uiFontSmall, UI_DX_BLUE, 2, infoY, 100);
  w.speed = uiLabel(p, uiFontSmall, UI_DX_BLUE, v ? 110 : 140, infoY, 60);
  w.hold = uiLabel(p, uiFontSmall, UI_DX_RED, v ? 196 : 278, infoY, 40);
  buildChart(p, v ? 238 : 134, width, v ? 39 : 62);
  buildSoftKeys(p, s);
  w.plottedSpan = -1;
  w.needlePixels = -1;
}

void newScreenUpdate(const UiState &s) {
  bool v = s.isVertical;
  float target = min(sMeterBarPixels(s.meterRssi, s.mode == MODE_FM), 204);
  // meter ballistics: a share of the way per frame
  w.needlePixels = w.needlePixels < 0 ? target : w.needlePixels + (target - w.needlePixels) * (s.isNeedleSlow ? 0.08f : 0.4f);
  setNeedle(w.needlePixels);

  char frequency[16], text[32];
  const char *unit = formatFrequency(frequency, s.frequency, s.bandType, s.mode, s.tuneBfoHz);
  uiSetText(w.frequency, frequency);
  uiSetTextColor(w.frequency, s.isRecallPending ? UI_BLUE : UI_WHITE);
  uiSetText(w.unit, unit);
  uiSetShown(w.mark, isSsbMode(s.mode));
  if (isSsbMode(s.mode)) {
    int fromRight = s.tuneDigit == 0 ? 3 : s.tuneDigit == 1 ? 1 : 0;
    int x = v ? 236 : 318, length = strlen(frequency);
    for (int i = 0; i <= fromRight && i < length; i++)
      x -= lv_font_get_glyph_width(&uiFontFreqNew, frequency[length - 1 - i], 0);
    if (lv_obj_get_style_x(w.mark, LV_PART_MAIN) != x + 2) lv_obj_set_x(w.mark, x + 2);
  }
  uiSetText(w.mode, s.modeName);
  uiSetText(w.name, s.mode == MODE_FM && s.rdsName[0] ? s.rdsName : s.bandName);
  text[0] = 0;
  if (s.hasRecall) {
    char recall[16];
    formatFrequency(recall, s.recallFrequency, s.recallBandType, s.recallMode, 0);
    snprintf(text, sizeof(text), "RCL %s", recall);
  }
  // the encoder may be on a setting: show it in place of the recall
  if (s.adjust) {
    static const char *const NAMES[] = {"", "AF", "SQL", "ATT", "DIMMER"};
    int value = s.adjust == ADJUST_VOLUME ? s.volume : s.adjust == ADJUST_SQUELCH ? s.squelch
                : s.adjust == ADJUST_ATTENUATOR ? s.attenuator : s.dimmerPercent;
    snprintf(text, sizeof(text), "%s %d", NAMES[s.adjust], value);
  }
  uiSetText(w.recall, text);
  uiSetTextColor(w.recall, s.adjust ? UI_ORANGE : UI_GREY);

  if (s.agcMode > 1) snprintf(text, sizeof(text), "%u", s.attenuator);
  else strcpy(text, s.agcMode ? "AUTO" : "0");
  uiSetText(w.value[0], text);
  uiSetText(w.value[1], s.agcMode == 1 ? "ON" : "OFF");
  float width = atof(s.bandwidthName);
  snprintf(text, sizeof(text), width > 0 ? "%sk" : "%s", s.bandwidthName);
  uiSetText(w.value[2], text);
  uiSetText(w.filterLabel, text);
  snprintf(text, sizeof(text), "%uk", isSsbMode(s.mode) ? 1 : s.mode == MODE_FM ? s.stepKHz10 * 10 : s.stepKHz10);
  uiSetText(w.value[3], text);

  UiFilter filter = {width, 6, UI_SIDE_BOTH, UI_NO_BFO};
  if (s.mode == MODE_FM) {
    filter.edgeKHz = width / 2;
    filter.axisKHz = 150;
  } else if (isSsbMode(s.mode)) {
    filter.axisKHz = 4;
    filter.side = s.mode == MODE_LSB ? UI_SIDE_LOWER : UI_SIDE_UPPER;
    filter.bfoHz = s.manualBfoHz;
  }
  uiSetFilter(w.filter, filter);

  int seconds = NEW_SPAN_SECONDS[s.newSpan];
  snprintf(text, sizeof(text), "%u dBuV", s.rssi);
  uiSetText(w.rssi, text);
  snprintf(text, sizeof(text), "%u dB", s.snr);
  uiSetText(w.snr, text);
  snprintf(text, sizeof(text), "SPAN %d s", seconds);
  uiSetText(w.span, text);
  uiSetText(w.speed, s.isNeedleSlow ? "SLOW" : "FAST");
  uiSetText(w.hold, s.isGraphHeld ? "HOLD" : "");

  if (!s.isGraphHeld) heldAt = sampleCount;
  if (w.plottedSpan != s.newSpan || w.plotted != heldAt) {
    w.plottedSpan = s.newSpan;
    w.plotted = heldAt;
    plot(seconds * 1000 / SAMPLE_MS, heldAt);
    snprintf(text, sizeof(text), "-%d s", seconds);
    uiSetText(w.from, text);
    snprintf(text, sizeof(text), "-%d s", seconds / 2);
    uiSetText(w.middle, text);
  }

  const int ids[] = {BUTTON_NEW_SPAN, BUTTON_NEW_SPEED, BUTTON_NEW_HOLD, BUTTON_NEW_BACK};
  for (int id : ids) {
    bool isLit = s.pressedKey == id || (id == BUTTON_NEW_HOLD && s.isGraphHeld);
    if (lv_buttonmatrix_has_button_ctrl(w.keys, id, LV_BUTTONMATRIX_CTRL_CHECKED) == isLit) continue;
    if (isLit) lv_buttonmatrix_set_button_ctrl(w.keys, id, LV_BUTTONMATRIX_CTRL_CHECKED);
    else lv_buttonmatrix_clear_button_ctrl(w.keys, id, LV_BUTTONMATRIX_CTRL_CHECKED);
  }
}
