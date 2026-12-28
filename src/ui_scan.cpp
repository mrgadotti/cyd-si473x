#include "state.h"
#include "ui_scan.h"
#include "display.h"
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
    drawButton(LAYOUT_SCAN, 1, BUTTON_STATE_ACTIVE);
  } else {
    g_si4735.setAudioMute(g_muteCommandOn);
    g_si4735.setFrequencyStep(1);
    g_scanTunedFrequency = g_scanOriginFrequency + int((g_scanOffsetColumns - 159 + portraitShift + g_scanColumn) * g_scanStepPerColumn);
    tuneScanFrequency(g_scanTunedFrequency);
    if (g_currentMode == MODE_LSB or g_currentMode == MODE_USB or g_currentMode == MODE_CW) g_bands[g_bandIndex].lastBfoHz = g_bfoHz = 0;
    g_agcMode = 0;
    applyAgcMode();
    drawButton(LAYOUT_SCAN, 1, BUTTON_STATE_NORMAL);
  }
}

//=======================================================================================
void drawScanSignalReadout() {
  //=======================================================================================
  int portraitShift = g_isScreenVertical * 40;
  g_tft.setTextSize(1);
  g_tft.setTextColor(TFT_WHITE, TFT_GREY);
  g_tft.setTextDatum(BL_DATUM);
  if (g_isScanPaused) g_tft.drawString("RSSI " + String(g_si4735.getCurrentRSSI()) + " dBuV ", 130 - portraitShift, 70); else g_tft.drawString("RSSI " + String((198 - g_scanRssiY[int(g_scanCursorColumn)]) / g_scanRssiPixelsPerDbuv, 0) + " dBuV ", 130 - portraitShift, 70);
  g_tft.setTextColor(TFT_ORANGE, TFT_GREY);
  if (g_isScanPaused) g_tft.drawString(" SNR " + String(g_si4735.getCurrentSNR()) + " dB ", 130 - portraitShift, 80); else g_tft.drawString(" SNR " + String(g_scanSnr[int(g_scanCursorColumn)]) + " dB ", 130 - portraitShift, 80);
}

//=======================================================================================
void drawScanScreen() {
  //=======================================================================================
  tuneScanFrequency(g_scanOriginFrequency + int((g_scanCursorColumn - 159 + (g_isScreenVertical * 40) + g_scanOffsetColumns) * g_scanStepPerColumn));
  updateFrequencyDisplay();
  drawList(LAYOUT_SCAN, String(g_bands[g_bandIndex].bandName) + " BAND SCOPE");
//indicators
  drawScanIndicators();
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
  for (int column = 0; column < (320 - portraitWidthLoss); column++) {
    g_scanRssiY[column] = 198 + (portraitWidthLoss / 2);
    g_scanSnr[column] = 0;
  }
}

//=======================================================================================
void drawScanGraph() {
  //=======================================================================================
  int portraitWidthLoss = g_isScreenVertical * 80;
  for (int column = 0; column < (320 - portraitWidthLoss); column++) {
    g_scanGridLineType[column] = 0;
    drawScanColumn(column);
  }
}

