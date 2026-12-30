#ifdef BOARD_ORIGINAL
#include <WiFi.h>
#endif
#include "control.h"
#include "chip_settings.h"
#include "display.h"
#include "input.h"
#include "net.h"
#include "netclock.h"
#include "digi.h"
#include "radio.h"
#include "web_radio.h"
#include "ui_buttons.h"
#include "ui_theme.h"
#include "ui_memo.h"
#include "ui_scan.h"
#include "battery.h"

const uint32_t SHOWN_WAIT_MS = 500;  // a full repaint is well below this
const uint32_t SCREEN_WAIT_MS = 1000; // a stuck display must not lock the input for good

static UiState sent;  // the last snapshot handed to the display
static uint32_t screenChangedMs;
static uint32_t batteryReadMs;  // 0: read at the next chance

//=======================================================================================
static void copyTrimmed(char *to, size_t size, const char *from) {
  //=======================================================================================
  strlcpy(to, from, size);
  for (int i = strlen(to) - 1; i >= 0 && to[i] == ' '; i--) to[i] = 0;
}

//=======================================================================================
static uint8_t currentLayout(const UiState &s) {
  //=======================================================================================
  switch (s.screen) {
    case SCREEN_MAIN: return LAYOUT_MAIN_PAGE;
    case SCREEN_SECOND: return LAYOUT_SECOND_PAGE;
    case SCREEN_THIRD: return LAYOUT_THIRD_PAGE;
    case SCREEN_RSSI: return LAYOUT_RSSI;
    case SCREEN_FM: return LAYOUT_RSSI;  // the same keys
    case SCREEN_NEW: return g_isNewSecondPage ? LAYOUT_NEW2 : LAYOUT_NEW;
    case SCREEN_DIGI: return LAYOUT_DIGI;
    case SCREEN_CW: return LAYOUT_CW;
    case SCREEN_KEYPAD: return LAYOUT_KEYPAD;
    case SCREEN_MEMORY: return LAYOUT_MEMORY;
    case SCREEN_SETUP: return LAYOUT_SETUP;
    case SCREEN_SCOPE: return LAYOUT_SCAN;
    case SCREEN_BFO: return LAYOUT_BFO;
    case SCREEN_LIST: break;
    default: return LAYOUT_MAIN_PAGE; // no keys
  }
  if (g_isHamBandListShown) return LAYOUT_HAM_BANDS;
  if (g_isBandListShown) return LAYOUT_BANDS;
  if (g_isModeListShown) return LAYOUT_MODES;
  if (g_isBandwidthListShown) return g_currentMode == MODE_AM ? LAYOUT_BANDWIDTH_AM : g_currentMode == MODE_FM ? LAYOUT_BANDWIDTH_FM : LAYOUT_BANDWIDTH_SSB;
  return g_currentMode == MODE_AM ? LAYOUT_STEP_AM : LAYOUT_STEP_FM;
}

//=======================================================================================
static uint8_t currentScreen() {
  //=======================================================================================
  if (g_isSplashShown) return SCREEN_SPLASH;
  if (g_isScreenSaverActive) return SCREEN_SAVER;
  if (g_isInfoShown) return SCREEN_INFO;
  if (g_calibrationStep >= 0) return SCREEN_CALIBRATE;
  if (g_isKeyboardShown) return SCREEN_KEYBOARD;
  if (g_isSetupShown or g_dialog) return SCREEN_SETUP;
  if (g_isMemoryScreenShown) return SCREEN_MEMORY;
  if (g_isKeypadShown) return SCREEN_KEYPAD;
  if (g_isHamBandListShown or g_isBandListShown or g_isModeListShown or g_isBandwidthListShown or g_isStepListShown) return SCREEN_LIST;
  if (g_isScanShown) return SCREEN_SCOPE;
  if (g_isBfoActive) return SCREEN_BFO;
  if (g_isNewShown) return SCREEN_NEW;
  if (g_isRssiShown) return SCREEN_RSSI;
  if (g_isFmRdsShown) return SCREEN_FM;
  if (g_digiScreen) return g_digiScreen;
  if (g_isThirdPageShown) return SCREEN_THIRD;
  return g_isSecondPageShown ? SCREEN_SECOND : SCREEN_MAIN;
}

