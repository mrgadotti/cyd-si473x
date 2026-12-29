#include <Arduino.h>
#include "ui_widgets.h"

const UiPalette *g_palette = &UI_PALETTES[THEME_YAESU];

namespace {

const int SCOPE_GRID_PX = 30;

lv_style_t keyStyle, keyPressedStyle, keyEncoderStyle, popStyle, popSelectedStyle, tabStyle, tabSelectedStyle;

void setGradient(lv_style_t &style, uint16_t top, uint16_t bottom) {
  lv_style_set_bg_opa(&style, LV_OPA_COVER);
  lv_style_set_bg_color(&style, uiColor(top));
  lv_style_set_bg_grad_color(&style, uiColor(bottom));
  lv_style_set_bg_grad_dir(&style, LV_GRAD_DIR_VER);
}

lv_color_t blend(int t, uint16_t from, uint16_t to) {  // t: 0 = from, 255 = to
  return lv_color_mix(uiColor(to), uiColor(from), constrain(t, 0, 255));
}

void fill(lv_layer_t *layer, int x1, int y1, int x2, int y2, lv_color_t color) {
  if (x2 < x1 || y2 < y1) return;
  lv_draw_rect_dsc_t dsc;
  lv_draw_rect_dsc_init(&dsc);
  dsc.bg_color = color;
  lv_area_t area = {x1, y1, x2, y2};
  lv_draw_rect(layer, &dsc, &area);
}

void line(lv_layer_t *layer, int x1, int y1, int x2, int y2, uint16_t color) {
  lv_draw_line_dsc_t dsc;
  lv_draw_line_dsc_init(&dsc);
  dsc.color = uiColor(color);
  dsc.width = 1;
  dsc.p1.x = x1;
  dsc.p1.y = y1;
  dsc.p2.x = x2;
  dsc.p2.y = y2;
  lv_draw_line(layer, &dsc);
}

// ---------------------------------------------------------------- filter shape

UiFilter filterValue;

void drawFilterEvent(lv_event_t *e) {
  lv_layer_t *layer = lv_event_get_layer(e);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  const UiFilter &f = filterValue;
  int w = lv_area_get_width(&a), h = lv_area_get_height(&a);
  int base = a.y1 + h - 10, top = a.y1 + 6, centre = a.x1 + w / 2;
  float pxPerKHz = (w / 2 - 6) / f.axisKHz;
  int edge = lroundf(min(f.edgeKHz, f.axisKHz) * pxPerKHz);
  if (f.edgeKHz > 0) {
    int low = f.side == UI_SIDE_UPPER ? centre + 2 : centre - edge - (f.side == UI_SIDE_LOWER);
    int high = f.side == UI_SIDE_LOWER ? centre - 2 : centre + edge + (f.side == UI_SIDE_UPPER);
    for (int row = top; row < base; row++) {
      int inset = (10 * (base - row) + (base - top)) / (2 * (base - top));  // rounded 0..5
      fill(layer, low - 5 + inset, row, high + 4 - inset, row, blend((row - top) * 255 / (base - top), UI_FILTER_TOP, UI_FILTER_BOT));
    }
    line(layer, a.x1 + 2, base, low - 5, base, UI_WHITE);
    line(layer, low - 5, base, low, top, UI_WHITE);
    line(layer, low, top, high, top, UI_WHITE);
    line(layer, high, top, high + 5, base, UI_WHITE);
    line(layer, high + 5, base, a.x2 - 2, base, UI_WHITE);
  } else {
    line(layer, a.x1 + 2, base, a.x2 - 2, base, UI_WHITE);
  }
  if (f.bfoHz != UI_NO_BFO) {
    int mark = centre + lroundf(constrain(f.bfoHz / 1000.0f, -f.axisKHz, f.axisKHz) * pxPerKHz);
    line(layer, mark - 2, top, mark, base, UI_ORANGE);
    line(layer, mark + 2, top, mark, base, UI_ORANGE);
  }
}

// ---------------------------------------------------------------- scope graph

uint16_t scopeColumn[320];  // packed: height 8 bits, snr 5, then freqLine, cursor, marked
int scopeDirtyFrom, scopeDirtyTo;

// Writes the pixels itself: a draw task per column and mark is several times slower. Relies on LVGL having drawn
// everything below already: LV_USE_OS is none and there is one software draw unit, so a task runs when it is added.
void drawScopeEvent(lv_event_t *e) {
  lv_layer_t *layer = lv_event_get_layer(e);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  int first = max<int>(a.x1, layer->_clip_area.x1), last = min<int>(a.x2, layer->_clip_area.x2);
  int y1 = max<int>(a.y1, layer->_clip_area.y1), y2 = min<int>(a.y2, layer->_clip_area.y2);
  int top = a.y1, bottom = a.y2, h = bottom - top + 1;
  uint32_t stride = layer->draw_buf->header.stride / 2;
  uint16_t red = lv_color_to_u16(uiColor(UI_RED)), orange = lv_color_to_u16(uiColor(UI_ORANGE));
  uint16_t scopeLine = lv_color_to_u16(uiColor(UI_SCOPE_LINE)), grid = lv_color_to_u16(uiColor(UI_DIVIDER));
  for (int x = first; x <= last; x++) {
    uint16_t packed = scopeColumn[x - a.x1];
    int height = packed & 255, snr = packed >> 8 & 31;
    bool freqLine = packed >> 13 & 1, cursor = packed >> 14 & 1, marked = packed >> 15;
    lv_color_t peak = snr < 12 ? blend(snr * 255 / 12, UI_SPEC_LO, UI_SPEC_MID) : blend((snr - 12) * 255 / 10, UI_SPEC_MID, UI_SPEC_HI);
    lv_color_t base = lv_color_mix(uiColor(UI_SPEC_BASE), peak, 178);  // the column fades to 70 % of the base colour
    uint16_t tip = lv_color_to_u16(snr < 1 ? uiColor(UI_WHITE) : lv_color_mix(uiColor(UI_WHITE), peak, 102));
    int signalTop = bottom - min(height, h - 1);
    uint16_t *px = (uint16_t *)lv_draw_buf_goto_xy(layer->draw_buf, x - layer->buf_area.x1, y1 - layer->buf_area.y1);
    for (int y = y1; y <= y2; y++, px += stride) {
      if (cursor) *px = red;
      else if ((snr >= 3 || marked) && (y == top + 2 || y == top + 4)) *px = orange;
      else if (y == signalTop) *px = tip;
      else if (y > signalTop) *px = lv_color_to_u16(lv_color_mix(base, peak, (y - signalTop) * 255 / (bottom - signalTop)));
      else if (freqLine) *px = scopeLine;
      else if ((x - a.x1) % 3 == 0 && y < bottom && (bottom - y) % SCOPE_GRID_PX == 0) *px = grid;
    }
  }
}

// ---------------------------------------------------------------- keys

lv_obj_t *keyLabel(lv_obj_t *button, const lv_font_t &font, int baseline, int w) {
  return uiLabel(button, font, UI_WHITE, 0, baseline, w, UI_CENTER);
}

}  // namespace