//=======================================================================================
void drawScanColumn(int column) {
  //=======================================================================================
  int portraitShift = g_isScreenVertical * 40;
  
  int columnFrequency = g_scanOriginFrequency + ((column - 159 + portraitShift + g_scanOffsetColumns) * g_scanStepPerColumn);
  bool isGridLine = false;

//cursor
  if (column == int(g_scanCursorColumn)) {
    g_tft.drawLine(int(g_scanCursorColumn), 81, int(g_scanCursorColumn), 198 + portraitShift, TFT_RED);
    drawScanSignalReadout();
  } else {
    int16_t barColor = TFT_NAVY;
    int16_t backColor = TFT_BLACK;

//scale line main
    if (!g_scanGridLineType[column]) {
      if (g_scanStepPerColumn > 4) {
        if ((columnFrequency - (int(columnFrequency / 1000) * 1000)) < g_scanStepPerColumn) g_scanGridLineType[column] = 2;
      } else {
        if ((columnFrequency - (int(columnFrequency / 100) * 100)) < g_scanStepPerColumn) {
          if (!g_wasPreviousColumnGridLine) g_scanGridLineType[column] = 2;
          if (g_scanStepPerColumn < 2) isGridLine = true;
        }
      }
    }
    if (g_scanGridLineType[column] == 2) {
      barColor = TFT_BLACK;
      backColor = TFT_OLIVE;
    }
//SNR
    if (g_scanSnr[column] > 0) {
      barColor = TFT_NAVY + 0x8000;
      if (g_scanSnr[column] < 16) {
        barColor += (g_scanSnr[column] * 2048);
      } else {
        barColor = 0xF810;
        if (g_scanSnr[column] < 24) barColor += ((g_scanSnr[column] - 16) * 258); else barColor = 0xFF1E;
      }
    }

//overflow BAND
    float exactFrequency = g_scanOriginFrequency + ((column - 159 + portraitShift + g_scanOffsetColumns) * g_scanStepPerColumn);
    if (exactFrequency > g_bands[g_bandIndex].maximumFreq or exactFrequency < g_bands[g_bandIndex].minimumFreq) barColor = TFT_GREY;

//RSSI background
    int rssiY = g_scanRssiY[column];
    if (rssiY < 82) rssiY = 82;
    g_tft.drawLine(column, rssiY + 1, column, 198 + portraitShift, barColor);
    g_tft.drawLine(column, 81, column, rssiY - 1, backColor);

//scale line half
    if (!g_scanGridLineType[column]) {
      if (g_scanStepPerColumn <= 2){
        if (g_scanStepPerColumn == 2) {
          if ((columnFrequency + 50 - (int((columnFrequency + 50) / 100) * 100)) < 2) g_scanGridLineType[column] = 3;
        } else {
          if ((columnFrequency + 50 - (int((columnFrequency + 50) / 100) * 100)) == 0) {
            if (!g_wasPreviousColumnGridLine) g_scanGridLineType[column] = 3;
            isGridLine = true;
          }
        }
      }
    }
    if (g_scanGridLineType[column] == 3) g_tft.drawLine(column, 81, column, 95, TFT_OLIVE);

//scale line decimal
    if (!g_scanGridLineType[column]) {
      if (g_scanStepPerColumn < 2){
        for (int i = 10; i < 50; i +=10) {
          if ((columnFrequency + i - (int((columnFrequency + i) / 100) * 100)) == 0) {
            if (!g_wasPreviousColumnGridLine) g_scanGridLineType[column] = 4;
            isGridLine = true;
          }
          if ((columnFrequency + i + 50 - (int((columnFrequency + i + 50) / 100) * 100)) == 0) {
            if (!g_wasPreviousColumnGridLine) g_scanGridLineType[column] = 4;
            isGridLine = true;
          }
        }
      }
    }
    if (g_scanGridLineType[column] == 4) g_tft.drawLine(column, 81, column, 88, TFT_OLIVE);

    g_wasPreviousColumnGridLine = isGridLine;
    if (!g_scanGridLineType[column]) g_scanGridLineType[column] = 1;
    
//RSSI value
    int previousRssiY = column ? g_scanRssiY[column - 1] : 0;
    if (previousRssiY < 82) previousRssiY = 82;
    if (column == 0 or column == int(g_scanCursorColumn) + 1) g_tft.drawPixel(column, rssiY, TFT_SILVER); else g_tft.drawLine(column - 1, previousRssiY, column, rssiY, TFT_SILVER);
  }

//Mark for SNR activity
  if (g_isScanColumnMarked[column]) drawStippledRect(column, 95, 1, 5, TFT_YELLOW);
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
    if (!g_isScreenSaverActive) {
      drawScanColumn(g_scanColumn);
      drawScanLabels(false);
    }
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
          if (!g_isScreenSaverActive) {
            drawScanColumn(g_scanColumn);
            drawScanLabels(false);
          }
        }
      }
      if ((g_currentMode == MODE_LSB or g_currentMode == MODE_USB or g_currentMode == MODE_CW) and !g_isScanFirstSweep) g_si4735.setSSBBfo(0);
    }
    g_lastScanColumn = g_scanColumn;

    if (g_isScanFirstSweep) tuneScanFrequency(g_scanOriginFrequency + int((g_scanOffsetColumns - 159 + portraitShift + g_scanColumn + 1) * g_scanStepPerColumn)); else stepScanFrequencyUp();
  }
}

