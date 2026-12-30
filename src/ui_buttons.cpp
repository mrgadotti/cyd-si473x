#include "state.h"
#include "ui_buttons.h"
#include "chip_settings.h"
#include "control.h"
#include "radio.h"
#include "input.h"
#include "ui_scan.h"
#include "ui_memo.h"
#include "ui_setup.h"
#include "ui_digi.h"
#include "storage.h"
#include "radio_sleep.h"
#include "hold.h"

static uint8_t menuOrigin = SCREEN_MAIN;  // the tuning screen the key pages were opened from

//=======================================================================================
bool isButtonBlocked(uint8_t layout, uint8_t buttonId) {
  //=======================================================================================
  bool isSsb = isSsbMode(g_currentMode);
  switch (layout) {
    case LAYOUT_NEW:
    case LAYOUT_NEW2:
      if (buttonId == BUTTON_NEW_CHANNEL) return g_bandIndex != BAND_CB;
      // STEP picks the tuning digit in SSB
      return buttonId <= BUTTON_MAIN_ATTENUATOR and buttonId != BUTTON_MAIN_STEP and isButtonBlocked(LAYOUT_MAIN_PAGE, buttonId);
    case LAYOUT_MAIN_PAGE:
      if (buttonId == BUTTON_MAIN_BFO) return !isSsb;
      if (buttonId == BUTTON_MAIN_STEP) return isSsb;
      return false;
    case LAYOUT_SECOND_PAGE:
      if (buttonId == BUTTON_PAGE2_SEEK_UP or buttonId == BUTTON_PAGE2_SEEK_DOWN) return isSsb;
      if (buttonId == BUTTON_PAGE2_FM or buttonId == BUTTON_PAGE2_RDS) return g_currentMode != MODE_FM;
      return buttonId == BUTTON_PAGE2_LIGHT and g_isBrightnessControlDisabled;
    case LAYOUT_THIRD_PAGE:
      return buttonId == BUTTON_PAGE3_FM and g_currentMode != MODE_FM;
    case LAYOUT_KEYPAD: // "." only fits an FM entry
      return buttonId == 9 and (g_hasDecimalPoint or g_keypadEntry < (g_bands[0].minimumFreq / 10) or g_keypadEntry > (g_bands[0].maximumFreq / 10));
    case LAYOUT_SCAN: // STEP
      return buttonId == 2 and isSsb and !g_isBfoActive;
    case LAYOUT_MEMORY: // NAME, STORE and ERASE do not apply to presets
      if (g_isPresetBankShown) return buttonId < 3;
      return buttonId == 1 and g_isMemoryDeletePending;
    case LAYOUT_SETUP: // PREV, NEXT
      return (buttonId == 0 and g_setupPage <= 0) or (buttonId == 1 and g_setupPage >= g_lastSetupPage);
  }
  return false;
}

//=======================================================================================
void handleKeypadKey(int key)  {
  //=======================================================================================
  g_isKeypadRejected = false;
  if (key > 11) {
    if (key == 12) {
      // DEL
      if (g_keypadDecimalDivisor == 1) g_keypadEntry = float(int(g_keypadEntry / 100)) * 10;
      if (g_keypadDecimalDivisor == 10) {
        g_hasDecimalPoint = false;
        g_keypadDecimalDivisor = 1;
      }
      if (g_keypadDecimalDivisor == 100) {
        g_keypadFraction = 0;
        g_keypadDecimalDivisor = 10;
      }
      if (g_keypadDecimalDivisor == 1000) {
        g_keypadFraction = float(int(g_keypadFraction * 10)) / 10;
        g_keypadDecimalDivisor = 100;
      }
    } else {
      // CE
      g_keypadEntry = 0;
      g_keypadFraction = 0;
      g_keypadDecimalDivisor = 1;
      g_hasDecimalPoint = false;
    }
  } else {
    if (g_hasDecimalPoint) {
      if (key < 10 and g_keypadDecimalDivisor < 1000) {
        g_keypadFraction = g_keypadFraction + key / g_keypadDecimalDivisor;
        g_keypadDecimalDivisor = g_keypadDecimalDivisor * 10;
      }
    } else {
      if ((g_keypadEntry + key) <= 30000) g_keypadEntry = (g_keypadEntry + key) * 10;
    }
  }
}

