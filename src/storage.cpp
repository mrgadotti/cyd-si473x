#include <Preferences.h>
#include <nvs.h>
#include "state.h"
#include "storage.h"
#include "chip_settings.h"
#include "input.h"
#include "rest.h"
#include "uitest.h"

#ifdef UI_TEST
uint32_t g_testStorageWrites;
#endif

// the sizes of the old EEPROM layout: a struct that changes size needs a conversion, or what is stored is dropped
static_assert(BLOCKS[BLOCK_SETTINGS].size == sizeof(StoredSettings), "stored settings size");
static_assert(BLOCKS[BLOCK_TOUCH].size == sizeof(TouchCalibration), "stored touch calibration size");
static_assert(BLOCKS[BLOCK_CHIP].size == sizeof(ChipSettings), "stored chip settings size");
static_assert(BLOCKS[BLOCK_BANK].size == sizeof(g_memoryBank), "stored memory bank size");

// Never cleared, not by the factory reset either: without IMPORTED_KEY the old blob would come back
static Preferences store;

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
static bool isStored(const char *key, const void *data, size_t size)  { // read back and compared
  //=======================================================================================
  if (!store.isKey(key) or store.getBytesLength(key) != size) return false;
  uint8_t *copy = (uint8_t *)malloc(size);
  bool isSame = copy and store.getBytes(key, copy, size) == size and !memcmp(copy, data, size);
  free(copy);
  return isSame;
}

//=======================================================================================
// The old EEPROM emulation, read once. Its blob stays, so the previous firmware still finds what it had.
static bool importEeprom()  {
  //=======================================================================================
  nvs_handle_t handle;
  esp_err_t error = nvs_open("eeprom", NVS_READONLY, &handle);
  size_t length = 0;
  if (error == ESP_OK) error = nvs_get_blob(handle, "eeprom", nullptr, &length);
  if (error == ESP_ERR_NVS_NOT_FOUND) { // a new board: nothing to copy
    const uint8_t done = 1;
    return store.putBytes(IMPORTED_KEY, &done, sizeof(done)) == sizeof(done);
  }
  bool isImported = false;
  size_t size = max(length, LEGACY_EEPROM_SIZE);
  uint8_t *image = error == ESP_OK ? (uint8_t *)malloc(size) : nullptr;
  if (image) {
    memset(image, 0xFF, size); // as EEPROM.begin() filled a shorter blob
    if (nvs_get_blob(handle, "eeprom", image, &length) == ESP_OK)
      isImported = importLegacy(image, [](const char *key, const void *data, size_t size) {
        return store.putBytes(key, data, size) == size and isStored(key, data, size);
      });
    free(image);
  }
  nvs_close(handle);
  Serial.println(isImported ? F("EEPROM imported") : F("EEPROM import failed"));
  return isImported;
}

//=======================================================================================
bool storageBegin()  {
  //=======================================================================================
  return store.begin("store") and (store.isKey(IMPORTED_KEY) or importEeprom());
}

//=======================================================================================
bool loadBlock(StoredBlock block, void *data)  {
  //=======================================================================================
  const BlockInfo &info = BLOCKS[block];
  return store.isKey(info.key) and store.getBytesLength(info.key) == info.size and
         store.getBytes(info.key, data, info.size) == info.size;
}

//=======================================================================================
bool storeBlock(StoredBlock block, const void *data)  {
  //=======================================================================================
  const BlockInfo &info = BLOCKS[block];
#ifdef UI_TEST
  g_testStorageWrites += !isStored(info.key, data, info.size);
#endif
  return store.putBytes(info.key, data, info.size) == info.size; // NVS writes nothing when unchanged
}

static uint32_t retryMs;        // of the last failed save, 0: none
static TouchCalibration touch;  // not yet stored while isTouchPending
static bool isTouchPending;

//=======================================================================================
static bool checkSaved(bool isSaved)  { // a failed save is heard once and tried again by saveIfDue()
  //=======================================================================================
  if (!isSaved) {
    Serial.println(F("Save failed: NVS"));
    if (!retryMs) errorBeep();
    retryMs = millis() | 1;
  }
  return isSaved;
}

//=======================================================================================
static bool storeTouch()  {
  //=======================================================================================
  if (isTouchPending and storeBlock(BLOCK_TOUCH, &touch)) isTouchPending = false;
  return !isTouchPending;
}