//=======================================================================================
void drawScanLabels(bool shouldDrawAll) {
  //=======================================================================================
  int portraitWidthLoss = g_isScreenVertical * 80;
  g_tft.setTextSize(1);
  g_tft.setTextColor(TFT_SILVER, TFT_BLACK);
  if ((g_scanBandEndColumn < (315 - portraitWidthLoss)) and ((g_scanColumn > (g_scanBandEndColumn + 5)) and (g_scanColumn < (g_scanBandEndColumn + 45))) or shouldDrawAll) {
    g_tft.fillRect(g_scanBandEndColumn + 3, 110, 40, 32, TFT_BLACK);
    g_tft.setTextDatum(BL_DATUM);
    g_tft.drawString("END OF", g_scanBandEndColumn + 5, 120);
    g_tft.drawString("BAND", g_scanBandEndColumn + 5, 130);
    g_tft.drawString(g_bands[g_bandIndex].bandName, g_scanBandEndColumn + 5, 140);
  }
  if ((g_scanBandStartColumn > 5) and ((g_scanColumn > (g_scanBandStartColumn - 43)) and (g_scanColumn < (g_scanBandStartColumn - 3))) or shouldDrawAll) {
    g_tft.fillRect(g_scanBandStartColumn - 43, 110, 40, 32, TFT_BLACK);
    g_tft.setTextDatum(BR_DATUM);
    g_tft.drawString("BEGIN", g_scanBandStartColumn - 5, 120);
    g_tft.drawString("BAND", g_scanBandStartColumn - 5, 130);
    g_tft.drawString(g_bands[g_bandIndex].bandName, g_scanBandStartColumn - 5, 140);
  }
  if (g_scanColumn < 60 or shouldDrawAll) {
    //start freq
    g_tft.setTextColor(TFT_GREEN, TFT_BLACK);
    g_tft.setTextDatum(BL_DATUM);
    if (g_currentMode == MODE_FM) g_tft.drawString(String((g_scanOriginFrequency + (g_scanStepPerColumn * (g_scanOffsetColumns - 159 + (portraitWidthLoss / 2)))) / 100) + " MHz ", 0, 90); else g_tft.drawString(String(int(g_scanOriginFrequency + (g_scanStepPerColumn * (g_scanOffsetColumns - 159 + (portraitWidthLoss / 2))))) + " kHz ", 0, 90);
    //scale
    g_tft.fillRect(0, 181 + (portraitWidthLoss / 2), 47, 17, TFT_BLACK);
    g_tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    if (g_currentMode == MODE_FM and g_scanStepPerColumn > 4) g_tft.drawString("10 MHz", 0, 195 + (portraitWidthLoss / 2));
    if ((g_currentMode == MODE_FM and g_scanStepPerColumn == 4) or (g_currentMode != MODE_FM and g_scanStepPerColumn > 4)) g_tft.drawString("1 MHz", 0, 195 + (portraitWidthLoss / 2));
    if (g_currentMode == MODE_FM and g_scanStepPerColumn == 2) g_tft.drawString("500 kHz", 0, 195 + (portraitWidthLoss / 2));
    if ((g_currentMode == MODE_FM and g_scanStepPerColumn < 2) or (g_currentMode != MODE_FM and g_scanStepPerColumn == 4)) g_tft.drawString("100 kHz", 0, 195 + (portraitWidthLoss / 2));
    if (g_currentMode != MODE_FM and g_scanStepPerColumn == 2) g_tft.drawString("50 kHz", 0, 195 + (portraitWidthLoss / 2));
    if (g_currentMode != MODE_FM and g_scanStepPerColumn < 2) g_tft.drawString("10 kHz", 0, 195 + (portraitWidthLoss / 2));
  }
  if (g_scanColumn > (240 - portraitWidthLoss) or shouldDrawAll) {  
    //end freq
    g_tft.setTextColor(TFT_GREEN, TFT_BLACK);
    g_tft.setTextDatum(BR_DATUM);
    if (g_currentMode == MODE_FM) g_tft.drawString(" " + String((g_scanOriginFrequency + (g_scanStepPerColumn * (160 - (portraitWidthLoss / 2) + g_scanOffsetColumns))) / 100) + " MHz", 319 - portraitWidthLoss, 90); else g_tft.drawString(" " + String(int(g_scanOriginFrequency + (g_scanStepPerColumn * (160 - (portraitWidthLoss / 2) + g_scanOffsetColumns)))) + " kHz", 319 - portraitWidthLoss, 90);
    //scale
    g_tft.fillRect(296 - portraitWidthLoss, 181 + (portraitWidthLoss / 2), 23, 17, TFT_BLACK);
    g_tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    if (g_scanStepPerColumn >= 1) g_tft.drawString("1:" + String(int(g_scanStepPerColumn)), 319 - portraitWidthLoss, 195 + (portraitWidthLoss / 2)); else g_tft.drawString("x" + String(int(1 / g_scanStepPerColumn)), 319 - portraitWidthLoss, 195 + (portraitWidthLoss / 2));
  }
}

