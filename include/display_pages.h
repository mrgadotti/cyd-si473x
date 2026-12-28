// Shared by the screen builders of the display module (src/display.cpp, src/display_new.cpp).
#pragma once

#include <Arduino.h>
#include "ui_layout.h"
#include "ui_state.h"
#include "ui_widgets.h"

inline bool isSsbMode(uint8_t mode) { return mode == MODE_LSB || mode == MODE_USB || mode == MODE_CW; }
// Returns the unit
const char *formatFrequency(char (&text)[16], float frequency, uint8_t bandType, uint8_t mode, int bfoHz);

// NEW screen
void newScreenBuild(lv_obj_t *parent, const UiState &state);
void newScreenUpdate(const UiState &state);
// Records the signal history of its graph; call it for every render()
void newScreenSample(const UiState &state);
