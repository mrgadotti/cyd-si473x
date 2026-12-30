// DIGI (FT8/FT4) and CW screens of the display module: frequency on top, waterfall, then the decode table
// (lv_table) or the CW text (lv_textarea). The waterfall is pushed straight to the panel: LVGL would turn an indexed
// canvas into a 60 kB ARGB8888 copy before drawing it.

#include <Arduino.h>
#include "digi.h"
#include "display_pages.h"
#include "lv_input.h"

namespace {

struct {
  lv_obj_t *frequency, *mode, *radioMode, *status, *demo, *led, *table, *text;
  uint32_t shownCount, shownGeneration, shownWater;
  int16_t scroll;
  int rowH;
} w;

const int TABLE_COLUMNS = 5, HEADER_H = 14;
const char *const HEADINGS[TABLE_COLUMNS] = {"UTC", "dB", "DT", "Freq", "Message"};
// widths, landscape and portrait, in the 6 pixel cells of the mono font: a standard message fits in both
const int16_t WIDTHS[2][TABLE_COLUMNS] = {{42, 24, 30, 30, 194}, {42, 24, 30, 30, 114}};
const int PAD_LEFT = 2, PAD_RIGHT = 4;
bool isNumberColumn(int c) { return c >= 1 && c <= 3; }  // aligned on the right, under their headings

void styleScrolled(lv_obj_t *obj, const lv_font_t &font) {
  lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(obj, uiColor(UI_BG), 0);
  lv_obj_set_style_text_color(obj, uiColor(UI_WHITE), 0);
  lv_obj_set_style_text_font(obj, &font, 0);
  lv_obj_set_style_width(obj, 3, LV_PART_SCROLLBAR);
  lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_PART_SCROLLBAR);
  lv_obj_set_style_bg_color(obj, uiColor(UI_GREY), LV_PART_SCROLLBAR);
}

bool isAtBottom(lv_obj_t *obj) {
  lv_obj_update_layout(obj);
  return lv_obj_get_scroll_bottom(obj) <= 4;
}

void toBottom(lv_obj_t *obj) {
  lv_obj_update_layout(obj);
  int below = lv_obj_get_scroll_bottom(obj);
  if (below > 0) lv_obj_scroll_by(obj, 0, -below, LV_ANIM_OFF);
}

// Draw tasks of the table: the numbers go right, and a line separates the decodes of one slot from the next, on the
// top border of the first row of a slot. Column 0 is the time.
void styleCell(lv_event_t *e) {
  lv_draw_task_t *task = lv_event_get_draw_task(e);
  if (lv_draw_label_dsc_t *label = lv_draw_task_get_label_dsc(task)) {
    if (label->base.part == LV_PART_ITEMS && isNumberColumn(label->base.id2)) label->align = LV_TEXT_ALIGN_RIGHT;
    return;
  }
  lv_draw_border_dsc_t *border = lv_draw_task_get_border_dsc(task);
  if (!border || border->base.part != LV_PART_ITEMS) return;
  int row = border->base.id1;
  if (!row || !strcmp(lv_table_get_cell_value(w.table, row, 0), lv_table_get_cell_value(w.table, row - 1, 0)))
    border->opa = LV_OPA_TRANSP;
}

void buildTable(lv_obj_t *p, bool v) {
  UiRect zone = digiScrollZone(v);
  const lv_font_t &font = uiFontGlcd;  // mono: the columns line up
  uiRect(p, 0, zone.y, zone.w, HEADER_H, UI_POP_TITLE);
  // whole rows only, so that none is cut by the header
  int rowH = lv_font_get_line_height(&font) + 2, height = (zone.h - HEADER_H) / rowH * rowH;
  w.table = lv_table_create(p);
  lv_obj_set_pos(w.table, 0, zone.y + HEADER_H);
  lv_obj_set_size(w.table, zone.w, height);
  w.rowH = rowH;
  styleScrolled(w.table, font);
  lv_obj_set_style_pad_ver(w.table, 1, LV_PART_ITEMS);
  lv_obj_set_style_pad_left(w.table, PAD_LEFT, LV_PART_ITEMS);
  lv_obj_set_style_pad_right(w.table, PAD_RIGHT, LV_PART_ITEMS);
  lv_obj_set_scroll_dir(w.table, LV_DIR_VER);
  lv_obj_set_style_border_width(w.table, 1, LV_PART_ITEMS);
  lv_obj_set_style_border_side(w.table, LV_BORDER_SIDE_TOP, LV_PART_ITEMS);
  lv_obj_set_style_border_color(w.table, uiColor(UI_DIVIDER), LV_PART_ITEMS);
  lv_obj_set_style_border_opa(w.table, LV_OPA_COVER, LV_PART_ITEMS);
  lv_obj_add_flag(w.table, LV_OBJ_FLAG_SEND_DRAW_TASK_EVENTS);
  lv_obj_add_event_cb(w.table, styleCell, LV_EVENT_DRAW_TASK_ADDED, nullptr);
  lv_table_set_column_count(w.table, TABLE_COLUMNS);
  int x = 0;
  for (int c = 0; c < TABLE_COLUMNS; c++) {
    lv_table_set_column_width(w.table, c, WIDTHS[v][c]);
    uiLabel(p, font, UI_ORANGE, x + PAD_LEFT, zone.y + 11, WIDTHS[v][c] - PAD_LEFT - PAD_RIGHT,
            isNumberColumn(c) ? UI_RIGHT : UI_LEFT, HEADINGS[c]);
    x += WIDTHS[v][c];
  }
}

