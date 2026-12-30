#include "state.h"
#include "ui_setup.h"
#include "chip_settings.h"
#include "control.h"
#include "input.h"
#include "storage.h"
#include "radio.h"
#include "ui_buttons.h"
#include "net.h"
#include "web_radio.h"
#include "ui_theme.h"
#include "lv_input.h"
#include "web_data.h"
#include "battery.h"

//=======================================================================================
void showStatusScreen() {
  //=======================================================================================
  g_si4735.getCurrentReceivedSignalQuality();
  g_info.rssi = g_si4735.getCurrentRSSI();
  g_info.snr = g_si4735.getCurrentSNR();
  g_info.isStereo = g_si4735.getCurrentPilot() and !chipOption(CS_MONO);
  g_si4735.getAutomaticGainControl();
  g_info.lnaGain = g_si4735.getAgcGainIndex();
  g_info.volume = g_si4735.getVolume();
  g_info.isAgcEnabled = g_si4735.isAgcEnabled();
  g_info.avcMaxGain = g_si4735.getCurrentAvcAmMaxGain();
  g_info.antennaCapacitor = g_si4735.getAntennaTuningCapacitor();
  readBattery();
  g_isInfoShown = true;
  publish();

  while (g_touchX == 0 and millis() - g_lastActivityMs < 120000 and !webHasChange()) {
    readTouch(&g_touchX, &g_touchY);
    webPoll(WEB_DEFER);
  }
  g_touchX = g_touchY = 0;
  beep(1, 0);
  delay(400);
  g_encoderSteps = 0; // turns made on this screen are not applied after it
  g_lastActivityMs = millis();
  g_isInfoShown = false;
}

//=======================================================================================
// One reading of the current target: the average while the finger is down. False: cancelled or timed out.
static bool readTarget(int &rawX, int &rawY) {
  //=======================================================================================
  const uint32_t TARGET_TIMEOUT_MS = 30000;
  const int SAMPLES = 32;
  for (uint32_t startMs = millis(); millis() - startMs < TARGET_TIMEOUT_MS;) {
    publish();
    webPoll(WEB_REFUSE);
    if (g_encoderSteps != 0 or isEncoderPressed()) return false;
#ifdef UI_TEST
    uint16_t x, y;
    int ignoredX, ignoredY;
    if (readTouch(&x, &y) and !g_touch.getRaw(ignoredX, ignoredY)) return false; // an injected touch cancels
#endif
    if (!g_touch.getRaw(rawX, rawY)) continue;
    delay(50); // the first contact reads off
    long sumX = 0, sumY = 0;
    int count = 0;
    while (count < SAMPLES and g_touch.getRaw(rawX, rawY)) {
      sumX += rawX;
      sumY += rawY;
      count++;
      delay(3);
    }
    if (count < SAMPLES / 4) continue; // too brief
    rawX = sumX / count;
    rawY = sumY / count;
    beep(1, 0);
    waitForTouchRelease();
    return true;
  }
  return false;
}

//=======================================================================================
void calibrateTouch() {
  //=======================================================================================
  const int AGREEMENT = 250; // raw units between the two targets on one side
  int x[CALIBRATION_POINTS], y[CALIBRATION_POINTS];
  waitForTouchRelease();
  bool isDone = true;
  for (g_calibrationStep = 0; g_calibrationStep < CALIBRATION_POINTS; g_calibrationStep++) {
    publishShown();
    if (!readTarget(x[g_calibrationStep], y[g_calibrationStep])) {
      isDone = false;
      break;
    }
  }
  g_calibrationStep = -1;
  if (isDone) {
    // targets: top left, top right, bottom right, bottom left
    int left = (x[0] + x[3]) / 2, right = (x[1] + x[2]) / 2, top = (y[0] + y[1]) / 2, bottom = (y[2] + y[3]) / 2;
    TouchCalibration value = {TOUCH_CALIBRATION_MAGIC,
                              int16_t(touchEdge(left, right, CALIBRATION_INSET, 320, false)),
                              int16_t(touchEdge(left, right, CALIBRATION_INSET, 320, true)),
                              int16_t(touchEdge(top, bottom, CALIBRATION_INSET, 240, false)),
                              int16_t(touchEdge(top, bottom, CALIBRATION_INSET, 240, true))};
    bool isGood = abs(x[0] - x[3]) < AGREEMENT and abs(x[1] - x[2]) < AGREEMENT and abs(y[0] - y[1]) < AGREEMENT and
                  abs(y[2] - y[3]) < AGREEMENT and isPlausibleSpan(value.xMin, value.xMax) and
                  isPlausibleSpan(value.yMin, value.yMax);
    if (isGood) saveTouchCalibration(value);
    else errorBeep(); // a missed target: the old calibration stays
  }
  g_encoderSteps = 0;
  g_lastActivityMs = millis();
  g_touchX = g_touchY = 0;
}

