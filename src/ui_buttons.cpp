#include "state.h"
#include "ui_buttons.h"
#include "display.h"
#include "radio.h"
#include "input.h"
#include "ui_scan.h"
#include "ui_memo.h"
#include "ui_setup.h"
#include "uitest.h"
#include "Button.h"
#include "key.h"

const int LAST_BUTTON_INDEX = (sizeof buttons / sizeof(ButtonDef)) - 1;

//=======================================================================================
bool isButtonBlocked(uint8_t layout, uint8_t buttonId) {
  //=======================================================================================
  bool isSsbMode = g_currentMode == MODE_LSB or g_currentMode == MODE_USB or g_currentMode == MODE_CW;
  switch (layout) {
    case LAYOUT_MAIN_PAGE:
      if (buttonId == BUTTON_MAIN_BFO) return !isSsbMode;
      if (buttonId == BUTTON_MAIN_STEP) return isSsbMode and !g_isBfoActive;
      return buttonId == BUTTON_MAIN_MODE and g_currentMode == MODE_FM;
    case LAYOUT_SECOND_PAGE:
      if (buttonId == BUTTON_PAGE2_SEEK_UP or buttonId == BUTTON_PAGE2_SEEK_DOWN) return isSsbMode;
      return buttonId == BUTTON_PAGE2_LIGHT and g_isBrightnessControlDisabled;
    case LAYOUT_KEYPAD: // "." only fits an FM entry
      return buttonId == 9 and (g_hasDecimalPoint or g_keypadEntry < (g_bands[0].minimumFreq / 10) or g_keypadEntry > (g_bands[0].maximumFreq / 10));
    case LAYOUT_SCAN: // STEP
      return buttonId == 2 and isSsbMode and !g_isBfoActive;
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
  if (key > 11) {
    g_tft.fillRect(0, 80, 240, 40, TFT_NAVY);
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
  g_tft.setTextDatum(BL_DATUM);
  g_tft.setTextSize(3);
  float enteredFrequency = (g_keypadEntry / 10) + g_keypadFraction;
  if ((enteredFrequency > 0 and enteredFrequency < 31) or (enteredFrequency >= 64 and enteredFrequency <= 108) or (enteredFrequency > 152 and enteredFrequency <= 30000)) g_tft.setTextColor(TFT_WHITE, TFT_NAVY); else g_tft.setTextColor(TFT_RED, TFT_NAVY);
  g_tft.setCursor(10, 90);
  String unitLabel = "    ";
  if (g_keypadEntry > 0) {
    if (g_hasDecimalPoint) {
      unitLabel = " MHz";
      if (g_keypadDecimalDivisor == 10) {
        g_tft.print((g_keypadEntry / 10), 0);
        g_tft.print(".");
      }
      if (g_keypadDecimalDivisor == 100) g_tft.print(((g_keypadEntry / 10) + g_keypadFraction), 1);
      if (g_keypadDecimalDivisor == 1000) g_tft.print(((g_keypadEntry / 10) + g_keypadFraction), 2);
    } else {
      int thousands = trunc(g_keypadEntry / 10000);
      int remainder = (g_keypadEntry - (thousands * 10000)) / 10;
      char s[7] = {'\0'}; // "30 000"
      if (enteredFrequency < 153) {
        sprintf(s, "%i", remainder);
        if ((enteredFrequency > 0 and enteredFrequency < 31) or (enteredFrequency >= 64 and enteredFrequency <= 108)) unitLabel = " MHz";
      } else {
        unitLabel = " kHz";
        if (enteredFrequency < 1000) sprintf(s, "%i", remainder); else sprintf(s, "%i %03i", thousands, remainder);
      }
      g_tft.drawString(s, 10, 114);
    }
  } else g_tft.print("0");
  drawButton(LAYOUT_KEYPAD, 9, BUTTON_STATE_NORMAL);
  g_tft.setTextSize(2);
  g_tft.setTextColor(TFT_YELLOW, TFT_NAVY);
  g_tft.drawString(unitLabel, 186, 114);
}

//=======================================================================================
void redrawCurrentScreen() {
  //=======================================================================================
  if (g_isMainPageShown) showMainPage();
  else if (g_isSecondPageShown) showSecondPage();
  if (g_isHamBandListShown) drawList(LAYOUT_HAM_BANDS, "HAM RADIO BAND");
  if (g_isKeypadShown) {
    drawList(LAYOUT_KEYPAD, "FREQUENCY");
    g_tft.fillRect(0, 80, 240, 40, TFT_NAVY);
    handleKeypadKey(0);
  }
  if (g_isModeListShown) drawList(LAYOUT_MODES, "MODE");
  if (g_isBandwidthListShown) {
    if (g_currentMode == MODE_AM) drawList(LAYOUT_BANDWIDTH_AM, "AM WIDTH in kHz");
    else if (g_currentMode == MODE_FM) drawList(LAYOUT_BANDWIDTH_FM, "FM WIDTH in kHz");
    else drawList(LAYOUT_BANDWIDTH_SSB, "SSB WIDTH in kHz");
  }
  if (g_isStepListShown) {
    if (g_currentMode == MODE_AM) drawList(LAYOUT_STEP_AM, "AM CH STEP"); else drawList(LAYOUT_STEP_FM, "FM CH STEP");
  }
  if (g_isBandListShown) drawList(LAYOUT_BANDS, "BAND");
  if (g_isMemoryScreenShown) {
    drawList(LAYOUT_MEMORY, "MEMORY CH LIST");
    if (g_isMemoryEditActive) {
      drawButton(LAYOUT_MEMORY, 0, BUTTON_STATE_NORMAL, "OK");
      drawButton(LAYOUT_MEMORY, 1, BUTTON_STATE_SELECTED);
      drawButton(LAYOUT_MEMORY, 3, BUTTON_STATE_NORMAL, "CANCEL");
    }
    if (g_isMemoryDeletePending) {
      drawButton(LAYOUT_MEMORY, 0, BUTTON_STATE_NORMAL, "OK");
      drawButton(LAYOUT_MEMORY, 2, BUTTON_STATE_SELECTED);
      drawButton(LAYOUT_MEMORY, 3, BUTTON_STATE_NORMAL, "CANCEL");
    }
    drawMemoryList();
  }
  if (g_isSetupShown) {
    drawList(LAYOUT_SETUP,"SETUP");
    drawSetupPage();
  }
  if (g_isScanShown and g_isStepListShown == false) {
    drawScanScreen();
    if (g_isScanPaused) drawButton(LAYOUT_SCAN, 1, BUTTON_STATE_ACTIVE);
    drawScanGraph();
    drawScanLabels(true);
  }
  if (g_isFmPresetModeActive) {
    g_tft.fillRect(g_freqDisplayX, g_freqDisplayY + 20 , 239, 65, TFT_DARKCYAN);
    drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_FM, BUTTON_STATE_SELECTED);
    g_tft.setTextSize(1);
    g_tft.setTextDatum(BL_DATUM);
    g_tft.setTextColor(TFT_WHITE, TFT_DARKCYAN );
    g_tft.drawString(String(g_presets[g_presetIndex].presetFrequency, 2) + " MHz ", 5, 83);  
    if (!g_presetNameScrollDirection) {
      tftTextSetFont(TEXT_FONT_15X16);
      tftTextSetSize(1);
      tftTextSetColor(TFT_WHITE, TEXT_TRANSPARENT);
      tftTextSetDatum(TEXT_ALIGN_CENTER);
      tftTextSetStyle(TEXT_STYLE_DENSE_BOLD);
      tftTextSetWindow(0, 18);
      tftTextPrint(String(g_presets[g_presetIndex].displayName), 120, 50);
      tftTextSetWindow(0, 0);
    }
  }
  if (g_isMainPageShown or g_isSecondPageShown) drawVolumeBar(g_si4735.getVolume());
}

//=======================================================================================
void expireVolumeAdjust()  {
  //=======================================================================================
  if (((millis() - g_volumeAdjustStartMs) > VOLUME_ADJUST_TIMEOUT_BASE_MS * 30) and (g_isVolumeAdjustActive == true)) {
    g_isVolumeAdjustActive = false;
    if (g_isMainPageShown) drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_VOLUME, BUTTON_STATE_NORMAL);
    updateFrequencyDisplay();
  }
  if (g_isVolumeAdjustActive == false) g_volumeAdjustStartMs = millis();
}