lv_color_t uiColor(uint16_t c) {
  int r = c >> 11, g = c >> 5 & 63, b = c & 31;
  return lv_color_make(r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2);
}

void uiWidgetsInit() {
  // reset, not init: a theme change sets them again
  for (lv_style_t *style : {&keyStyle, &keyPressedStyle, &keyEncoderStyle, &popStyle, &popSelectedStyle, &tabStyle,
                            &tabSelectedStyle})
    lv_style_reset(style);
  setGradient(keyStyle, UI_KEY_TOP, UI_KEY_BOT);
  lv_style_set_border_color(&keyStyle, uiColor(UI_DIVIDER));
  lv_style_set_border_width(&keyStyle, 1);
  lv_style_set_border_side(&keyStyle, LV_BORDER_SIDE_RIGHT);
  setGradient(keyPressedStyle, UI_PRESS_TOP, UI_PRESS_BOT);
  lv_style_set_outline_color(&keyEncoderStyle, uiColor(UI_ORANGE));
  lv_style_set_outline_width(&keyEncoderStyle, 1);
  lv_style_set_outline_pad(&keyEncoderStyle, -2);
  setGradient(popStyle, UI_POP_KEY_TOP, UI_POP_KEY_BOT);
  lv_style_set_text_color(&popStyle, uiColor(UI_POP_KEY_TEXT));
  lv_style_set_border_color(&popStyle, uiColor(UI_POP_EDGE));
  lv_style_set_border_width(&popStyle, 1);
  setGradient(popSelectedStyle, UI_POP_SEL, UI_POP_SEL);
  lv_style_set_text_color(&popSelectedStyle, uiColor(UI_WHITE));
  lv_style_set_border_color(&popSelectedStyle, uiColor(UI_POP_SEL_EDGE));
  lv_style_set_border_width(&popSelectedStyle, 2);
  setGradient(tabStyle, UI_KEY_MID, UI_KEY_MID);
  lv_style_set_text_color(&tabStyle, uiColor(UI_WHITE));
  lv_style_set_border_color(&tabStyle, uiColor(UI_DIM));
  lv_style_set_border_width(&tabStyle, 1);
  setGradient(tabSelectedStyle, UI_TAB_SEL, UI_TAB_SEL);
  lv_style_set_text_color(&tabSelectedStyle, uiColor(UI_TAB_SEL_TEXT));
}

