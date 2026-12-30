#pragma once

// SI473x properties and later options the user can change: the chip SETUP pages and stereo/mono (MODE key in FM).
// Values apply at once and are stored in their own EEPROM block.

#include <stddef.h>
#include <stdint.h>

enum ChipSetting { // stored in this order: append only
  CS_CAP_MW, CS_CAP_SW, CS_AVC, CS_LINE_FILTER,
  CS_AM_MUTE, CS_AM_MUTE_SNR, CS_FM_MUTE, CS_DEEMPHASIS,
  CS_FM_SEEK_SNR, CS_FM_SEEK_RSSI, CS_AM_SEEK_SNR, CS_AM_SEEK_RSSI,
  CS_MW_SPACING, CS_FM_SPACING, CS_MONO, CS_TUNE_ACCEL, CS_ANT_SWITCH,
  CS_COUNT
};

struct ChipSettings {
  uint16_t magic;
  uint16_t value[CS_COUNT]; // index of the option, 0 = default; capacitors: chip value, 0 = AUTO
};
static_assert(sizeof(ChipSettings) == 36, "ChipSettings layout is stored in EEPROM");

const int CHIP_FIRST_PAGE = 5; // SETUP pages after HARDWARE
const int CHIP_PAGE_COUNT = 4;
const int WIFI_SETUP_PAGE = CHIP_FIRST_PAGE + CHIP_PAGE_COUNT;  // tools/uitest.py repeats it and the next two
const int WIFI_NAME_SETUP_PAGE = WIFI_SETUP_PAGE + 1;           // the mDNS name: the Wi-Fi page has no free row
const int RESET_SETUP_PAGE = WIFI_NAME_SETUP_PAGE + 1;           
const int BATTERY_SETUP_PAGE = RESET_SETUP_PAGE + 1;            // the last one, after it so the others keep their number
const int8_t CHIP_PAGES[CHIP_PAGE_COUNT][4] = { // rows, -1: empty
  {CS_CAP_MW, CS_CAP_SW, CS_AVC, CS_LINE_FILTER},
  {CS_AM_MUTE, CS_AM_MUTE_SNR, CS_FM_MUTE, CS_DEEMPHASIS},
  {CS_FM_SEEK_SNR, CS_FM_SEEK_RSSI, CS_AM_SEEK_SNR, CS_AM_SEEK_RSSI},
  {CS_MW_SPACING, CS_FM_SPACING, CS_TUNE_ACCEL, CS_ANT_SWITCH},
};

extern ChipSettings g_chip;
extern int8_t g_selectedSetting; // the encoder turns this one, -1: none

void loadChipSettings();
bool isChipValueValid(int id, uint16_t value);
void storeChipSettings();  // into the EEPROM buffer: the caller commits
void eraseChipSettings();
int chipOption(int id);                // the value behind the stored index
bool isChipSettingActive(int id);      // may be sent to the chip in the current band and mode
void applyChipSettings();              // after every chip power up
void changeChipSetting(int id);        // next option, or select a capacitor for the encoder
void turnChipCapacitor(int steps);
void resetChipSettings();              // the SETUP pages to their defaults
const char *chipSettingName(int id);
void formatChipSetting(int id, char *text, size_t size);