//=======================================================================================
void expireVolumeAdjust()  {
  //=======================================================================================
  if (((millis() - g_volumeAdjustStartMs) > VOLUME_ADJUST_TIMEOUT_BASE_MS * 30) and (g_isVolumeAdjustActive == true)) {
    g_isVolumeAdjustActive = false;
    refreshFrequency();
  }
  if (g_isVolumeAdjustActive == false) g_volumeAdjustStartMs = millis();
}

//=======================================================================================
void expireSquelchAdjust()  {
  //=======================================================================================
  if (!g_isSquelchAdjustActive and !g_isSquelchButtonActive) g_squelchAdjustStartMs = millis();
  else if (millis() - g_squelchAdjustStartMs > SQUELCH_ADJUST_TIMEOUT_BASE_MS * 30) g_isSquelchAdjustActive = g_isSquelchButtonActive = false;
}

//=======================================================================================
void showMainPage() {
  //=======================================================================================
  // the lists and the keypad opened on the NEW screen close back to it; at boot it may be the RSSI screen
  g_isSubScreenShown = g_isNewShown or g_isRssiShown or g_isFmRdsShown or g_digiScreen;
  g_isMainPageShown = !g_isSubScreenShown;
  g_lastBatteryUpdateMs = 0;
  refreshFrequency();
  publish();
}

//=======================================================================================
void showSecondPage() {
  //=======================================================================================
  g_isSecondPageShown = true;
  g_lastBatteryUpdateMs = 0;
  refreshFrequency();
  publish();
}

//=======================================================================================
int pressTouchedButton(uint8_t layout) {
  //=======================================================================================
  for (int n = 0; n <= LAST_BUTTON_INDEX; n++) {
    if (buttons[n].layout != layout or !buttonRect(buttons[n], g_isScreenVertical).contains(g_touchX, g_touchY)) continue;
    if (!buttons[n].caption[0]) return -1;
    int buttonId = buttons[n].id;
    // the SQL key toggles the squelch adjustment itself, any other key ends it
    if (layout != LAYOUT_SECOND_PAGE or buttonId != BUTTON_PAGE2_SQUELCH) g_isSquelchAdjustActive = g_isSquelchButtonActive = false;
    if (!isButtonBlocked(layout, buttonId)) {
      g_pressedKey = buttonId;
      publishShown();
      uint32_t startMs = millis();
      delay(200);
      beep(1, 0);
      waitForTouchRelease();
      g_isLongPress = millis() - startMs >= LONG_PRESS_MS;
      g_touchX = g_touchY = 0;
      g_pressedKey = -1; // shown until the next publish()
    }
    return buttonId;
  }
  return -1;
}

//=======================================================================================
// A/B: a tap changes VFO, a hold copies the active one to the other
static void onSwapKey() {
  //=======================================================================================
  if (g_isLongPress) {
    copyVfo();
    beep(1, 0);
  } else swapVfos();
}