//=======================================================================================
void showMainPage()   {// Draw of first layer
  //=======================================================================================
  MEASURE_RENDER;
  g_isMainPageShown = true;
  g_isSubScreenShown = false;
  g_tft.fillScreen(TFT_BLACK);
  drawMainPageButtons();
  drawFrequencyPanel();
  drawSMeterScale();
  drawVolumeBarFrame();
  drawBatteryBackground();
  g_lastBatteryUpdateMs = 0;
}

//=======================================================================================
void showSecondPage()  {  // Draw of Third layer
  //=======================================================================================
  MEASURE_RENDER;
  g_isSecondPageShown = true;
  g_isFourthPageShown = false;
  g_tft.fillScreen(TFT_BLACK);
  drawSecondPageButtons();
  drawFrequencyPanel();
  drawSMeterScale();
  drawVolumeBarFrame();
  drawBatteryBackground();
  g_lastBatteryUpdateMs = 0;
}

//=======================================================================================
void drawMainPageButtons() { // Buttons First layer
  //=======================================================================================
  drawButtons(LAYOUT_MAIN_PAGE);
  //BFO
  if (g_isBfoActive) drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_BFO, BUTTON_STATE_SELECTED);
  //AGC
  if (g_agcMode == 1) drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_AGC, BUTTON_STATE_ACTIVE);
  //MUTE
  if (g_isMuted) drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_MUTE, BUTTON_STATE_ACTIVE);
}