//=======================================================================================
static void fillKeys(UiState &s) {
  //=======================================================================================
  for (int n = 0; n <= LAST_BUTTON_INDEX; n++) {
    if (buttons[n].layout == s.layout and isButtonBlocked(s.layout, buttons[n].id)) s.blockedKeys |= 1u << buttons[n].id;
  }
  auto set = [](uint32_t &keys, int id, bool isSet) { keys |= uint32_t(isSet) << id; };
  if (s.layout == LAYOUT_MAIN_PAGE) {
    set(s.onKeys, BUTTON_MAIN_MUTE, g_isMuted);
    set(s.encoderKeys, BUTTON_MAIN_VOLUME, g_isVolumeAdjustActive);
    set(s.encoderKeys, BUTTON_MAIN_ATTENUATOR, g_isAttenuatorAdjustActive);
  }
  if (s.layout == LAYOUT_MAIN_PAGE or s.layout == LAYOUT_NEW2) {
    set(s.onKeys, BUTTON_MAIN_MODE, g_currentMode == MODE_FM and chipOption(CS_MONO));
  }
  if (s.layout == LAYOUT_SECOND_PAGE) {
    set(s.onKeys, BUTTON_PAGE2_RDS, g_isRdsEnabled);
    set(s.onKeys, BUTTON_PAGE2_FM, g_isFmPresetModeActive);
    set(s.onKeys, BUTTON_PAGE2_LOCK, g_isLocked);
    set(s.encoderKeys, BUTTON_PAGE2_SQUELCH, g_isSquelchButtonActive);
    set(s.encoderKeys, BUTTON_PAGE2_LIGHT, g_isBrightnessAdjustActive);
  }
  if (s.layout == LAYOUT_MEMORY) {
    set(s.encoderKeys, 1, g_isMemoryEditActive);
    set(s.encoderKeys, 2, g_isMemoryDeletePending);
  }
  if (s.layout == LAYOUT_RSSI) set(s.onKeys, BUTTON_RSSI_HOLD, g_isGraphHeld);
  if (s.screen == SCREEN_NEW) {
    set(s.onKeys, BUTTON_NEW_CHANNEL, isCbChannelMode());
    set(s.encoderKeys, BUTTON_MAIN_ATTENUATOR, g_isAttenuatorAdjustActive);
  }
  if (s.layout == LAYOUT_DIGI) set(s.onKeys, BUTTON_DIGI_SCROLL, !g_isEncoderScroll);
  if (s.layout == LAYOUT_CW) {
    set(s.onKeys, BUTTON_DIGI_SCROLL, g_isEncoderScroll);
    set(s.onKeys, BUTTON_CW_TONE, g_isEncoderTone);
  }
  s.pressedKey = g_pressedKey;
  s.selectedKey = -1;
  if (s.layout == LAYOUT_HAM_BANDS or s.layout == LAYOUT_BANDS) s.selectedKey = g_bandIndex;
  if (s.layout == LAYOUT_BANDWIDTH_AM) s.selectedKey = g_amBandwidthIndex;
  if (s.layout == LAYOUT_BANDWIDTH_FM) s.selectedKey = g_fmBandwidthIndex;
  if (s.layout == LAYOUT_BANDWIDTH_SSB) s.selectedKey = g_ssbBandwidthIndex;
  if (s.layout == LAYOUT_MODES) s.selectedKey = g_currentMode;
  if (s.layout == LAYOUT_STEP_AM or s.layout == LAYOUT_STEP_FM) {
    uint8_t type = g_bands[g_bandIndex].bandType;
    s.selectedKey = (type == MW_BAND_TYPE or type == LW_BAND_TYPE) ? g_mwStepKHz : g_currentMode == MODE_FM ? g_fmStep10KHz : g_swStepKHz;
  }
}