void uiSetTheme(uint8_t theme) {
  const UiPalette *palette = &UI_PALETTES[theme < THEME_COUNT ? theme : THEME_YAESU];
  if (palette == g_palette) return;
  g_palette = palette;
  uiWidgetsInit();
}

int uiTextWidth(const char *text, const lv_font_t &font) {
  int width = 0;
  for (; *text; text++) width += lv_font_get_glyph_width(&font, *text, 0);
  return width;
}

lv_obj_t *uiBox(lv_obj_t *parent, int x, int y, int w, int h) {
  lv_obj_t *obj = lv_obj_create(parent);
  lv_obj_set_pos(obj, x, y);
  lv_obj_set_size(obj, w, h);
  lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
  return obj;
}

lv_obj_t *uiRect(lv_obj_t *parent, int x, int y, int w, int h, uint16_t color) {
  lv_obj_t *obj = uiBox(parent, x, y, w, h);
  lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(obj, uiColor(color), 0);
  return obj;
}

lv_obj_t *uiGradient(lv_obj_t *parent, int x, int y, int w, int h, uint16_t top, uint16_t bottom) {
  lv_obj_t *obj = uiRect(parent, x, y, w, h, top);
  lv_obj_set_style_bg_grad_color(obj, uiColor(bottom), 0);
  lv_obj_set_style_bg_grad_dir(obj, LV_GRAD_DIR_VER, 0);
  return obj;
}

lv_obj_t *uiLabel(lv_obj_t *parent, const lv_font_t &font, uint16_t color, int x, int baseline, int w, UiAlign align,
                  const char *text) {
  lv_obj_t *label = lv_label_create(parent);
  lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_CLIP);
  lv_obj_set_pos(label, x, baseline - (font.line_height - font.base_line));
  lv_obj_set_size(label, w, font.line_height);
  lv_obj_set_style_text_font(label, &font, 0);
  lv_obj_set_style_text_color(label, uiColor(color), 0);
  if (align != UI_LEFT) lv_obj_set_style_text_align(label, align == UI_CENTER ? LV_TEXT_ALIGN_CENTER : LV_TEXT_ALIGN_RIGHT, 0);
  lv_label_set_text(label, text);
  return label;
}