void buildText(lv_obj_t *p, bool v) {
  UiRect zone = digiScrollZone(v);
  w.text = lv_textarea_create(p);
  lv_obj_set_pos(w.text, 0, zone.y);
  lv_obj_set_size(w.text, zone.w, zone.h);
  styleScrolled(w.text, uiFontKey);
  lv_obj_set_style_pad_all(w.text, 4, 0);
  lv_obj_set_style_opa(w.text, LV_OPA_TRANSP, LV_PART_CURSOR);
}

void fillTable() {
  bool follow = isAtBottom(w.table);
  int count = min<uint32_t>(g_digi.decodeCount, DIGI_ROWS);
  lv_table_set_row_count(w.table, max(count, 1));
  for (int i = 0; i < count; i++) {
    const DigiRow &row = g_digi.rows[(g_digi.decodeCount - count + i) % DIGI_ROWS];
    lv_table_set_cell_value(w.table, i, 0, row.time);
    lv_table_set_cell_value_fmt(w.table, i, 1, "%d", row.decode.snr);
    int tenths = row.decode.dtTenths;
    lv_table_set_cell_value_fmt(w.table, i, 2, "%s%d.%d", tenths < 0 ? "-" : "", abs(tenths) / 10, abs(tenths) % 10);
    lv_table_set_cell_value_fmt(w.table, i, 3, "%u", row.decode.freq);
    lv_table_set_cell_value(w.table, i, 4, row.decode.text);
  }
  if (!count)
    for (int c = 0; c < TABLE_COLUMNS; c++) lv_table_set_cell_value(w.table, 0, c, "");
  if (follow || !count) toBottom(w.table);
}

void fillText() {
  static char text[DIGI_CW_TEXT + 1];
  int count = min<uint32_t>(g_digi.textCount, DIGI_CW_TEXT);
  for (int i = 0; i < count; i++) text[i] = g_digi.text[(g_digi.textCount - count + i) % DIGI_CW_TEXT];
  text[count] = 0;
  bool follow = isAtBottom(w.text);
  int y = lv_obj_get_scroll_y(w.text);
  lv_textarea_set_text(w.text, text);
  if (follow) toBottom(w.text);
  else lv_obj_scroll_to_y(w.text, y, LV_ANIM_OFF);
}

const char *statusText(const UiState &s) {
  switch (s.digiStatus) {
    case DIGI_STARTING: return "Starting...";
    case DIGI_SYNCING: return "Wi-Fi: reading the time...";
    case DIGI_NO_CLOCK: return "Clock not set: SETUP > WI-FI";
    case DIGI_WAITING: return "Waiting for the slot";
    case DIGI_RECEIVING: return "Receiving";
    case DIGI_DECODING: return "Decoding...";
    case DIGI_NO_MEMORY: return "Not enough memory";
    case DIGI_NO_AUDIO: return "No audio input (ADC)";
  }
  return "";
}

// the FT-710 waterfall: black through blue, cyan and yellow to red
const uint16_t PALETTE[16] = {0x0000, 0x0006, 0x000B, 0x0011, 0x0017, 0x001F, 0x033F, 0x055F,
                              0x07FF, 0x07F0, 0x87E0, 0xFFE0, 0xFD20, 0xFBE0, 0xF800, 0xF9E7};

}  // namespace

