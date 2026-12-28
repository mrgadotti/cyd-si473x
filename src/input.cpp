#include "state.h"
#include "input.h"
#include "display.h"
#include "radio.h"
#include "storage.h"
#include "ui_buttons.h"
#include "ui_scan.h"
#include "ui_memo.h"
#include "ui_setup.h"
#include "uitest.h"

const int MAX_TUNE_STEPS = 8;  // per retune; detents beyond it are dropped so tuning stops with the knob

void IRAM_ATTR handleEncoderInterrupt() {
  //=======================================================================================
  // rotary encoder events
  g_encoderEvent = g_encoder.process();
  if (g_encoderEvent) {
    if (g_encoderEvent == DIR_CW) g_encoderSteps += 1; else g_encoderSteps -= 1;          // Direction clockwise
  }
}

//=======================================================================================
bool readTouch(uint16_t *x, uint16_t *y) {
  //=======================================================================================
#ifdef UI_TEST
  if (uiTestPoll(x, y)) return true;
#endif
  return g_touch.getTouch(x, y);
}

//=======================================================================================
void handleEncoderRotation()  {
  //=======================================================================================
  int steps = g_encoderSteps.exchange(0); // detents arriving from now on wait for the next pass
  if (steps != 0)
  {
    bool shouldTune = true;
    int direction = steps > 0 ? 1 : -1;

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
        int oldCursorColumn = g_scanCursorColumn;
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
          for (int i = 319 - (portraitShift * 2); i > (abs(g_scanCursorColumn) - 1); i--) {
            g_scanRssiY[i] = g_scanRssiY[int(i + g_scanCursorColumn)];
            g_scanSnr[i] = g_scanSnr[int(i + g_scanCursorColumn)];
          }
          for (int i = 0; i < abs(g_scanCursorColumn) and i < (320 - (portraitShift * 2)); i++) {
            g_scanRssiY[i] = 198 + portraitShift;
            g_scanSnr[i] = 0;
          }
          g_scanOffsetColumns += g_scanCursorColumn;
          g_scanCursorColumn = 0;
          restartSweep();
          drawScanGraph();
          drawScanLabels(true);
          g_scanColumn = 0;
        } else {
          if (trunc(g_scanCursorColumn) > (319 - (portraitShift * 2))) {
            for (int i = g_scanCursorColumn - 319 + (portraitShift * 2); i < (320 - (portraitShift * 2)); i++) {
              g_scanRssiY[int(i - g_scanCursorColumn + 319 - (portraitShift * 2))] = g_scanRssiY[i];
              g_scanSnr[int(i - g_scanCursorColumn + 319 - (portraitShift * 2))] = g_scanSnr[i];
            }
            for (int i = max(0, int(639 - (portraitShift * 4) - g_scanCursorColumn)); i < (320 - (portraitShift * 2)); i++) {
              g_scanRssiY[i] = 198 + portraitShift;
              g_scanSnr[i] = 0;
            }
            g_scanOffsetColumns += g_scanCursorColumn - 319 + (portraitShift * 2);
            g_scanCursorColumn = 319 - (portraitShift * 2);
            restartSweep();
            drawScanGraph();
            drawScanLabels(true);
            g_scanColumn = 0;
          } else {
            if (direction != 1) g_scanCursorColumn -= 10;
            drawScanColumn(oldCursorColumn);
            if (direction != 1) g_scanCursorColumn += 10;
            drawScanColumn(g_scanCursorColumn);
            drawScanLabels(true);
          }
        }
      }
      shouldTune = false;
    }

    if (g_isBfoActive)  {
#ifdef USE_SI5351
      g_manualBfoHz = 0;
      g_si5351Frequency = g_si5351Frequency + steps * g_si5351Step;
      g_isSi5351Calibrated = false;
      g_si5351wire.set_freq(g_si5351Frequency, SI5351_CLOCK_OUTPUT);
      shouldTune = false;
#endif

#ifdef USE_CRYSTAL
      for (int i = 0; i != steps; i += direction) {
        int nextHz = g_manualBfoHz + direction * g_manualBfoStepHz;
        if (nextHz <= 999 and nextHz >= -999) g_manualBfoHz = nextHz;
      }
      shouldTune = false;
#endif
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
      if (g_isSquelchOnRssi) {
        g_squelchSignalLevel = g_latestRssi;
      } else {
        g_squelchSignalLevel = g_latestSnr;
      }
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
      g_setupPage = g_setupPage + steps;
      if (g_setupPage < 0) g_setupPage = 0;
      if (g_setupPage > g_lastSetupPage) g_setupPage = g_lastSetupPage;
      drawButton(LAYOUT_SETUP, 0, BUTTON_STATE_NORMAL);
      drawButton(LAYOUT_SETUP, 1, BUTTON_STATE_NORMAL);
      drawSetupPage();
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
        if (cancelEmptyDelete()) drawButtons(LAYOUT_MEMORY);
        drawMemoryList();
      }
      shouldTune = false;
    }

    if (shouldTune)
    {

// ======================= Manage Squelch ========================= LWH
     if (!g_isMuted) {
      g_si4735.getCurrentReceivedSignalQuality();
      if (g_isSquelchOnRssi){
        g_squelchSignalLevel = g_si4735.getCurrentRSSI();
      } else {
        g_squelchSignalLevel = g_si4735.getCurrentSNR();
										   
      }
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

      int tuneSteps = constrain(steps, -MAX_TUNE_STEPS, MAX_TUNE_STEPS);
      if (g_currentMode == MODE_LSB || g_currentMode == MODE_USB || g_currentMode == MODE_CW) {
        int tunedKHz = g_si4735.getFrequency();
        int kHz = tunedKHz;
        if (turnSsbDial(tuneSteps, g_bfoTuneStepHz, g_bands[g_bandIndex].minimumFreq, g_bands[g_bandIndex].maximumFreq, kHz, g_bfoTuneOffsetHz)) startTransientMute();
        if (kHz != tunedKHz) g_si4735.setFrequency(kHz);
        g_bfoHz = g_bfoTuneOffsetHz;
        g_bands[g_bandIndex].lastBfoHz = g_bfoHz;
        applyAgcMode();
      } else  {
        g_si4735.stepFrequency(tuneSteps);
      }
      g_bands[g_bandIndex].currentFreq = g_si4735.getFrequency();
    }
    if (!g_isFmPresetModeActive and !g_isVolumeAdjustActive and !g_isAttenuatorAdjustActive and !g_isBrightnessAdjustActive and !g_isSetupShown and !g_isMemoryScreenShown and !g_isSquelchAdjustActive) updateFrequencyDisplay();  // LWH - added "and g_isSquelchAdjustActive"
    if (g_isScanShown) {
      drawScanIndicators();
      drawScanSignalReadout();
    }
  }
}