//=======================================================================================
// What a key of the main page does; the NEW screen shares these.
static void pressMainKey(int n) {
  //=======================================================================================
          if ((g_isVolumeAdjustActive) and (n != BUTTON_MAIN_VOLUME)) {
            g_isVolumeAdjustActive = false;
            refreshFrequency();
          }

          if (g_isAttenuatorAdjustActive and (n != BUTTON_MAIN_ATTENUATOR)) {
            g_isAttenuatorAdjustActive = false;
            refreshFrequency();
          }

//check button
          if (n == BUTTON_MAIN_ATTENUATOR) {
            if (g_isAttenuatorAdjustActive) g_isAttenuatorAdjustActive = false;
            else {
              g_isAttenuatorAdjustActive = true;
              g_si4735.getAutomaticGainControl();
              g_previousAttenuatorIndex = 38; // force to setup AGC gain
            }
            refreshFrequency();
          }

          if (n == BUTTON_MAIN_AGC) { //============================== AGC switch
            if  (g_agcMode == 1) g_agcMode = 0;               // disabled
            else g_agcMode = 1;                               //  enabled
            applyAgcMode();
          }

          if (n == BUTTON_MAIN_HAM) { //============================== HAM button
            g_isHamBandListShown = true;
            g_isMainPageShown = false;
            g_isSubScreenShown = true;
          }

          if (n == BUTTON_MAIN_BFO) { //============================== BFO button
            if (isSsbMode(g_currentMode))  {
              publishShown(); // the dialog opens over the page: not with this key still lit
              g_isBfoActive = true;
              refreshFrequency();
            } else errorBeep();
          }

          if (n == BUTTON_MAIN_FREQ) { //============================ Frequency input
            g_isKeypadShown = true;
            g_hasDecimalPoint = false;
            g_keypadEntry = 0;
            g_keypadFraction = 0;
            g_keypadDecimalDivisor = 1;
            handleKeypadKey(0);
            g_isMainPageShown = false;
            g_isSubScreenShown = true;
          }

          if (n == BUTTON_MAIN_MODE) { //============================= MODE
            if (g_currentMode != MODE_FM)  {
              g_isModeListShown = true;
              g_isMainPageShown = false;
              g_isSubScreenShown = true;
            } else { // FM has one mode: the key forces mono
              changeChipSetting(CS_MONO);
              saveSettings();
            }
          }

          if (n == BUTTON_MAIN_BANDWIDTH) { //========================= BANDWIDTH
            g_isBandwidthListShown = true;
            g_isMainPageShown = false;
            g_isSubScreenShown = true;
          }

          if (n == BUTTON_MAIN_STEP) { //========================== STEPS for tune and bfo
            if (isSsbMode(g_currentMode)) {
              errorBeep();
            } else {
              g_isStepListShown = true;
              g_isMainPageShown = false;
              g_isSubScreenShown = true;
            }
          }

          if (n == BUTTON_MAIN_BAND)  { //========================== BAND button
            g_isBandListShown = true;
            g_isMainPageShown = false;
            g_isSubScreenShown = true;
          }
          
          if (n == BUTTON_MAIN_VOLUME) { //================================== VOL button
            if (g_isBfoActive) {
              g_isBfoActive = false;
            }
            if (g_isVolumeAdjustActive == false) {
              g_isVolumeAdjustActive = true;
              g_volume = g_si4735.getVolume();
              g_previousVolume = g_volume;
            } else {
              g_isVolumeAdjustActive = false;
            }
            refreshFrequency();
          }

          if (n == BUTTON_MAIN_MUTE) { //================================ MUTE button
            if (g_isMuted) g_isMuted = false; else g_isMuted = true;
            if (g_isMuted) g_si4735.setAudioMute(true); else g_si4735.setAudioMute(false);
          }

          if (n == BUTTON_MAIN_NEXT) { //================================ NEXT button
            menuOrigin = SCREEN_MAIN;
            g_isMainPageShown  = false;
            g_isSubScreenShown = false;
            g_isSecondPageShown  = true;
            showSecondPage();
          }
}

//=======================================================================================
void handleMainPageButtons() {
  //=======================================================================================
  int n = pressTouchedButton(LAYOUT_MAIN_PAGE);
  if (n >= 0) pressMainKey(n);
}

//=======================================================================================
void handleNewScreen() {
  //=======================================================================================
  int n = pressTouchedButton(g_isNewSecondPage ? LAYOUT_NEW2 : LAYOUT_NEW);
  if (n < 0) return;
  bool isSsb = isSsbMode(g_currentMode);
  if (n <= BUTTON_MAIN_ATTENUATOR and !(n == BUTTON_MAIN_STEP and isSsb)) {
    pressMainKey(n);
    return;
  }
  g_isAttenuatorAdjustActive = false;
  if (n == BUTTON_MAIN_STEP) { // the digit the encoder steps: 1 kHz, 100 Hz, 10 Hz
    g_bfoTuneDigitIndex = (g_bfoTuneDigitIndex + 1) % DIGIT_BOX_COUNT;
    g_bfoTuneStepHz = g_bfoTuneDigitIndex == 0 ? 1000 : g_bfoTuneDigitIndex == 1 ? 100 : 10;
  }
  if (n == BUTTON_NEW_PAGE) g_isNewSecondPage = !g_isNewSecondPage;
  if (n == BUTTON_NEW_SWAP) onSwapKey();
  if (n == BUTTON_NEW_COPY) copyVfo();
  if (n == BUTTON_NEW_CHANNEL) onChannelKey();
  if (n == BUTTON_NEW_BACK) {
    menuOrigin = SCREEN_NEW;
    g_isNewShown = false;
    g_isSubScreenShown = false;
    g_isThirdPageShown = true;
  }
}

