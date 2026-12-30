#pragma once

// UI palettes (RGB565). The UI_ names read the theme in use, so only the display task may evaluate them.

#include <stdint.h>

enum UiTheme { THEME_YAESU, THEME_ICOM, THEME_LIGHT, THEME_COUNT };  // stored in NVS: append only
inline constexpr const char *THEME_NAMES[THEME_COUNT] = {"YAESU", "ICOM", "LIGHT"};

struct UiPalette {
  uint16_t
    bg, white, accent, warn, blue, badge, badgeGrey, red, meter, meterEnd, scaleHi, grey, dim, divider, keyTop,
    keyMid, keyBot, pressTop, pressBot, specLo, specMid, specHi, specBase, scopeLine, popBg, popTitle, popKeyTop,
    popKeyBot, popKeyText, popEdge, popSel, popSelEdge, rowSel, filterTop, filterBot, winBg, winEdge, tabSel,
    tabSelText, dxRed, dxBadge, dxCaption, dxBlue, dxHi, dxCyan, dxBox,
    onFill,  // text on a badge, a selected pop key and a row to be deleted
    cwLed;   // CW key indicator, lit
};

inline constexpr UiPalette UI_PALETTES[THEME_COUNT] = {
  // YAESU
  {.bg = 0x0000, .white = 0xFFFF, .accent = 0xECAB, .warn = 0xECAB, .blue = 0x741C, .badge = 0x5337,
   .badgeGrey = 0x4A4A, .red = 0xF146, .meter = 0xFFFF, .meterEnd = 0xF146, .scaleHi = 0x7BDB, .grey = 0x9492,
   .dim = 0x5ACB, .divider = 0x3186, .keyTop = 0x3186, .keyMid = 0x2104, .keyBot = 0x1082, .pressTop = 0x741B,
   .pressBot = 0x3212, .specLo = 0x5B56, .specMid = 0x92D7, .specHi = 0xE148, .specBase = 0x190A, .scopeLine = 0x2946,
   .popBg = 0x7C31, .popTitle = 0x5B0C, .popKeyTop = 0xFFDF, .popKeyBot = 0xCE7A, .popKeyText = 0x0000,
   .popEdge = 0x4A8A, .popSel = 0x3B16, .popSelEdge = 0xEA85, .rowSel = 0x29CF, .filterTop = 0x5ACC,
   .filterBot = 0x18C3, .winBg = 0x18A3, .winEdge = 0x9CF3, .tabSel = 0xED64, .tabSelText = 0x0000, .dxRed = 0xE924,
   .dxBadge = 0xE924, .dxCaption = 0xE924, .dxBlue = 0x3C3F, .dxHi = 0x3C3F, .dxCyan = 0x07FF, .dxBox = 0x2945,
   .onFill = 0xFFFF, .cwLed = 0xFFE0},
  // ICOM: the colours of the IC-7300
  {.bg = 0x0000, .white = 0xFFFF, .accent = 0x5DBE, .warn = 0xF4A3, .blue = 0x7DDF, .badge = 0x2B55,
   .badgeGrey = 0x4A49, .red = 0xD8C3, .meter = 0x347F, .meterEnd = 0x347F, .scaleHi = 0xE104, .grey = 0x9CD3,
   .dim = 0x5ACB, .divider = 0x39C7, .keyTop = 0x632C, .keyMid = 0x39E7, .keyBot = 0x2124, .pressTop = 0x4CBC,
   .pressBot = 0x1A91, .specLo = 0x0859, .specMid = 0x4D5F, .specHi = 0x7FEA, .specBase = 0x0010, .scopeLine = 0x31A6,
   .popBg = 0x18E3, .popTitle = 0x39E7, .popKeyTop = 0x6B6D, .popKeyBot = 0x2965, .popKeyText = 0xFFFF,
   .popEdge = 0x9492, .popSel = 0x2B55, .popSelEdge = 0x65BF, .rowSel = 0x1A2E, .filterTop = 0x4BD4,
   .filterBot = 0x0909, .winBg = 0x10A2, .winEdge = 0x9CF3, .tabSel = 0x2B55, .tabSelText = 0xFFFF, .dxRed = 0xE924,
   .dxBadge = 0x2B55, .dxCaption = 0x9CD3, .dxBlue = 0x5DBE, .dxHi = 0xE104, .dxCyan = 0x07FF, .dxBox = 0x2124,
   .onFill = 0xFFFF, .cwLed = 0xFFE0},
  // LIGHT: ICOM on white; checked by tools/test_theme.cpp. Flat fills: RGB565 has too few light greys for a gradient
  {.bg = 0xFFFF, .white = 0x10A3, .accent = 0x02D2, .warn = 0x9A40, .blue = 0x2A57, .badge = 0x2B55,
   .badgeGrey = 0x528A, .red = 0xC082, .meter = 0x1B9B, .meterEnd = 0x1B9B, .scaleHi = 0xC082, .grey = 0x4A6A,
   .dim = 0x73D0, .divider = 0xCE7A, .keyTop = 0xE73C, .keyMid = 0xE73C, .keyBot = 0xE73C, .pressTop = 0xC6FF,
   .pressBot = 0xC6FF, .specLo = 0x1154, .specMid = 0x0356, .specHi = 0x23C0, .specBase = 0xD6DF, .scopeLine = 0xB5B7,
   .popBg = 0xEF5D, .popTitle = 0xDEDB, .popKeyTop = 0xFFFF, .popKeyBot = 0xFFFF, .popKeyText = 0x0000,
   .popEdge = 0x632D, .popSel = 0x2B55, .popSelEdge = 0x1B18, .rowSel = 0xCF1F, .filterTop = 0xBEBF,
   .filterBot = 0xBEBF, .winBg = 0xF79E, .winEdge = 0x4A6A, .tabSel = 0x2B55, .tabSelText = 0xFFFF, .dxRed = 0xC085,
   .dxBadge = 0x2B55, .dxCaption = 0x4A6A, .dxBlue = 0x02D2, .dxHi = 0xC082, .dxCyan = 0x034E, .dxBox = 0xEF5D,
   .onFill = 0xFFFF, .cwLed = 0xB300},
};