lv_obj_t *uiBadge(lv_obj_t *parent, int x, int y, int w, int h, uint16_t background) {
  lv_obj_t *label = uiLabel(parent, uiFontSmall, UI_WHITE, x, 0, w, UI_CENTER);
  int ascent = uiFontSmall.line_height - uiFontSmall.base_line;
  lv_obj_set_pos(label, x, y);
  lv_obj_set_size(label, w, h);
  lv_obj_set_style_pad_top(label, h / 2 + 5 - ascent, 0);
  lv_obj_set_style_bg_opa(label, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(label, uiColor(background), 0);
  return label;
}

void uiSetText(lv_obj_t *label, const char *text) {
  if (strcmp(lv_label_get_text(label), text)) lv_label_set_text(label, text);
}

void uiSetTextColor(lv_obj_t *obj, uint16_t color) {
  if (!lv_color_eq(lv_obj_get_style_text_color(obj, LV_PART_MAIN), uiColor(color)))
    lv_obj_set_style_text_color(obj, uiColor(color), 0);
}

void uiSetBg(lv_obj_t *obj, uint16_t color) {
  if (!lv_color_eq(lv_obj_get_style_bg_color(obj, LV_PART_MAIN), uiColor(color)))
    lv_obj_set_style_bg_color(obj, uiColor(color), 0);
}

void uiSetShown(lv_obj_t *obj, bool isShown) {
  if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN) != isShown) return;
  if (isShown) lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

UiKeyWidget uiKey(lv_obj_t *parent, int x, int y, int w, int h, bool isTwoLine) {
  lv_obj_t *button = lv_button_create(parent);
  lv_obj_set_pos(button, x + 1, y + 1);
  lv_obj_set_size(button, w - 1, h - 2);
  lv_obj_add_style(button, &keyStyle, 0);
  lv_obj_add_style(button, &keyPressedStyle, LV_STATE_PRESSED);
  lv_obj_add_style(button, &keyEncoderStyle, LV_STATE_USER_1);
  UiKeyWidget key = {button, nullptr, nullptr};
  if (isTwoLine) {
    key.caption = keyLabel(button, uiFontKey, 17, w - 2);
    key.value = keyLabel(button, uiFontKey, 36, w - 2);
  } else {
    key.caption = keyLabel(button, uiFontKey, h / 2 + 6, w - 2);
  }
  return key;
}

void uiSetKey(UiKeyWidget &key, const char *label, const char *value, UiKeyState state) {
  uint16_t text = state == UI_KEY_BLOCKED ? UI_DIM : state == UI_KEY_ENCODER ? UI_ORANGE : state == UI_KEY_ON ? UI_BLUE : UI_WHITE;
  lv_obj_set_state(key.button, LV_STATE_PRESSED, state == UI_KEY_PRESSED);
  lv_obj_set_state(key.button, LV_STATE_USER_1, state == UI_KEY_ENCODER);
  char squeezed[8];  // "<< DOWN" does not fit with its space
  const char *space = strchr(label, ' ');
  if (space && uiTextWidth(label, uiFontKey) > 70) {
    snprintf(squeezed, sizeof(squeezed), "%.*s%s", int(space - label), label, space + 1);
    label = squeezed;
  }
  uiSetText(key.caption, label);
  if (key.value) {
    uiSetText(key.value, value);
    uiSetTextColor(key.caption, state == UI_KEY_BLOCKED ? UI_DIM : UI_ORANGE);
    uiSetTextColor(key.value, text);
  } else {
    uiSetTextColor(key.caption, text);
  }
}

UiKeyWidget uiPopKey(lv_obj_t *parent, int x, int y, int w, int h, bool isTab) {
  lv_obj_t *button = lv_button_create(parent);
  lv_obj_set_pos(button, x, y);
  lv_obj_set_size(button, w, h);
  lv_obj_add_style(button, isTab ? &tabStyle : &popStyle, 0);
  lv_obj_add_style(button, isTab ? &tabSelectedStyle : &popSelectedStyle, LV_STATE_CHECKED);
  lv_obj_t *label = lv_label_create(button);
  lv_obj_center(label);
  return {button, label, nullptr};
}

void uiSetPopKey(UiKeyWidget &key, const char *label, bool selected) {
  lv_obj_set_state(key.button, LV_STATE_CHECKED, selected);
  const lv_font_t *font = uiTextWidth(label, uiFontLarge) > lv_obj_get_style_width(key.button, LV_PART_MAIN) - 8 ? &uiFontKey : &uiFontLarge;
  if (lv_obj_get_style_text_font(key.caption, LV_PART_MAIN) != font) lv_obj_set_style_text_font(key.caption, font, 0);
  uiSetText(key.caption, label);
}

