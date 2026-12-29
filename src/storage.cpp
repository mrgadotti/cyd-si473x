#include "state.h"
#include "storage.h"
#include "chip_settings.h"

//=======================================================================================
void packOptionFlags() {
  //=======================================================================================
  g_optionFlags = 0;
  // bit 0 is reserved (was the digit backlight)
  g_optionFlags += g_isBatteryShown      * 2;
  g_optionFlags += g_isBeeperEnabled     * 8;
  g_optionFlags += g_isExtendedFmEnabled        * 16;
  g_optionFlags += g_shouldLoadDefaultMemories   * 32;
  g_optionFlags += g_isMemoryInPresetsEnabled   * 64;
  g_optionFlags += g_isScreenSaverEnabled      * 128;
  g_optionFlags += g_isScreenVertical      * 256;
  g_optionFlags += g_isBacklightOffOnIdle   * 512;
  g_optionFlags += g_isScanAccurate * 1024;
  g_optionFlags += g_isBrightnessControlDisabled * 2048;
  g_optionFlags += g_isRdsAlwaysOn    * 4096;
  g_optionFlags += g_isSeekAm1KHz * 8192;
  g_optionFlags += g_isCwShiftActive * 16384; // bfoHz is saved with the shift in it
}

//=======================================================================================
void unpackOptionFlags() {
  //=======================================================================================
  g_isBatteryShown       = bool((g_optionFlags >>  1) & 1);
  g_isBeeperEnabled      = bool((g_optionFlags >>  3) & 1);
  g_isExtendedFmEnabled         = bool((g_optionFlags >>  4) & 1);
  g_shouldLoadDefaultMemories    = bool((g_optionFlags >>  5) & 1);
  g_isMemoryInPresetsEnabled    = bool((g_optionFlags >>  6) & 1);
  g_isScreenSaverEnabled       = bool((g_optionFlags >>  7) & 1);
  g_isScreenVertical       = bool((g_optionFlags >>  8) & 1);
  g_isBacklightOffOnIdle    = bool((g_optionFlags >>  9) & 1);
  g_isScanAccurate  = bool((g_optionFlags >> 10) & 1);
  g_isBrightnessControlDisabled  = bool((g_optionFlags >> 11) & 1);
  g_isRdsAlwaysOn     = bool((g_optionFlags >> 12) & 1);
  g_isSeekAm1KHz  = bool((g_optionFlags >> 13) & 1);
  g_isCwShiftActive = bool((g_optionFlags >> 14) & 1);
}

//=======================================================================================
void packScanOptions() {
  //=======================================================================================
  g_scanScaleCode = uint8_t((g_isScanAutoScaleEnabled * 128) + (g_scanMaxStepSetting * 8) + (g_scanMinStepSetting * 8));
  if (g_scanSampleCount == 3) g_isScanAccurate = true; else g_isScanAccurate = false;
}

//=======================================================================================
void unpackScanOptions() {
  //=======================================================================================
  if (g_scanScaleCode > 128) g_isScanAutoScaleEnabled = true; else g_isScanAutoScaleEnabled = false;
  g_scanMinStepSetting = float(g_scanScaleCode & 0x07) / 8;
  g_scanMaxStepSetting = float(g_scanScaleCode & 0x78) / 8;
  if (g_isScanAccurate) g_scanSampleCount = 3; else g_scanSampleCount = 1;
}

//=======================================================================================
//=======================================================================================