//=======================================================================================
void packSettings()  { // the live values into g_settings, nothing is written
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
  int *bfo = &g_settings.bfoLwHz; // bfoLwHz..bfoSwHz: one int per band from 1
  for (int i = 1; i <= LAST_BAND_INDEX; i++) bfo[i - 1] = g_bands[i].lastManualBfoHz;
  g_settings.presetIndex = g_presetIndex;
  g_settings.saverTimeoutMin = g_saverTimeoutMin;
  g_settings.scanScaleCode = g_scanScaleCode;
  g_settings.optionFlags = g_optionFlags;
  g_settings.squelchThreshold = g_squelchThreshold;  //LWH
}

//=======================================================================================
bool saveSettings()  {
  //=======================================================================================
  packSettings();
  bool isSaved = storeBlock(BLOCK_SETTINGS, &g_settings); // & and not "and": each one is tried
  isSaved &= storeBlock(BLOCK_BANK, g_memoryBank);
  isSaved &= storeChipSettings();
  isSaved &= storeTouch();
  if (isSaved) retryMs = 0;
  return checkSaved(isSaved);
}

static uint32_t saveSoonMs; // of the last saveSoon(), 0: none

//=======================================================================================
void saveSoon() { // for a value that changes with every detent: save once the knob rests
  //=======================================================================================
  saveSoonMs = millis() | 1;
}

//=======================================================================================
static bool isSettingsChanged()  { // since the last call
  //=======================================================================================
  static uint8_t seen[sizeof(g_settings) + sizeof(g_chip)];
  uint8_t *seenChip = seen + sizeof(g_settings);
  packSettings();
  if (!memcmp(seen, &g_settings, sizeof(g_settings)) and !memcmp(seenChip, &g_chip, sizeof(g_chip))) return false;
  memcpy(seen, &g_settings, sizeof(g_settings));
  memcpy(seenChip, &g_chip, sizeof(g_chip));
  return true;
}

//=======================================================================================
void saveIfDue()  {
  //=======================================================================================
  static RestTimer rest;
  bool isDue = rest.poll(isSettingsChanged(), millis());
  if (saveSoonMs and millis() - saveSoonMs >= SETTINGS_SETTLE_MS) {
    saveSoonMs = 0;
    isDue = true;
  }
  if (retryMs and millis() - retryMs >= SETTINGS_REST_MS) isDue = true;
  if (isDue) saveSettings();
}

//=======================================================================================
bool saveMemoryBank() {
  //=======================================================================================
  return checkSaved(storeBlock(BLOCK_BANK, g_memoryBank));
}

//=======================================================================================
void loadMemoryBank() {
  //=======================================================================================
  // new, not a silent skip on failure: the defaults would later be saved over the bank
  MemorySlot *bank = new MemorySlot[LAST_MEMORY_SLOT + 1];
  if (loadBlock(BLOCK_BANK, bank)) { // never stored: keep the built-in default memories
    for (int i = 0; i <= LAST_MEMORY_SLOT; i++) {
      MemorySlot &slot = bank[i];
      if ((slot.band & 0x1F) > LAST_BAND_INDEX or slot.band / 32 > MODE_CW) continue; // keeps the default
      slot.label[20] = '\0'; // older saves lack it
      g_memoryBank[i] = slot;
    }
    Serial.println("Load config done");
  }
  delete[] bank;
}

//=======================================================================================
void loadTouchCalibration() {
  //=======================================================================================
  TouchCalibration value;
  if (loadBlock(BLOCK_TOUCH, &value) and value.magic == TOUCH_CALIBRATION_MAGIC and
      isPlausibleSpan(value.xMin, value.xMax) and isPlausibleSpan(value.yMin, value.yMax))
    g_touch.setCalibration(value);
}

//=======================================================================================
static void keepTouch(const TouchCalibration &value) {
  //=======================================================================================
  touch = value;
  isTouchPending = true;
  checkSaved(storeTouch());
}

//=======================================================================================
void saveTouchCalibration(const TouchCalibration &value) {
  //=======================================================================================
  keepTouch(value);
  g_touch.setCalibration(value);
}

//=======================================================================================
void eraseTouchCalibration() {
  //=======================================================================================
  keepTouch(TouchCalibration{});
}

//=======================================================================================
bool saveConfig() {
  //=======================================================================================
  return storeBlock(BLOCK_SETTINGS, &g_settings);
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
  StoredSettings stored;
  if (loadBlock(BLOCK_SETTINGS, &stored) and stored.layoutMarker == g_settings.layoutMarker) {
    const StoredSettings defaults = g_settings;
    g_settings = stored;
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