//=======================================================================================
static void applyExtendedFm() {
  //=======================================================================================
  g_bands[0].minimumFreq = g_isExtendedFmEnabled ? 6400 : 8750;
  if (g_bandIndex) return; // applied when the FM band is entered
  applyBand();
  refreshFrequency();
}

//=======================================================================================
void resetSetupToDefaults() {
  //=======================================================================================
  if (askConfirmation(DIALOG_CLEAR) != 1) return;
  g_isExtendedFmEnabled = true;
  g_isSeekAm1KHz = false;

  g_isRdsAlwaysOn = false;
  g_isMemoryInPresetsEnabled = false;

  g_isScreenSaverEnabled = true;
  g_isBacklightOffOnIdle = false;
  g_saverTimeoutMin = 10;
  g_isScreenVertical = false;

  g_scanMinStepSetting = 0.125;
  g_scanMaxStepSetting = 8;
  g_isScanAutoScaleEnabled = true;
  g_isScanAccurate = true;
  g_scanSampleCount = 3;

  g_isBatteryShown = false;
  g_isBeeperEnabled = true;
  g_isBrightnessControlDisabled = false;

  applyScreenRotation();
  loadPresets();
  sortPresets();
  resetChipSettings();
  netSetEnabled(false);
  g_isCbOn = false;
  setCbGrid(CB_40);
  setTheme(THEME_YAESU);
  setUtcOffset(UTC_OFFSET_DEFAULT);
  applyExtendedFm();
  saveSettings();
}

//=======================================================================================
// Factory reset and default memories erase data: the next boot does it, after an OK
static void rebootToErase(uint8_t dialog) {
  //=======================================================================================
  waitForTouchRelease();
  g_touchX = g_touchY = 0; // the tap on the row must not answer the dialog
  if (askConfirmation(dialog) != 1) return;
  if (dialog == DIALOG_FACTORY) {
    g_settings.layoutMarker = 32;
    netForget();
    forgetVfos();
  } else g_shouldLoadDefaultMemories = true;
  g_dialog = DIALOG_REBOOTING;
  publishShown();
  if (saveSettings()) ESP.restart();
  g_dialog = DIALOG_NONE; // not stored (the beep): saveIfDue() tries again, the next boot then completes it
}

//=======================================================================================
// Hands a touch to LVGL until the finger leaves: a drag scrolls, a tap types
void forwardTouch(uint16_t x, uint16_t y) {
  //=======================================================================================
  uint32_t startMs = millis(), lastMs = startMs;
  do {
    uint16_t nextX, nextY;
    if (g_touch.getTouch(&nextX, &nextY)) {
      x = nextX;
      y = nextY;
      lastMs = millis();
    }
    g_pointer = POINTER_DOWN | uint32_t(x) << 16 | y;
    publish();
    delay(10);
  } while (millis() - lastMs < 50 && millis() - startMs < 20000);
  g_pointer = uint32_t(x) << 16 | y;
  delay(40);
}

//=======================================================================================
// Shows the keyboard until OK, Esc or the encoder button; true with the typed text
static bool askText(const char *title, bool isSecret, char (&text)[KEYBOARD_TEXT_SIZE], int length, bool isNumeric = false) {
  //=======================================================================================
  g_keyboardTitle = title;
  g_keyboardSecret = isSecret;
  g_keyboardNumeric = isNumeric;
  g_keyboardLength = length;
  strcpy(g_keyboardText, text);
  g_keyboardResult = 0;
  g_isKeyboardShown = true;
  publish();
  while (g_keyboardResult == 0 and millis() - g_lastActivityMs < 120000 and !isEncoderPressed()) {
    uint16_t x, y;
    if (readTouch(&x, &y)) {
      forwardTouch(x, y);
      g_lastActivityMs = millis();
    }
    webPoll(WEB_REFUSE);
    publish();
    delay(5);
  }
  bool isDone = g_keyboardResult == 1;
  if (isDone) strcpy(text, g_keyboardText);
  memset(g_keyboardText, 0, sizeof(g_keyboardText));  // it may be the password
  g_isKeyboardShown = false;
  publishShown();
  ignoreTouchUntilReleased();
  g_encoderSteps = 0;
  return isDone;
}

