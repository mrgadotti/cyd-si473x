#include "state.h"
#include "ui_scan.h"
#include "control.h"
#include "radio.h"
#include "input.h"
#include "ui_buttons.h"

//=======================================================================================
void applyScanPauseState() {
  //=======================================================================================
  int portraitShift = g_isScreenVertical * 40;
  if (g_isScanPaused) {
    g_si4735.setAudioMute(g_muteCommandOff);
    if (g_bands[g_bandIndex].bandType == MW_BAND_TYPE or g_bands[g_bandIndex].bandType == LW_BAND_TYPE) g_si4735.setFrequencyStep(g_mwStepKHz);
    else if (g_currentMode == MODE_FM) g_si4735.setFrequencyStep(g_fmStep10KHz);
    else g_si4735.setFrequencyStep(g_swStepKHz);
    tuneScanFrequency(g_scanOriginFrequency + int((g_scanCursorColumn - 159 + portraitShift + g_scanOffsetColumns) * g_scanStepPerColumn));
    g_agcMode = g_agcModeBeforeScan;
    applyAgcMode();
  } else {
    g_si4735.setAudioMute(g_muteCommandOn);
    g_si4735.setFrequencyStep(1);
    g_scanTunedFrequency = g_scanOriginFrequency + int((g_scanOffsetColumns - 159 + portraitShift + g_scanColumn) * g_scanStepPerColumn);
    tuneScanFrequency(g_scanTunedFrequency);
    if (g_currentMode == MODE_LSB or g_currentMode == MODE_USB or g_currentMode == MODE_CW) g_bands[g_bandIndex].lastBfoHz = g_bfoHz = 0;
    g_agcMode = 0;
    applyAgcMode();
  }
}

//=======================================================================================
void tuneScanCursor() {
  //=======================================================================================
  tuneScanFrequency(g_scanOriginFrequency + int((g_scanCursorColumn - 159 + (g_isScreenVertical * 40) + g_scanOffsetColumns) * g_scanStepPerColumn));
  refreshFrequency();
}

//=======================================================================================
void updateScanBandEdges() {
  //=======================================================================================
  // last column below the band (-1: none) and first column above it (screen width: none)
  int portraitShift = g_isScreenVertical * 40;
  int width = 320 - (portraitShift * 2);
  g_scanBandStartColumn = -1;
  g_scanBandEndColumn = width;
  for (int column = 0; column < width; column++) {
    float frequency = g_scanOriginFrequency + ((column - 159 + portraitShift + g_scanOffsetColumns) * g_scanStepPerColumn);
    if (frequency > g_bands[g_bandIndex].maximumFreq and g_scanBandEndColumn == width) g_scanBandEndColumn = column;
    if (frequency < g_bands[g_bandIndex].minimumFreq) g_scanBandStartColumn = column;
  }
}

//=======================================================================================
void restartSweep() { // after the view moved: the samples are kept
  //=======================================================================================
  g_isScanFirstSweep = true;
  for (int i = 0; i < 320; i++) g_isScanColumnMarked[i] = false;
  updateScanBandEdges();
}

//=======================================================================================
void resetSweep() { // also forgets the samples
  //=======================================================================================
  int portraitWidthLoss = g_isScreenVertical * 80;
  restartSweep();
  g_scanTunedFrequency = g_scanOriginFrequency + int((g_scanOffsetColumns - 159 + portraitWidthLoss) * g_scanStepPerColumn);
  portENTER_CRITICAL(&g_scanMux);
  for (int column = 0; column < (320 - portraitWidthLoss); column++) {
    g_scanRssiY[column] = scanBaseY(g_isScreenVertical);
    g_scanSnr[column] = 0;
  }
  portEXIT_CRITICAL(&g_scanMux);
}