//=======================================================================================
void drawScanIndicators() {
  //=======================================================================================
  int xOffset = !g_isScreenVertical * 40;
  g_tft.fillRect(xOffset, 60, 80, 20, TFT_GREY);
  g_tft.setTextSize(1);
  g_tft.setTextDatum(BC_DATUM);
  //STEP
  g_tft.drawRect(xOffset, 64, 49, 13, TFT_SKYBLUE);
  g_tft.setTextColor(TFT_SKYBLUE, TFT_GREY);
  if (g_currentMode == MODE_FM) g_tft.drawString(String((g_bands[g_bandIndex].currentStep) * 10) + " kHz", xOffset + 25, 75); else  g_tft.drawString(String(g_bands[g_bandIndex].currentStep) + " kHz", xOffset + 25, 75);
  // MODE
  g_tft.drawRect(xOffset + 50, 64, 29, 13, TFT_YELLOW);
  g_tft.setTextColor(TFT_YELLOW, TFT_GREY);
  g_modeText = modeLabels[g_currentMode];
  if ((g_modeText == "USB") and (g_isCwShiftActive == true)) g_modeText = "CW-U";
  g_tft.drawString(g_modeText, xOffset + 65, 75);
}

//=======================================================================================
void handleScanScreen() {
  //=======================================================================================
        int portraitShift = g_isScreenVertical * 40;
        if (g_touchX > 20 and g_touchX < 220 and g_touchY > 20 and g_touchY < 60 and !g_isVolumeAdjustActive) {
          g_scanStepPerColumn = 0;
          g_isScanPaused = true;
          applyScanPauseState();
          if (g_currentMode == MODE_LSB or g_currentMode == MODE_USB or g_currentMode == MODE_CW) g_bands[g_bandIndex].lastBfoHz = g_bfoHz = 0;
          if (g_isMuted) g_si4735.setAudioMute(g_muteCommandOn);
          g_isScanShown = false;
          beep(1, 0);
          showSecondPage(); //Draw third layer
          g_touchX = g_touchY = 0;
          delay(200);    
        }
        if (g_touchY > 80 and g_touchY < 200) {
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
              if (previousOffset == g_scanOffsetColumns) {
                if (g_scanCursorColumn < previousCursorColumn) g_scanCursorColumn -= 10;
                drawScanColumn(previousCursorColumn);
                if (g_scanCursorColumn < previousCursorColumn) g_scanCursorColumn += 10;
                drawScanColumn(g_scanCursorColumn);
              } else {
                previousOffset = min(abs(previousOffset - g_scanOffsetColumns), float(320 - (portraitShift * 2))); // a view far outside the band can jump more than one screen
                if (g_touchX < 40) {
                  for (int i = 319 - (portraitShift * 2); i > previousOffset - 1; i--) {
                    g_scanRssiY[i] = g_scanRssiY[i - int(previousOffset)];
                    g_scanSnr[i] = g_scanSnr[i - int(previousOffset)];
                  }
                  for (int i = 0; i < previousOffset; i++) {
                    g_scanRssiY[i] = 198 + portraitShift;
                    g_scanSnr[i] = 0;
                  }
                } else {
                  for (int i = previousOffset; i < (320 - (portraitShift * 2)); i++) {
                    g_scanRssiY[i - int(previousOffset)] = g_scanRssiY[i];
                    g_scanSnr[i - int(previousOffset)] = g_scanSnr[i];
                  }
                  for (int i = 320 - (portraitShift * 2) - previousOffset; i < (320 - (portraitShift * 2)); i++) {
                    g_scanRssiY[i] = 198 + portraitShift;
                    g_scanSnr[i] = 0;
                  }
                }
                restartSweep();
                drawScanGraph();
                g_scanTunedFrequency = g_scanOriginFrequency + int((g_scanOffsetColumns - 159 + portraitShift) * g_scanStepPerColumn);
                g_scanColumn = 0;
              }
              updateFrequencyDisplay();
              drawScanLabels(true);
              drawScanSignalReadout();
              drawScanIndicators();
            }
          } else {
//tap on graph if non pause for signal scale
            if (g_isScanFirstSweep) {
              errorBeep();
            } else {
              beep(1, 0);
              int peakY = 198 + portraitShift;
              float scaleFactor = 0;
              for (int i = 0; i < (320 - (portraitShift * 2)); i++) {
                scaleFactor += 198 + portraitShift - g_scanRssiY[i];
                if (g_scanRssiY[i] < peakY) peakY = g_scanRssiY[i];
              }
              scaleFactor = (140 + (portraitShift / 2)) / (float(scaleFactor) / (320 - (portraitShift * 2)));
              if ((198 + portraitShift - ((198 + portraitShift - peakY) * scaleFactor)) < (100 + (portraitShift / 2))) scaleFactor = (98 + (portraitShift / 2)) / float(198 + portraitShift - peakY);
              if (scaleFactor != 1 and scaleFactor > 0) {
                if ((g_scanRssiPixelsPerDbuv * scaleFactor) > 10) scaleFactor = 10 / g_scanRssiPixelsPerDbuv;
                g_scanRssiPixelsPerDbuv *= scaleFactor;
                for (int i = 0; i < (320 - (portraitShift * 2)); i++) g_scanRssiY[i] = 198 + portraitShift - ((198 + portraitShift - g_scanRssiY[i]) * scaleFactor);
                drawScanGraph();
                drawScanLabels(true);
              }
            }
          }
        }
        //Check which button is pressed
          int n = pressTouchedButton(LAYOUT_SCAN);
          if (n >= 0) {
            if (n == 0) { //SPAN
              drawButton(LAYOUT_SCAN, 0, BUTTON_STATE_NORMAL);
              g_scanOffsetColumns += g_scanCursorColumn - 159 + portraitShift;
              g_scanCursorColumn = 159 - portraitShift;
              g_scanStepPerColumn *= 2;
              if (g_scanStepPerColumn > g_scanZoomMaxStep) g_scanStepPerColumn = g_scanZoomMinStep;
              if (g_scanStepPerColumn == g_scanZoomMinStep) g_scanOffsetColumns *= (g_scanZoomMaxStep / g_scanZoomMinStep); else g_scanOffsetColumns /= 2;
              g_isScanPaused = false;
              applyScanPauseState();
              resetSweep();
              drawScanGraph();
              drawScanLabels(true);
            }

            if (n == 1) { //STOP
              g_isScanPaused = !g_isScanPaused;
              applyScanPauseState();
            }

            if (n == 2) { //STEP
              if (g_currentMode == MODE_LSB or g_currentMode == MODE_USB or g_currentMode == MODE_CW) {
                if (g_isBfoActive) applyStepChange(); else errorBeep();
                drawButton(LAYOUT_SCAN, 2, BUTTON_STATE_NORMAL);
              } else {
                g_isScanPaused = true;
                applyScanPauseState();
                g_isStepListShown = true;
                if (g_currentMode == MODE_AM) drawList(LAYOUT_STEP_AM, "AM CH STEP"); else drawList(LAYOUT_STEP_FM, "FM CH STEP");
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
            drawScanScreen();
            g_isScanPaused = false;
            applyScanPauseState();
            resetSweep();
            drawScanGraph();
            drawScanLabels(true);
            g_scanRssiPixelsPerDbuv = 1.5 + (portraitShift / 80);
            g_isSecondPageShown = false;
            g_isSubScreenShown  = true;
}
