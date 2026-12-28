#pragma once

#include "state.h"
#include "ui_state.h"

// Takes the UI snapshot and renders it: call after changing anything visible, before waiting.
void publish();
void refreshFrequency();
void readBattery();
void updateBatteryReadout();
void runScreenSaver();
void applyScreenRotation();
void handleDigitTap();
void handleBatteryTap();
void onLightButton();
void applyBrightness();