//=======================================================================================
void advanceScan() {
  //=======================================================================================
  int portraitShift = g_isScreenVertical * 40;
  bool shouldRetune = false;
  g_scanColumn = (int(g_scanTunedFrequency - g_scanOriginFrequency) / g_scanStepPerColumn) + 159 - portraitShift - g_scanOffsetColumns;
  if (g_scanColumn < 0) g_scanColumn = 0;
  if (g_scanColumn >= g_scanBandEndColumn and !g_isScanFirstSweep) {
    g_scanColumn = 0;
    shouldRetune = true;
  }
  if (g_scanColumn > (319 - (portraitShift * 2))) {
    g_scanColumn = 0;
    shouldRetune = true;
    g_isScanFirstSweep = false;
  }
  if (g_scanColumn < 0) {
    g_scanColumn = 0;
    shouldRetune = true;
  }
  if (g_scanColumn <= g_scanBandStartColumn and !g_isScanFirstSweep) {
    g_scanColumn = min(g_scanBandStartColumn + 1, 319 - (portraitShift * 2));
    shouldRetune = true;
  }
  if (shouldRetune) {
    tuneScanFrequency(g_scanOriginFrequency + int((g_scanOffsetColumns - 159 + portraitShift + g_scanColumn) * g_scanStepPerColumn));
  } else {
    if (g_scanColumn == g_lastScanColumn) g_scanRssiY[g_scanColumn] = (g_scanRssiY[g_scanColumn] + measureScanSignal(true)) / 2; else g_scanRssiY[g_scanColumn] = measureScanSignal(true);
    if (g_scanColumn == g_lastScanColumn) g_scanSnr[g_scanColumn] = (g_scanSnr[g_scanColumn] + measureScanSignal(false)) / 2; else g_scanSnr[g_scanColumn] = measureScanSignal(false);
    if (g_scanSnr[g_scanColumn] >= g_scanMarkSnrThreshold and g_scanColumn > g_scanBandStartColumn and g_scanColumn < g_scanBandEndColumn) g_isScanColumnMarked[g_scanColumn] = true;
    if (g_scanStepPerColumn < 1) {
      for (int i = 1; i < 1 / g_scanStepPerColumn; i++) {
        g_scanColumn++;
        if (g_scanColumn < (320 - (portraitShift * 2))) {
          if ((g_currentMode == MODE_LSB or g_currentMode == MODE_USB or g_currentMode == MODE_CW) and !g_isScanFirstSweep) {
            g_si4735.setSSBBfo(1000 * g_scanStepPerColumn * i);
            g_scanRssiY[g_scanColumn] = measureScanSignal(true);
            g_scanSnr[g_scanColumn] = measureScanSignal(false);
          } else {
            g_scanRssiY[g_scanColumn] = g_scanRssiY[g_scanColumn - 1];
            g_scanSnr[g_scanColumn] = g_scanSnr[g_scanColumn - 1];
          }
          if (g_scanSnr[g_scanColumn] >= g_scanMarkSnrThreshold) g_isScanColumnMarked[g_scanColumn] = true;
        }
      }
      if ((g_currentMode == MODE_LSB or g_currentMode == MODE_USB or g_currentMode == MODE_CW) and !g_isScanFirstSweep) g_si4735.setSSBBfo(0);
    }
    g_lastScanColumn = g_scanColumn;

    publish();
    if (g_isScanFirstSweep) tuneScanFrequency(g_scanOriginFrequency + int((g_scanOffsetColumns - 159 + portraitShift + g_scanColumn + 1) * g_scanStepPerColumn)); else stepScanFrequencyUp();
  }
}

//=======================================================================================
void closeScanScreen() {
  //=======================================================================================
  g_scanStepPerColumn = 0;
  g_isScanPaused = true;
  applyScanPauseState();
  if (g_currentMode == MODE_LSB or g_currentMode == MODE_USB or g_currentMode == MODE_CW) g_bands[g_bandIndex].lastBfoHz = g_bfoHz = 0;
  if (g_isMuted) g_si4735.setAudioMute(g_muteCommandOn);
  g_isScanShown = false;
  showSecondPage(); //Draw third layer
}

