#pragma once

// Control side of the DIGI and CW screens (loopTask).

#include "state.h"

void openDigiScreen(uint8_t screen);  // SCREEN_DIGI or SCREEN_CW
void handleDigiScreen();              // a touch on either