//=======================================================================================
void handleBfoDialog() {
  //=======================================================================================
  int n = pressTouchedButton(LAYOUT_BFO);
  if (n == BUTTON_BFO_DOWN or n == BUTTON_BFO_UP) {
    int nextHz = g_manualBfoHz + (n == BUTTON_BFO_UP ? g_manualBfoStepHz : -g_manualBfoStepHz);
    if (abs(nextHz) <= 999) g_manualBfoHz = nextHz;
  }
  if (n == BUTTON_BFO_STEP) applyStepChange();
  if (n == BUTTON_BFO_CLOSE) {
    g_isBfoActive = false;
    refreshFrequency();
  }
}

//=======================================================================================
void setMode(uint8_t mode) {
  //=======================================================================================
  g_currentMode = mode;
  if (g_previousMode == MODE_USB) clearCwShift();
  if ((g_currentMode !=  g_previousMode) and (g_currentMode == MODE_CW) and (g_isCwShiftActive == false)) {
    g_currentMode = MODE_USB;
    g_isCwShiftActive = true;
    g_bfoHz = g_bfoHz + 700;
    g_bands[g_bandIndex].lastBfoHz = g_bfoHz;
    g_bfoTuneOffsetHz = g_bfoHz;
  }
  g_previousMode = g_currentMode;
  g_bands[g_bandIndex].preferredMode = g_currentMode;
  applyBand();
}

//=======================================================================================
void handleModeList() {
  //=======================================================================================
        if (g_touchX > 20 and g_touchX < 220 and g_touchY > 20 and g_touchY < 60 and !g_isVolumeAdjustActive) {
          g_isModeListShown = false;
          showMainPage();
          delay(400);
        } else {
          int n = pressTouchedButton(LAYOUT_MODES);
          if (n >= 0) {
            g_currentMode = n;
            publish();
            delay(400);
            g_isModeListShown = false;
            setMode(n);
            showMainPage();
          }
        }
}

//=======================================================================================
void handleBandWidthList() {
  //=======================================================================================
        if (g_touchX > 20 and g_touchX < 220 and g_touchY > 20 and g_touchY < 60 and !g_isVolumeAdjustActive) {
          g_isBandwidthListShown = false;
          showMainPage();
          delay(200);
        } else {
          int layout = LAYOUT_BANDWIDTH_SSB;
          if (g_currentMode == MODE_AM) layout = LAYOUT_BANDWIDTH_AM;
          else if (g_currentMode == MODE_FM) layout = LAYOUT_BANDWIDTH_FM;
          int n = pressTouchedButton(layout);
          if (n >= 0) {
            if (layout == LAYOUT_BANDWIDTH_AM) g_amBandwidthIndex = n;
            else if (layout == LAYOUT_BANDWIDTH_FM) g_fmBandwidthIndex = n;
            else g_ssbBandwidthIndex = n;
            publish();
            delay(400);
            g_isBandwidthListShown = false;
            applyBand();
            showMainPage();
          }
        }
}

//=======================================================================================
void setTuneStep(uint8_t step) { // AM and FM: kHz, FM in 10 kHz
  //=======================================================================================
  if (g_bands[g_bandIndex].bandType == MW_BAND_TYPE or g_bands[g_bandIndex].bandType == LW_BAND_TYPE) g_mwStepKHz = step;
  else if (g_currentMode == MODE_FM) g_fmStep10KHz = step;
  else g_swStepKHz = step;
  g_si4735.setFrequencyStep(step);
  g_bands[g_bandIndex].currentStep = step;
  applyStepChange();
}

