#pragma once

#include "state.h"
#include "legacy_eeprom.h"

void packOptionFlags();
void unpackOptionFlags();
void packScanOptions();
void unpackScanOptions();
bool storageBegin();  // the first boot imports the old EEPROM emulation; false: NVS failed, nothing may be saved
bool loadBlock(StoredBlock block, void *data);  // false: never stored, or of another size
bool storeBlock(StoredBlock block, const void *data);
void packSettings();
bool saveSettings();  // false: not all was written, saveIfDue() tries again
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