void digiScreenBuild(lv_obj_t *p, const UiState &s) {
  bool v = s.isVertical, isCw = s.screen == SCREEN_CW;
  w = {};
  w.shownGeneration = ~0u;
  w.scroll = s.digiScroll;
  w.mode = uiBadge(p, 2, 4, 44, 18, UI_RED);
  w.radioMode = uiBadge(p, 2, 26, 44, 18, UI_BADGE);
  w.frequency = frequencyLabel(p, v ? 46 : 80, v ? 238 : 316, 41);
  w.status = uiLabel(p, uiFontSmall, UI_ORANGE, 2, 57, v ? 180 : 200);
  w.demo = uiBadge(p, (v ? 240 : 320) - 46, 46, 44, 14, UI_RED);
  lv_label_set_text(w.demo, "DEMO");
  uiSetShown(w.demo, s.isDigiDemo);
  // the axis of the waterfall, under it
  int width = v ? 240 : 320, axisY = DIGI_WATER_Y + DIGI_WATER_ROWS + 9;
  uiLabel(p, uiFontGlcd, UI_ORANGE, 0, axisY, 30, UI_LEFT, "0");
  uiLabel(p, uiFontGlcd, UI_ORANGE, width / 3 - 20, axisY, 40, UI_CENTER, "1000");
  uiLabel(p, uiFontGlcd, UI_ORANGE, width * 2 / 3 - 20, axisY, 40, UI_CENTER, "2000");
  uiLabel(p, uiFontGlcd, UI_ORANGE, width - 50, axisY, 50, UI_RIGHT, "3000 Hz");
  if (isCw) {
    w.led = uiRect(p, v ? 180 : 250, 48, 10, 10, UI_DIVIDER);
    buildText(p, v);
  } else {
    buildTable(p, v);
  }
}

void digiScreenUpdate(lv_obj_t *p, const UiState &s) {
  bool isCw = s.screen == SCREEN_CW;
  char frequency[16];
  formatFrequency(frequency, s.frequency, s.bandType, s.mode, s.tuneBfoHz);
  uiSetText(w.frequency, frequency);
  uiSetText(w.mode, isCw ? "CW" : s.digiMode == DIGI_FT4 ? "FT4" : "FT8");
  uiSetText(w.radioMode, s.modeName);
  char status[48];
  if (s.digiStatus == DIGI_LISTENING) snprintf(status, sizeof(status), "Tone %d Hz   %u WPM", CW_TONE_HZ, s.cwWpm);
  else if (!isCw && s.utcClock[0] && s.digiStatus != DIGI_NO_MEMORY) snprintf(status, sizeof(status), "%s UTC  %s", s.utcClock, statusText(s));
  else strlcpy(status, statusText(s), sizeof(status));
  uiSetText(w.status, status);
  if (w.led) uiSetBg(w.led, s.cwKey ? 0xFFE0 : UI_DIVIDER);

  digiLock();
  uint32_t count = isCw ? g_digi.textCount : g_digi.decodeCount;
  if (count != w.shownCount || g_digi.generation != w.shownGeneration) {
    w.shownCount = count;
    w.shownGeneration = g_digi.generation;
    if (isCw) fillText();
    else fillTable();
  }
  digiUnlock();

  if (s.digiScroll != w.scroll) {
    lv_obj_t *obj = isCw ? w.text : w.table;
    lv_obj_update_layout(obj);
    lv_obj_scroll_by_bounded(obj, 0, (w.scroll - s.digiScroll) * (isCw ? lv_font_get_line_height(&uiFontKey) : w.rowH), LV_ANIM_OFF);
    w.scroll = s.digiScroll;
  }
  pageKeys(p, s, s.layout);
}

void digiScreenPushWaterfall(const UiState &s, bool isRepainted) {
  int width = s.isVertical ? 240 : 320;
  digiLock();
  if (g_digi.water && (isRepainted || g_digi.waterCount != w.shownWater)) {
    w.shownWater = g_digi.waterCount;
    // newest row on top
    for (int y = 0; y < DIGI_WATER_ROWS; y++) {
      static uint16_t line[320];
      const uint8_t *row = y < int(g_digi.waterCount)
                               ? g_digi.water + (g_digi.waterCount - 1 - y) % DIGI_WATER_ROWS * (DIGI_WATER_COLS / 2)
                               : nullptr;
      for (int x = 0; x < width; x++) {
        int column = x * DIGI_WATER_COLS / width;
        line[x] = PALETTE[row ? row[column / 2] >> (column & 1) * 4 & 15 : 0];
      }
      // the red mark: where a CW signal belongs
      if (s.screen == SCREEN_CW && (y < 6 || y >= DIGI_WATER_ROWS - 6)) {
        int mark = CW_TONE_HZ * width / DIGI_SPAN_MAX_HZ;
        line[mark] = line[mark + 1] = 0xF800;
      }
      displayPushRow(0, DIGI_WATER_Y + y, width, line);
    }
  }
  digiUnlock();
}