//=======================================================================================
void handleScanScreen() {
  //=======================================================================================
        int portraitShift = g_isScreenVertical * 40;
        if (SCOPE_HEADER_ZONE.contains(g_touchX, g_touchY) and !g_isVolumeAdjustActive) {
          beep(1, 0);
          closeScanScreen();
          g_touchX = g_touchY = 0;
          delay(200);    
        }
        if (g_touchY >= SCAN_TOP_Y and g_touchY < scanBaseY(g_isScreenVertical)) {
          beep(1, 0);
          if (g_isScanPaused) {
//Select frequency on graph 
            float previousOffset = g_scanOffsetColumns;   
            if (g_touchX < 40 and (g_scanOriginFrequency + int((g_scanOffsetColumns - 159 + portraitShift) * g_scanStepPerColumn)) > g_bands[g_bandIndex].minimumFreq) g_scanOffsetColumns -= (40 - g_touchX);
            if (g_touchX > (280 - (portraitShift * 2)) and (g_scanOriginFrequency + int((g_scanOffsetColumns + 160 - portraitShift) * g_scanStepPerColumn)) < g_bands[g_bandIndex].maximumFreq) g_scanOffsetColumns += (g_touchX - 280 + (portraitShift * 2));
            float tappedFrequency = g_scanOriginFrequency + int((g_touchX - 159 + portraitShift + g_scanOffsetColumns) * g_scanStepPerColumn);
            int previousCursorColumn = g_scanCursorColumn;
            if (tappedFrequency <= g_bands[g_bandIndex].maximumFreq and tappedFrequency >= g_bands[g_bandIndex].minimumFreq) {
              g_scanCursorColumn = g_touchX;
            } else {
              if (previousOffset != g_scanOffsetColumns) {
                if (tappedFrequency > g_bands[g_bandIndex].maximumFreq) {
                  g_scanOffsetColumns -= ((tappedFrequency - g_bands[g_bandIndex].maximumFreq) / g_scanStepPerColumn);
                } else {
                  g_scanOffsetColumns += ((g_bands[g_bandIndex].minimumFreq - tappedFrequency) / g_scanStepPerColumn);
                }
                tappedFrequency = g_scanOriginFrequency + int((g_touchX - 159 + portraitShift + g_scanOffsetColumns) * g_scanStepPerColumn);
                g_scanCursorColumn = g_touchX;
              }
            }
            if (previousCursorColumn != g_scanCursorColumn or previousOffset != g_scanOffsetColumns) {
              tuneScanFrequency(tappedFrequency);
              if (g_currentMode == MODE_LSB or g_currentMode == MODE_USB or g_currentMode == MODE_CW) g_bands[g_bandIndex].lastBfoHz = g_bfoHz = 0;
              if (previousOffset != g_scanOffsetColumns) {
                previousOffset = min(abs(previousOffset - g_scanOffsetColumns), float(320 - (portraitShift * 2))); // a view far outside the band can jump more than one screen
                portENTER_CRITICAL(&g_scanMux);
                if (g_touchX < 40) {
                  for (int i = 319 - (portraitShift * 2); i > previousOffset - 1; i--) {
                    g_scanRssiY[i] = g_scanRssiY[i - int(previousOffset)];
                    g_scanSnr[i] = g_scanSnr[i - int(previousOffset)];
                  }
                  for (int i = 0; i < previousOffset; i++) {
                    g_scanRssiY[i] = scanBaseY(g_isScreenVertical);
                    g_scanSnr[i] = 0;
                  }
                } else {
                  for (int i = previousOffset; i < (320 - (portraitShift * 2)); i++) {
                    g_scanRssiY[i - int(previousOffset)] = g_scanRssiY[i];
                    g_scanSnr[i - int(previousOffset)] = g_scanSnr[i];
                  }
                  for (int i = 320 - (portraitShift * 2) - previousOffset; i < (320 - (portraitShift * 2)); i++) {
                    g_scanRssiY[i] = scanBaseY(g_isScreenVertical);
                    g_scanSnr[i] = 0;
                  }
                }
                portEXIT_CRITICAL(&g_scanMux);
                restartSweep();
                g_scanTunedFrequency = g_scanOriginFrequency + int((g_scanOffsetColumns - 159 + portraitShift) * g_scanStepPerColumn);
                g_scanColumn = 0;
              }
              refreshFrequency();
            }
          } else {
//tap on graph if non pause for signal scale
            if (g_isScanFirstSweep) {
              errorBeep();
            } else {
              beep(1, 0);
              int peakY = scanBaseY(g_isScreenVertical);
              float scaleFactor = 0;
              for (int i = 0; i < (320 - (portraitShift * 2)); i++) {
                scaleFactor += scanBaseY(g_isScreenVertical) - g_scanRssiY[i];
                if (g_scanRssiY[i] < peakY) peakY = g_scanRssiY[i];
              }
              scaleFactor = ((scanBaseY(g_isScreenVertical) - SCAN_TOP_Y) * 7 / 5) / (float(scaleFactor) / (320 - (portraitShift * 2)));
              int highest = scanBaseY(g_isScreenVertical) - SCAN_TOP_Y - 2;
              if ((scanBaseY(g_isScreenVertical) - peakY) * scaleFactor > highest) scaleFactor = highest / float(scanBaseY(g_isScreenVertical) - peakY);
              if (scaleFactor != 1 and scaleFactor > 0) {
                if ((g_scanRssiPixelsPerDbuv * scaleFactor) > 10) scaleFactor = 10 / g_scanRssiPixelsPerDbuv;
                g_scanRssiPixelsPerDbuv *= scaleFactor;
                portENTER_CRITICAL(&g_scanMux);
                for (int i = 0; i < (320 - (portraitShift * 2)); i++) g_scanRssiY[i] = scanBaseY(g_isScreenVertical) - ((scanBaseY(g_isScreenVertical) - g_scanRssiY[i]) * scaleFactor);
                portEXIT_CRITICAL(&g_scanMux);
              }
            }
          }
        }
        //Check which button is pressed
          int n = pressTouchedButton(LAYOUT_SCAN);
          if (n >= 0) {
            if (n == 0) { //SPAN
              g_scanOffsetColumns += g_scanCursorColumn - 159 + portraitShift;
              g_scanCursorColumn = 159 - portraitShift;
              g_scanStepPerColumn *= 2;
              if (g_scanStepPerColumn > g_scanZoomMaxStep) g_scanStepPerColumn = g_scanZoomMinStep;
              if (g_scanStepPerColumn == g_scanZoomMinStep) g_scanOffsetColumns *= (g_scanZoomMaxStep / g_scanZoomMinStep); else g_scanOffsetColumns /= 2;
              g_isScanPaused = false;
              applyScanPauseState();
              resetSweep();
            }

            if (n == 1) { //STOP
              g_isScanPaused = !g_isScanPaused;
              applyScanPauseState();
            }

            if (n == 2) { //STEP
              if (g_currentMode == MODE_LSB or g_currentMode == MODE_USB or g_currentMode == MODE_CW) {
                if (g_isBfoActive) applyStepChange(); else errorBeep();
              } else {
                g_isScanPaused = true;
                applyScanPauseState();
                g_isStepListShown = true;
                              }
            }
            
            if (n == 3) { //BACK
              g_isScanPaused = true;
              applyScanPauseState();
              g_bands[g_bandIndex].currentFreq = g_si4735.getFrequency();
              if (g_currentMode == MODE_LSB or g_currentMode == MODE_USB or g_currentMode == MODE_CW) g_bands[g_bandIndex].lastBfoHz = g_bfoHz = 0;
              if (g_isMuted) g_si4735.setAudioMute(g_muteCommandOn);
              g_isScanShown = false;
              beep(1, 0);
              showSecondPage(); //Draw third layer
            }
          }
}

