// Pure drawing widgets: everything shown comes in as a parameter. Only the task that owns TFT_eSPI may call them.
#pragma once

#include <TFT_eSPI.h>
#include "ui_theme.h"

// The frequency readout covers baseline - UI_FREQ_ASCENT .. baseline + 2
const int UI_FREQ_ASCENT = 40;
const int UI_FREQ_HEIGHT = 43;
const int UI_NO_BFO = -32768;

enum UiFont { UI_FONT_SMALL, UI_FONT_KEY };
enum UiAlign { UI_LEFT, UI_CENTER, UI_RIGHT };
enum UiKeyState { UI_KEY_NORMAL, UI_KEY_ON, UI_KEY_ENCODER, UI_KEY_PRESSED, UI_KEY_BLOCKED };
enum UiSide { UI_SIDE_LOWER, UI_SIDE_UPPER, UI_SIDE_BOTH };
enum UiRowState { UI_ROW_NORMAL, UI_ROW_CURRENT, UI_ROW_DELETE };

struct UiScopeColumn {
  int16_t height;   // signal above the base line, px
  uint8_t snr;      // dB
  bool freqLine;    // a labelled frequency falls on this column
  bool cursor;      // tuned frequency
};
struct UiScopeTick {
  int16_t x;
  const char *label;
};

// Length of the next radio text line: breaks at the last space that fits
constexpr int uiWrapLength(const char *text, int maxChars) {
  int space = 0, i = 0;
  for (; text[i] && i < maxChars; i++)
    if (text[i] == ' ') space = i;
  if (!text[i] || text[i] == ' ' || !space) return i;
  return space;
}
static_assert(uiWrapLength("ab cd", 5) == 5 && uiWrapLength("ab cd", 4) == 2 && uiWrapLength("abcdef", 4) == 4 &&
              uiWrapLength("ab cd", 2) == 2, "radio text wrap");

int uiTextWidth(const char *text, UiFont font);
// Only the letters are drawn; background is the colour they are smoothed against
void uiDrawText(TFT_eSPI &tft, int x, int baseline, const char *text, UiFont font, uint16_t color, UiAlign align = UI_LEFT,
                uint16_t background = UI_BG);
// UI_FONT_SMALL line that clears its own w px box (baseline - 11 .. baseline + 3), flicker free
void uiDrawInfo(TFT_eSPI &tft, int x, int baseline, int w, const char *text, uint16_t color);
void uiDrawRadioText(TFT_eSPI &tft, int x, int y, int charsPerLine, int lines, const char *text);

// Cells end at rightX. markFromRight: index from the right of the underlined character, -1 for none.
void uiDrawFrequency(TFT_eSPI &tft, int x, int w, int rightX, int baseline, const char *text, uint16_t color,
                     int markFromRight = -1);

// Band, mode and STEREO/MONO badges
void uiDrawBadge(TFT_eSPI &tft, int x, int y, int w, int h, const char *text, uint16_t background);
void uiDrawKnobBox(TFT_eSPI &tft, int x, int y, const char *label);
void uiDrawBattery(TFT_eSPI &tft, int x, int y, const char *text, uint16_t color);

void uiDrawSMeterScale(TFT_eSPI &tft, int x, int y);
// Returns the segments now lit; pass it back next time, or -1 right after uiDrawSMeterScale()
int uiDrawSMeter(TFT_eSPI &tft, int x, int y, int rssiDbuv, bool isVhf, int previousSegments);

// edgeKHz: filter edge from the carrier (<= 0: axis and label only, as for FM AUTO). axisKHz: half width of the axis.
void uiDrawFilterShape(TFT_eSPI &tft, int x, int y, int w, int h, float edgeKHz, float axisKHz, UiSide side, int bfoHz,
                       const char *label);

// Dark key. value == nullptr: label only, centred. Otherwise label is the orange caption.
void uiDrawKey(TFT_eSPI &tft, int x, int y, int w, int h, const char *label, const char *value = nullptr,
               UiKeyState state = UI_KEY_NORMAL);
// Light key of lists and keypad
void uiDrawPopKey(TFT_eSPI &tft, int x, int y, int w, int h, const char *label, bool selected = false);

void uiDrawTitleBar(TFT_eSPI &tft, int x, int y, int w, int h, const char *title);
// Grey panel behind light keys; title == nullptr for the keypad
void uiDrawPopup(TFT_eSPI &tft, int x, int y, int w, int h, const char *title);
void uiDrawEntryField(TFT_eSPI &tft, int x, int y, int w, int h, const char *text, const char *unit, bool outOfRange);
// 40 px row; an empty band means no badges
void uiDrawMemoryRow(TFT_eSPI &tft, int y, int w, const char *number, const char *frequency, const char *name,
                     const char *band, const char *mode, UiRowState state);

// Display-only box of the SCOPE screen, w x 36 cell
void uiDrawReadout(TFT_eSPI &tft, int x, int y, int w, const char *label, const char *value);
// Everything around the graph: GRID and SPAN texts, marker triangle, labels under the base line
void uiDrawScopeFrame(TFT_eSPI &tft, int w, int top, int base, int markerX, const char *gridText, const char *spanText,
                      const UiScopeTick *ticks, int tickCount);
// Repaints the whole graph column x from top to base
void uiDrawScopeColumn(TFT_eSPI &tft, int x, int top, int base, const UiScopeColumn &column);