//=======================================================================================
static void fillRadio(UiState &s) {
  //=======================================================================================
  const Band &band = g_bands[g_bandIndex];
  s.frequency = g_currentFrequency;
  s.bandIndex = g_bandIndex;
  s.bandType = band.bandType;
  s.bandName = band.bandName;
  s.mode = g_currentMode;
  s.modeName = (g_currentMode == MODE_USB and g_isCwShiftActive) ? modeLabels[MODE_CW] : modeLabels[g_currentMode];
  s.bandwidthName = g_currentMode == MODE_AM ? amBandwidthLabels[g_amBandwidthIndex]
                    : g_currentMode == MODE_FM ? fmBandwidthLabels[g_fmBandwidthIndex]
                                               : ssbBandwidthLabels[g_ssbBandwidthIndex];
  s.isBfoActive = g_isBfoActive;
  s.isRecallPending = g_isRecallTapPending;
  s.tuneBfoHz = band.lastBfoHz - (g_isCwShiftActive ? 700 : 0);
  s.manualBfoHz = g_manualBfoHz;
  s.manualBfoStepHz = g_manualBfoStepHz;
  s.tuneDigit = g_bfoTuneDigitIndex;
  s.agcMode = g_agcMode;
  s.attenuator = g_attenuatorIndex;
  s.volume = g_volume;
  s.squelch = g_squelchThreshold;
  s.dimmerPercent = constrain(map(g_backlightDuty, g_dimmestBacklightDuty, g_brightestBacklightDuty, 0, 100), 0, 100);
  s.stepKHz10 = band.currentStep;
  s.isFmPresetMode = g_isFmPresetModeActive;
  s.isStereo = g_isStereo and !chipOption(CS_MONO); // the pilot is there even when blended to mono
  s.seek = g_seek;
  s.isRdsEnabled = g_isRdsEnabled;

  if (g_isBrightnessAdjustActive) {
    s.adjust = ADJUST_DIMMER;
    s.adjustPercent = s.dimmerPercent;
  } else if (g_isAttenuatorAdjustActive) {
    s.adjust = ADJUST_ATTENUATOR;
    int highest = g_currentMode == MODE_FM ? g_maxAttenuatorIndexFm : g_maxAttenuatorIndexAm;
    s.adjustPercent = constrain(map(g_attenuatorIndex, g_minAttenuatorIndex, highest, 0, 100), 0, 100);
  } else if (g_isSquelchAdjustActive or (s.screen == SCREEN_SECOND and g_isSquelchButtonActive)) {
    s.adjust = ADJUST_SQUELCH;
    s.adjustPercent = constrain(map(g_squelchThreshold, g_minSquelchThreshold, g_maxSquelchThreshold, 0, 100), 0, 100);
  } else if (g_isVolumeAdjustActive) {
    s.adjust = ADJUST_VOLUME;
    s.adjustPercent = constrain(map(g_volume, g_minVolume, g_maxVolume, 0, 100), 0, 100);
  }

  s.rssi = g_latestRssi;
  s.snr = g_latestSnr;
  s.meterRssi = g_rssi;
  s.isBatteryShown = g_isBatteryShown and g_batteryVolts > 0; // hidden without a valid reading
  s.isBatteryInVolts = g_isBatteryShownInVolts or g_batteryPercent == BATTERY_NO_PERCENT;
  s.batteryCentivolts = lroundf(g_batteryVolts * 100);
  s.batteryPercent = g_batteryPercent;
  s.hasRecall = g_hasRecallEntry;
  s.recallFrequency = g_recall.frequency;
  s.recallBandType = g_bands[g_recall.band].bandType;
  s.recallMode = g_recall.mode;
  s.bFrequency = g_vfoOther.frequency;
  s.bBandType = g_bands[g_vfoOther.band].bandType;
  s.bMode = g_vfoOther.mode;
  s.bBfoHz = g_vfoOther.bfoHz;
  s.bModeName = (g_vfoOther.mode == MODE_USB and g_vfoOther.isCw) ? modeLabels[MODE_CW] : modeLabels[g_vfoOther.mode];
  s.isVfoB = g_isVfoB;
  if (isCbChannelMode()) {
    // the frequency shown: in SSB the dial offset is in the BFO
    long hz = lroundf(g_currentFrequency) * 1000L - (s.mode == MODE_LSB or s.mode == MODE_USB ? s.tuneBfoHz : 0);
    int channel = hz % 1000 ? 0 : cbChannel(g_cbGrid, hz / 1000);
    s.cbChannel = channel ? channel : CB_BETWEEN;
  }
  if (g_currentMode == MODE_FM) {
    strlcpy(s.rdsName, g_rdsStationName, sizeof(s.rdsName));
    strlcpy(s.rdsText, g_rdsMessage, sizeof(s.rdsText));
    strlcpy(s.rdsClock, g_rdsTime, sizeof(s.rdsClock));
    strlcpy(s.rdsDate, g_rdsDate, sizeof(s.rdsDate));
    s.rdsPi = g_rdsPi;
    s.rdsProgramType = g_rdsProgramType;
    s.isRdsSynced = g_isRdsSynced;
  }
  if (g_isFmPresetModeActive and g_presetIndex <= g_lastPresetIndex) copyTrimmed(s.presetName, sizeof(s.presetName), g_presets[g_presetIndex].displayName);
}

