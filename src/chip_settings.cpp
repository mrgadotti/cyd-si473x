#include "state.h"
#include "chip_settings.h"
#include "radio.h"

const uint16_t CHIP_SETTINGS_MAGIC = 0x7501;
const uint16_t MAX_ANTENNA_CAPACITOR = 6143;

static_assert(EEPROM_CHIP_OFFSET >= EEPROM_TOUCH_OFFSET + sizeof(TouchCalibration) and
              EEPROM_CHIP_OFFSET + sizeof(ChipSettings) <= EEPROM_MEMORY_OFFSET, "chip settings overlap");

ChipSettings g_chip = {CHIP_SETTINGS_MAGIC, {}};
int8_t g_selectedSetting = -1;

struct ChipInfo {
  const char *name;
  const char *format;   // of an option other than the default
  uint8_t count;        // 0: antenna capacitor
  int16_t options[9];   // options[0] is the firmware's default (AN332, or the sketch or library)
  const char *const *labels; // texts of the options, instead of format
};

static const char *const ACCEL_LABELS[] = {"MED", "HIGH", "OFF", "LOW"};
static const char *const ANT_LABELS[] = {"OFF", "FM HIGH", "FM LOW"};
const int ANT_FM_HIGH = 1;

// shortcut: going back to DEF sends the AN332 value for the Si4735; another part gets its own default at the next power up
static const ChipInfo CHIP_INFO[CS_COUNT] = {
  {"Ant. cap MW/LW", "%d",      0, {0}},
  {"Ant. cap SW",    "%d",      0, {1}}, // AN332: 1 in SW
  {"AVC max gain",   "%d dB",   9, {36, 42, 48, 60, 72, 90, 12, 24, 30}},
  {"AM line filter", "ON",      2, {0, 1}},
  {"AM soft mute",   "%d dB",   5, {16, 0, 4, 8, 12}},
  {"AM mute SNR",    "%d dB",   6, {10, 12, 16, 4, 6, 8}},
  {"FM soft mute",   "%d dB",   5, {16, 0, 4, 8, 12}},
  {"FM de-emphasis", "75 us",   2, {1, 2}},
  {"FM seek SNR",    "%d dB",   5, {5, 3, 8, 12, 1}},
  {"FM seek RSSI",   "%d dBuV", 6, {5, 25, 30, 40, 20, 10}},
  {"AM seek SNR",    "%d dB",   6, {20, 8, 12, 5, 1, 3}},
  {"AM seek RSSI",   "%d dBuV", 6, {50, 35, 25, 63, 10, 15}},
  {"MW seek step",   "%d kHz",  2, {9, 10}},
  {"FM seek step",   "%d0 kHz", 3, {10, 20, 5}}, // chip units of 10 kHz
  {"Mono",           "ON",      2, {0, 1}},
  {"Tune accel.",    "",        4, {2, 3, 0, 1}, ACCEL_LABELS}, // levels of encoderMultiplier()
  {"Ant switch",     "",        3, {0, 1, 2}, ANT_LABELS},
};

//=======================================================================================
bool isChipValueValid(int id, uint16_t value) {
  //=======================================================================================
  return CHIP_INFO[id].count ? value < CHIP_INFO[id].count : value <= MAX_ANTENNA_CAPACITOR;
}

//=======================================================================================
void loadChipSettings() {
  //=======================================================================================
  ChipSettings stored;
  EEPROM.get(EEPROM_CHIP_OFFSET, stored);
  if (stored.magic != CHIP_SETTINGS_MAGIC) return;
  for (int id = 0; id < CS_COUNT; id++) {
    uint16_t value = stored.value[id];
    g_chip.value[id] = isChipValueValid(id, value) ? value : 0;
  }
}

//=======================================================================================
void storeChipSettings() {
  //=======================================================================================
  const uint8_t *bytes = (const uint8_t *)&g_chip;
  for (unsigned int t = 0; t < sizeof(g_chip); t++)
    if (EEPROM.read(EEPROM_CHIP_OFFSET + t) != bytes[t]) EEPROM.write(EEPROM_CHIP_OFFSET + t, bytes[t]);
}

//=======================================================================================
void eraseChipSettings() {
  //=======================================================================================
  g_chip = {CHIP_SETTINGS_MAGIC, {}};
  storeChipSettings();
  EEPROM.commit();
}

//=======================================================================================
int chipOption(int id) {
  //=======================================================================================
  return CHIP_INFO[id].options[g_chip.value[id]];
}

//=======================================================================================
bool isChipSettingActive(int id) {
  //=======================================================================================
  bool isFm = g_currentMode == MODE_FM, isAm = g_currentMode == MODE_AM;
  uint8_t type = g_bands[g_bandIndex].bandType;
  switch (id) {
    case CS_CAP_MW: return !isFm and (type == MW_BAND_TYPE or type == LW_BAND_TYPE);
    case CS_CAP_SW: return !isFm and type == SW_BAND_TYPE;
    case CS_AVC:
    case CS_AM_MUTE:
    case CS_AM_MUTE_SNR: return !isFm; // AM and SSB
    case CS_LINE_FILTER:
    case CS_AM_SEEK_SNR:
    case CS_AM_SEEK_RSSI: return isAm; // no seek in SSB
    case CS_MW_SPACING: return isAm and type == MW_BAND_TYPE;
    case CS_TUNE_ACCEL:
    case CS_ANT_SWITCH: return true;
  }
  return isFm;
}