extern const UiPalette *g_palette;  // src/ui_widgets.cpp

#define UI_BG            (g_palette->bg)
#define UI_WHITE         (g_palette->white)
#define UI_ORANGE        (g_palette->accent)
#define UI_WARN          (g_palette->warn)
#define UI_BLUE          (g_palette->blue)
#define UI_BADGE         (g_palette->badge)
#define UI_BADGE_GREY    (g_palette->badgeGrey)
#define UI_RED           (g_palette->red)
#define UI_METER         (g_palette->meter)
#define UI_METER_END     (g_palette->meterEnd)
#define UI_SCALE_HI      (g_palette->scaleHi)
#define UI_GREY          (g_palette->grey)
#define UI_DIM           (g_palette->dim)
#define UI_DIVIDER       (g_palette->divider)
#define UI_KEY_TOP       (g_palette->keyTop)
#define UI_KEY_MID       (g_palette->keyMid)
#define UI_KEY_BOT       (g_palette->keyBot)
#define UI_PRESS_TOP     (g_palette->pressTop)
#define UI_PRESS_BOT     (g_palette->pressBot)
#define UI_SPEC_LO       (g_palette->specLo)
#define UI_SPEC_MID      (g_palette->specMid)
#define UI_SPEC_HI       (g_palette->specHi)
#define UI_SPEC_BASE     (g_palette->specBase)
#define UI_SCOPE_LINE    (g_palette->scopeLine)
#define UI_POP_BG        (g_palette->popBg)
#define UI_POP_TITLE     (g_palette->popTitle)
#define UI_POP_KEY_TOP   (g_palette->popKeyTop)
#define UI_POP_KEY_BOT   (g_palette->popKeyBot)
#define UI_POP_KEY_TEXT  (g_palette->popKeyText)
#define UI_POP_EDGE      (g_palette->popEdge)
#define UI_POP_SEL       (g_palette->popSel)
#define UI_POP_SEL_EDGE  (g_palette->popSelEdge)
#define UI_ROW_SEL       (g_palette->rowSel)
#define UI_FILTER_TOP    (g_palette->filterTop)
#define UI_FILTER_BOT    (g_palette->filterBot)
#define UI_WIN_BG        (g_palette->winBg)
#define UI_WIN_EDGE      (g_palette->winEdge)
#define UI_TAB_SEL       (g_palette->tabSel)
#define UI_TAB_SEL_TEXT  (g_palette->tabSelText)
#define UI_DX_RED        (g_palette->dxRed)
#define UI_DX_BADGE      (g_palette->dxBadge)
#define UI_DX_CAPTION    (g_palette->dxCaption)
#define UI_DX_BLUE       (g_palette->dxBlue)
#define UI_DX_HI         (g_palette->dxHi)
#define UI_DX_CYAN       (g_palette->dxCyan)
#define UI_DX_BOX        (g_palette->dxBox)
#define UI_ON_FILL       (g_palette->onFill)
#define UI_CW_LED        (g_palette->cwLed)