//=======================================================================================
static void fillMemoryRows(UiState &s) {
  //=======================================================================================
  s.isPresetBank = g_isPresetBankShown;
  s.isMemoryEdit = g_isMemoryEditActive;
  s.isMemoryDelete = g_isMemoryDeletePending;
  s.editCursor = g_editCursorPosition;
  s.tappedRow = g_memoryTappedRow;
  int last = g_isPresetBankShown ? g_lastPresetIndex : LAST_MEMORY_SLOT;
  for (int k = 0; k < UI_MEMORY_ROWS; k++) {
    int index = g_memoryIndex + k - 1; // the current entry is the second row
    UiMemoryRow &row = s.rows[k];
    if (index < 0 or index > last) continue;
    row.number = index + 1;
    if (g_isPresetBankShown) {
      float frequency = g_presets[index].presetFrequency;
      int bandIndex = findBandIndex(frequency);
      row.frequency = frequency;
      row.isFm = bandIndex == 0;
      row.band = g_bands[bandIndex].bandName;
      row.mode = modeLabels[g_bandModes[bandIndex]];
      copyTrimmed(row.name, sizeof(row.name), g_presets[index].displayName);
    } else {
      bool isEdited = k == 1 and g_isMemoryEditActive;
      const MemorySlot &slot = g_memoryBank[index];
      uint16_t frequency = isEdited ? g_editMemoryFrequency : slot.freq;
      uint8_t bandIndex = isEdited ? g_editMemoryBand : slot.band & 0x1F;
      uint8_t mode = isEdited ? g_editMemoryMode : slot.band / 32;
      bool isEmpty = !isEdited and (frequency < 153 or frequency > 30000);
      row.isFm = mode == MODE_FM;
      row.frequency = isEmpty ? 0 : row.isFm ? frequency / 100.0f : frequency;
      row.band = g_bands[bandIndex].bandName;
      row.mode = modeLabels[mode];
      strlcpy(row.name, isEdited ? g_editMemoryLabel : slot.label, sizeof(row.name));
    }
  }
}

