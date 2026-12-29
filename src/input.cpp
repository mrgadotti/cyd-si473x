#include "state.h"
#include "input.h"
#include "chip_settings.h"
#include "control.h"
#include "radio.h"
#include "storage.h"
#include "ui_buttons.h"
#include "ui_scan.h"
#include "ui_memo.h"
#include "uitest.h"

const int MAX_TUNE_STEPS = 8;  // per retune; detents beyond it are dropped so tuning stops with the knob

void IRAM_ATTR handleEncoderInterrupt() {
  //=======================================================================================
  // rotary encoder events
  g_encoderEvent = g_encoder.process();
  if (g_encoderEvent) {
    static uint32_t lastUs;
    static int lastDirection;
    int direction = g_encoderEvent == DIR_CW ? 1 : -1;            // Direction clockwise
    uint32_t nowUs = esp_timer_get_time();
    if (g_encoderSteps == 0) g_encoderBoost = 0; // left by turns that were dropped
    g_encoderBoost += direction * (encoderMultiplier(nowUs - lastUs, direction == lastDirection, g_accelLevel) - 1);
    g_encoderSteps += direction;
    lastUs = nowUs;
    lastDirection = direction;
  }
}

const uint32_t RELEASED_MS = 50;  // the panel drops out briefly
static bool isTouchIgnored;
static uint32_t ignoredTouchMs;

//=======================================================================================
void ignoreTouchUntilReleased() {
  //=======================================================================================
  isTouchIgnored = true;
  ignoredTouchMs = millis();
}

//=======================================================================================
bool readTouch(uint16_t *x, uint16_t *y) {
  //=======================================================================================
  // no touch counts before the screen it would act on is visible
  bool isReady = isScreenShown();
#ifdef UI_TEST
  if (uiTestPoll(x, y, isReady)) return true;
#endif
  if (isTouchIgnored) {
    uint16_t ignoredX, ignoredY;
    if (g_touch.getTouch(&ignoredX, &ignoredY)) ignoredTouchMs = millis();
    else if (millis() - ignoredTouchMs >= RELEASED_MS) isTouchIgnored = false;
    return false;
  }
  return isReady and g_touch.getTouch(x, y);
}

//=======================================================================================
void waitForTouchRelease() {
  //=======================================================================================
  // one tap must act once: the loop would take a finger still down as another tap
  const uint32_t GIVE_UP_MS = 2000; // a stuck panel must not lock the radio
#ifdef UI_TEST
  delay(g_testHoldMs);
  g_testHoldMs = 0;
#endif
  uint16_t x, y;
  uint32_t startMs = millis(), lastTouchMs = startMs;
  while (millis() - lastTouchMs < RELEASED_MS and millis() - startMs < GIVE_UP_MS) {
    if (g_touch.getTouch(&x, &y)) lastTouchMs = millis();
    delay(1);
  }
}

