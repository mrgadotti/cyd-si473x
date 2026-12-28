#pragma once

#include "state.h"

void showStatusScreen();
void showFirmwareInformation();
void drawSetupPage();
void drawSetupCheckbox(String itemName, int pos, bool state, bool changed);
void drawSetupValue(String itemName, int pos, String state, bool changed);
void resetSetupToDefaults();
void toggleSetupItem(int pos);
void saveSetup();
int askConfirmation(String text);
void handleSetupScreen();
void openSetupScreen();