//=======================================================================================
void handleStepList() {
  //=======================================================================================
        if (g_touchX > 20 and g_touchX < 220 and g_touchY > 20 and g_touchY < 60 and !g_isVolumeAdjustActive) {
          g_isStepListShown = false;
          if (g_isScanShown) {
            g_isScanPaused = false;
            applyScanPauseState();
            tuneScanCursor();
            g_touchX = g_touchY = 0;
          } else showMainPage();
          delay(200);
        } else {
          int layout = LAYOUT_STEP_AM;
          if (g_currentMode == MODE_FM) layout = LAYOUT_STEP_FM;
          int n = pressTouchedButton(layout);
          if (n >= 0) {
            setTuneStep(n);
            publish();
            delay(400);
            g_isStepListShown = false;
            if (g_isScanShown) {
              tuneScanCursor();
              g_isScanPaused = false;
              applyScanPauseState();
            } else showMainPage();
          }
        }
}

//=======================================================================================
void handleBandList() {
  //=======================================================================================
        g_bands[g_bandIndex].lastManualBfoHz = g_manualBfoHz;

        if (g_touchX > 20 and g_touchX < 220 and g_touchY > 20 and g_touchY < 60 and !g_isVolumeAdjustActive) {
          g_isBandListShown = false;
          showMainPage();
          delay(200);
        } else {
          int n = pressTouchedButton(LAYOUT_BANDS);
          if (n >= 0) {
            if (n == g_bandIndex) { // the same band again: its next stack register
              g_isBandListShown = false;
              stepBandStack();
              showMainPage();
              return;
            }
            clearCwShift();
            g_bandIndex = n;
            publish();
            delay(400);
            g_isBandListShown = false;
            if (g_bandIndex == 0 and g_attenuatorIndex > 26) g_attenuatorIndex = g_previousAttenuatorIndex = 26; // g_attenuatorIndex in FM max. 26
            g_si4735.setAM();
            delay(50);
            g_bfoHz = g_bands[g_bandIndex].lastBfoHz;
            g_bfoTuneOffsetHz = g_bfoHz;
            g_currentMode = g_bands[g_bandIndex].preferredMode;
            g_manualBfoHz = g_bands[g_bandIndex].lastManualBfoHz;
            g_isSsbPatchLoaded = false;
            applyBand();
            showMainPage();
          }
        }
}

//=======================================================================================
void handleHamList() {
  //=======================================================================================
        g_bands[g_bandIndex].lastManualBfoHz = g_manualBfoHz;

        if (g_touchX > 20 and g_touchX < 220 and g_touchY > 20 and g_touchY < 60 and !g_isVolumeAdjustActive) {
          g_isHamBandListShown = false;
          showMainPage();
          delay(200);
        } else {
          int n = pressTouchedButton(LAYOUT_HAM_BANDS);
          if (n >= 0) {
            if (n == g_bandIndex) { // the same band again: its next stack register
              g_isHamBandListShown = false;
              stepBandStack();
              showMainPage();
              return;
            }
            clearCwShift();
            g_bandIndex = n;
            publish();
            delay(400);
            g_isHamBandListShown = false;
            if (g_isSsbPatchLoaded == false) {
              g_si4735.setAM();
              delay(50);
            }
            g_manualBfoHz = g_bands[g_bandIndex].lastManualBfoHz;
            g_bfoHz = g_bands[g_bandIndex].lastBfoHz;
            g_bfoTuneOffsetHz = g_bfoHz;
            g_currentMode = g_bands[g_bandIndex].preferredMode;
            applyBand();
            showMainPage();
          }
        }
}