lv_obj_t *uiWindow(lv_obj_t *parent, int x, int y, int w, int h) {
  lv_obj_t *box = uiRect(parent, x, y, w, h, UI_WIN_BG);
  lv_obj_set_style_radius(box, 6, 0);
  lv_obj_set_style_border_width(box, 2, 0);
  lv_obj_set_style_border_color(box, uiColor(UI_WIN_EDGE), 0);
  return box;
}

UiPopup uiPopup(lv_obj_t *parent, int x, int y, int w, int h) {
  UiPopup p;
  p.box = uiWindow(parent, x, y, w, h);
  int middle = (h - 4) / 2;  // inside the 2 px frame
  p.name = uiLabel(p.box, uiFontKey, UI_ORANGE, 6, middle + 6, 76);
  p.value = uiLabel(p.box, uiFontLarge, UI_WHITE, 88, middle + 8, 56, UI_RIGHT);
  p.bar = lv_slider_create(p.box);
  lv_obj_set_pos(p.bar, 152, middle - 4);
  lv_obj_set_size(p.bar, w - 152 - 30, 8);
  lv_obj_set_style_border_width(p.bar, 1, LV_PART_MAIN);
  lv_obj_set_style_border_color(p.bar, uiColor(UI_DIM), LV_PART_MAIN);
  lv_obj_set_style_pad_all(p.bar, 1, LV_PART_MAIN);
  lv_obj_set_style_bg_opa(p.bar, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(p.bar, uiColor(UI_ORANGE), LV_PART_INDICATOR);
  // the knob mark: a slot with a dot at its top
  lv_obj_t *slot = uiBox(p.box, w - 23, middle - 9, 12, 18);
  lv_obj_set_style_radius(slot, 6, 0);
  lv_obj_set_style_border_width(slot, 1, 0);
  lv_obj_set_style_border_color(slot, uiColor(UI_WHITE), 0);
  lv_obj_set_style_radius(uiRect(slot, 1, 1, 8, 8, UI_ORANGE), 4, 0);
  uiSetShown(p.box, false);
  return p;
}

void uiSetPopup(UiPopup &p, const char *name, const char *value, int percent) {
  uiSetShown(p.box, name);
  if (!name) return;
  uiSetText(p.name, name);
  uiSetText(p.value, value);
  if (lv_slider_get_value(p.bar) != percent) lv_slider_set_value(p.bar, percent, LV_ANIM_OFF);
}

lv_obj_t *uiTitleBar(lv_obj_t *parent, int x, int y, int w, int h, const char *title) {
  lv_obj_t *bar = uiRect(parent, x, y, w, h, UI_POP_TITLE);
  return uiLabel(bar, uiFontKey, UI_WHITE, 0, 16, w, UI_CENTER, title);
}

void uiSMeter(lv_obj_t *parent, UiMeter &meter, int y) {
  // S0..S9 every 12 px, then +10..+60 dB every 16 px: two linear scales end to end
  static const char *const S_TEXT[] = {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9", nullptr};
  static const char *const DB_TEXT[] = {"", "", "+20", "", "+40", "", "+60", nullptr};
  auto scale = [&](int x, int w, int ticks, const char *const *text, uint16_t color, int tickWidth) {
    lv_obj_t *s = lv_scale_create(parent);
    lv_obj_set_pos(s, x, y + 13);
    lv_obj_set_size(s, w + 1, 21);
    lv_scale_set_mode(s, LV_SCALE_MODE_HORIZONTAL_TOP);
    lv_scale_set_total_tick_count(s, ticks);
    lv_scale_set_major_tick_every(s, 1);
    lv_scale_set_range(s, 0, ticks - 1);
    lv_scale_set_label_show(s, true);
    lv_scale_set_text_src(s, const_cast<const char **>(text));
    lv_obj_set_style_text_font(s, &uiFontGlcd, LV_PART_INDICATOR);
    lv_obj_set_style_text_color(s, uiColor(color), LV_PART_INDICATOR);
    lv_obj_set_style_pad_bottom(s, 0, LV_PART_INDICATOR);
    lv_obj_set_style_line_color(s, uiColor(color), LV_PART_MAIN);
    lv_obj_set_style_line_width(s, 3, LV_PART_MAIN);
    lv_obj_set_style_line_color(s, uiColor(color), LV_PART_INDICATOR);
    lv_obj_set_style_line_width(s, tickWidth, LV_PART_INDICATOR);
    lv_obj_set_style_length(s, 9, LV_PART_INDICATOR);
  };
  scale(16, 108, 10, S_TEXT, UI_WHITE, 2);
  scale(124, 96, 7, DB_TEXT, UI_SCALE_HI, 3);
  for (int i = 0; i < 16; i++) {
    int left = i == 0 ? 15 : i < 9 ? 20 + i * 12 : i < 15 ? 128 + (i - 9) * 16 : 224;
    int width = i == 0 ? 15 : i < 9 ? 10 : i < 15 ? 14 : 3;
    uint16_t color = i == 0 || i == 15 ? UI_METER_END : i < 9 ? UI_METER : UI_SCALE_HI;
    meter.segments[i] = uiRect(parent, left, y + 38, width, 6, color);
    lv_obj_add_flag(meter.segments[i], LV_OBJ_FLAG_HIDDEN);
  }
  meter.lit = 0;
}

// Segments lit for a bar length: 9 up to S9, 6 above, then the end cap
static constexpr int sMeterSegments(int barPixels) {
  int segments = 0, remaining = barPixels + 2;
  while (remaining > 11 && segments < 9) { remaining -= 12; segments++; }
  while (remaining > 15 && segments < 15) { remaining -= 16; segments++; }
  return segments == 15 && remaining > 4 ? 16 : segments;
}
static_assert(sMeterSegments(0) == 0 && sMeterSegments(108) == 9 && sMeterSegments(124) == 10 &&
              sMeterSegments(208) == 16, "S-meter segments");

void uiSetSMeter(UiMeter &meter, int barPixels) {
  int lit = sMeterSegments(barPixels);
  for (int i = min(lit, meter.lit); i < max(lit, meter.lit); i++) uiSetShown(meter.segments[i], i < lit);
  meter.lit = lit;
}

lv_obj_t *uiFilter(lv_obj_t *parent, int x, int y, int w, int h) {
  lv_obj_t *obj = uiBox(parent, x, y, w, h);
  lv_obj_add_event_cb(obj, drawFilterEvent, LV_EVENT_DRAW_MAIN, nullptr);
  filterValue = {0, 6, UI_SIDE_BOTH, UI_NO_BFO};
  return obj;
}

void uiSetFilter(lv_obj_t *filter, const UiFilter &value) {
  if (value.edgeKHz == filterValue.edgeKHz && value.axisKHz == filterValue.axisKHz && value.side == filterValue.side &&
      value.bfoHz == filterValue.bfoHz)
    return;
  filterValue = value;
  lv_obj_invalidate(filter);
}

lv_obj_t *uiScope(lv_obj_t *parent, int width, int top, int base) {
  lv_obj_t *obj = uiBox(parent, 0, top, width, base - top + 1);
  lv_obj_add_event_cb(obj, drawScopeEvent, LV_EVENT_DRAW_MAIN, nullptr);
  memset(scopeColumn, 0, sizeof(scopeColumn));
  scopeDirtyFrom = 320;
  scopeDirtyTo = -1;
  return obj;
}

void uiSetScopeColumn(int x, const UiScopeColumn &c) {
  uint16_t packed = constrain(c.height, 0, 255) | (c.snr & 31) << 8 | c.freqLine << 13 | c.cursor << 14 | c.marked << 15;
  if (scopeColumn[x] == packed) return;
  scopeColumn[x] = packed;
  scopeDirtyFrom = min(scopeDirtyFrom, x);
  scopeDirtyTo = max(scopeDirtyTo, x);
}

void uiFlushScope(lv_obj_t *scope) {
  if (scopeDirtyTo < scopeDirtyFrom) return;
  lv_area_t area;
  lv_obj_update_layout(scope);
  lv_obj_get_coords(scope, &area);
  area.x2 = area.x1 + scopeDirtyTo;
  area.x1 += scopeDirtyFrom;
  lv_obj_invalidate_area(scope, &area);
  scopeDirtyFrom = 320;
  scopeDirtyTo = -1;
}

// degrees as LVGL counts them; a third of a degree per pixel of the main page's bar, so S0..S9 takes 36 and the dB 32
static const int FIRST_ANGLE = 236, S9_ANGLE = FIRST_ANGLE + 36, LAST_ANGLE = FIRST_ANGLE + 68;

// The face has the S scale only
void uiNeedleMeter(lv_obj_t *parent, UiNeedle &meter, int w, int h, int apexY, int radius, int length, const lv_font_t &font) {
  static const char *const S_TEXT[] = {"", "1", "", "3", "", "5", "", "7", "", "9", nullptr};
  static const char *const DB_TEXT[] = {"", "", "+20", "", "+40", "", "+60", nullptr};
  meter = {nullptr, {}, w / 2, apexY, radius, length, -1};
  lv_obj_t *panel = uiBox(parent, 0, 0, w, h);
  auto arc = [&](int from, int to, int ticks, const char *const *text, uint16_t color) {
    lv_obj_t *scale = lv_scale_create(panel);
    lv_obj_set_pos(scale, meter.centreX - radius, apexY);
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
    lv_obj_set_style_arc_width(scale, 3, LV_PART_MAIN);
    lv_obj_set_style_line_color(scale, uiColor(color), LV_PART_INDICATOR);
    lv_obj_set_style_line_width(scale, 2, LV_PART_INDICATOR);
    lv_obj_set_style_length(scale, 7, LV_PART_INDICATOR);
    lv_obj_set_style_text_font(scale, &font, LV_PART_INDICATOR);
    lv_obj_set_style_text_color(scale, uiColor(color), LV_PART_INDICATOR);
    lv_obj_set_style_pad_radial(scale, -1, LV_PART_INDICATOR);
  };
  arc(S9_ANGLE, LAST_ANGLE, 7, DB_TEXT, UI_DX_HI);
  arc(FIRST_ANGLE, S9_ANGLE, 10, S_TEXT, UI_WHITE);
  meter.line = lv_line_create(panel);
  lv_obj_set_style_line_color(meter.line, uiColor(UI_DX_RED), 0);
  lv_obj_set_style_line_width(meter.line, 2, 0);
}

void uiSetNeedle(UiNeedle &meter, int barPixels, bool isSlow) {
  float target = min(barPixels, 204);
  // meter ballistics: a share of the way per frame
  meter.pixels = meter.pixels < 0 ? target : meter.pixels + (target - meter.pixels) * (isSlow ? 0.08f : 0.4f);
  float angle = (FIRST_ANGLE + meter.pixels / 3) * DEG_TO_RAD;
  lv_point_precise_t points[2];
  const int reach[2] = {meter.radius - meter.length, meter.radius + 10};
  for (int i = 0; i < 2; i++) {
    points[i].x = lv_value_precise_t(lroundf(meter.centreX + reach[i] * cosf(angle)));
    points[i].y = lv_value_precise_t(lroundf(meter.apexY + meter.radius + reach[i] * sinf(angle)));
  }
  if (!memcmp(points, meter.points, sizeof(points))) return;
  memcpy(meter.points, points, sizeof(points));
  lv_line_set_points(meter.line, meter.points, 2);
}

lv_obj_t *uiStatusBox(lv_obj_t *parent, int x, int y, int w, const char *caption) {
  lv_obj_t *box = uiRect(parent, x, y, w, 30, UI_DX_BOX);
  uiLabel(box, uiFontSmall, UI_DX_CAPTION, 0, 11, w, UI_CENTER, caption);
  return uiLabel(box, uiFontKey, UI_WHITE, 0, 27, w, UI_CENTER);
}
