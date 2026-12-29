#pragma once

#include "state.h"

void packOptionFlags();
void unpackOptionFlags();
void packScanOptions();
void unpackScanOptions();
void writeChanged(int offset, const void *data, size_t size); // into the EEPROM buffer: the caller commits
void packSettings();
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