//=======================================================================================
void handleFreqKeypad() {
  //=======================================================================================
        g_bands[g_bandIndex].lastManualBfoHz = g_manualBfoHz;

        if (g_touchX > 20 and g_touchX < 220 and g_touchY > 20 and g_touchY < 60 and !g_isVolumeAdjustActive) {
          g_isKeypadShown = false;
          showMainPage();
          delay(200);
        } else {
          int n = pressTouchedButton(LAYOUT_KEYPAD);
          if (n >= 0) {
           if (!isButtonBlocked(LAYOUT_KEYPAD, n)) {

            if ((n >= 0) and (n <= 8)) handleKeypadKey(n + 1);
            if (n == 10) handleKeypadKey(0);
            if (n == 9) {
              g_hasDecimalPoint = true;
              g_keypadDecimalDivisor = 10;
              handleKeypadKey(10);
            }
            if (n > 11 and n < 14) handleKeypadKey(n); // DEL or CE button
            if (n == 14) { // BACK button
              g_isKeypadShown = false;
              showMainPage();
            }
            if (n == 11) {// ENT button
                g_isKeypadShown = false;
                g_keypadEntry = (g_keypadEntry / 10) + g_keypadFraction;
                if ((g_keypadEntry > 30 and g_keypadEntry < (g_bands[0].minimumFreq / 100)) or (g_keypadEntry > 108 and g_keypadEntry < 153 ) or g_keypadEntry == 0) {
                  g_isKeypadRejected = true;
                  g_isKeypadShown = true;
                  publishShown();
                  errorBeep();
                  delay(1000); // time to read the message
                  g_isKeypadShown = false;
                } else {
                    clearCwShift();
                    if ((g_keypadEntry >= (g_bands[0].minimumFreq / 100)) and (g_keypadEntry <= (g_bands[0].maximumFreq / 100))) {
                      //FM
                      g_currentFrequency = lroundf(g_keypadEntry * 100);
                      g_bandIndex = 0;
                      g_bands[g_bandIndex].currentFreq = g_currentFrequency;
                    } else {
                      //LW/MW/SW
                      if (g_keypadEntry < 153) g_currentFrequency = g_keypadEntry * 1000; else g_currentFrequency = g_keypadEntry;
                      for (int q = 1 ; q <= LAST_BAND_INDEX; q++) {
                        if (((g_currentFrequency) >= g_bands[q].minimumFreq) and ((g_currentFrequency) <= g_bands[q].maximumFreq)) {
                          g_bandIndex = q;
                          g_currentMode = g_bands[q].preferredMode;
                          break;
                        }
                      }
                      g_bands[g_bandIndex].currentFreq = g_currentFrequency;
                      g_bfoTuneOffsetHz = g_bfoHz = g_bands[g_bandIndex].lastBfoHz = 0;
                    }
                }
              g_manualBfoHz = g_bands[g_bandIndex].lastManualBfoHz;
              applyBand();
              showMainPage();
            } //   End   n=11 Send button
           }
          }
        }
}

//=======================================================================================
void handleSecondPageButtons() {
  //=======================================================================================
        bool wasPresetModeExited = false;
        int n = pressTouchedButton(LAYOUT_SECOND_PAGE);
        if (n >= 0) {
          if (isButtonBlocked(LAYOUT_SECOND_PAGE, n)) {
            errorBeep();
            return;
          }

          if ((g_isBrightnessAdjustActive) and (n != BUTTON_PAGE2_LIGHT)) {
            g_isBrightnessAdjustActive = false;
          }

          if (g_isVolumeAdjustActive) {
            g_isVolumeAdjustActive = false;
            refreshFrequency();
          }

          if (g_isFmPresetModeActive and n != BUTTON_PAGE2_RDS and n != BUTTON_PAGE2_LIGHT and n != BUTTON_PAGE2_LOCK) {
            g_isFmPresetModeActive = false; // Preset stopped after other button is pressed
            refreshFrequency();
            wasPresetModeExited = true;
          }
          
          if (g_isBfoActive and (n == BUTTON_PAGE2_SCAN or n == BUTTON_PAGE2_FM or n == BUTTON_PAGE2_MEMORY or n == BUTTON_PAGE2_SETUP)) {
            g_isBfoActive = false;
            refreshFrequency();
          }

//check button
          if (n == BUTTON_PAGE2_FM) onFmButton(wasPresetModeExited); //============================== FM button

          if (n == BUTTON_PAGE2_LOCK) {
            g_isLocked = true;
            ignoreTouchUntilReleased(); // a finger still down must not start the unlock hold
          }

          if (n == BUTTON_PAGE2_MEMORY) openMemoScreen();

          if (n == BUTTON_PAGE2_SETUP) openSetupScreen();
          
          if (n == BUTTON_PAGE2_SCAN) openScanScreen();
          
          if (n == BUTTON_PAGE2_SEEK_UP or n == BUTTON_PAGE2_SEEK_DOWN) {
            seekStationAndTune(n == BUTTON_PAGE2_SEEK_UP ? SEEK_UP : SEEK_DOWN, g_isSeekAm1KHz);
          }

          if (n == BUTTON_PAGE2_INFO) {
            showStatusScreen();
            showSecondPage();
          }

          if (n == BUTTON_PAGE2_LIGHT) onLightButton();

          if (n == BUTTON_PAGE2_NEXT) {
            g_isSecondPageShown = false;
            g_isThirdPageShown = true;
          }

          if (n == BUTTON_PAGE2_RDS) {
            if (g_isRdsEnabled) g_isRdsEnabled = false;
            else g_isRdsEnabled = true;
            saveSettings();
          }

// ==================== Removed the CHIP function =============== LWH
// ==================== Replaced it with the Squelch function ============= LWH
          if (n == BUTTON_PAGE2_SQUELCH) onSquelchButton();
// ========================================================================
        }
}