//=======================================================================================
void drawSecondPageButtons() { // Buttons Third layer
  //=======================================================================================
  drawButtons(LAYOUT_SECOND_PAGE);
  //RDS
  if (g_isRdsEnabled) drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_RDS, BUTTON_STATE_ACTIVE);
}

//=======================================================================================
void drawList(uint8_t layout, String text) {
  //=======================================================================================
  MEASURE_RENDER;
  g_tft.fillScreen(COLOR_BACKGROUND);
  updateFrequencyDisplay();
  int xOffset = 0;
  if (!g_isScreenVertical and !g_isBandListShown and !g_isKeypadShown){
    xOffset = 40;
    for (int n = 1; n <= 20; n++) {
      g_tft.fillRect(40 - (n * 2), 0, 2, 240, ((int(n / 2) * 4096) + (n * 32)));
      g_tft.fillRect((n * 2) + 278, 0, 2, 240, ((int(n / 2) * 4096) + (n * 32)));
    }
  }
  g_tft.fillRect(xOffset, 0, 240, 20, TFT_GREY);
  g_tft.setTextSize(2);
  g_tft.setTextColor(TFT_CYAN, TFT_GREY);
  g_tft.setTextDatum(BC_DATUM);
  g_tft.drawString(text, 120 + xOffset, 20);
  if (layout == LAYOUT_SETUP) {
    g_sprite.createSprite(265, 120);
    g_sprite.fillScreen(COLOR_BACKGROUND);
    //g_sprite.pushImage(0, 0, 265, 120, (uint16_t *)logo); //===== Logo removed from the SETUP screen
    if (g_isScreenVertical) g_sprite.pushSprite(-25, 80); else g_sprite.pushSprite(27, 80);
    g_sprite.deleteSprite();
  }
  drawListButtons(layout);
}

//=======================================================================================
void drawListButtons(uint8_t layout) {
  //=======================================================================================
  drawButtons(layout);
  if (g_isBandListShown || g_isHamBandListShown) {
    drawButton(layout, g_bandIndex, BUTTON_STATE_ACTIVE);
  } else if (g_isBandwidthListShown) {
    if (g_currentMode == MODE_AM) drawButton(layout, g_amBandwidthIndex, BUTTON_STATE_ACTIVE);
    else if (g_currentMode == MODE_FM) drawButton(layout, g_fmBandwidthIndex, BUTTON_STATE_ACTIVE);
    else drawButton(layout, g_ssbBandwidthIndex, BUTTON_STATE_ACTIVE);
  } else if (g_isStepListShown) {
    if (g_bands[g_bandIndex].bandType == MW_BAND_TYPE or g_bands[g_bandIndex].bandType == LW_BAND_TYPE) drawButton(layout, g_mwStepKHz, BUTTON_STATE_ACTIVE);
    else if (g_currentMode == MODE_FM) drawButton(layout, g_fmStep10KHz, BUTTON_STATE_ACTIVE);
    else drawButton(layout, g_swStepKHz, BUTTON_STATE_ACTIVE);
  } else if (g_isModeListShown) drawButton(layout, g_currentMode, BUTTON_STATE_ACTIVE);
}

//=======================================================================================
void drawButtons(uint8_t layout) {
  //=======================================================================================
  for (int n = 0 ; n <= LAST_BUTTON_INDEX; n++) if (buttons[n].layout == layout) drawButtonAt(n, BUTTON_STATE_NORMAL, "");
}

//=======================================================================================
void drawButton(uint8_t layout, uint8_t buttonId, uint8_t state) {
  //=======================================================================================
  int n = 0;
  bool isFound = false;
  while (n <= LAST_BUTTON_INDEX && !isFound) {
    if (buttons[n].layout == layout && buttons[n].id == buttonId) {
      isFound = true;
      drawButtonAt(n, state, "");
    }
    n++;
  }
}

//=======================================================================================
void drawButton(uint8_t layout, uint8_t buttonId, uint8_t state, String altText) {
  //=======================================================================================
  int n = 0;
  bool isFound = false;
  while (n <= LAST_BUTTON_INDEX && !isFound) {
    if (buttons[n].layout == layout && buttons[n].id == buttonId) {
      isFound = true;
      drawButtonAt(n, state, altText);
    }
    n++;
  }
}