//=======================================================================================
void saveSettings()  {
  //=======================================================================================
  packOptionFlags();
  packScanOptions();
  
  g_settings.bandIndex           = g_bandIndex;
  g_settings.frequency              = g_bands[g_bandIndex].currentFreq;
  g_settings.currentMode       = g_currentMode;
  g_settings.ssbBandwidthIndex          = g_ssbBandwidthIndex;
  g_settings.amBandwidthIndex           = g_amBandwidthIndex;
  g_settings.fmBandwidthIndex           = g_fmBandwidthIndex;
  g_settings.mwStepKHz           = g_mwStepKHz;
  g_settings.swStepKHz           = g_swStepKHz;
  g_settings.fmStep10KHz           = g_fmStep10KHz;
  g_settings.bfoHz        = g_bfoHz;
  g_settings.manualBfoHz    = g_manualBfoHz;
  g_settings.agcMode           = g_agcMode;
  g_settings.volume        = g_volume;
  g_settings.manualBfoStepHz    = g_manualBfoStepHz;
  g_settings.isRdsEnabled               = g_isRdsEnabled;
  g_settings.backlightDuty = g_backlightDuty;
  g_settings.attenuatorIndex    = g_attenuatorIndex;
  g_settings.bfoLwHz = g_bands[1].lastManualBfoHz;
  g_settings.bfoMwHz = g_bands[2].lastManualBfoHz;
  g_settings.bfoNdbHz = g_bands[3].lastManualBfoHz;
  g_settings.bfo630mHz = g_bands[4].lastManualBfoHz;
  g_settings.bfo160mHz = g_bands[5].lastManualBfoHz;
  g_settings.bfo120mHz = g_bands[6].lastManualBfoHz;
  g_settings.bfo90mHz = g_bands[7].lastManualBfoHz;
  g_settings.bfo80mHz = g_bands[8].lastManualBfoHz;
  g_settings.bfo75mHz = g_bands[9].lastManualBfoHz;
  g_settings.bfo60mHz = g_bands[10].lastManualBfoHz;
  g_settings.bfo49mHz = g_bands[11].lastManualBfoHz;
  g_settings.bfo40mHz = g_bands[12].lastManualBfoHz;
  g_settings.bfo41mHz = g_bands[13].lastManualBfoHz;
  g_settings.bfo31mHz = g_bands[14].lastManualBfoHz;
  g_settings.bfo30mHz = g_bands[15].lastManualBfoHz;
  g_settings.bfo25mHz = g_bands[16].lastManualBfoHz;
  g_settings.bfo22mHz = g_bands[17].lastManualBfoHz;
  g_settings.bfo20mHz = g_bands[18].lastManualBfoHz;
  g_settings.bfo19mHz = g_bands[19].lastManualBfoHz;
  g_settings.bfo16mHz = g_bands[20].lastManualBfoHz;
  g_settings.bfo17mHz = g_bands[21].lastManualBfoHz;
  g_settings.bfo14mHz = g_bands[22].lastManualBfoHz;
  g_settings.bfo15mHz = g_bands[23].lastManualBfoHz;
  g_settings.bfo13mHz = g_bands[24].lastManualBfoHz;
  g_settings.bfo12mHz = g_bands[25].lastManualBfoHz;
  g_settings.bfo11mHz = g_bands[26].lastManualBfoHz;
  g_settings.bfoCbHz  = g_bands[27].lastManualBfoHz;
  g_settings.bfo10mHz = g_bands[28].lastManualBfoHz;
  g_settings.bfoSwHz  = g_bands[29].lastManualBfoHz;
  g_settings.presetIndex = g_presetIndex;
  g_settings.saverTimeoutMin = g_saverTimeoutMin;
  g_settings.scanScaleCode = g_scanScaleCode;
  g_settings.optionFlags = g_optionFlags;
  g_settings.squelchThreshold = g_squelchThreshold;  //LWH

  for (unsigned int t = 0; t < sizeof(g_settings); t++) {
    if (EEPROM.read(EEPROM_SETTINGS_OFFSET + t) != *((char*)&g_settings + t)) {
      EEPROM.write(EEPROM_SETTINGS_OFFSET + t, *((char*)&g_settings + t));
    }
  }

  for (unsigned int t = 0; t < sizeof(g_memoryBank); t++) {
    if (EEPROM.read(EEPROM_MEMORY_OFFSET + t) != *((char*)&g_memoryBank + t)) {
      EEPROM.write(EEPROM_MEMORY_OFFSET + t, *((char*)&g_memoryBank + t));
    }
  }

  storeChipSettings();
  EEPROM.commit(); // writes flash only if something changed
}

