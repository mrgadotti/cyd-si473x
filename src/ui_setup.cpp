#include "state.h"
#include "ui_setup.h"
#include "chip_settings.h"
#include "control.h"
#include "input.h"
#include "storage.h"
#include "radio.h"
#include "ui_buttons.h"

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

  while (g_touchX == 0 and millis() - g_lastActivityMs < 120000) {
    readTouch(&g_touchX, &g_touchY);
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
    if (g_encoderSteps != 0 or digitalRead(PIN_ENCODER_SWITCH) == LOW) return false;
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
void resetSetupToDefaults() {
  //=======================================================================================
  if (askConfirmation(DIALOG_CLEAR) == 1) {
    g_pendingExtendedFm = true;
    g_pendingSeekAm1KHz = false;

    g_pendingRdsAlwaysOn = false;
    g_pendingMemoryInPresets = false;

    g_pendingScreenSaver = true;
    g_pendingBacklightOffOnIdle = false;
    g_pendingSaverTimeoutMin = 10;
    g_pendingScreenVertical = false;

    g_pendingScanMinStep = 0.125;
    g_pendingScanMaxStep = 8;
    g_pendingScanAutoScale = true;
    g_pendingScanAccurate = true;

    g_pendingBatteryShown = false;
    g_pendingBeeper = true;
    g_pendingBrightnessControlDisabled = false;
    
    g_pendingLoadDefaultMemories = false;
    g_pendingFactoryReset = false;
    resetChipSettings();
  }
}

//=======================================================================================
void toggleSetupItem(int row) {
  //=======================================================================================
  switch (g_setupPage) {
    case 0:
      switch (row) {
        case 1:
          g_pendingExtendedFm = !g_pendingExtendedFm;
          break;
        case 2:
          g_pendingSeekAm1KHz = !g_pendingSeekAm1KHz;
          break;
      }
      break;
    case 1:
      switch (row) {
        case 0:
          g_pendingRdsAlwaysOn = !g_pendingRdsAlwaysOn;
          break;
        case 1:
          g_pendingMemoryInPresets = !g_pendingMemoryInPresets;
          break;
      }
      break;
    case 2:
      switch (row) {
        case 0:
          g_pendingScreenSaver = !g_pendingScreenSaver;
          break;
        case 1:
          g_pendingBacklightOffOnIdle = !g_pendingBacklightOffOnIdle;
          break;
        case 2:
          if (g_pendingSaverTimeoutMin == 2) g_pendingSaverTimeoutMin = 5;
          else
          if (g_pendingSaverTimeoutMin == 5) g_pendingSaverTimeoutMin = 10;
          else
          if (g_pendingSaverTimeoutMin == 10) g_pendingSaverTimeoutMin = 30;
          else
          if (g_pendingSaverTimeoutMin == 30) g_pendingSaverTimeoutMin = 2;
          break;
        case 3:
          g_pendingScreenVertical = !g_pendingScreenVertical;
          break;
      }
      break;
    case 3:
      switch (row) {
        case 0:
          g_pendingScanMinStep *= 2;
          if (g_pendingScanMinStep == 1) g_pendingScanMinStep = 0.125;
          break;
        case 1:
          g_pendingScanMaxStep *= 2;
          if (g_pendingScanMaxStep == 16) g_pendingScanMaxStep = 1;
          break;
        case 2:
          g_pendingScanAutoScale = !g_pendingScanAutoScale;
          break;
        case 3:
          g_pendingScanAccurate = !g_pendingScanAccurate;
          break;
      }
      break;
    case 4:
      switch (row) {
        case 0:
          calibrateTouch();
          break;
        case 1:
          g_pendingBatteryShown = !g_pendingBatteryShown;
          break;
        case 2:
          g_pendingBeeper = !g_pendingBeeper;
          break;
        case 3:
          g_pendingBrightnessControlDisabled = !g_pendingBrightnessControlDisabled;
          break;
      }
      break;
    case RESET_SETUP_PAGE:
      switch (row) {
        case 1:
          g_pendingLoadDefaultMemories = !g_pendingLoadDefaultMemories;
          if (g_pendingLoadDefaultMemories) g_pendingFactoryReset = false;
          break;
        case 2:
          g_pendingFactoryReset = !g_pendingFactoryReset;
          if (g_pendingFactoryReset) g_pendingLoadDefaultMemories = false;
          break;
      }
      break;
    default: {
      int id = CHIP_PAGES[g_setupPage - CHIP_FIRST_PAGE][row];
      if (id >= 0) changeChipSetting(id); // applies at once, saved with the other settings
      break;
    }
  }
}

//=======================================================================================
void saveSetup() {
  //=======================================================================================
  if (g_isExtendedFmEnabled != g_pendingExtendedFm or g_isBeeperEnabled != g_pendingBeeper or g_shouldLoadDefaultMemories != g_pendingLoadDefaultMemories or
      g_isBatteryShown != g_pendingBatteryShown or g_isMemoryInPresetsEnabled != g_pendingMemoryInPresets or g_shouldFactoryReset != g_pendingFactoryReset or g_isScreenSaverEnabled != g_pendingScreenSaver or g_saverTimeoutMin != g_pendingSaverTimeoutMin or
      g_isScreenVertical != g_pendingScreenVertical or g_isBacklightOffOnIdle != g_pendingBacklightOffOnIdle or g_scanMinStepSetting != g_pendingScanMinStep or g_scanMaxStepSetting != g_pendingScanMaxStep or
      g_isScanAutoScaleEnabled != g_pendingScanAutoScale or g_isScanAccurate != g_pendingScanAccurate or g_isBrightnessControlDisabled != g_pendingBrightnessControlDisabled or g_isRdsAlwaysOn != g_pendingRdsAlwaysOn or
      g_isSeekAm1KHz != g_pendingSeekAm1KHz) {
    int answer = askConfirmation(DIALOG_SAVE);
    if (answer == 1) {
      if (g_isExtendedFmEnabled != g_pendingExtendedFm) {
        g_isExtendedFmEnabled = g_pendingExtendedFm;
        if (g_isExtendedFmEnabled) g_bands[0].minimumFreq = 6400; else g_bands[0].minimumFreq = 8750;
        g_si4735.setSeekFmLimits(g_bands[0].minimumFreq, g_bands[0].maximumFreq);
        if (!g_bandIndex) applyBand();
      }
      if (g_isMemoryInPresetsEnabled != g_pendingMemoryInPresets) {
        g_isMemoryInPresetsEnabled = g_pendingMemoryInPresets;
        loadPresets();
        sortPresets();
      }
      if (g_shouldFactoryReset != g_pendingFactoryReset) {
        g_shouldFactoryReset = g_pendingFactoryReset;
        if (g_shouldFactoryReset) g_settings.layoutMarker = 32; else g_settings.layoutMarker = EEPROM_LAYOUT_MARKER;
      }
      if (g_isScreenVertical != g_pendingScreenVertical) {
        g_isScreenVertical = g_pendingScreenVertical;
        applyScreenRotation();
      }
      g_isBeeperEnabled = g_pendingBeeper;
      g_shouldLoadDefaultMemories = g_pendingLoadDefaultMemories;
      g_isBatteryShown = g_pendingBatteryShown;
      g_isScreenSaverEnabled = g_pendingScreenSaver;
      g_saverTimeoutMin = g_pendingSaverTimeoutMin;
      g_isBacklightOffOnIdle = g_pendingBacklightOffOnIdle;
      g_scanMinStepSetting = g_pendingScanMinStep;
      g_scanMaxStepSetting = g_pendingScanMaxStep;
      g_isScanAutoScaleEnabled = g_pendingScanAutoScale;
      g_isScanAccurate = g_pendingScanAccurate;
      g_isBrightnessControlDisabled = g_pendingBrightnessControlDisabled;
      g_isRdsAlwaysOn = g_pendingRdsAlwaysOn;
      g_isSeekAm1KHz = g_pendingSeekAm1KHz;
      if (g_isScanAccurate) g_scanSampleCount = 3; else g_scanSampleCount = 1;
      
      if (g_shouldLoadDefaultMemories or g_shouldFactoryReset) {
        if (askConfirmation(DIALOG_REBOOT) == 1) {
          g_dialog = DIALOG_REBOOTING;
          publishShown();
          saveSettings();
          ESP.restart();
        }
      }
    } else if (answer == -1) {
      g_isSetupShown = true;
    }
  }
}

//=======================================================================================
int askConfirmation(uint8_t dialog) {
  //=======================================================================================
  g_dialog = dialog;
  publish();
  int answer = -1;
  while (answer < 0 and millis() - g_lastActivityMs < 120000) {
    readTouch(&g_touchX, &g_touchY);
    answer = pressTouchedButton(LAYOUT_CONFIRM);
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
              saveSetup();
              if (!g_isSetupShown) {
                showSecondPage();
                beep(1, 0);
              }
            }
          }
}