//=======================================================================================
static void typeWifiSetting(bool isPassword) {
  //=======================================================================================
  char text[KEYBOARD_TEXT_SIZE] = "", ssid[33];
  netSavedNetwork(ssid);
  if (!isPassword) strcpy(text, ssid);  // a stored password is never shown
  waitForTouchRelease();
  g_touchX = g_touchY = 0;
  while (askText(isPassword ? "Password (8-63, empty: open)" : "Wi-Fi name (SSID)", isPassword, text, isPassword ? 63 : 32)) {
    if (isPassword and text[0] and strlen(text) < 8) {
      errorBeep();
      continue;
    }
    netSaveNetwork(isPassword ? nullptr : text, isPassword ? text : nullptr);
    break;
  }
  memset(text, 0, sizeof(text));
}

//=======================================================================================
static void typeHostname() {
  //=======================================================================================
  char text[KEYBOARD_TEXT_SIZE] = "", current[33], name[33];
  netHostname(current);
  strcpy(text, current);
  waitForTouchRelease();
  g_touchX = g_touchY = 0;
  while (askText("Address (name.local)", false, text, 38)) {  // 32 and a typed ".local"
    if (!normalizeHostname(text, name)) {
      errorBeep();
      continue;
    }
    netSaveHostname(name);
    break;
  }
}

//=======================================================================================
// The voltage a multimeter shows on the battery now gives the ratio of the divider
static void typeBatteryVoltage() {
  //=======================================================================================
  if (readBatteryPinMv() < BATTERY_PIN_MIN_MV) { // Wi-Fi on the original radio, or nothing on the pin
    errorBeep();
    return;
  }
  char text[KEYBOARD_TEXT_SIZE] = "";
  waitForTouchRelease();
  g_touchX = g_touchY = 0;
  while (askText("Battery volts (2.5-30)", false, text, 5, true)) {
    float ratio = batteryRatio(parseBatteryMv(text), readBatteryPinMv());
    if (!ratio) {
      errorBeep();
      continue;
    }
    setBatteryRatio(ratio);
    break;
  }
  readBattery();
}

//=======================================================================================
static void showWifiStatus() {
  //=======================================================================================
  waitForTouchRelease();
  g_touchX = g_touchY = 0; // the tap on the row must not close the window
  askConfirmation(DIALOG_WIFI);
}

//=======================================================================================
void toggleSetupItem(int row) {
  //=======================================================================================
  switch (g_setupPage) {
    case 0:
      switch (row) {
        case 1:
          g_isExtendedFmEnabled = !g_isExtendedFmEnabled;
          applyExtendedFm();
          break;
        case 2:
          g_isSeekAm1KHz = !g_isSeekAm1KHz;
          break;
        case 3:
          setCbGrid((g_cbGrid + 1) % CB_GRID_COUNT);
          break;
      }
      break;
    case 1:
      switch (row) {
        case 0:
          g_isRdsAlwaysOn = !g_isRdsAlwaysOn;
          break;
        case 1:
          g_isMemoryInPresetsEnabled = !g_isMemoryInPresetsEnabled;
          loadPresets();
          sortPresets();
          break;
        case 2: {
          waitForTouchRelease();
          g_touchX = g_touchY = 0; // the tap on the row must not choose
          int theme = askConfirmation(DIALOG_THEME);
          if (theme >= 0) setTheme(theme);
          return; // kept in NVS
        }
        case 3:  // shortcut: whole hours only; step by minutes if a half-hour zone needs it
          setUtcOffset(g_utcOffset >= 14 ? -12 : g_utcOffset + 1);
          break;
      }
      break;
    case 2:
      switch (row) {
        case 0:
          g_isScreenSaverEnabled = !g_isScreenSaverEnabled;
          break;
        case 1:
          g_isBacklightOffOnIdle = !g_isBacklightOffOnIdle;
          break;
        case 2:
          g_saverTimeoutMin = g_saverTimeoutMin == 2 ? 5 : g_saverTimeoutMin == 5 ? 10 : g_saverTimeoutMin == 10 ? 30 : 2;
          break;
        case 3:
          waitForTouchRelease();
          g_touchX = g_touchY = 0; // the tap on the row must not answer the dialog
          if (askConfirmation(DIALOG_ROTATE) != 1) return;
          g_isScreenVertical = !g_isScreenVertical;
          applyScreenRotation();
          break;
      }
      break;
    case 3:
      switch (row) {
        case 0:
          g_scanMinStepSetting *= 2;
          if (g_scanMinStepSetting >= 1) g_scanMinStepSetting = 0.125;
          break;
        case 1:
          g_scanMaxStepSetting *= 2;
          if (g_scanMaxStepSetting >= 16) g_scanMaxStepSetting = 1;
          break;
        case 2:
          g_isScanAutoScaleEnabled = !g_isScanAutoScaleEnabled;
          break;
        case 3:
          g_isScanAccurate = !g_isScanAccurate;
          g_scanSampleCount = g_isScanAccurate ? 3 : 1; // packScanOptions() derives the flag from it
          break;
      }
      break;
    case 4:
      switch (row) {
        case 0:
          calibrateTouch();
          break;
        case 1:
          g_isBatteryShown = !g_isBatteryShown;
          if (g_isBatteryShown) readBattery();
          break;
        case 2:
          g_isBeeperEnabled = !g_isBeeperEnabled;
          break;
        case 3:
          g_isBrightnessControlDisabled = !g_isBrightnessControlDisabled;
          break;
      }
      break;
    case WIFI_SETUP_PAGE:
      if (row == 0) netSetEnabled(!netEnabled());
      if (row == 1) typeWifiSetting(false);
      if (row == 2) typeWifiSetting(true);
      if ((row == 0 or row == 3) and netEnabled()) showWifiStatus();
      return; // kept by the network module, not in the settings
    case WIFI_NAME_SETUP_PAGE:
      if (row == 0) typeHostname();
      return; // kept by the network module
    case RESET_SETUP_PAGE:
      if (row == 1) rebootToErase(DIALOG_MEMORIES);
      if (row == 2) rebootToErase(DIALOG_FACTORY);
      return; // nothing to save
    case BATTERY_SETUP_PAGE:
      if (row == 0) setBatteryType((g_batteryType + 1) % BATTERY_TYPE_COUNT);
      if (row == 1) typeBatteryVoltage();
      if (row == 2) setBatteryRatio(BATTERY_RATIO_DEFAULT);
      readBattery();
      return; // kept in NVS
    default: {
      int id = CHIP_PAGES[g_setupPage - CHIP_FIRST_PAGE][row];
      if (id >= 0) changeChipSetting(id);
      break;
    }
  }
  saveSettings(); // at once: the radio may be switched off next
}