static uint32_t saveSoonMs; // of the last saveSoon(), 0: none

//=======================================================================================
void saveSoon() { // for a value that changes with every detent: save once the knob rests
  //=======================================================================================
  saveSoonMs = millis() | 1;
}

//=======================================================================================
void saveIfDue()  {
  //=======================================================================================
  static uint32_t lastSaveMs = 0;
  bool isKnobAtRest = saveSoonMs and millis() - saveSoonMs >= SETTINGS_SETTLE_MS;
  if (!isKnobAtRest and millis() - lastSaveMs < SETTINGS_SAVE_INTERVAL_MS) return;
  if (isKnobAtRest) saveSoonMs = 0;
  lastSaveMs = millis();
  saveSettings();
}

//=======================================================================================
bool saveMemoryBank() {
  //=======================================================================================
  delay(10);
  for (unsigned int t = 0; t < sizeof(g_memoryBank); t++) {
    if (EEPROM.read(EEPROM_MEMORY_OFFSET + t) != *((char*)&g_memoryBank + t)) {
      EEPROM.write(EEPROM_MEMORY_OFFSET + t, *((char*)&g_memoryBank + t));
    }
  }
  return EEPROM.commit();
}

//=======================================================================================
void loadMemoryBank() {
  //=======================================================================================
  if (EEPROM.read(EEPROM_SETTINGS_OFFSET + 0) == g_settings.layoutMarker) {
    // a bank that was never written reads all 0xFF: keep the built-in default memories
    unsigned int blank = 0;
    while (blank < sizeof(g_memoryBank) && EEPROM.read(EEPROM_MEMORY_OFFSET + blank) == 0xFF) blank++;
    if (blank == sizeof(g_memoryBank)) return;
    for (int i = 0; i <= LAST_MEMORY_SLOT; i++) {
      MemorySlot slot;
      for (unsigned int t = 0; t < sizeof(slot); t++)
        *((char*)&slot + t) = EEPROM.read(EEPROM_MEMORY_OFFSET + i * sizeof(slot) + t);
      if ((slot.band & 0x1F) > LAST_BAND_INDEX or slot.band / 32 > MODE_CW) continue; // keeps the default
      slot.label[20] = '\0'; // older saves lack it
      g_memoryBank[i] = slot;
    }
    Serial.println("Load config done");
  }
}

//=======================================================================================
static_assert(EEPROM_TOUCH_OFFSET >= EEPROM_SETTINGS_OFFSET + sizeof(StoredSettings) and
              EEPROM_TOUCH_OFFSET + sizeof(TouchCalibration) <= EEPROM_MEMORY_OFFSET, "touch calibration overlaps");

void loadTouchCalibration() {
  //=======================================================================================
  TouchCalibration value;
  EEPROM.get(EEPROM_TOUCH_OFFSET, value);
  if (value.magic == TOUCH_CALIBRATION_MAGIC and isPlausibleSpan(value.xMin, value.xMax) and isPlausibleSpan(value.yMin, value.yMax))
    g_touch.setCalibration(value);
}

//=======================================================================================
void saveTouchCalibration(const TouchCalibration &value) {
  //=======================================================================================
  EEPROM.put(EEPROM_TOUCH_OFFSET, value);
  EEPROM.commit();
  g_touch.setCalibration(value);
}

//=======================================================================================
void eraseTouchCalibration() {
  //=======================================================================================
  EEPROM.put(EEPROM_TOUCH_OFFSET, TouchCalibration{});
  EEPROM.commit();
}

//=======================================================================================
bool saveConfig() {
  //=======================================================================================
  delay(10);
  for (unsigned int t = 0; t < sizeof(g_settings); t++) {
    if (EEPROM.read(EEPROM_SETTINGS_OFFSET + t) != *((char*)&g_settings + t)) {
      EEPROM.write(EEPROM_SETTINGS_OFFSET + t, *((char*)&g_settings + t));
    }
  }
  return EEPROM.commit();
}

