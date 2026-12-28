#pragma once

// The display module: the only code that touches the TFT.

#include "ui_state.h"

void displayInit();
// Draws what differs from the last call; repaints everything when the screen changes. Also runs the animations.
void render(const UiState &state);
#ifdef UI_TEST
void dumpScreen();
#endif