//=======================================================================================
static void fillSetupRows(UiState &s) {
  //=======================================================================================
  s.setupPage = g_setupPage;
  s.lastSetupPage = g_lastSetupPage;
  auto item = [&](int row, const char *name) -> char * {
    s.setup[row].name = name;
    return s.setup[row].value;
  };
  auto checkbox = [&](int row, const char *name, bool isChecked) {
    strcpy(item(row, name), isChecked ? "ON" : "OFF");
  };
  const size_t size = sizeof(s.setup[0].value);
  switch (g_setupPage) {
    case 0:
      checkbox(1, "FM start 64 MHz", g_isExtendedFmEnabled);
      checkbox(2, "Seek AM 1 kHz", g_isSeekAm1KHz);
      strcpy(item(3, "CB channels"), CB_GRID_NAMES[g_cbGrid]);
      break;
    case 1:
      checkbox(0, "RDS only FM button", !g_isRdsAlwaysOn);
      checkbox(1, "Memory in preset", g_isMemoryInPresetsEnabled);
      strcpy(item(2, "Theme"), THEME_NAMES[g_theme]);
      snprintf(item(3, "UTC offset"), size, "%+d", g_utcOffset);
      break;
    case 2:
      checkbox(0, "Screen saver", g_isScreenSaverEnabled);
      checkbox(1, "Display light off", g_isBacklightOffOnIdle);
      snprintf(item(2, "Saver time in min"), size, "%u", g_saverTimeoutMin);
      checkbox(3, "Vertical screen", g_isScreenVertical);
      break;
    case 3:
      snprintf(item(0, "Minimum span"), size, "x%d", int(1 / g_scanMinStepSetting));
      snprintf(item(1, "Maximum span"), size, "1:%d", int(g_scanMaxStepSetting));
      checkbox(2, "Auto span", g_isScanAutoScaleEnabled);
      checkbox(3, "Scope accuracy", g_isScanAccurate);
      break;
    case 4:
      strcpy(item(0, "Calibrate touch"), ">");
      checkbox(1, "Battery show", g_isBatteryShown);
      checkbox(2, "Beeper On", g_isBeeperEnabled);
      checkbox(3, "Dimmer disabled", g_isBrightnessControlDisabled);
      break;
    case WIFI_SETUP_PAGE: {
      checkbox(0, "Wi-Fi", netEnabled());
      char ssid[33];
      bool hasPassword = netSavedNetwork(ssid);
      snprintf(s.netRows[0], sizeof(s.netRows[0]), "SSID: %s", ssid[0] ? ssid : "(none)");
      snprintf(s.netRows[1], sizeof(s.netRows[1]), "Password: %s", hasPassword ? "********" : "(none)");
      item(1, "");
      item(2, "");
      if (netEnabled()) strcpy(item(3, "Status"), ">");
      if (g_dialog == DIALOG_WIFI) netDescribe(s.netLines);
      break;
    }
    case WIFI_NAME_SETUP_PAGE: {
      char name[33];
      netHostname(name);
      snprintf(s.netRows[0], sizeof(s.netRows[0]), "Address: %s.local", name);
      item(0, "");
      break;
    }
    case RESET_SETUP_PAGE:
      strcpy(item(1, "Default memories"), ">");
      strcpy(item(2, "Reset to factory"), ">");
      break;
    case BATTERY_SETUP_PAGE: {
      strcpy(item(0, "Battery type"), BATTERY_TYPE_NAMES[g_batteryType]);
      char *volts = item(1, "Set voltage"); // the reading, or why there is none
      if (isBatteryBlocked()) strcpy(volts, "WIFI ON");
      else if (g_batteryVolts > 0) snprintf(volts, size, "%.2f V", g_batteryVolts);
      else strcpy(volts, "NO ADC");
      snprintf(item(2, "Default ratio"), size, "%.3f", g_batteryRatio);
      break;
    }
    default:
      for (int r = 0; r < SETUP_ROWS; r++) {
        int id = CHIP_PAGES[g_setupPage - CHIP_FIRST_PAGE][r];
        if (id < 0) continue;
        formatChipSetting(id, item(r, chipSettingName(id)), size);
        s.setup[r].isSelected = g_selectedSetting == id;
      }
      break;
  }
}

//=======================================================================================
static void fillScan(UiState &s) {
  //=======================================================================================
  s.scanOrigin = g_scanOriginFrequency;
  s.scanStepPerColumn = g_scanStepPerColumn;
  s.scanOffsetColumns = g_scanOffsetColumns;
  s.scanPixelsPerDbuv = g_scanRssiPixelsPerDbuv;
  s.scanCursor = int(g_scanCursorColumn);
  s.scanBandStart = g_scanBandStartColumn;
  s.scanBandEnd = g_scanBandEndColumn;
  if (g_isScanPaused) {
    s.scanRssi = g_latestRssi;
    s.scanSnr = g_latestSnr;
  } else if (s.scanCursor >= 0 and s.scanCursor < 320) {
    s.scanRssi = lroundf((scanBaseY(g_isScreenVertical) - g_scanRssiY[s.scanCursor]) / g_scanRssiPixelsPerDbuv);
    s.scanSnr = g_scanSnr[s.scanCursor];
  }
}

