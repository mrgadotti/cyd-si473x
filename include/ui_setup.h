#pragma once

#include "state.h"

void showStatusScreen();
void calibrateTouch();
void resetSetupToDefaults();
void toggleSetupItem(int pos);
void saveSetup();
int askConfirmation(uint8_t dialog);
void handleSetupScreen();
void openSetupScreen();