//=======================================================================================
static void checkSettings(const StoredSettings &defaults)  {
  //=======================================================================================
  // values that index tables or drive the hardware
  StoredSettings &s = g_settings;
  if (s.bandIndex > LAST_BAND_INDEX) {
    s.bandIndex = defaults.bandIndex;
    s.frequency = defaults.frequency;
    s.currentMode = defaults.currentMode;
  }
  if (s.currentMode > MODE_CW) s.currentMode = g_bands[s.bandIndex].preferredMode;
  if (s.ssbBandwidthIndex > 5) s.ssbBandwidthIndex = defaults.ssbBandwidthIndex;
  if (s.amBandwidthIndex > 6) s.amBandwidthIndex = defaults.amBandwidthIndex;
  if (s.fmBandwidthIndex > 4) s.fmBandwidthIndex = defaults.fmBandwidthIndex;
  auto isAmStep = [](uint8_t step) { return step == 1 or step == 5 or step == 9 or step == 10; };
  if (!isAmStep(s.mwStepKHz)) s.mwStepKHz = defaults.mwStepKHz;
  if (!isAmStep(s.swStepKHz)) s.swStepKHz = defaults.swStepKHz;
  if (s.fmStep10KHz != 1 and s.fmStep10KHz != 10) s.fmStep10KHz = defaults.fmStep10KHz;
  if (s.attenuatorIndex < g_minAttenuatorIndex or s.attenuatorIndex > g_maxAttenuatorIndexAm) s.attenuatorIndex = defaults.attenuatorIndex;
  if (s.volume > g_maxVolume) s.volume = defaults.volume;
  if (s.backlightDuty > g_dimmestBacklightDuty) s.backlightDuty = defaults.backlightDuty;
}

//=======================================================================================
void loadConfig() {
  //=======================================================================================
  if (EEPROM.read(EEPROM_SETTINGS_OFFSET + 0) == g_settings.layoutMarker) {
    const StoredSettings defaults = g_settings;
    for (unsigned int t = 0; t < sizeof(g_settings); t++)
      *((char*)&g_settings + t) = EEPROM.read(EEPROM_SETTINGS_OFFSET + t);
    checkSettings(defaults);
    Serial.println("Load config done");
  }
}

//=======================================================================================
void printConfig() {
  //=======================================================================================
  Serial.print("Storage = ");
  Serial.println(sizeof(g_settings));
}

//=======================================================================================
void loadPresets() { //loading the preset list --------------------------------
  //=======================================================================================
  int count = 0;  
  for (int i = 0; i <= LAST_STATION_PRESET_INDEX; i++) {
    g_presets[count].presetFrequency = stationPresets[i].stationFrequency;
    g_presets[count].displayName = stationPresets[i].stationLabel;
    count++;
  }

  if (g_isMemoryInPresetsEnabled and !g_isPresetBankShown) {
    for (int i = 0; i <= LAST_MEMORY_SLOT; i++) {
      if (g_memoryBank[i].freq >= 153 and g_memoryBank[i].freq <= 30000) {
        if (g_memoryBank[i].band) g_presets[count].presetFrequency = g_memoryBank[i].freq; else g_presets[count].presetFrequency = float(g_memoryBank[i].freq) / 100;
        g_presets[count].displayName = g_memoryBank[i].label; // space padded: trimmed where it is drawn
        count++;
      }
    }
  }
  
  g_lastPresetIndex = count - 1;
}

//=======================================================================================
void sortPresets() { //sorting preset by frequency ----------------------------------------
  //=======================================================================================
  for (int i = 0; i < g_lastPresetIndex; i++) {
    for (int j = i + 1; j <= g_lastPresetIndex; j++) {
      if (g_presets[j].presetFrequency < g_presets[i].presetFrequency) {
        float frequency = g_presets[i].presetFrequency;
        char *name = g_presets[i].displayName;
        g_presets[i].presetFrequency = g_presets[j].presetFrequency;
        g_presets[i].displayName = g_presets[j].displayName;
        g_presets[j].presetFrequency = frequency;
        g_presets[j].displayName = name;
      }
    }
  }
}