//=======================================================================================
static void fillDigi(UiState &s) {
  //=======================================================================================
  s.digiMode = g_digiMode;
  s.digiStatus = digiStatus();
  s.cwWpm = digiCwWpm();
  s.cwKey = digiCwKey();
  s.cwToneHz = digiCwTone();
  s.isDigiDemo = g_si4735.isDemo;
  s.isEncoderScroll = g_isEncoderScroll;
  s.digiScroll = g_digiScroll;
  s.digiEnd = g_digiEnd;
  if (clockIsSet()) {
    time_t now = time(nullptr);
    strftime(s.utcClock, sizeof(s.utcClock), "%H:%M:%S", gmtime(&now));
  }
}

//=======================================================================================
void publish() {
  //=======================================================================================
#ifdef UI_TEST
  configASSERT(xPortGetCoreID() == 1); // I2C and the radio state belong to this core
#endif
  // the FM screen is for FM only: a band change from any source (tap, encoder, memory, web) takes it away
  if (g_isFmRdsShown and g_currentMode != MODE_FM) {
    g_isFmRdsShown = false;
    showMainPage();
  }
  static UiState s;
  memset(&s, 0, sizeof(s)); // padding too, so that snapshots compare byte for byte
  s.screen = currentScreen();
  s.layout = currentLayout(s);
  s.dialog = g_dialog;
  s.isVertical = g_isScreenVertical and s.screen != SCREEN_CALIBRATE;
  s.theme = g_theme;
  s.calibrationStep = max<int>(g_calibrationStep, 0);
  s.repaintSeq = g_repaintSeq;
  fillKeys(s);
  fillRadio(s);
  if (clockIsSet()) {
    time_t local = time(nullptr) + g_utcOffset * 3600;
    strftime(s.clock, sizeof(s.clock), "%H:%M", gmtime(&local));
  }
  s.splash = g_splash;
  s.chipAddress = g_chipAddress;
  s.tappedRow = -1;
  if (s.screen == SCREEN_KEYPAD) {
    s.keypadEntry = g_keypadEntry;
    s.keypadFraction = g_keypadFraction;
    s.keypadDivisor = g_keypadDecimalDivisor;
    s.hasDecimalPoint = g_hasDecimalPoint;
    s.isKeypadRejected = g_isKeypadRejected;
  }
  if (s.screen == SCREEN_MEMORY) fillMemoryRows(s);
  if (s.screen == SCREEN_SETUP) fillSetupRows(s);
  if (s.screen == SCREEN_SCOPE) fillScan(s);
  if (s.screen == SCREEN_DIGI or s.screen == SCREEN_CW) fillDigi(s);
  s.rssiSpan = g_rssiSpan;
  s.isNeedleSlow = g_isNeedleSlow;
  s.isGraphHeld = g_isGraphHeld;
  if (s.screen == SCREEN_SAVER) {
    s.frequency = g_saverFrequency;
    s.isSaverBlank = !g_isScreenSaverEnabled;
  }
  if (s.screen == SCREEN_INFO) {
    s.rssi = g_info.rssi;
    s.snr = g_info.snr;
    s.isStereo = g_info.isStereo;
    s.lnaGain = g_info.lnaGain;
    s.volume = g_info.volume;
    s.isAgcEnabled = g_info.isAgcEnabled;
    s.avcMaxGain = g_info.avcMaxGain;
    s.antennaCapacitor = g_info.antennaCapacitor;
    s.preferredModeName = modeLabels[g_bands[g_bandIndex].preferredMode];
    s.ssbBandwidthName = ssbBandwidthLabels[g_ssbBandwidthIndex];
    s.amBandwidthName = amBandwidthLabels[g_amBandwidthIndex];
    s.fmBandwidthName = fmBandwidthLabels[g_fmBandwidthIndex];
    s.mwStepKHz = g_mwStepKHz;
    s.swStepKHz = g_swStepKHz;
    s.fmStep10KHz = g_fmStep10KHz;
    s.eepromSize = EEPROM_SIZE;
    s.eepromFree = EEPROM_SIZE - EEPROM_SETTINGS_OFFSET - sizeof(g_memoryBank) - sizeof(g_settings);
    s.settingsSize = sizeof(g_settings);
    s.settingsOffset = EEPROM_SETTINGS_OFFSET;
    s.memorySize = sizeof(g_memoryBank);
    s.memoryOffset = EEPROM_MEMORY_OFFSET;
  }
  // setup pages and the preset bank change what a tap does without changing the layout
  static uint32_t lastScreen, screenSeq;
  uint32_t screen = s.screen | s.layout << 5 | s.dialog << 13 | s.isVertical << 16 | s.setupPage << 17 | uint32_t(s.isPresetBank) << 22;
  if (!screenSeq or screen != lastScreen) {
    lastScreen = screen;
    screenSeq++;
    screenChangedMs = millis();
  }
  s.screenSeq = screenSeq;
  s.seq = sent.seq;
  if (!memcmp(&s, &sent, sizeof(s))) return;
  s.seq++;
  memcpy(&sent, &s, sizeof(s));
  displaySend(sent);
}