//=======================================================================================
int pressTouchedButton(uint8_t layout) {
  //=======================================================================================
  int buttonId = -1;
  int n = 0;
  bool isFound = false;
  while (n <= LAST_BUTTON_INDEX && !isFound) {
    if (buttons[n].layout == layout) {
      if (g_isScreenVertical) {
        if (g_touchX >= (buttons[n].xPortrait) && g_touchX < (buttons[n].xPortrait + BUTTON_WIDTH) && g_touchY >= (buttons[n].yPortrait) && g_touchY < (buttons[n].yPortrait + BUTTON_HEIGHT)) isFound = true;
      } else {
        if (g_touchX >= (buttons[n].xLandscape) && g_touchX < (buttons[n].xLandscape + BUTTON_WIDTH) && g_touchY >= (buttons[n].yLandscape) && g_touchY < (buttons[n].yLandscape + BUTTON_HEIGHT)) isFound = true;
      }
      if (isFound and buttons[n].caption[0] != '\0' and strcmp(buttons[n].caption, " ") != 0) {
        buttonId = buttons[n].id;
        if (!isButtonBlocked(layout, buttonId)) {
          drawButtonAt(n, BUTTON_STATE_ACTIVE, "");
          delay(200);
          beep(1, 0);
          g_touchX = g_touchY = 0;
        }
      }
    }
    n++;
  }
  return buttonId;
}

//=======================================================================================
void drawButtonAt(uint8_t buttonIndex, uint8_t state, String altText) {
  //=======================================================================================
  g_sprite.createSprite(BUTTON_WIDTH, BUTTON_HEIGHT);
  g_sprite.fillScreen(COLOR_BACKGROUND);
  g_sprite.setTextSize(2);
  g_sprite.setTextDatum(BC_DATUM);
  g_sprite.setTextPadding(0);
  if (altText == "") altText = buttons[buttonIndex].caption;
  int type = buttons[buttonIndex].type;
  if (altText == "" or isButtonBlocked(buttons[buttonIndex].layout, buttons[buttonIndex].id)) state = BUTTON_STATE_BLOCKED;
  if (state == BUTTON_STATE_BLOCKED) g_sprite.pushImage(0, 0, BUTTON_WIDTH, BUTTON_HEIGHT, (uint16_t *)buttonImageBlocked);
  else
  if (state == BUTTON_STATE_NORMAL) {
    if (type == BUTTON_TYPE_STANDARD)  g_sprite.pushImage(0, 0, BUTTON_WIDTH, BUTTON_HEIGHT, (uint16_t *)buttonImageStandard);
    if (type == BUTTON_TYPE_PAGE) g_sprite.pushImage(0, 0, BUTTON_WIDTH, BUTTON_HEIGHT, (uint16_t *)buttonImagePage);
  } else
  if (state == BUTTON_STATE_ACTIVE) g_sprite.pushImage(0, 0, BUTTON_WIDTH, BUTTON_HEIGHT, (uint16_t *)buttonImageActive);
  else g_sprite.pushImage(0, 0, BUTTON_WIDTH, BUTTON_HEIGHT, (uint16_t *)buttonImageSelected);
  if (state == BUTTON_STATE_BLOCKED) g_sprite.setTextColor(TFT_SILVER);
  else
  if (state == BUTTON_STATE_ACTIVE) g_sprite.setTextColor(TFT_GREENYELLOW);
  else
  if (state == BUTTON_STATE_SELECTED) g_sprite.setTextColor(TFT_GOLD);
  else
  g_sprite.setTextColor(TFT_BLUE);
  g_sprite.drawString(altText, (BUTTON_WIDTH / 2) + 3, (BUTTON_HEIGHT / 2) + 10);
  if (state != BUTTON_STATE_ACTIVE && state != BUTTON_STATE_SELECTED) {
    g_sprite.setTextColor(TFT_YELLOW);
    g_sprite.drawString(altText, (BUTTON_WIDTH / 2) + 2, (BUTTON_HEIGHT / 2) + 9);
  }
  if (g_isScreenVertical) g_sprite.pushSprite(buttons[buttonIndex].xPortrait, buttons[buttonIndex].yPortrait); else  g_sprite.pushSprite(buttons[buttonIndex].xLandscape, buttons[buttonIndex].yLandscape);
  g_sprite.deleteSprite(); 
}

//=======================================================================================
void scrollPresetName() {
  //=======================================================================================
      if (g_presetNameScrollDirection and int32_t(millis() - g_presetNameScrollMs) > 200) {
        g_presetNameScrollOffset += g_presetNameScrollDirection;
        tftTextSetFont(TEXT_FONT_15X16);
        tftTextSetSize(1);
        tftTextSetColor(TFT_WHITE, TFT_DARKCYAN);
        tftTextSetDatum(TEXT_ALIGN_CENTER);
        tftTextSetStyle(TEXT_STYLE_DENSE_BOLD);
        tftTextSetWindow(g_presetNameScrollOffset, 18);
        tftTextPrint(String(g_presets[g_presetIndex].displayName), 120, 50);
        tftTextSetWindow(0, 0);
        if (g_presetNameScrollOffset == (tftTextLength(String(g_presets[g_presetIndex].displayName)) - 18)) {
          g_presetNameScrollMs = millis() + 3000;
          g_presetNameScrollDirection = -1;
        } else
        if (!g_presetNameScrollOffset) {
          g_presetNameScrollMs = millis() + 3000;
          g_presetNameScrollDirection = 1;
        } else g_presetNameScrollMs = millis();
      }
}

