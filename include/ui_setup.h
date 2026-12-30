#pragma once

#include "state.h"

void showStatusScreen();
void calibrateTouch();
void resetSetupToDefaults();
void toggleSetupItem(int pos);
int askConfirmation(uint8_t dialog);
void handleSetupScreen();
void openSetupScreen();
void forwardTouch(uint16_t x, uint16_t y);  // to the LVGL widgets that take touch
