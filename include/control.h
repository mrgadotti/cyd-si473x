#pragma once

#include "state.h"
#include "ui_state.h"

// Takes the UI snapshot and sends it to the display if it changed: call after changing anything visible, before waiting.
void publish();
// The same, then waits (bounded) until it is drawn: for states that the next one would replace at once.
void publishShown();
// False while the display still shows another screen than the one a touch would act on.
bool isScreenShown();
#ifdef UI_TEST
void reportScreen();  // prints the "STATE ..." line of the current screen
#endif
void refreshFrequency();
void readBattery();
void updateBatteryReadout();
void runScreenSaver();
void applyScreenRotation();
void handleDigitTap();
void handleBatteryTap();
void onLightButton();
void applyBrightness();