//=======================================================================================
// The locked panel, polled by loop(): turns are dropped, and a touch only counts as the hold on LOCK.
void pollLockedPanel() {
  //=======================================================================================
  static HoldTimer unlockHold;
  g_encoderSteps = 0;
  uint16_t x, y;
  bool isTouched = readTouch(&x, &y);
  if (isTouched) g_lastActivityMs = millis(); // no screen saver under a finger
  bool isOnKey = false;
  for (const ButtonDef &button : buttons) {
    if (button.layout == LAYOUT_SECOND_PAGE and button.id == BUTTON_PAGE2_LOCK)
      isOnKey = isTouched and buttonRect(button, g_isScreenVertical).contains(x, y);
  }
  // not with the encoder pressed: loop() would act on it right after the unlock
  if (!unlockHold.poll(isOnKey and !isEncoderPressed(), millis())) return;
  g_isLocked = false;
  publish(); // key unlit with the beep
  beep(1, 0);
  ignoreTouchUntilReleased(); // the release must not lock again
}

//=======================================================================================
void handleThirdPageButtons() {
  //=======================================================================================
  int n = pressTouchedButton(LAYOUT_THIRD_PAGE);
  if (n == BUTTON_PAGE3_SWAP) onSwapKey();
  if (n == BUTTON_PAGE3_COPY) copyVfo();
  if (n == BUTTON_PAGE3_NEW) {
    g_isThirdPageShown = false;
    g_isNewShown = true;
    g_isSubScreenShown = true;
  }
  if (n == BUTTON_PAGE3_RSSI) {
    g_isThirdPageShown = false;
    g_isRssiShown = true;
    g_isSubScreenShown = true;
  }
  if (n == BUTTON_PAGE3_SLEEP) {
    g_isThirdPageShown = false;
    g_isNewShown = menuOrigin == SCREEN_NEW;
    g_isRssiShown = menuOrigin == SCREEN_RSSI;
    g_isFmRdsShown = menuOrigin == SCREEN_FM and g_currentMode == MODE_FM;
    showMainPage(); // or NEW, RSSI or FM
    radioSleep();
  }
  if (n == BUTTON_PAGE3_FM) {
    if (isButtonBlocked(LAYOUT_THIRD_PAGE, n)) {
      errorBeep();
      return;
    }
    g_isThirdPageShown = false;
    g_isFmRdsShown = true;
    g_isSubScreenShown = true;
  }
  if (n == BUTTON_PAGE3_DIGI) openDigiScreen(SCREEN_DIGI);
  if (n == BUTTON_PAGE3_CW) openDigiScreen(SCREEN_CW);
  if (n == BUTTON_PAGE3_BACK) {
    g_isThirdPageShown = false;
    showMainPage();
  }
}

//=======================================================================================
// The RSSI screen and the FM screen, which have the same keys
void handleRssiScreen() {
  //=======================================================================================
  int n = pressTouchedButton(LAYOUT_RSSI);
  if (n == BUTTON_RSSI_SPAN) g_rssiSpan = (g_rssiSpan + 1) % RSSI_SPAN_COUNT;
  if (n == BUTTON_RSSI_SPEED) g_isNeedleSlow = !g_isNeedleSlow;
  if (n == BUTTON_RSSI_HOLD) g_isGraphHeld = !g_isGraphHeld;
  if (n == BUTTON_RSSI_BACK) {
    menuOrigin = g_isFmRdsShown ? SCREEN_FM : SCREEN_RSSI;
    g_isRssiShown = false;
    g_isFmRdsShown = false;
    g_isSubScreenShown = false;
    g_isThirdPageShown = true;
  }
}
