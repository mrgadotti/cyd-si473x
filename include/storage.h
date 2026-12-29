#pragma once

#include "state.h"

void packOptionFlags();
void unpackOptionFlags();
void packScanOptions();
void unpackScanOptions();
void saveSettings();
void saveIfDue();
void saveSoon();
bool saveMemoryBank();
void loadMemoryBank();
void loadTouchCalibration();
void saveTouchCalibration(const TouchCalibration &value);
void eraseTouchCalibration();
bool saveConfig();
void loadConfig();
void printConfig();
void loadPresets();
void sortPresets();