//=======================================================================================
void openSetupScreen() {
  //=======================================================================================
            g_isSetupShown = true;
            g_setupPage = 0;
            g_selectedSetting = -1;
            
            g_pendingExtendedFm = g_isExtendedFmEnabled;
            g_pendingBeeper = g_isBeeperEnabled;
            g_pendingLoadDefaultMemories = g_shouldLoadDefaultMemories;
            g_pendingBatteryShown = g_isBatteryShown;
            g_pendingMemoryInPresets = g_isMemoryInPresetsEnabled;
            g_pendingFactoryReset = g_shouldFactoryReset;
            g_pendingScreenSaver = g_isScreenSaverEnabled;
            g_pendingSaverTimeoutMin = g_saverTimeoutMin;
            g_pendingBacklightOffOnIdle = g_isBacklightOffOnIdle;
            g_pendingScanMinStep = g_scanMinStepSetting;
            g_pendingScanMaxStep = g_scanMaxStepSetting;
            g_pendingScanAutoScale = g_isScanAutoScaleEnabled;
            g_pendingScanAccurate = g_isScanAccurate;
            g_pendingScreenVertical = g_isScreenVertical;
            g_pendingBrightnessControlDisabled = g_isBrightnessControlDisabled;
            g_pendingRdsAlwaysOn = g_isRdsAlwaysOn;
            g_pendingSeekAm1KHz = g_isSeekAm1KHz;
            
            g_isSecondPageShown = false;
            g_isSubScreenShown  = true;
}