//=======================================================================================
int askConfirmation(uint8_t dialog) {
  //=======================================================================================
  g_dialog = dialog;
  publish();
  int answer = -1;
  uint8_t layout = dialog == DIALOG_WIFI ? LAYOUT_WIFI : dialog == DIALOG_THEME ? LAYOUT_THEME : LAYOUT_CONFIRM;
  uint32_t shownMs = millis();
  while (answer < 0 and millis() - g_lastActivityMs < 120000) {
    if (dialog == DIALOG_WIFI and millis() - shownMs >= 250) { // its status changes by itself
      publish();
      shownMs = millis();
    }
    readTouch(&g_touchX, &g_touchY);
    webPoll(WEB_REFUSE);
    if (dialog == DIALOG_THEME and HEADER_ZONE.contains(g_touchX, g_touchY)) { // close, as the lists do
      beep(1, 0);
      waitForTouchRelease(); // the finger must not reach the row under it
      g_touchX = g_touchY = 0;
      g_lastActivityMs = millis();
      break;
    }
    answer = pressTouchedButton(layout);
  }
  if (answer >= 0) {
    g_lastActivityMs = millis();
    g_touchX = g_touchY = 0;
  }
  g_encoderSteps = 0; // turns made on the dialog are not applied after it
  g_dialog = DIALOG_NONE;
  return answer;
}

//=======================================================================================
void handleSetupScreen() {
  //=======================================================================================
        if (g_touchY > SETUP_ROWS_Y and g_touchY < SETUP_ROWS_Y + SETUP_ROWS * 40) {
          beep(1, 0);
          toggleSetupItem(int(g_touchY / 40) - 1);
          publish();
          waitForTouchRelease();
          g_touchX = g_touchY = 0; // the screen may have turned under it
        }
       //Check which button is pressed
          int n = pressTouchedButton(LAYOUT_SETUP);
          if (n >= 0) {
            if (n != 2) g_selectedSetting = -1;

            if (n == 0) { //PREV
              if (!g_setupPage) {
                errorBeep();
              } else {
                g_setupPage--;
              }
            }

            if (n == 1) { //NEXT
              if (g_setupPage == g_lastSetupPage) {
                errorBeep();
              } else {
                g_setupPage++;
              }
            }

            if (n == 2) { //RESET
              resetSetupToDefaults();
            }
            
            if (n == 3) { //BACK
              g_isSetupShown = false;
              showSecondPage();
              beep(1, 0);
            }
            saveSettings(); // a capacitor the encoder was turning
          }
}

//=======================================================================================
void openSetupScreen() {
  //=======================================================================================
            g_isSetupShown = true;
            g_setupPage = 0;
            g_selectedSetting = -1;
            
            g_isSecondPageShown = false;
            g_isSubScreenShown  = true;
}