//=======================================================================================
void handleMainPageButtons() {
  //=======================================================================================
//Check which button is pressed in First Layer.
        int n = pressTouchedButton(LAYOUT_MAIN_PAGE);
        if (n >= 0) {
          if ((g_isVolumeAdjustActive) and (n != BUTTON_MAIN_VOLUME)) {
            g_isVolumeAdjustActive = false;
            drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_VOLUME, BUTTON_STATE_NORMAL);
            drawFrequencyPanel ();
          }

          if (g_isAttenuatorAdjustActive and (n != BUTTON_MAIN_ATTENUATOR)) {
            g_isAttenuatorAdjustActive = false;
            drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_ATTENUATOR, BUTTON_STATE_NORMAL);
            updateFrequencyDisplay();
          }

//check button
          if (n == BUTTON_MAIN_ATTENUATOR) {
            if (g_isAttenuatorAdjustActive) g_isAttenuatorAdjustActive = false;
            else {
              g_isAttenuatorAdjustActive = true;
              g_si4735.getAutomaticGainControl();
              g_previousAttenuatorIndex = 38; // force to setup AGC gain
            }
            updateFrequencyDisplay();
            if (g_isAttenuatorAdjustActive) drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_ATTENUATOR, BUTTON_STATE_SELECTED); else drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_ATTENUATOR, BUTTON_STATE_NORMAL);
            drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_AGC, BUTTON_STATE_NORMAL);
          }

          if (n == BUTTON_MAIN_AGC) { //============================== AGC switch
            if  (g_agcMode == 1) {
              g_agcMode = 0;                                  // disabled
              drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_AGC, BUTTON_STATE_NORMAL);
            } else g_agcMode = 1;                             //  enabled
            applyAgcMode();
            drawAgcBox();
          }

          if (n == BUTTON_MAIN_HAM) { //============================== HAM button
            g_isHamBandListShown = true;
            drawList(LAYOUT_HAM_BANDS, "HAM RADIO BAND");
            g_isMainPageShown = false;
            g_isSubScreenShown = true;
          }

          if (n == BUTTON_MAIN_BFO) { //============================== BFO button
            if (g_currentMode == MODE_LSB || g_currentMode == MODE_USB || g_currentMode == MODE_CW)  {
              if (g_isBfoActive) g_isBfoActive = false; else g_isBfoActive = true;
              if (g_isBfoActive) {
                drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_BFO, BUTTON_STATE_SELECTED);
              } else {
                drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_BFO, BUTTON_STATE_NORMAL);
              }
              drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_STEP, BUTTON_STATE_NORMAL);
              g_isBfoTransitionPending = true;
              drawFrequencyPanel ();
            } else errorBeep();
          }

          if (n == BUTTON_MAIN_FREQ) { //============================ Frequency input
            g_isKeypadShown = true;
            drawList(LAYOUT_KEYPAD, "FREQUENCY");
            g_tft.fillRect(0, 80, 240, 40, TFT_NAVY);
            g_hasDecimalPoint = false;
            g_keypadEntry = 0;
            g_keypadFraction = 0;
            handleKeypadKey(0);
            g_isMainPageShown = false;
            g_isSubScreenShown = true;
          }

          if (n == BUTTON_MAIN_MODE) { //============================= MODE
            if (g_currentMode != MODE_FM)  {
              g_isModeListShown = true;
              drawList(LAYOUT_MODES, "MODE");
              g_isMainPageShown = false;
              g_isSubScreenShown = true;
            } else errorBeep();
          }

          if (n == BUTTON_MAIN_BANDWIDTH) { //========================= BANDWIDTH
            g_isBandwidthListShown = true;
            if (g_currentMode == MODE_AM) drawList(LAYOUT_BANDWIDTH_AM, "AM WIDTH in kHz");
            else if (g_currentMode == MODE_FM) drawList(LAYOUT_BANDWIDTH_FM, "FM WIDTH in kHz");
            else drawList(LAYOUT_BANDWIDTH_SSB, "SSB WIDTH in kHz");
            g_isMainPageShown = false;
            g_isSubScreenShown = true;
          }

          if (n == BUTTON_MAIN_STEP) { //========================== STEPS for tune and bfo
            if (g_isBfoActive) {
              drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_STEP, BUTTON_STATE_NORMAL);
              applyStepChange();
            } else if (g_currentMode == MODE_LSB || g_currentMode == MODE_USB || g_currentMode == MODE_CW) {
              errorBeep();
            } else {
              g_isStepListShown = true;
              g_isMainPageShown = false;
              g_isSubScreenShown = true;
              if (g_currentMode == MODE_AM) drawList(LAYOUT_STEP_AM, "AM CH STEP"); else drawList(LAYOUT_STEP_FM, "FM CH STEP");
            }
          }

          if (n == BUTTON_MAIN_BAND)  { //========================== BAND button
            g_isBandListShown = true;
            drawList(LAYOUT_BANDS, "BAND");
            g_isMainPageShown = false;
            g_isSubScreenShown = true;
          }
          
          if (n == BUTTON_MAIN_VOLUME) { //================================== VOL button
            if (g_isBfoActive) {
              g_isBfoActive = false;
              drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_BFO, BUTTON_STATE_NORMAL);
            }
            if (g_isVolumeAdjustActive == false) {
              g_isVolumeAdjustActive = true;
              g_volume = g_si4735.getVolume();
              g_previousVolume = g_volume;
            } else {
              g_isVolumeAdjustActive = false;
            }
            updateFrequencyDisplay();
            if (g_isVolumeAdjustActive) drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_VOLUME, BUTTON_STATE_SELECTED); else drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_VOLUME, BUTTON_STATE_NORMAL);
          }

          if (n == BUTTON_MAIN_MUTE) { //================================ MUTE button
            if (g_isMuted) g_isMuted = false; else g_isMuted = true;
            if (!g_isMuted) drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_MUTE, BUTTON_STATE_NORMAL);
            if (g_isMuted) g_si4735.setAudioMute(g_muteCommandOn); else g_si4735.setAudioMute(g_muteCommandOff);
          }

          if (n == BUTTON_MAIN_NEXT) { //================================ NEXT button
            g_isMainPageShown  = false;
            g_isSubScreenShown = false;
            g_isSecondPageShown  = true;
            g_isFourthPageShown  = false;
            showSecondPage();
          }
        }
}

