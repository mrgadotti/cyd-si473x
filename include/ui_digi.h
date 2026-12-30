#pragma once

// Control side of the DIGI and CW screens (loopTask).

#include "state.h"

void openDigiScreen(uint8_t screen);  // SCREEN_DIGI or SCREEN_CW
void handleDigiScreen();              // a touch on either
void digiScrollBy(int rows);         // the decode list: positive goes back in time
void cwToneBy(int detents);          // the decoded tone, within the audio that passes
