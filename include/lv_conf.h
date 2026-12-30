// LVGL 9 configuration, trimmed for a board without PSRAM. What is not set here keeps the LVGL default.
#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_DEPTH 16
#define LV_USE_OS LV_OS_NONE  // only the display task calls LVGL
#define LV_MEM_SIZE (32 * 1024U)
#define LV_USE_STDLIB_STRING LV_STDLIB_CLIB   // libc is linked anyway
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_CLIB
#define LV_ASSERT_HANDLER_INCLUDE <stdlib.h>
#define LV_ASSERT_HANDLER abort();  // out of LVGL memory: reboot, do not hang
#define LV_USE_LOG 0

#define LV_USE_FLOAT 0
#define LV_USE_OBSERVER 0

// software renderer: only the formats in use
#define LV_DRAW_SW_SUPPORT_RGB565 1
#define LV_DRAW_SW_SUPPORT_RGB565_SWAPPED 0
#define LV_DRAW_SW_SUPPORT_RGB565A8 0
#define LV_DRAW_SW_SUPPORT_RGB888 0
#define LV_DRAW_SW_SUPPORT_XRGB8888 0
#define LV_DRAW_SW_SUPPORT_ARGB8888 0
#define LV_DRAW_SW_SUPPORT_ARGB8888_PREMULTIPLIED 0
#define LV_DRAW_SW_SUPPORT_L8 0
#define LV_DRAW_SW_SUPPORT_AL88 0
#define LV_DRAW_SW_SUPPORT_A8 1
#define LV_DRAW_SW_SUPPORT_I1 0

// widgets: obj, label and image are always used
#define LV_USE_ARC 0
#define LV_USE_BAR 1
#define LV_USE_BUTTON 1
#define LV_USE_BUTTONMATRIX 1
#define LV_USE_CHART 1
#define LV_USE_IMAGE 1
#define LV_USE_LABEL 1
#define LV_USE_LINE 1
#define LV_USE_LIST 1
#define LV_USE_MSGBOX 0
#define LV_USE_SCALE 1
#define LV_USE_SLIDER 1
#define LV_USE_ANIMIMG 0
#define LV_USE_ARCLABEL 0
#define LV_USE_CALENDAR 0
#define LV_USE_CANVAS 0
#define LV_USE_CHECKBOX 0
#define LV_USE_DROPDOWN 0
#define LV_USE_IMAGEBUTTON 0
#define LV_USE_KEYBOARD 1
#define LV_USE_LED 0
#define LV_USE_MENU 0
#define LV_USE_ROLLER 0
#define LV_USE_SPAN 0
#define LV_USE_SPINBOX 0
#define LV_USE_SPINNER 0
#define LV_USE_SWITCH 0
#define LV_USE_TABLE 1
#define LV_USE_TABVIEW 0
#define LV_USE_TEXTAREA 1
#define LV_USE_TILEVIEW 0
#define LV_USE_WIN 0

// the fonts are ASCII: text for the symbols lv_keyboard uses
#define LV_SYMBOL_OK "OK"
#define LV_SYMBOL_BACKSPACE "Del"
#define LV_SYMBOL_CLOSE "Esc"
#define LV_SYMBOL_KEYBOARD "Esc"
#define LV_SYMBOL_LEFT "<"
#define LV_SYMBOL_RIGHT ">"
#define LV_SYMBOL_NEW_LINE "Ent"
// every style is set by the code: no theme
#define LV_USE_THEME_DEFAULT 0
#define LV_USE_THEME_SIMPLE 0
#define LV_USE_THEME_MONO 0
#define LV_USE_FLEX 1  // list
#define LV_USE_GRID 0

// the fonts are the project's own (src/ui_fonts.cpp)
#define LV_FONT_MONTSERRAT_14 0
#define LV_FONT_CUSTOM_DECLARE LV_FONT_DECLARE(uiFontSmall)
#define LV_FONT_DEFAULT &uiFontSmall

#define LV_BUILD_EXAMPLES 0
#define LV_BUILD_DEMOS 0

#endif