//=======================================================================================
void handleEncoderButton()  {
  //=======================================================================================
  //Encoder button
  if (digitalRead(PIN_ENCODER_SWITCH) == LOW and (g_isSecondPageShown or g_isMainPageShown or g_isSubScreenShown)) {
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
        g_pendingScreenVertical = g_isScreenVertical;
        if (g_isScanShown) {
          g_scanCursorColumn = 159 - (g_isScreenVertical * 40);
          resetSweep();
          drawScanGraph();
          drawScanLabels(true);
          g_scanColumn = 0;
        }
        applyScreenRotation();
        redrawCurrentScreen();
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
        if (g_isPresetBankShown) {
          loadPresets();
          sortPresets();
          if (g_lastPresetIndex < 0) g_isPresetBankShown = false; else g_memoryIndex = 0;
        } else g_memoryIndex = 0;
        drawButtons(LAYOUT_MEMORY);
        if (cancelEmptyDelete()) drawButtons(LAYOUT_MEMORY);
        drawMemoryList();
      //----end
       } else {
      //BFO
        if (g_currentMode == MODE_LSB || g_currentMode == MODE_USB || g_currentMode == MODE_CW) {
          if (g_isBfoActive) g_isBfoActive = false; else g_isBfoActive = true;
          if (g_isMainPageShown) {
            if (g_isBfoActive) drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_BFO, BUTTON_STATE_SELECTED); else drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_BFO, BUTTON_STATE_NORMAL);
            drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_STEP, BUTTON_STATE_NORMAL);
          }
          if (g_isVolumeAdjustActive) {
            g_isVolumeAdjustActive = false;
            if (g_isMainPageShown) drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_VOLUME, BUTTON_STATE_NORMAL);
          }
          g_isBfoTransitionPending = true;
          updateFrequencyDisplay();
          if (g_isScanShown) {
            drawButton(LAYOUT_SCAN, 2, BUTTON_STATE_NORMAL);
            if (g_isBfoActive) {
              if (g_isScanPaused == false) {
                g_isScanPaused = true;
                applyScanPauseState();
              }
            } else {
              drawScanIndicators();
              drawScanSignalReadout();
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
            if ((g_currentMode != MODE_LSB) and (g_currentMode != MODE_USB) and (g_currentMode != MODE_CW) and (g_isSecondPageShown or g_isMainPageShown))   {
              g_isSeeking = true;
              drawSeekIndicator(1);
              if (g_isSecondPageShown) drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_SEEK_DOWN, BUTTON_STATE_SELECTED);
              if (g_currentMode != MODE_FM) {
                if (g_bands[g_bandIndex].bandType == MW_BAND_TYPE || g_bands[g_bandIndex].bandType == LW_BAND_TYPE) {
                  g_si4735.setSeekAmSpacing(1);
                  g_si4735.setSeekAmLimits(g_bands[g_bandIndex].minimumFreq, g_bands[g_bandIndex].maximumFreq);
                }
                else {
                  g_bandIndex = 29;// all sw
                  g_si4735.setSeekAmSpacing(1);
                  g_si4735.setSeekAmLimits(g_bands[g_bandIndex].minimumFreq, g_bands[g_bandIndex].maximumFreq);
                }
              }
              g_si4735.seekStationProgress(showSeekFrequency, shouldStopSeeking,  SEEK_DOWN);
              delay(300);
              g_isSeeking = false;
              if (g_isSecondPageShown) drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_SEEK_DOWN, BUTTON_STATE_NORMAL);
              g_currentFrequency = g_si4735.getFrequency();
              g_bands[g_bandIndex].currentFreq = g_currentFrequency ;
              g_previousFrequency = g_currentFrequency;
              drawFrequency(g_currentFrequency, 0);
              delay(300);
              g_encoderSteps = 0; // the turn that stopped the seek must not tune too
            }
          } else {
// double press encoder button
            if ((g_currentMode != MODE_LSB) and (g_currentMode != MODE_USB) and (g_currentMode != MODE_CW) and (g_isSecondPageShown or g_isMainPageShown))   {
              g_isSeeking = true;
              drawSeekIndicator(0);
              if (g_isSecondPageShown) drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_SEEK_UP, BUTTON_STATE_SELECTED);
              if (g_currentMode != MODE_FM) {
                if (g_bands[g_bandIndex].bandType == MW_BAND_TYPE || g_bands[g_bandIndex].bandType == LW_BAND_TYPE) {
                  g_si4735.setSeekAmSpacing(1);
                  g_si4735.setSeekAmLimits(g_bands[g_bandIndex].minimumFreq, g_bands[g_bandIndex].maximumFreq);
                } else {
                  g_bandIndex = 29;// all sw
                  g_si4735.setSeekAmSpacing(1);
                  g_si4735.setSeekAmLimits(g_bands[g_bandIndex].minimumFreq, g_bands[g_bandIndex].maximumFreq);
                }
              }
              g_si4735.seekStationProgress(showSeekFrequency, shouldStopSeeking,  SEEK_UP);
              delay(300);
              g_isSeeking = false;
              if (g_isSecondPageShown) drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_SEEK_UP, BUTTON_STATE_NORMAL);
              g_currentFrequency = g_si4735.getFrequency();
              g_bands[g_bandIndex].currentFreq = g_currentFrequency ;
              g_previousFrequency = g_currentFrequency;
              drawFrequency(g_currentFrequency, 0);
              delay(300);
              g_encoderSteps = 0; // the turn that stopped the seek must not tune too
            }
          }
        } else {
//short press encoder button
         bool shouldToggleVolume = true;
          
         if (g_isFmPresetModeActive) {// FM preset selection
            g_isFmPresetModeActive = false;
            drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_FM, BUTTON_STATE_NORMAL);
            drawFrequencyPanel();
            shouldToggleVolume = false;
         }

         if (g_isBrightnessAdjustActive) {
            g_isBrightnessAdjustActive = false;
            drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_LIGHT, BUTTON_STATE_NORMAL);
            shouldToggleVolume = false;
         }

         if (g_isAttenuatorAdjustActive) {
            g_isAttenuatorAdjustActive = false;
            updateFrequencyDisplay();
            if (g_isMainPageShown) drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_ATTENUATOR, BUTTON_STATE_NORMAL);
            shouldToggleVolume = false;
         }

         if (g_isSetupShown) shouldToggleVolume = false;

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
                  selectBandMode(tmpBand, g_bandModes[tmpBand]);
                  if (tmpBand) g_si4735.setFrequency(g_presets[g_memoryIndex].presetFrequency); else g_si4735.setFrequency(g_presets[g_memoryIndex].presetFrequency * 100);
                  g_bands[g_bandIndex].currentFreq = g_si4735.getFrequency();
                  updateFrequencyDisplay();
                  drawMemoryList();
                }
              } else {
                if (g_memoryBank[g_memoryIndex].freq < 153 or g_memoryBank[g_memoryIndex].freq > 30000) {
                  errorBeep();
                } else {
                  selectBandMode(g_memoryBank[g_memoryIndex].band & 0x1F, g_memoryBank[g_memoryIndex].band / 32);
                  g_si4735.setFrequency(g_memoryBank[g_memoryIndex].freq);
                  g_bands[g_bandIndex].currentFreq = g_memoryBank[g_memoryIndex].freq;
                  updateFrequencyDisplay();
                }
              }
              applyAgcMode();
            }
            shouldToggleVolume = false;
         }

#ifdef USE_SI5351
         if (g_isMainPageShown) {
            if ((g_isBfoActive) and (g_isSi5351Calibrated == false)) {
              g_isSi5351Calibrated = true;
              g_si5351Calibration = 3276800 - g_si5351Frequency;
              updateFrequencyDisplay();
              shouldToggleVolume = false;
            }
         }
#endif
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
          // ==========================================================================
          if (g_isMainPageShown) {
            if (g_isVolumeAdjustActive) drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_VOLUME, BUTTON_STATE_SELECTED); else drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_VOLUME, BUTTON_STATE_NORMAL);
          }
          if (g_isBfoActive) {
            g_isBfoActive = false;
            if (g_isMainPageShown) drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_BFO, BUTTON_STATE_NORMAL);
          }
          updateFrequencyDisplay();
          if (g_isScanShown) {
            if (g_isVolumeAdjustActive) {
              if (g_isScanPaused == false) {
                g_isScanPaused = true;
                applyScanPauseState();
              }
            } else {
              drawScanIndicators();
              drawScanSignalReadout();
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