//=======================================================================================
void openScanScreen() {
  //=======================================================================================
            int portraitShift = g_isScreenVertical * 40;
            g_isScanShown = true;
            g_agcModeBeforeScan = g_agcMode;
            clearCwShift(); // the scope zeroes the BFO
            g_scanOriginFrequency = g_si4735.getFrequency();
            if (g_currentMode == MODE_USB or g_currentMode == MODE_LSB or g_currentMode == MODE_CW) {
              g_scanOriginFrequency -= (g_bfoHz / 1000);
              g_bfoHz = g_bfoTuneOffsetHz = g_bands[g_bandIndex].lastBfoHz = 0;
              g_si4735.setSSBBfo(g_manualBfoHz);
              g_si4735.setFrequency(g_scanOriginFrequency);
            }

            //min & max scale
            if (g_isScanAutoScaleEnabled) {
              float stepNeeded = float(g_bands[g_bandIndex].maximumFreq - g_bands[g_bandIndex].minimumFreq) / (320 - (portraitShift * 2));
              float candidateStep = g_scanMaxStepSetting / 2;
              // a band narrower than the finest step matches no candidate below
              g_scanZoomMinStep = g_scanMinStepSetting;
              g_scanZoomMaxStep = g_scanMinStepSetting * 2;
              while (candidateStep >= g_scanMinStepSetting) {
                if (stepNeeded > candidateStep) {
                  g_scanZoomMinStep = candidateStep / 4;
                  g_scanZoomMaxStep = candidateStep * 2;
                  candidateStep = 0;
                }
                candidateStep /= 2;
              }
              if (g_scanZoomMinStep > 0.5) g_scanZoomMinStep = 0.5;
              if ((g_scanZoomMinStep < g_scanMinStepSetting) or (g_currentMode == MODE_USB or g_currentMode == MODE_LSB or g_currentMode == MODE_CW)) g_scanZoomMinStep = g_scanMinStepSetting;
              if (g_scanZoomMaxStep == g_scanMinStepSetting) g_scanZoomMaxStep *= 2;
            } else {
              g_scanZoomMinStep = g_scanMinStepSetting;
              g_scanZoomMaxStep = g_scanMaxStepSetting;
            }
            g_scanStepPerColumn = g_scanZoomMaxStep / 2;
            
            g_scanCursorColumn = 159 - portraitShift;
            g_scanOffsetColumns = 0;
            tuneScanCursor();
            g_isScanPaused = false;
            applyScanPauseState();
            resetSweep();
            g_scanRssiPixelsPerDbuv = 1.5 + (portraitShift / 80);
            g_isSecondPageShown = false;
            g_isSubScreenShown  = true;
}