//=======================================================================================
void handleModeList() {
  //=======================================================================================
        if (g_touchX > 20 and g_touchX < 220 and g_touchY > 20 and g_touchY < 60 and !g_isVolumeAdjustActive) {
          g_isModeListShown = false;
          showMainPage(); //Draw first layer
          delay(400);
        } else {
          int n = pressTouchedButton(LAYOUT_MODES);
          if (n >= 0) {
            g_currentMode = n;
            drawListButtons(LAYOUT_MODES);
            delay(400);
            if (g_previousMode == MODE_USB) clearCwShift();
            if ((g_currentMode !=  g_previousMode) and (g_currentMode == MODE_CW) and (g_isCwShiftActive == false)) {
              g_currentMode = MODE_USB;
              g_isCwShiftActive = true;
              g_bfoHz = g_bfoHz + 700;
              g_bands[g_bandIndex].lastBfoHz = g_bfoHz;
              g_bfoTuneOffsetHz = g_bfoHz;
            }
            g_isModeListShown = false;
            g_previousMode = g_currentMode;
            g_bands[g_bandIndex].preferredMode = g_currentMode;
            applyBand();
            showMainPage();
          }
        }
}

//=======================================================================================
void handleBandWidthList() {
  //=======================================================================================
        if (g_touchX > 20 and g_touchX < 220 and g_touchY > 20 and g_touchY < 60 and !g_isVolumeAdjustActive) {
          g_isBandwidthListShown = false;
          showMainPage(); //Draw first layer        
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
            drawListButtons(layout);
            delay(400);
            g_isBandwidthListShown = false;
            applyBand();
            showMainPage();
          }
        }
}

//=======================================================================================
void handleStepList() {
  //=======================================================================================
        if (g_touchX > 20 and g_touchX < 220 and g_touchY > 20 and g_touchY < 60 and !g_isVolumeAdjustActive) {
          g_isStepListShown = false;
          if (g_isScanShown) {
            g_isScanPaused = false;
            applyScanPauseState();
            drawScanScreen();
            drawScanGraph();
            drawScanLabels(true);
            g_touchX = g_touchY = 0;
          } else showMainPage(); //Draw first layer        
          delay(200);
        } else {
          int layout = LAYOUT_STEP_AM;
          if (g_currentMode == MODE_FM) layout = LAYOUT_STEP_FM;
          int n = pressTouchedButton(layout);
          if (n >= 0) {
            if (g_bands[g_bandIndex].bandType == MW_BAND_TYPE or g_bands[g_bandIndex].bandType == LW_BAND_TYPE) {
              g_mwStepKHz = n;
              g_si4735.setFrequencyStep(g_mwStepKHz);
              g_bands[g_bandIndex].currentStep = g_mwStepKHz;
            } else if (g_currentMode == MODE_FM) {
              g_fmStep10KHz = n;
              g_si4735.setFrequencyStep(g_fmStep10KHz);
              g_bands[g_bandIndex].currentStep = g_fmStep10KHz;
            } else {
              g_swStepKHz = n;
              g_si4735.setFrequencyStep(g_swStepKHz);
              g_bands[g_bandIndex].currentStep = g_swStepKHz;
            }
            applyStepChange();
            drawListButtons(layout);
            delay(400);
            g_isStepListShown = false;
            if (g_isScanShown) {
              drawScanScreen();
              g_isScanPaused = false;
              applyScanPauseState();
              drawScanGraph();
              drawScanLabels(true);
            } else showMainPage();
          }
        }
}

