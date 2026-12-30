#pragma once

// Screen geometry, shared by the hit tests and the renderer.

#include <stdint.h>
#include <string.h>
#include "config.h"

struct ButtonDef {
  uint8_t     id;
  uint8_t     layout;
  const char *caption;
  int16_t     xPortrait;
  int16_t     yPortrait;
  int16_t     xLandscape;
  int16_t     yLandscape;
};

struct UiRect {
  int16_t x, y, w, h;
  bool contains(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

//buttons: {number, layer, name, x vert, y vert, x hori, y hori}
inline constexpr ButtonDef buttons[] = {
  {0,   LAYOUT_MAIN_PAGE,   "HAM",      0,  144,    0,  152},
  {1,   LAYOUT_MAIN_PAGE,   "BFO",      0,  188,    0,  196},
  {2,   LAYOUT_MAIN_PAGE,   "FREQ",   160,  144,  160,  152},
  {3,   LAYOUT_MAIN_PAGE,   "AGC",      0,  232,   80,  108},
  {4,   LAYOUT_MAIN_PAGE,   "MUTE",     0,  276,   80,  196},
  {5,   LAYOUT_MAIN_PAGE,   "AF",      80,  276,  160,  196},
  {6,   LAYOUT_MAIN_PAGE,   "MODE",   160,  232,  240,  152},
  {7,   LAYOUT_MAIN_PAGE,   "WIDTH",  160,  188,  160,  108},
  {8,   LAYOUT_MAIN_PAGE,   "STEP",    80,  188,  240,  108},
  {9,   LAYOUT_MAIN_PAGE,   "BAND",    80,  144,   80,  152},
  {10,  LAYOUT_MAIN_PAGE,   "ATT",     80,  232,    0,  108},
  {11,  LAYOUT_MAIN_PAGE,   "NEXT",   160,  276,  240,  196},

  {0,   LAYOUT_SECOND_PAGE, "UP >>",    0,  144,    0,  152},
  {1,   LAYOUT_SECOND_PAGE, "<< DOWN",  0,  188,    0,  196},
  {2,   LAYOUT_SECOND_PAGE, "INFO",   160,  232,  160,  196},
  {3,   LAYOUT_SECOND_PAGE, "RDS",      0,  232,    0,  108},
  {4,   LAYOUT_SECOND_PAGE, "FM",       0,  276,   80,  108},
  {5,   LAYOUT_SECOND_PAGE, "M-LIST",  80,  276,  160,  152},
  {6,   LAYOUT_SECOND_PAGE, "DIMMER",  80,  188,  240,  108},
  {7,   LAYOUT_SECOND_PAGE, "SETUP",  160,  144,  240,  152},
  {8,   LAYOUT_SECOND_PAGE, "SQL",    160,  188,  160,  108},
  {9,   LAYOUT_SECOND_PAGE, "SCOPE",   80,  144,   80,  152},
  {10,  LAYOUT_SECOND_PAGE, "LOCK",    80,  232,   80,  196},
  {11,  LAYOUT_SECOND_PAGE, "NEXT",   160,  276,  240,  196},

  {1,   LAYOUT_THIRD_PAGE,  "NEW",      0,  144,    0,  152},
  {0,   LAYOUT_THIRD_PAGE,  "RSSI",    80,  144,   80,  152},
  {2,   LAYOUT_THIRD_PAGE,  "A/B",      0,  188,    0,  196},
  {3,   LAYOUT_THIRD_PAGE,  "A=B",     80,  188,   80,  196},
  {5,   LAYOUT_THIRD_PAGE,  "FM RDS", 160,  188,  160,  196},
  {4,   LAYOUT_THIRD_PAGE,  "SLEEP",  160,  144,  160,  152},
  {6,   LAYOUT_THIRD_PAGE,  "DIGI",     0,  232,    0,  108},
  {7,   LAYOUT_THIRD_PAGE,  "CW",      80,  232,   80,  108},
  {11,  LAYOUT_THIRD_PAGE,  "BACK",   160,  276,  240,  196},

  {0,   LAYOUT_RSSI,         "SPAN",     0,  288,    0,  208},
  {1,   LAYOUT_RSSI,         "SPEED",   60,  288,   80,  208},
  {2,   LAYOUT_RSSI,         "HOLD",   120,  288,  160,  208},
  {3,   LAYOUT_RSSI,         "BACK",   180,  288,  240,  208},

  {12,  LAYOUT_NEW,         "A/B",      0,  232,    0,  174},
  {13,  LAYOUT_NEW,         "A=B",     60,  232,   80,  174},
  {14,  LAYOUT_NEW,         "CB",     120,  232,  160,  174},
  {2,   LAYOUT_NEW,         "FREQ",   180,  232,  240,  174},
  {0,   LAYOUT_NEW,         "HAM",      0,  276,    0,  207},
  {9,   LAYOUT_NEW,         "BAND",    60,  276,   80,  207},
  {15,  LAYOUT_NEW,         "NEXT",   120,  276,  160,  207},
  {11,  LAYOUT_NEW,         "BACK",   180,  276,  240,  207},

  {6,   LAYOUT_NEW2,        "MODE",     0,  232,    0,  174},
  {7,   LAYOUT_NEW2,        "WIDTH",   60,  232,   80,  174},
  {8,   LAYOUT_NEW2,        "STEP",   120,  232,  160,  174},
  {1,   LAYOUT_NEW2,        "BFO",    180,  232,  240,  174},
  {10,  LAYOUT_NEW2,        "ATT",      0,  276,    0,  207},
  {3,   LAYOUT_NEW2,        "AGC",     60,  276,   80,  207},
  {15,  LAYOUT_NEW2,        "NEXT",   120,  276,  160,  207},
  {11,  LAYOUT_NEW2,        "BACK",   180,  276,  240,  207},

  {0,   LAYOUT_DIGI,        "FT8/FT4",  0,  288,    0,  208},
  {1,   LAYOUT_DIGI,        "TUNE",    60,  288,   80,  208},
  {2,   LAYOUT_DIGI,        "CLR",    120,  288,  160,  208},
  {3,   LAYOUT_DIGI,        "BACK",   180,  288,  240,  208},

  {1,   LAYOUT_CW,          "SCROLL",   0,  288,    0,  208},
  {4,   LAYOUT_CW,          "TONE",    60,  288,   80,  208},
  {2,   LAYOUT_CW,          "CLR",    120,  288,  160,  208},
  {3,   LAYOUT_CW,          "BACK",   180,  288,  240,  208},

  {3,   LAYOUT_HAM_BANDS,   "NDB",      0,   80,   40,   80},
  {4,   LAYOUT_HAM_BANDS,   "630M",     0,  120,   40,  120},
  {5,   LAYOUT_HAM_BANDS,   "160M",     0,  160,   40,  160},
  {8,   LAYOUT_HAM_BANDS,   "80M",      0,  200,   40,  200},
  {10,  LAYOUT_HAM_BANDS,   "60M",     80,   80,  120,   80},
  {12,  LAYOUT_HAM_BANDS,   "40M",     80,  120,  120,  120},
  {15,  LAYOUT_HAM_BANDS,   "30M",     80,  160,  120,  160},
  {18,  LAYOUT_HAM_BANDS,   "20M",     80,  200,  120,  200},
  {21,  LAYOUT_HAM_BANDS,   "17M",    160,   80,  200,   80},
  {23,  LAYOUT_HAM_BANDS,   "15M",    160,  120,  200,  120},
  {25,  LAYOUT_HAM_BANDS,   "12M",    160,  160,  200,  160},
  {28,  LAYOUT_HAM_BANDS,   "10M",    160,  200,  200,  200},

  {0,   LAYOUT_BANDS,       "FM",       0,   80,    0,   80},
  {1,   LAYOUT_BANDS,       "LW",      80,   80,   80,   80},
  {2,   LAYOUT_BANDS,       "MW",     160,   80,  160,   80},
  {6,   LAYOUT_BANDS,       "120M",     0,  120,  240,   80},
  {7,   LAYOUT_BANDS,       "90M",     80,  120,    0,  120},
  {9,   LAYOUT_BANDS,       "75M",    160,  120,   80,  120},
  {11,  LAYOUT_BANDS,       "49M",      0,  160,  160,  120},
  {13,  LAYOUT_BANDS,       "41M",     80,  160,  240,  120},
  {14,  LAYOUT_BANDS,       "31M",    160,  160,    0,  160},
  {16,  LAYOUT_BANDS,       "25M",      0,  200,   80,  160},
  {17,  LAYOUT_BANDS,       "22M",     80,  200,  160,  160},
  {19,  LAYOUT_BANDS,       "19M",    160,  200,  240,  160},
  {20,  LAYOUT_BANDS,       "16M",      0,  240,    0,  200},
  {22,  LAYOUT_BANDS,       "15M",     80,  240,   80,  200},
  {24,  LAYOUT_BANDS,       "13M",    160,  240,  160,  200},
  {26,  LAYOUT_BANDS,       "11M",      0,  280,  240,  200},
  {27,  LAYOUT_BANDS,       "CB",      80,  280,  240,    0},
  {29,  LAYOUT_BANDS,       "GEN",    160,  280,  240,   40},

  {0,   LAYOUT_KEYPAD,      "1",        0,  160,    0,   80},
  {1,   LAYOUT_KEYPAD,      "2",       80,  160,   80,   80},
  {2,   LAYOUT_KEYPAD,      "3",      160,  160,  160,   80},
  {3,   LAYOUT_KEYPAD,      "4",        0,  200,    0,  120},
  {4,   LAYOUT_KEYPAD,      "5",       80,  200,   80,  120},
  {5,   LAYOUT_KEYPAD,      "6",      160,  200,  160,  120},
  {6,   LAYOUT_KEYPAD,      "7",        0,  240,    0,  160},
  {7,   LAYOUT_KEYPAD,      "8",       80,  240,   80,  160},
  {8,   LAYOUT_KEYPAD,      "9",      160,  240,  160,  160},
  {9,   LAYOUT_KEYPAD,      ".",       80,  280,   80,  200},
  {10,  LAYOUT_KEYPAD,      "0",        0,  280,    0,  200},
  {11,  LAYOUT_KEYPAD,      "ENT",    160,  280,  240,  120},
  {12,  LAYOUT_KEYPAD,      "DEL",    160,  120,  240,   80},
  {13,  LAYOUT_KEYPAD,      "CE",      80,  120,  160,  200},
  {14,  LAYOUT_KEYPAD,      "BACK",     0,  120,  240,  200},

  {0,   LAYOUT_BANDWIDTH_SSB, "1.2",   20,  150,  220,   94},
  {1,   LAYOUT_BANDWIDTH_SSB, "2.2",  140,  150,   20,  144},
  {2,   LAYOUT_BANDWIDTH_SSB, "3.0",   20,  200,  120,  144},
  {3,   LAYOUT_BANDWIDTH_SSB, "4.0",  140,  200,  220,  144},
  {4,   LAYOUT_BANDWIDTH_SSB, "0.5",   20,  100,   20,   94},
  {5,   LAYOUT_BANDWIDTH_SSB, "1.0",  140,  100,  120,   94},

  {0,   LAYOUT_BANDWIDTH_AM,  "6.0",   80,  250,  120,  194},
  {1,   LAYOUT_BANDWIDTH_AM,  "4.0",  140,  200,  220,  144},
  {2,   LAYOUT_BANDWIDTH_AM,  "3.0",   20,  200,  120,  144},
  {3,   LAYOUT_BANDWIDTH_AM,  "2.0",   20,  150,  220,   94},
  {4,   LAYOUT_BANDWIDTH_AM,  "1.0",   20,  100,   20,   94},
  {5,   LAYOUT_BANDWIDTH_AM,  "1.8",  140,  100,  120,   94},
  {6,   LAYOUT_BANDWIDTH_AM,  "2.5",  140,  150,   20,  144},

  {0,   LAYOUT_BANDWIDTH_FM,  "AUTO",  80,  200,  120,  194},
  {1,   LAYOUT_BANDWIDTH_FM,  "110",   20,  100,   60,   94},
  {2,   LAYOUT_BANDWIDTH_FM,  "84",   140,  100,  180,   94},
  {3,   LAYOUT_BANDWIDTH_FM,  "60",    20,  150,   60,  144},
  {4,   LAYOUT_BANDWIDTH_FM,  "40",   140,  150,  180,  144},

  {1,   LAYOUT_STEP_AM,     "1kHz",    20,  120,   60,  120},
  {5,   LAYOUT_STEP_AM,     "5kHz",   140,  120,  180,  120},
  {9,   LAYOUT_STEP_AM,     "9kHz",    20,  180,   60,  180},
  {10,  LAYOUT_STEP_AM,     "10kHz",  140,  180,  180,  180},

  {10,  LAYOUT_STEP_FM,     "100kHz",  20,  120,   60,  120},
  {1,   LAYOUT_STEP_FM,     "10kHz",  140,  120,  180,  120},

  {1,   LAYOUT_MODES,       "LSB",     20,  120,   60,  120},
  {2,   LAYOUT_MODES,       "USB",    140,  120,  180,  120},
  {3,   LAYOUT_MODES,       "AM",      20,  180,   60,  180},
  {4,   LAYOUT_MODES,       "CW-U",   140,  180,  180,  180},

  {0,   LAYOUT_SCAN,        "SPAN",     0,  280,    0,  200},
  {1,   LAYOUT_SCAN,        "STOP",    80,  280,   80,  200},
  {2,   LAYOUT_SCAN,        "STEP",     0,  240,  160,  200},
  {3,   LAYOUT_SCAN,        "BACK",   160,  280,  240,  200},
  {4,   LAYOUT_SCAN,        "",        80,  240,  320,  240},
  {4,   LAYOUT_SCAN,        "",       160,  240,  320,  240},

  {0,   LAYOUT_MEMORY,      "NAME",     0,  280,    0,  200},
  {1,   LAYOUT_MEMORY,      "STORE",   80,  240,   80,  200},
  {2,   LAYOUT_MEMORY,      "ERASE",   80,  280,  160,  200},
  {3,   LAYOUT_MEMORY,      "BACK",   160,  280,  240,  200},
  {4,   LAYOUT_MEMORY,      "",         0,  240,  320,  240},
  {4,   LAYOUT_MEMORY,      "",       160,  240,  320,  240},

  {0,   LAYOUT_SETUP,       "PREV",     0,  240,    0,  200},
  {1,   LAYOUT_SETUP,       "NEXT",     0,  280,   80,  200},
  {2,   LAYOUT_SETUP,       "RESET",  160,  240,  160,  200},
  {3,   LAYOUT_SETUP,       "BACK",   160,  280,  240,  200},
  {4,   LAYOUT_SETUP,       "",        80,  240,  320,  240},
  {4,   LAYOUT_SETUP,       "",        80,  280,  320,  240},

  {0,   LAYOUT_BFO,         "-",        0,  170,   40,  128},
  {1,   LAYOUT_BFO,         "STEP",    80,  170,  120,  128},
  {2,   LAYOUT_BFO,         "+",      160,  170,  200,  128},
  {3,   LAYOUT_BFO,         "CLOSE",   80,  210,  120,  168},

  {1,   LAYOUT_CONFIRM,     "YES",     20,  100,   60,  100},
  {0,   LAYOUT_CONFIRM,     "NO",     140,  100,  180,  100},

  {0,   LAYOUT_WIFI,        "CLOSE",   80,  174,  120,  174},

  // ids are UiTheme (include/ui_theme.h); the grid of the WIDTH window
  {0,   LAYOUT_THEME,       "YAESU",   20,  100,   20,   94},
  {1,   LAYOUT_THEME,       "ICOM",   140,  100,  120,   94},
  {2,   LAYOUT_THEME,       "LIGHT",   20,  150,  220,   94}
};
const int LAST_BUTTON_INDEX = (sizeof buttons / sizeof(ButtonDef)) - 1;

inline UiRect buttonRect(const ButtonDef &button, bool vertical) {
  UiRect r = {vertical ? button.xPortrait : button.xLandscape, vertical ? button.yPortrait : button.yLandscape, 80, 40};
  if (button.layout == LAYOUT_MAIN_PAGE || button.layout == LAYOUT_SECOND_PAGE || button.layout == LAYOUT_THIRD_PAGE) r.h = 44;
  if (button.layout == LAYOUT_RSSI) { r.w = vertical ? 60 : 80; r.h = 32; }  // soft keys, a buttonmatrix
  if (button.layout == LAYOUT_NEW || button.layout == LAYOUT_NEW2) { r.w = vertical ? 60 : 80; r.h = vertical ? 44 : 33; }
  if (button.layout == LAYOUT_DIGI || button.layout == LAYOUT_CW) { r.w = vertical ? 60 : 80; r.h = 32; }  // soft keys
  if (button.layout == LAYOUT_KEYPAD && !vertical && !strcmp(button.caption, "ENT")) r.h = 80;
  return r;
}

// Tap on the header of a list: close
const UiRect HEADER_ZONE = {21, 21, 199, 39};
// Same on the scope, ending above its readout boxes
const UiRect SCOPE_HEADER_ZONE = {21, 21, 199, 23};
// Double tap on the meter: swap with the recall frequency
const UiRect RECALL_ZONE = {0, 48, 236, 42};
inline UiRect batteryZone(bool vertical) { return vertical ? UiRect{0, 122, 54, 22} : UiRect{48, 0, 56, 45}; }
// SSB tuning digits of the frequency: 0 = 1 kHz, 1 = 100 Hz, 2 = 10 Hz
const int DIGIT_BOX_COUNT = 3;
inline UiRect digitZone(int digit, bool vertical) {
  static const int16_t X[DIGIT_BOX_COUNT] = {214, 255, 284};
  return {int16_t(X[digit] - (vertical ? 80 : 0)), 0, 29, 48};
}

// Memory list rows and setup rows are 40 px high and as wide as the screen
const int MEMORY_ROWS_Y = 80;
const int SETUP_ROWS_Y = 40;
const int SETUP_ROWS = 4;

// BFO dialog, over the main pages
inline UiRect bfoDialog(bool vertical) { return vertical ? UiRect{0, 70, 240, 184} : UiRect{40, 28, 240, 184}; }

// Touch calibration targets, always in landscape
const int CALIBRATION_POINTS = 4;
const int CALIBRATION_INSET = 20;
inline void calibrationTarget(int step, int &x, int &y) {
  x = step == 1 || step == 2 ? 320 - CALIBRATION_INSET : CALIBRATION_INSET;
  y = step >= 2 ? 240 - CALIBRATION_INSET : CALIBRATION_INSET;
}

// DIGI and CW screens: a line of readouts, the waterfall and its axis, the decode list under its column headings or the
// CW text, and the soft keys
const int DIGI_WATER_Y = 19, DIGI_HEAD_Y = 81, DIGI_LIST_Y = 95, DIGI_ROW_H = 10, DIGI_KEYS_H = 32;
inline int digiListRows(bool vertical) { return ((vertical ? 320 : 240) - DIGI_KEYS_H - DIGI_LIST_Y) / DIGI_ROW_H; }
inline UiRect digiListZone(bool vertical) {
  return {0, DIGI_LIST_Y, int16_t(vertical ? 240 : 320), int16_t(digiListRows(vertical) * DIGI_ROW_H)};
}
inline UiRect cwTextZone(bool vertical) {
  return {0, DIGI_HEAD_Y, int16_t(vertical ? 240 : 320), int16_t((vertical ? 320 : 240) - DIGI_KEYS_H - DIGI_HEAD_Y - 1)};
}

// Scope graph
const int SCAN_TOP_Y = 93;
inline int scanBaseY(bool vertical) { return vertical ? 229 : 189; }
