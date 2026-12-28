// LVGL building blocks of the screens. Everything shown comes in as a parameter.
// Only the display task may call them. Setters do nothing when the value is unchanged, so nothing is redrawn.
#pragma once

#include <lvgl.h>
#include "ui_fonts.h"
#include "ui_theme.h"

enum UiAlign { UI_LEFT, UI_CENTER, UI_RIGHT };
enum UiKeyState { UI_KEY_NORMAL, UI_KEY_ON, UI_KEY_ENCODER, UI_KEY_PRESSED, UI_KEY_BLOCKED };
enum UiSide { UI_SIDE_LOWER, UI_SIDE_UPPER, UI_SIDE_BOTH };
enum UiRowState { UI_ROW_NORMAL, UI_ROW_CURRENT, UI_ROW_DELETE };

const int UI_NO_BFO = -32768;

struct UiKeyWidget {
  lv_obj_t *button, *caption, *value;
};
struct UiMeter {
  lv_obj_t *segments[16];
  int lit;
};
struct UiFilter {  // passband shape; one per screen
  float edgeKHz, axisKHz;  // edge from the carrier, <= 0: axis only (FM AUTO); half width of the axis
  UiSide side;
  int bfoHz;
};
struct UiScopeColumn {
  int16_t height;   // signal above the base line, px
  uint8_t snr;      // dB
  bool freqLine;    // a labelled frequency falls on this column
  bool cursor;      // tuned frequency
  bool marked;      // a station was seen here
};

lv_color_t uiColor(uint16_t rgb565);
void uiWidgetsInit();  // the shared styles
int uiTextWidth(const char *text, const lv_font_t &font);

lv_obj_t *uiBox(lv_obj_t *parent, int x, int y, int w, int h);  // plain object, transparent
lv_obj_t *uiRect(lv_obj_t *parent, int x, int y, int w, int h, uint16_t color);
lv_obj_t *uiGradient(lv_obj_t *parent, int x, int y, int w, int h, uint16_t top, uint16_t bottom);
// One line of text in a w px box; baseline is the pixel row the letters stand on
lv_obj_t *uiLabel(lv_obj_t *parent, const lv_font_t &font, uint16_t color, int x, int baseline, int w,
                  UiAlign align = UI_LEFT, const char *text = "");
// Label on its own background, text centred
lv_obj_t *uiBadge(lv_obj_t *parent, int x, int y, int w, int h, uint16_t background);

void uiSetText(lv_obj_t *label, const char *text);
void uiSetTextColor(lv_obj_t *obj, uint16_t color);
void uiSetBg(lv_obj_t *obj, uint16_t color);
void uiSetShown(lv_obj_t *obj, bool isShown);

// Dark key of the pages. isTwoLine: orange caption over a value
UiKeyWidget uiKey(lv_obj_t *parent, int x, int y, int w, int h, bool isTwoLine);
void uiSetKey(UiKeyWidget &key, const char *label, const char *value, UiKeyState state);
// Light key of lists, keypad and dialogs
UiKeyWidget uiPopKey(lv_obj_t *parent, int x, int y, int w, int h);
void uiSetPopKey(UiKeyWidget &key, const char *label, bool selected);

lv_obj_t *uiTitleBar(lv_obj_t *parent, int x, int y, int w, int h, const char *title);  // returns the label

// FT-710 style S-meter: two lv_scale and the bar segments
void uiSMeter(lv_obj_t *parent, UiMeter &meter, int y);
void uiSetSMeter(UiMeter &meter, int barPixels);

lv_obj_t *uiFilter(lv_obj_t *parent, int x, int y, int w, int h);
void uiSetFilter(lv_obj_t *filter, const UiFilter &value);

// The SCOPE graph, `width` columns from row top to row base
lv_obj_t *uiScope(lv_obj_t *parent, int width, int top, int base);
void uiSetScopeColumn(int x, const UiScopeColumn &column);
void uiFlushScope(lv_obj_t *scope);  // invalidates what uiSetScopeColumn() changed