//=======================================================================================
void handleEncoderRotation()  {
  //=======================================================================================
  int boost = g_encoderBoost.exchange(0); // extra steps of a fast turn; read before the detents
  int steps = g_encoderSteps.exchange(0); // detents arriving from now on wait for the next pass
  if (steps != 0)
  {
    bool shouldTune = true;
    int direction = steps > 0 ? 1 : -1;
    if (boost * direction < 0) boost = 0;

    if (g_isScanShown and g_isVolumeAdjustActive == false and g_isBfoActive == false) {
      int portraitShift = g_isScreenVertical * 40;
      if (g_isScanPaused == false) {
        g_isScanPaused = true;
        applyScanPauseState();
      }
      float columnsPerStep = direction * (float(g_bands[g_bandIndex].currentStep) / g_scanStepPerColumn);
      float newCursorColumn = g_scanCursorColumn;
      int movedSteps = 0;
      while (movedSteps != steps) {
        float candidate = newCursorColumn + columnsPerStep;
        float candidateFrequency = g_scanOriginFrequency + ((candidate - 159 + portraitShift + g_scanOffsetColumns) * g_scanStepPerColumn);
        if (direction == 1 ? !(candidateFrequency <= g_bands[g_bandIndex].maximumFreq) : !(candidateFrequency >= g_bands[g_bandIndex].minimumFreq)) break;
        newCursorColumn = candidate;
        movedSteps += direction;
      }
      if (movedSteps != 0) {
        g_scanCursorColumn = newCursorColumn;
        
        //set frequency ========================================================
        if (g_currentMode == MODE_USB or g_currentMode == MODE_LSB or g_currentMode == MODE_CW) {
          int kHz = g_si4735.getFrequency();
          if (turnSsbDial(movedSteps, 1000, 0, UINT16_MAX, kHz, g_bfoHz)) {
            g_si4735.setFrequency(kHz);
            applyAgcMode();
          }
          g_si4735.setSSBBfo(g_bfoHz + g_manualBfoHz);
          g_bands[g_bandIndex].lastBfoHz = g_bfoHz;
        } else {
          g_si4735.stepFrequency(movedSteps);
        }
        //======================================================================
        
        if (trunc(g_scanCursorColumn) < 0) {
          portENTER_CRITICAL(&g_scanMux);
          for (int i = 319 - (portraitShift * 2); i > (abs(g_scanCursorColumn) - 1); i--) {
            g_scanRssiY[i] = g_scanRssiY[int(i + g_scanCursorColumn)];
            g_scanSnr[i] = g_scanSnr[int(i + g_scanCursorColumn)];
          }
          for (int i = 0; i < abs(g_scanCursorColumn) and i < (320 - (portraitShift * 2)); i++) {
            g_scanRssiY[i] = scanBaseY(g_isScreenVertical);
            g_scanSnr[i] = 0;
          }
          portEXIT_CRITICAL(&g_scanMux);
          g_scanOffsetColumns += g_scanCursorColumn;
          g_scanCursorColumn = 0;
          restartSweep();
          g_scanColumn = 0;
        } else {
          if (trunc(g_scanCursorColumn) > (319 - (portraitShift * 2))) {
            portENTER_CRITICAL(&g_scanMux);
            for (int i = g_scanCursorColumn - 319 + (portraitShift * 2); i < (320 - (portraitShift * 2)); i++) {
              g_scanRssiY[int(i - g_scanCursorColumn + 319 - (portraitShift * 2))] = g_scanRssiY[i];
              g_scanSnr[int(i - g_scanCursorColumn + 319 - (portraitShift * 2))] = g_scanSnr[i];
            }
            for (int i = max(0, int(639 - (portraitShift * 4) - g_scanCursorColumn)); i < (320 - (portraitShift * 2)); i++) {
              g_scanRssiY[i] = scanBaseY(g_isScreenVertical);
              g_scanSnr[i] = 0;
            }
            portEXIT_CRITICAL(&g_scanMux);
            g_scanOffsetColumns += g_scanCursorColumn - 319 + (portraitShift * 2);
            g_scanCursorColumn = 319 - (portraitShift * 2);
            restartSweep();
            g_scanColumn = 0;
          }
        }
      }
      shouldTune = false;
    }

    if (g_isBfoActive)  {
      for (int i = 0; i != steps; i += direction) {
        int nextHz = g_manualBfoHz + direction * g_manualBfoStepHz;
        if (nextHz <= 999 and nextHz >= -999) g_manualBfoHz = nextHz;
      }
      shouldTune = false;
    }

    if (g_isFmPresetModeActive and !g_isBrightnessAdjustActive) {     // FM preset
      for (int i = 0; i != steps; i += direction) {
        g_presetIndex = (direction == 1) ? (g_presetIndex + g_presetIndexStep) : (g_presetIndex - g_presetIndexStep);
        if (g_presetIndex == 255) g_presetIndex = g_lastPresetIndex;
        if (g_presetIndex > g_lastPresetIndex) g_presetIndex = 0;
        while ((g_presets[g_presetIndex].presetFrequency * 100) < g_bands[0].minimumFreq or (g_presets[g_presetIndex].presetFrequency * 100) > g_bands[0].maximumFreq) {
          g_presetIndex = (direction == 1) ? (g_presetIndex + g_presetIndexStep) : (g_presetIndex - g_presetIndexStep);
          if (g_presetIndex > g_lastPresetIndex) {
            if (direction == 1) g_presetIndex = 0; else g_presetIndex = g_lastPresetIndex;
          }
        }
      }
      shouldTune = false;
    }

    if (g_isBrightnessAdjustActive) {     // Brightness control
      // clamped here: the unsigned value would wrap on a jump below zero
      g_backlightDuty = constrain(g_backlightDuty - steps * 10, int(g_brightestBacklightDuty), int(g_dimmestBacklightDuty));
      shouldTune = false;
    }
// ======================== Change the Squelch Setting ========================= LWH
    if (g_isSquelchAdjustActive) {     // Squelch control
      g_squelchThreshold = g_squelchThreshold + steps * g_squelchStep;
      g_squelchAdjustStartMs = millis();
      g_lastSquelchOpenMs = 0;
      shouldTune = false;
      g_si4735.getCurrentReceivedSignalQuality();
      g_squelchSignalLevel = g_latestRssi;
      if (g_squelchSignalLevel >= g_squelchThreshold){
        if (g_isScanPaused == true) {
          g_si4735.setAudioMute(g_muteCommandOff); 
        }
      } else {
        g_si4735.setAudioMute(g_muteCommandOn);
      }
    }
// =============================================================================
    if (g_isVolumeAdjustActive) {     // Volume control
      g_volume = g_volume + steps * g_volumeStep;
      g_volumeAdjustStartMs = millis();
      shouldTune = false;
    }

    if (g_isAttenuatorAdjustActive) {     // AGC gain control
      // unsigned too; applyAttenuator() enforces the upper limit of the mode
      g_attenuatorIndex = constrain(g_attenuatorIndex + steps * g_attenuatorStep, int(g_minAttenuatorIndex), 255);
      shouldTune = false;
    }

    if (g_isSetupShown) {
      if (g_selectedSetting >= 0) {
        turnChipCapacitor(steps + boost);
        saveSoon();
      }
      else g_setupPage = constrain(g_setupPage + steps, 0, int(g_lastSetupPage));
      shouldTune = false;
    }

    if (g_isMemoryScreenShown) {
      if (g_isMemoryEditActive) {
        for (int i = 0; i != steps; i += direction) {
          g_editCharCode = g_editCharCode + direction;
          if (g_editCharCode == 31) g_editCharCode = 127;
          if (g_editCharCode > 127) g_editCharCode = 32;
        }
      } else {
        g_memoryIndex = g_memoryIndex + steps;
        if (g_memoryIndex < 0) g_memoryIndex = 0;
        if (g_isPresetBankShown) {
          if (g_memoryIndex > g_lastPresetIndex) g_memoryIndex = g_lastPresetIndex;
        } else {
          if (g_memoryIndex > LAST_MEMORY_SLOT) g_memoryIndex = LAST_MEMORY_SLOT;
        }
        cancelEmptyDelete();
      }
      shouldTune = false;
    }

    if (shouldTune)
    {

// ======================= Manage Squelch ========================= LWH
     if (!g_isMuted) {
      g_si4735.getCurrentReceivedSignalQuality();
      g_squelchSignalLevel = g_si4735.getCurrentRSSI();
      if (g_squelchSignalLevel >= g_squelchThreshold){
        if (g_isScanPaused == true) {
          g_si4735.setAudioMute(g_muteCommandOff); 
          g_lastSquelchOpenMs = millis();
        }
      } else {
        if (millis() - g_lastSquelchOpenMs > SQUELCH_HANG_MS) {
          g_si4735.setAudioMute(g_muteCommandOn);
        }
		 
      }
   }
// ================================================================   

      int tuneSteps = constrain(steps, -MAX_TUNE_STEPS, MAX_TUNE_STEPS) + boost;
      if (isCbChannelMode()) {
        stepCbChannel(constrain(steps, -MAX_TUNE_STEPS, MAX_TUNE_STEPS)); // channels are not accelerated
      } else if (g_currentMode == MODE_LSB || g_currentMode == MODE_USB || g_currentMode == MODE_CW) {
        int tunedKHz = g_si4735.getFrequency();
        int kHz = tunedKHz;
        if (turnSsbDial(tuneSteps, g_bfoTuneStepHz, g_bands[g_bandIndex].minimumFreq, g_bands[g_bandIndex].maximumFreq, kHz, g_bfoTuneOffsetHz)) startTransientMute();
        if (kHz != tunedKHz) g_si4735.setFrequency(kHz);
        g_bfoHz = g_bfoTuneOffsetHz;
        g_bands[g_bandIndex].lastBfoHz = g_bfoHz;
        applyAgcMode();
      } else  {
        const Band &band = g_bands[g_bandIndex];
        if (boost) tuneSteps = stepsToLimit(g_si4735.getFrequency(), tuneSteps, band.currentStep, band.minimumFreq, band.maximumFreq);
        g_si4735.stepFrequency(tuneSteps);
      }
      g_bands[g_bandIndex].currentFreq = g_si4735.getFrequency();
    }
    if (!g_isFmPresetModeActive and !g_isVolumeAdjustActive and !g_isAttenuatorAdjustActive and !g_isBrightnessAdjustActive and !g_isSetupShown and !g_isMemoryScreenShown and !g_isSquelchAdjustActive) refreshFrequency();  // LWH - added "and g_isSquelchAdjustActive"
  }
}

