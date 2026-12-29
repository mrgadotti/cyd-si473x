// The project's fonts as LVGL fonts (src/ui_fonts.cpp).
#pragma once

#include <lvgl.h>

extern "C" {
extern const lv_font_t uiFontSmall;    // Noto Sans Bold 12 px: captions, units
extern const lv_font_t uiFontKey;      // Noto Sans Bold 18 px: keys
extern const lv_font_t uiFontLarge;    // Noto Sans Bold 24 px: light keys
extern const lv_font_t uiFontFreq;     // Lato 40 px digits in fixed cells
extern const lv_font_t uiFontFreqNew;  // the same, two thirds size and slanted (RSSI and NEW screens)
extern const lv_font_t uiFontGlcd;     // 6x8 cell of the meter scale, radio text and INFO
}

// Cell widths of uiFontFreq
const int UI_FREQ_DIGIT_CELL = 29;
const int UI_FREQ_DOT_CELL = 12;
