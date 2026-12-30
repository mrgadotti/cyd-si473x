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
struct UiPopup {  // adjust popup, after the FT-710's
  lv_obj_t *box, *name, *value, *bar;
};
struct UiMeter {
  lv_obj_t *segments[16];
  int lit;
};
struct UiNeedle {  // needle S-meter
  lv_obj_t *line;
  lv_point_precise_t points[2];
  int centreX, apexY, radius, length;  // of the arc; the needle reaches length px inside it
  float pixels;  // bar pixels shown, < 0: none yet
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
void uiSetTheme(uint8_t theme);  // UiTheme; widgets already made keep their colours: rebuild them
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
// Light key of lists and keypad; isTab: flat dark key of the windows below
UiKeyWidget uiPopKey(lv_obj_t *parent, int x, int y, int w, int h, bool isTab = false);
// font nullptr: the large one, or the key one for a label too wide for it
void uiSetPopKey(UiKeyWidget &key, const char *label, bool selected, const lv_font_t *font = nullptr);

lv_obj_t *uiTitleBar(lv_obj_t *parent, int x, int y, int w, int h, const char *title);  // returns the label

// Dark window with a light rounded frame, after the FT-710's popups
lv_obj_t *uiWindow(lv_obj_t *parent, int x, int y, int w, int h);
// One row in such a window: name, value and level bar. Hidden until uiSetPopup() gets a name
UiPopup uiPopup(lv_obj_t *parent, int x, int y, int w, int h);
void uiSetPopup(UiPopup &popup, const char *name, const char *value, int percent);  // name nullptr: hide

// FT-710 style S-meter: two lv_scale and the bar segments
void uiSMeter(lv_obj_t *parent, UiMeter &meter, int y);
void uiSetSMeter(UiMeter &meter, int barPixels);

// Needle S-meter in a w x h panel, which clips the needle. barPixels: sMeterBarPixels()
void uiNeedleMeter(lv_obj_t *parent, UiNeedle &meter, int w, int h, int apexY, int radius, int length, const lv_font_t &font);
void uiSetNeedle(UiNeedle &meter, int barPixels, bool isSlow);

// Box with a red caption over a value; returns the value label
lv_obj_t *uiStatusBox(lv_obj_t *parent, int x, int y, int w, const char *caption);

lv_obj_t *uiFilter(lv_obj_t *parent, int x, int y, int w, int h);
void uiSetFilter(lv_obj_t *filter, const UiFilter &value);

// The SCOPE graph, `width` columns from row top to row base
lv_obj_t *uiScope(lv_obj_t *parent, int width, int top, int base);
void uiSetScopeColumn(int x, const UiScopeColumn &column);
void uiFlushScope(lv_obj_t *scope);  // invalidates what uiSetScopeColumn() changed