//=======================================================================================
void handleEncoderButton()  {
  //=======================================================================================
  //Encoder button
  if (digitalRead(PIN_ENCODER_SWITCH) == LOW and (g_isSecondPageShown or g_isThirdPageShown or g_isMainPageShown or g_isSubScreenShown)) {
      beep(1, 0);
      uint32_t startMs = millis();
      while (digitalRead(PIN_ENCODER_SWITCH) == LOW and millis() - startMs < 1000);
      if (digitalRead(PIN_ENCODER_SWITCH) == LOW) {
// long press encoder button
       beep(1, 0);
       g_isScreenTouched = readTouch(&g_touchX, &g_touchY);
       if (g_isScreenTouched) {
     //rotate display
        beep(1, 0);
        g_touchX = g_touchY = 0;
        bool wasScanPaused;
        if (g_isScanShown) {
          wasScanPaused = g_isScanPaused;
          g_isScanPaused = true;
          applyScanPauseState();
          g_scanOffsetColumns += g_scanCursorColumn - 159 + (g_isScreenVertical * 40);
        }
        g_isScreenVertical = !g_isScreenVertical;
        saveSettings();
        if (g_isScanShown) {
          g_scanCursorColumn = 159 - (g_isScreenVertical * 40);
          resetSweep();
          g_scanColumn = 0;
        }
        applyScreenRotation();
        if (g_isScanShown and !g_isStepListShown) tuneScanCursor();
        else refreshFrequency();
        g_lastBatteryUpdateMs = 0;
        publish();
        if (g_isScanShown) {
          g_isScanPaused = false;
          applyScanPauseState();
          g_isScanPaused = wasScanPaused;
          applyScanPauseState();
        }
        delay(500);
      //----end
       } else if (g_isMemoryScreenShown) {
      //preset / memo bank
        g_isPresetBankShown = !g_isPresetBankShown;
        g_isMemoryDeletePending = false; // the other bank shows another entry
        if (g_isPresetBankShown) {
          loadPresets();
          sortPresets();
          if (g_lastPresetIndex < 0) g_isPresetBankShown = false; else g_memoryIndex = 0;
        } else g_memoryIndex = 0;
      //----end
       } else {
      //BFO
        if (g_currentMode == MODE_LSB || g_currentMode == MODE_USB || g_currentMode == MODE_CW) {
          if (g_isBfoActive) g_isBfoActive = false; else g_isBfoActive = true;
          if (g_isVolumeAdjustActive) {
            g_isVolumeAdjustActive = false;
          }
          refreshFrequency();
          if (g_isScanShown) {
            if (g_isBfoActive and g_isScanPaused == false) {
              g_isScanPaused = true;
              applyScanPauseState();
            }
          }
        } else errorBeep();
       }
      } else {
        uint32_t startMs = millis(); 
        while (digitalRead(PIN_ENCODER_SWITCH) == HIGH and millis() - startMs < 400);
        if (digitalRead(PIN_ENCODER_SWITCH) == LOW) {
          while (digitalRead(PIN_ENCODER_SWITCH) == LOW);
          uint32_t startMs = millis(); 
          while (digitalRead(PIN_ENCODER_SWITCH) == HIGH and millis() - startMs < 400);
          if (digitalRead(PIN_ENCODER_SWITCH) == LOW) {
// triple press encoder button
            if ((g_currentMode != MODE_LSB) and (g_currentMode != MODE_USB) and (g_currentMode != MODE_CW) and (g_isSecondPageShown or g_isThirdPageShown or g_isMainPageShown or g_isRssiShown or g_isNewShown))   {
              seekStationAndTune(SEEK_DOWN, true);
            }
          } else {
// double press encoder button
            if ((g_currentMode != MODE_LSB) and (g_currentMode != MODE_USB) and (g_currentMode != MODE_CW) and (g_isSecondPageShown or g_isThirdPageShown or g_isMainPageShown or g_isRssiShown or g_isNewShown))   {
              seekStationAndTune(SEEK_UP, true);
            }
          }
        } else {
//short press encoder button
         bool shouldToggleVolume = true;
          
         if (g_isFmPresetModeActive) {// FM preset selection
            g_isFmPresetModeActive = false;
            refreshFrequency();
            shouldToggleVolume = false;
         }

         if (g_isBrightnessAdjustActive) {
            g_isBrightnessAdjustActive = false;
            shouldToggleVolume = false;
         }

         if (g_isAttenuatorAdjustActive) {
            g_isAttenuatorAdjustActive = false;
            refreshFrequency();
            shouldToggleVolume = false;
         }

         if (g_isSetupShown) shouldToggleVolume = false;

         if (g_isBfoActive and !g_isScanShown) { // closes the dialog
            g_isBfoActive = false;
            refreshFrequency();
            shouldToggleVolume = false;
         }

         if (g_isMemoryScreenShown) {
            if (g_isMemoryEditActive) {
              g_editCursorPosition++;
              if (g_editCursorPosition < 20) g_editCharCode = g_editMemoryLabel[g_editCursorPosition];
            } else {
              if (g_isPresetBankShown) {
                int tmpBand = findBandIndex(g_presets[g_memoryIndex].presetFrequency);
                if (tmpBand == 29 and (g_presets[g_memoryIndex].presetFrequency < 153 or g_presets[g_memoryIndex].presetFrequency > 30000)) {
                  errorBeep();
                } else {
                  beep(1, 0);
                  float frequency = g_presets[g_memoryIndex].presetFrequency;
                  recallStation(tmpBand, g_bandModes[tmpBand], tmpBand ? frequency : lroundf(frequency * 100));
                }
              } else {
                if (g_memoryBank[g_memoryIndex].freq < 153 or g_memoryBank[g_memoryIndex].freq > 30000) {
                  errorBeep();
                } else {
                  recallStation(g_memoryBank[g_memoryIndex].band & 0x1F, g_memoryBank[g_memoryIndex].band / 32, g_memoryBank[g_memoryIndex].freq);
                }
              }
              applyAgcMode();
            }
            shouldToggleVolume = false;
         }

         if (shouldToggleVolume) {
          // ================== Toggle between the volume control and the squelch control ========== LWH
          if (g_encoderClickCycle == 0) {
            g_isSquelchAdjustActive = false;
            g_lastSquelchOpenMs = 0;
          if (g_isVolumeAdjustActive) g_isVolumeAdjustActive = false; else g_isVolumeAdjustActive = true;
          }
          if (g_encoderClickCycle == 1) {
            g_isVolumeAdjustActive = false;
            if (g_isSquelchAdjustActive) g_isSquelchAdjustActive = false; else g_isSquelchAdjustActive = true;
          }
          if (g_encoderClickCycle == 2) {
            g_isVolumeAdjustActive = false;
            g_isSquelchAdjustActive = false;
            g_lastSquelchOpenMs = 0;
          }
          g_encoderClickCycle = g_encoderClickCycle + 1;
          if (g_encoderClickCycle == 3) g_encoderClickCycle = 0;
          if (!g_isSquelchAdjustActive) g_isSquelchButtonActive = false;
          // ==========================================================================
          if (g_isBfoActive) {
            g_isBfoActive = false;
          }
          refreshFrequency();
          if (g_isScanShown) {
            if (g_isVolumeAdjustActive and g_isScanPaused == false) {
              g_isScanPaused = true;
              applyScanPauseState();
            }
          }
         }
        }
      }
    while (digitalRead(PIN_ENCODER_SWITCH) == LOW);
  }
}

//=======================================================================================
void beep(int count, int gapMs) {
  //=======================================================================================
  if (g_isBeeperEnabled) {
    int toneMs = 100;
    for (int i = 0; i < count; i++) {
      ledcWriteTone(PIN_BEEPER, 2000);
      delay(toneMs);
      ledcWriteTone(PIN_BEEPER, 0);
      delay(gapMs);
    }
  }
}

//=======================================================================================
void errorBeep()  {
  //=======================================================================================
  beep(2, 100);
}
