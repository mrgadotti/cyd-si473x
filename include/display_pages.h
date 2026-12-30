// Shared by the screen builders of the display module (src/display.cpp, src/display_rssi.cpp, src/display_new.cpp).
#pragma once

#include <Arduino.h>
#include "cb.h"
#include "ui_layout.h"
#include "ui_state.h"
#include "ui_widgets.h"

// Returns the unit
const char *formatFrequency(char (&text)[16], float frequency, uint8_t bandType, uint8_t mode, int bfoHz);
UiFilter filterShape(const UiState &state);
void formatBandwidth(char (&text)[12], const UiState &state);
void formatAttenuator(char (&text)[12], const UiState &state);
// The step of the knob with its unit; kilo: the text for kHz
void formatStep(char (&text)[12], const UiState &state, const char *kilo);
// The active VFO readout and its unit: the channel number and "CH" while CB is on
const char *formatReadout(char (&text)[16], const UiState &state);
// "RCL 7.100", or "" with nothing to recall
void formatRecall(char (&text)[24], const UiState &state);
// Underline of the SSB digit the encoder steps, under a frequency that ends at rightX
void showDigitMark(lv_obj_t *mark, const UiState &state, const char *frequency, int rightX, const lv_font_t &font);
// The ATT, AGC, WIDTH and STEP boxes of the NEW, RSSI and FM screens
void statusBoxesBuild(lv_obj_t *parent, lv_obj_t *(&value)[4], int y, int width);
void statusBoxesUpdate(lv_obj_t *(&value)[4], const UiState &state);
// Keys of a layout in the dark page style
void pageKeys(lv_obj_t *parent, const UiState &state, uint8_t layout);
// Value of the setting the encoder is on (state.adjust); returns its name
const char *formatAdjust(char (&value)[12], const UiState &state);
// Shows that setting in the popup, or hides it
void showAdjust(UiPopup &popup, const UiState &state);

// RSSI screen
// The full width needle S-meter of the RSSI and NEW screens: 74 px high at the top
void largeMeter(lv_obj_t *parent, UiNeedle &meter, bool vertical);
void rssiScreenBuild(lv_obj_t *parent, const UiState &state);
void rssiScreenUpdate(const UiState &state);
// Records the signal history of its graph; call it for every render()
void rssiScreenSample(const UiState &state);

// FM screen: the RSSI screen with the RDS readouts in place of the S-meter (src/display_fm.cpp)
struct RdsPanel {
  lv_obj_t *name, *sync, *stereo, *text, *programType, *pi, *clock, *date;
};
void fmPanelBuild(lv_obj_t *parent, RdsPanel &panel, bool vertical);
void fmPanelUpdate(RdsPanel &panel, const UiState &state);

// The frequency in its large cells
lv_obj_t *frequencyLabel(lv_obj_t *parent, int x, int rightX, int baseline);
// Writes pixels straight to the panel: the waterfall
void displayPushRow(int x, int y, int width, const uint16_t *pixels);
// DIGI and CW screens (src/display_digi.cpp)
void digiScreenBuild(lv_obj_t *parent, const UiState &state);
void digiScreenUpdate(lv_obj_t *parent, const UiState &state);
void digiScreenPushWaterfall(const UiState &state, bool isRepainted);  // after LVGL has drawn
// NEW screen
void newScreenBuild(lv_obj_t *parent, const UiState &state);
void newScreenUpdate(lv_obj_t *parent, const UiState &state);