//=======================================================================================
void handleBandList() {
  //=======================================================================================
#ifdef USE_CRYSTAL
        g_bands[g_bandIndex].lastManualBfoHz = g_manualBfoHz;
#endif

        if (g_touchX > 20 and g_touchX < 220 and g_touchY > 20 and g_touchY < 60 and !g_isVolumeAdjustActive) {
          g_isBandListShown = false;
          showMainPage(); //Draw first layer        
          delay(200);
        } else {
          int n = pressTouchedButton(LAYOUT_BANDS);
          if (n >= 0) {
            clearCwShift();
            g_bandIndex = n;
            drawListButtons(LAYOUT_BANDS);
            delay(400);
            g_isBandListShown = false;
            if (g_bandIndex == 0 and g_attenuatorIndex > 26) g_attenuatorIndex = g_previousAttenuatorIndex = 26; // g_attenuatorIndex in FM max. 26
            g_si4735.setAM();
            delay(50);
            g_bfoHz = g_bands[g_bandIndex].lastBfoHz;
            g_bfoTuneOffsetHz = g_bfoHz;
            g_currentMode = g_bands[g_bandIndex].preferredMode;
#ifdef USE_CRYSTAL
            g_manualBfoHz = g_bands[g_bandIndex].lastManualBfoHz;
#endif
            g_isSsbPatchLoaded = false;
            applyBand();
            showMainPage(); //Draw first layer
          }
        }
}