//=======================================================================================
static void sendChipSetting(int id) {
  //=======================================================================================
  if (!isChipSettingActive(id)) return; // the next power up of that mode sends it
  int value = CHIP_INFO[id].count ? chipOption(id) : g_chip.value[id] ? g_chip.value[id] : CHIP_INFO[id].options[0];
  switch (id) {
    case CS_CAP_MW:
    case CS_CAP_SW: g_si4735.setTuneFrequencyAntennaCapacitor(value); break;
    case CS_AVC: g_si4735.setAvcAmMaxGain(value); break;
    case CS_LINE_FILTER: applyBandwidth(); break; // part of the channel filter property
    case CS_AM_MUTE: g_si4735.setAmSoftMuteMaxAttenuation(value); break;
    case CS_AM_MUTE_SNR: g_si4735.setAMSoftMuteSnrThreshold(value); break;
    case CS_FM_MUTE: g_si4735.setFmSoftMuteMaxAttenuation(value); break;
    case CS_DEEMPHASIS: g_si4735.setFMDeEmphasis(value); break;
    case CS_FM_SEEK_SNR: g_si4735.setSeekFmSrnThreshold(value); break;
    case CS_FM_SEEK_RSSI: g_si4735.setSeekFmRssiThreshold(value); break;
    case CS_AM_SEEK_SNR: g_si4735.setSeekAmSrnThreshold(value); break;
    case CS_AM_SEEK_RSSI: g_si4735.setSeekAmRssiThreshold(value); break;
    case CS_FM_SPACING: g_si4735.setSeekFmSpacing(value); break;
    case CS_MONO: // 127: always mono; 49 and 30 are the chip's blend thresholds
      g_si4735.setFmBlendRssiStereoThreshold(value ? 127 : 49);
      g_si4735.setFmBLendRssiMonoThreshold(value ? 127 : 30);
      break;
    case CS_ANT_SWITCH: // GPO1 only: GPO3 is a crystal pin
      g_si4735.setGpioCtl(value != 0, 0, 0);
      if (value) g_si4735.setGpio((value == ANT_FM_HIGH) == (g_currentMode == MODE_FM), 0, 0);
      break;
  } // CS_MW_SPACING is read by the seek, CS_TUNE_ACCEL by the encoder
}

//=======================================================================================
void applyChipSettings() {
  //=======================================================================================
  if (g_currentMode == MODE_FM) g_si4735.setSeekFmLimits(g_bands[0].minimumFreq, g_bands[0].maximumFreq);
  for (int id = 0; id < CS_COUNT; id++) {
    // Defaults stay unsent, except: de-emphasis and the seek thresholds (the sketch's are not the chip's), and the
    // AM AVC gain, which the library remembers and sends again by itself
    bool isAlwaysSent = id == CS_DEEMPHASIS or (id == CS_AVC and g_currentMode == MODE_AM) or
                        (id >= CS_FM_SEEK_SNR and id <= CS_AM_SEEK_RSSI);
    if (id == CS_LINE_FILTER) continue; // applyBandwidth() did it
    if (g_chip.value[id] or isAlwaysSent) sendChipSetting(id);
  }
}

//=======================================================================================
void changeChipSetting(int id) {
  //=======================================================================================
  if (!CHIP_INFO[id].count) {
    g_selectedSetting = g_selectedSetting == id ? -1 : id;
    return;
  }
  g_selectedSetting = -1;
  g_chip.value[id] = (g_chip.value[id] + 1) % CHIP_INFO[id].count;
  sendChipSetting(id);
}

//=======================================================================================
void turnChipCapacitor(int steps) {
  //=======================================================================================
  int value = g_chip.value[g_selectedSetting];
  for (int i = 0; i != steps; i += steps > 0 ? 1 : -1) {
    int step = max(1, value / 32); // fine at the low end, about 200 detents over the range
    value = constrain(value + (steps > 0 ? step : -step), 0, int(MAX_ANTENNA_CAPACITOR));
  }
  g_chip.value[g_selectedSetting] = value;
  sendChipSetting(g_selectedSetting);
}

//=======================================================================================
void resetChipSettings() {
  //=======================================================================================
  g_selectedSetting = -1;
  for (int id = 0; id < CS_COUNT; id++) {
    if (id == CS_MONO or !g_chip.value[id]) continue; // MONO is a key, not a SETUP option
    g_chip.value[id] = 0;
    sendChipSetting(id);
  }
}

//=======================================================================================
const char *chipSettingName(int id) {
  //=======================================================================================
  return CHIP_INFO[id].name;
}

//=======================================================================================
void formatChipSetting(int id, char *text, size_t size) {
  //=======================================================================================
  const ChipInfo &info = CHIP_INFO[id];
  if (info.labels) strlcpy(text, info.labels[g_chip.value[id]], size);
  else if (!g_chip.value[id]) strlcpy(text, info.count ? "DEF" : "AUTO", size);
  else snprintf(text, size, info.format, info.count ? chipOption(id) : g_chip.value[id]);
}