#ifdef UI_TEST
//=======================================================================================
void reportScreen() {
  //=======================================================================================
  publish();
  Serial.printf("STATE screen=%u page=%u dialog=%u vertical=%u\n", sent.screen, sent.setupPage, sent.dialog, sent.isVertical);
}
#endif

//=======================================================================================
void publishShown() {
  //=======================================================================================
  publish();
  for (uint32_t startMs = millis(); g_shownSeq != sent.seq and millis() - startMs < SHOWN_WAIT_MS;) delay(1);
}

//=======================================================================================
bool isScreenShown() {
  //=======================================================================================
  return g_shownScreenSeq == sent.screenSeq or millis() - screenChangedMs > SCREEN_WAIT_MS;
}

//=======================================================================================
void refreshFrequency() {
  //=======================================================================================
  g_currentFrequency = g_si4735.getFrequency();
}

//=======================================================================================
bool isBatteryBlocked() {
  //=======================================================================================
#ifdef BOARD_ORIGINAL
  return netEnabled() or WiFi.getMode() != WIFI_MODE_NULL; // the pin is on ADC2, which belongs to Wi-Fi
#else
  return false;
#endif
}

//=======================================================================================
int readBatteryPinMv() {
  //=======================================================================================
  if (isBatteryBlocked()) return 0;
  uint32_t sum = 0;
  for (int i = 0; i < 16; i++) sum += analogReadMilliVolts(PIN_BATTERY_ADC); // calibrated by the chip's eFuse
  return sum / 16;
}

//=======================================================================================
void readBattery() {
  //=======================================================================================
  if (g_digiScreen) return; // the audio sampler owns ADC1
  int pinMv = readBatteryPinMv();
  int mv = pinMv >= BATTERY_PIN_MIN_MV ? lroundf(pinMv * g_batteryRatio) : 0;
  g_batteryVolts = mv / 1000.0f;
  g_batteryPercent = batteryPercent(g_batteryType, mv);
  batteryReadMs = millis();
}

//=======================================================================================
void updateBatteryReadout() { //battery info
  //=======================================================================================
  if (g_digiScreen) return;
  if (isBatteryBlocked()) { // no stale value, and a reading as soon as Wi-Fi is off
    g_batteryVolts = 0;
    batteryReadMs = 0;
    return;
  }
  if (batteryReadMs and millis() - batteryReadMs < 30000) return;
  readBattery();
  if (g_isBatteryShown and g_batteryVolts > 0 and g_batteryPercent < 5) errorBeep();
}