//=======================================================================================
void handleHamList() {
  //=======================================================================================
#ifdef USE_CRYSTAL
        g_bands[g_bandIndex].lastManualBfoHz = g_manualBfoHz;
#endif

        if (g_touchX > 20 and g_touchX < 220 and g_touchY > 20 and g_touchY < 60 and !g_isVolumeAdjustActive) {
          g_isHamBandListShown = false;
          showMainPage(); //Draw first layer        
          delay(200);
        } else {
          int n = pressTouchedButton(LAYOUT_HAM_BANDS);
          if (n >= 0) {
            clearCwShift();
            g_bandIndex = n;
            drawListButtons(LAYOUT_HAM_BANDS);
            delay(400);
            g_isHamBandListShown = false;
            if (g_isSsbPatchLoaded == false) {
              g_si4735.setAM();
              delay(50);
            }
#ifdef USE_CRYSTAL
            g_manualBfoHz = g_bands[g_bandIndex].lastManualBfoHz;
#endif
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
#ifdef USE_CRYSTAL
        g_bands[g_bandIndex].lastManualBfoHz = g_manualBfoHz;
#endif

        if (g_touchX > 20 and g_touchX < 220 and g_touchY > 20 and g_touchY < 60 and !g_isVolumeAdjustActive) {
          g_isKeypadShown = false;
          showMainPage(); //Draw first layer        
          delay(200);
        } else {
          int n = pressTouchedButton(LAYOUT_KEYPAD);
          if (n >= 0) {
           if (!isButtonBlocked(LAYOUT_KEYPAD, n)) {
            drawButton(LAYOUT_KEYPAD, n, BUTTON_STATE_NORMAL);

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
              showMainPage(); //Draw first layer        
            }
            if (n == 11) {// ENT button
                g_isKeypadShown = false;
                g_keypadEntry = (g_keypadEntry / 10) + g_keypadFraction;
                if ((g_keypadEntry > 30 and g_keypadEntry < (g_bands[0].minimumFreq / 100)) or (g_keypadEntry > 108 and g_keypadEntry < 153 ) or g_keypadEntry == 0) {
                  g_tft.setTextSize(2);
                  g_tft.setTextColor(TFT_WHITE, TFT_RED);
                  g_tft.setCursor(0, 97);
                  g_tft.print("Freq. not supported ");
                  errorBeep();
                } else {
                    clearCwShift();
                    if ((g_keypadEntry >= (g_bands[0].minimumFreq / 100)) and (g_keypadEntry <= (g_bands[0].maximumFreq / 100))) {
                      //FM
                      g_currentFrequency = g_keypadEntry * 100;
                      g_bandIndex = 0;
                      g_bands[g_bandIndex].currentFreq = g_currentFrequency;
                    } else {
                      //LW/MW/SW
                      if (g_keypadEntry < 153) g_currentFrequency = g_keypadEntry * 1000; else g_currentFrequency = g_keypadEntry;
                      for (int q = 1 ; q <= LAST_BAND_INDEX; q++) {
                        if (((g_currentFrequency) >= g_bands[q].minimumFreq) and ((g_currentFrequency) <= g_bands[q].maximumFreq)) {
                          g_bandIndex = q;
                          g_currentMode = g_bands[q].preferredMode;
                          if (((g_bands[g_bandIndex].bandType == MW_BAND_TYPE) or (g_bands[g_bandIndex].bandType == LW_BAND_TYPE)) and ( g_currentMode == MODE_AM)) {
                            g_mwStepKHz = g_bands[g_bandIndex].currentStep;
                          }

                          if ((g_bands[g_bandIndex].bandType == SW_BAND_TYPE) and ( g_currentMode == MODE_AM)) {
                            g_swStepKHz = g_bands[g_bandIndex].currentStep;
                          }

                          if (g_currentMode == MODE_FM) {
                            g_fmStep10KHz = g_bands[g_bandIndex].currentStep;
                          }
                          break;
                        }
                      }
                      delay(100);
                      g_bands[g_bandIndex].currentFreq = g_currentFrequency;
                      g_bfoTuneOffsetHz = g_bfoHz = g_bands[g_bandIndex].lastBfoHz = 0;
                    }
                }
#ifdef USE_CRYSTAL
              g_manualBfoHz = g_bands[g_bandIndex].lastManualBfoHz;
#endif
              applyBand();
              showMainPage();
            } //   End   n=11 Send button
           }
          }
        }
}

//=======================================================================================
void handleSecondPageButtons(boolean wasPresetModeExited) {
  //=======================================================================================
//Check which button is pressed in Third Layer.
        int n = pressTouchedButton(LAYOUT_SECOND_PAGE);
        if (n >= 0) {

// ==================== Squelch Button Disable =================== LWH
          if (g_isSquelchAdjustActive and (n != BUTTON_PAGE2_SQUELCH)) {
            g_isSquelchAdjustActive = false;
            g_isSquelchButtonActive = false;
            drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_SQUELCH, BUTTON_STATE_NORMAL);
            updateFrequencyDisplay();
          }
// ===============================================================
          if ((g_isBrightnessAdjustActive) and (n != BUTTON_PAGE2_LIGHT)) {
            g_isBrightnessAdjustActive = false;
            drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_LIGHT, BUTTON_STATE_NORMAL);
          }

          if (g_isVolumeAdjustActive) {
            g_isVolumeAdjustActive = false;
            drawFrequencyPanel ();
          }

          if (g_isFmPresetModeActive and n != BUTTON_PAGE2_RDS and n != BUTTON_PAGE2_LIGHT) {
            g_isFmPresetModeActive = false; // Preset stopped after other button is pressed
            drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_FM, BUTTON_STATE_NORMAL);
            drawFrequencyPanel();
            wasPresetModeExited = true;
          }
          
          if (g_isBfoActive and (n == BUTTON_PAGE2_SCAN or n == BUTTON_PAGE2_FM or n == BUTTON_PAGE2_MEMORY or n == BUTTON_PAGE2_SETUP)) {
            g_isBfoActive = false;
            drawFrequencyPanel ();
          }

//check button
          if (n == BUTTON_PAGE2_FM) onFmButton(wasPresetModeExited); //============================== FM button

          if (n == BUTTON_PAGE2_MEMORY) openMemoScreen();

          if (n == BUTTON_PAGE2_SETUP) openSetupScreen();
          
          if (n == BUTTON_PAGE2_SCAN) openScanScreen();
          
          if (n == BUTTON_PAGE2_SEEK_UP or n == BUTTON_PAGE2_SEEK_DOWN) {
            if (isButtonBlocked(LAYOUT_SECOND_PAGE, n)) errorBeep();
            else if (n == BUTTON_PAGE2_SEEK_UP) onSeekUpButton();
            else onSeekDownButton();
          }

          if (n == BUTTON_PAGE2_INFO) {
            showStatusScreen();
            showSecondPage();
          }

          if (n == BUTTON_PAGE2_LIGHT) onLightButton();

          if (n == BUTTON_PAGE2_BACK) {
            g_isMainPageShown  = true;
            g_isSubScreenShown = false;
            g_isSecondPageShown  = false;
            g_isFourthPageShown  = false;
            showMainPage();
          }

          if (n == BUTTON_PAGE2_RDS) {
            if (g_isRdsEnabled) g_isRdsEnabled = false;
            else g_isRdsEnabled = true;
            if (!g_isRdsEnabled) drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_RDS, BUTTON_STATE_NORMAL);
          }

// ==================== Removed the CHIP function =============== LWH
//          if (n == B_CHIP) {  
//            showFirmwareInformation();
//            showSecondPage();
//          }
// ==================== Replaced it with the Squelch function ============= LWH
          if (n == BUTTON_PAGE2_SQUELCH) onSquelchButton();
// ========================================================================
        }
}