//=======================================================================================
void runScreenSaver() {
  //=======================================================================================
  if (g_isBacklightOffOnIdle) {
    if (g_isBrightnessControlDisabled) ledcWrite(PIN_BACKLIGHT, 256); else ledcWrite(PIN_BACKLIGHT, g_dimmestBacklightDuty);
  }
  g_isScreenSaverActive = true;
  if (g_isScreenSaverEnabled) {
    g_seek = SEEK_NONE;
    g_isBrightnessAdjustActive = false;
    g_isAttenuatorAdjustActive = false;
    refreshFrequency();
    g_saverFrequency = g_currentFrequency;
    if (g_isScanShown) g_saverFrequency = g_scanOriginFrequency + int((g_scanCursorColumn - 159 + (g_isScreenVertical * 40) + g_scanOffsetColumns) * g_scanStepPerColumn);
    else if (isSsbMode(g_currentMode)) g_saverFrequency -= int(g_bfoHz / 1000);
  }
//WAIT activity
  while ((g_isScreenTouched == false) and (g_encoderSteps == 0) and (!isEncoderPressed()) and !webHasChange()) {  // wait loop
    webPoll(WEB_DEFER); // a change from the web wakes the screen, then loop() runs it
    g_isScreenTouched = readTouch(&g_touchX, &g_touchY);
    publish();
    if (g_isScanShown and !g_isScanPaused) advanceScan();
    updateSquelch();
  }
//activity
  g_isScreenSaverActive = false;
  if (g_isScreenTouched) ignoreTouchUntilReleased();  // the touch that woke the screen must not also press
  g_isScreenTouched = false;
  g_touchX = g_touchY = 0;
  g_encoderSteps = 0;  // the turn that woke the screen must not also tune
  if (g_isBacklightOffOnIdle) {
    if (g_isBrightnessControlDisabled) ledcWrite(PIN_BACKLIGHT, 0); else ledcWrite(PIN_BACKLIGHT, g_backlightDuty);
  }
  if (g_isScanShown and !g_isStepListShown) tuneScanCursor();
  else refreshFrequency();
  publish();
  g_lastActivityMs = millis();
}

//=======================================================================================
void applyScreenRotation() {
  //=======================================================================================
  g_touch.setRotation(g_isScreenVertical ? 0 : 1); // same numbering as the display
}

//=======================================================================================
void handleDigitTap() {
  //=======================================================================================
// digit selection
  if (!isSsbMode(g_currentMode)) return;
  for (int n = 0; n < DIGIT_BOX_COUNT; n++) {
    if (!digitZone(n, g_isScreenVertical).contains(g_touchX, g_touchY)) continue;
    beep(1, 0);
    delay(200);
    if (g_isBfoActive == false) {
      g_bfoTuneDigitIndex = n;
      if (g_bfoTuneDigitIndex == 0)  g_bfoTuneStepHz = 1000;
      if (g_bfoTuneDigitIndex == 1)  g_bfoTuneStepHz = 100;
      if (g_bfoTuneDigitIndex == 2)  g_bfoTuneStepHz = 10;
    }
    refreshFrequency();
    publish();
    g_touchX = g_touchY = 0;
  }
}

//=======================================================================================
void handleBatteryTap() {
  //=======================================================================================
// battery selection
  if (g_isBatteryShown and g_batteryVolts > 0 and batteryZone(g_isScreenVertical).contains(g_touchX, g_touchY)) {
    beep(1, 0);
    delay(200);
    g_isBatteryShownInVolts = !g_isBatteryShownInVolts;
  }
}

//=======================================================================================
void onLightButton() {
  //=======================================================================================
  if (g_isBrightnessControlDisabled) {
    errorBeep();
  } else {
    if (g_isBrightnessAdjustActive == false)  {
      g_isBrightnessAdjustActive = true;
      if (g_isBfoActive) g_isBfoActive = false;
      g_previousBacklightDuty = g_backlightDuty;
    } else {
      g_isBrightnessAdjustActive = false;
    }
  }
}

//=======================================================================================
void applyBrightness() {
  //=======================================================================================
  if (g_backlightDuty < g_brightestBacklightDuty) g_backlightDuty = g_brightestBacklightDuty;
  if (g_backlightDuty > g_dimmestBacklightDuty) g_backlightDuty = g_dimmestBacklightDuty;
  g_previousBacklightDuty = g_backlightDuty;
  ledcWrite(PIN_BACKLIGHT, g_backlightDuty);
}
