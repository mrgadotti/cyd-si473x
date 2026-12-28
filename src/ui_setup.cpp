#include "state.h"
#include "ui_setup.h"
#include "display.h"
#include "input.h"
#include "storage.h"
#include "radio.h"
#include "ui_buttons.h"

//=======================================================================================
void showStatusScreen() {
  //=======================================================================================
  g_tft.fillScreen(TFT_BLACK);
  
  g_sprite.createSprite(265, 120);
  g_sprite.fillScreen(COLOR_BACKGROUND);
  g_sprite.pushImage(0, 0, 265, 120, (uint16_t *)logo);
  if (g_isScreenVertical) g_sprite.pushSprite(-25, 0); else g_sprite.pushSprite(27, 0);
  g_sprite.deleteSprite();
  
  g_tft.setTextDatum(TL_DATUM);
  g_tft.setTextSize(1);
  g_tft.setCursor(0, 0);
  g_tft.setTextColor(TFT_YELLOW, TFT_BLACK);
  g_tft.drawString("Software V" FW_VERSION " " FW_DATE " QEX Team MOD", 5, 0);
  g_tft.drawString("Mode     : " + String(modeLabels[g_bands[g_bandIndex].preferredMode]), 5, 10);
  if ( g_currentMode != MODE_FM)  g_tft.drawString("Freq.    : " + String(g_currentFrequency, 0) + " kHz", 5, 20);
  else g_tft.drawString("Freq.    : " + String(g_currentFrequency / 100, 1) + " MHz", 5, 20);
  g_si4735.getCurrentReceivedSignalQuality();
  g_tft.drawString("RSSI     : " + String(g_si4735.getCurrentRSSI()) + "dBuV", 5, 30);
  g_tft.drawString("SNR      : " + String(g_si4735.getCurrentSNR()) + "dB", 5, 40);
  if (  g_currentMode == MODE_FM ) {
    sprintf(g_textBuffer, "%s", (g_si4735.getCurrentPilot()) ? "STEREO" : "MONO");
    g_tft.drawString("         : " + String(g_textBuffer), 5, 50);
  }
  g_si4735.getAutomaticGainControl();
  g_si4735.getCurrentReceivedSignalQuality();
  g_tft.drawString("LNA GAIN index: " + String(g_si4735.getAgcGainIndex()) + "/" + String(g_attenuatorIndex), 5, 60);
  g_tft.drawString("AF GAIN  : " + String(g_si4735.getVolume()), 5, 70);
  sprintf(g_textBuffer, "%s", (g_si4735.isAgcEnabled()) ? "AGC ON " : "AGC OFF");
  g_tft.drawString(g_textBuffer, 5, 80);
  if (g_isBfoActive) g_tft.drawString("BFO ON  ", 5, 90);
  else g_tft.drawString("BFO OFF ", 5, 90);
  g_tft.drawString("AVC max GAIN  : " + String(g_si4735.getCurrentAvcAmMaxGain()), 5, 100);
  g_tft.drawString("Ant. Cap = " + String(g_si4735.getAntennaTuningCapacitor()) , 5, 110);

  g_tft.setTextColor(TFT_WHITE, TFT_BLACK);
  g_tft.drawString("Band          :  " + String(g_bandIndex) + "  " + String(g_bands[g_bandIndex].bandName) , 5, 120);
  g_tft.drawString("WIDTH SSB     : " + String(ssbBandwidthLabels[g_ssbBandwidthIndex]) + " kHz", 5, 130);
  g_tft.drawString("WIDTH AM      : " + String(amBandwidthLabels[g_amBandwidthIndex]) + " kHz", 5, 140);
  g_tft.drawString("WIDTH FM      : " + String(fmBandwidthLabels[g_fmBandwidthIndex]) + " kHz", 5, 150);
  g_tft.drawString("MW CH STEP    :   " + String(g_mwStepKHz) + " kHz", 5, 160);
  g_tft.drawString("AM CH STEP    :   " + String(g_swStepKHz) + " kHz", 5, 170);
  g_tft.drawString("SSB DIAL STEP :   " "1 kHz fixed", 5, 180);
  g_tft.drawString("FM CH STEP    : " + String(g_fmStep10KHz * 10) + " kHz", 5, 190);
  
  g_tft.setTextColor(TFT_CYAN, TFT_BLACK);
  readBattery();
  g_tft.drawString("Power Supply   : " + String(g_batteryVolts, 2) + " V", 5, 200);
  g_tft.drawString("EEPROM SIZE    : " + String(EEPROM_SIZE) + " byte | FREE: " + String(EEPROM_SIZE - EEPROM_SETTINGS_OFFSET - sizeof(g_memoryBank) - sizeof(g_settings)) + " byte", 5, 210);
  g_tft.drawString("EEPROM storage : " + String(sizeof(g_settings)) + " byte. Offset: " + String(EEPROM_SETTINGS_OFFSET), 5, 220);
  g_tft.drawString("EEPROM MemoBank: " + String(sizeof(g_memoryBank)) + " byte. Offset: " + String(EEPROM_MEMORY_OFFSET), 5, 230);
  
  while (g_touchX == 0 and millis() - g_lastActivityMs < 120000) {
    g_isDialogTouched = readTouch(&g_touchX, &g_touchY);
  }
  g_touchX = g_touchY = 0;
  beep(1, 0);
  delay(400);
  g_encoderSteps = 0; // turns made on this screen are not applied after it
  g_lastActivityMs = millis();
}

//=======================================================================================
void showFirmwareInformation() {
  //=======================================================================================
  g_tft.fillScreen(TFT_BLACK);
  g_tft.setTextSize(1);
  g_tft.setTextColor(TFT_GREEN, TFT_BLACK);
  int textX;
  int textY;
  if (g_isScreenVertical) {
    g_tft.setCursor(0, 20);
    g_tft.println("Firmware Information:");
    g_tft.setCursor(0, 35);
    g_tft.println("_____________________");
    textX = 35;
    textY = 50;
  } else {
    g_tft.setCursor(40, 20);
    g_tft.println("Firmware Information:");
    g_tft.setCursor(40, 35);
    g_tft.println("_____________________");
    textX = 75;
    textY = 50;
  }
  g_tft.setTextSize(1);
  g_tft.setTextColor(TFT_YELLOW, TFT_BLACK);
  g_tft.setCursor(textX, textY + 20);
  g_tft.print("Part Number (HEX)........: ");
  g_tft.println(g_si4735.getFirmwarePN(), HEX);
  g_tft.setCursor(textX, textY + 40);
  g_tft.print("Firmware Major Revision..: ");
  g_tft.println(g_si4735.getFirmwareFWMAJOR());
  g_tft.setCursor(textX, textY + 60);
  g_tft.print("Firmware Minor Revision..: ");
  g_tft.println(g_si4735.getFirmwareFWMINOR());
  g_tft.setCursor(textX, textY + 80);
  g_tft.print("Patch ID ................: ");
  g_tft.print(g_si4735.getFirmwarePATCHH(), HEX);
  g_tft.println(g_si4735.getFirmwarePATCHL(), HEX);
  g_tft.setCursor(textX, textY + 100);
  g_tft.print("Component Major Revision.: ");
  g_tft.println(g_si4735.getFirmwareCMPMAJOR());
  g_tft.setCursor(textX, textY + 120);
  g_tft.print("Component Minor Revision.: ");
  g_tft.println(g_si4735.getFirmwareCMPMINOR());
  g_tft.setCursor(textX, textY + 140);
  g_tft.print("Chip Revision............: ");
  g_tft.println(g_si4735.getFirmwareCHIPREV());

  while (g_touchX == 0 and millis() - g_lastActivityMs < 120000) {
    g_isDialogTouched = readTouch(&g_touchX, &g_touchY);
  }
  g_touchX = g_touchY = 0;
  beep(1, 0);
  delay(400);
  g_encoderSteps = 0; // turns made on this screen are not applied after it
  g_lastActivityMs = millis();
}

//=======================================================================================
void drawSetupPage() {
  //=======================================================================================
  int xOffset = !g_isScreenVertical * 40;
  if (!g_isScreenVertical) {
    for (int n = 1; n <= 20; n++) {
      g_tft.fillRect(40 - (n * 2), 40, 2, 160, ((int(n / 2) * 4096) + (n * 32)));
      g_tft.fillRect((n * 2) + 278, 40, 2, 160, ((int(n / 2) * 4096) + (n * 32)));
    }
  }
  g_tft.fillRect(xOffset, 20, 240, 100, TFT_BLACK);
  g_sprite.createSprite(265, 120);
  g_sprite.fillScreen(COLOR_BACKGROUND);
  //g_sprite.pushImage(0, 0, 265, 120, (uint16_t *)logo); //===== Logo removed from the SETUP screen
  if (g_isScreenVertical) g_sprite.pushSprite(-25, 80); else g_sprite.pushSprite(27, 80);
  g_sprite.deleteSprite();

  g_tft.setTextSize(2);
  g_tft.setTextDatum(BR_DATUM);
  g_tft.setTextColor(TFT_LIGHTYELLOW, TFT_BLACK);

  switch (g_setupPage) {
    case 0:
      g_tft.drawString("SI473X", 240 + xOffset, 40);
      drawSetupCheckbox     ("FM start 64 MHz  ", 80,  g_pendingExtendedFm, (g_isExtendedFmEnabled != g_pendingExtendedFm));
      drawSetupCheckbox     ("Seek AM 1 kHz    ", 120,  g_pendingSeekAm1KHz, (g_isSeekAm1KHz != g_pendingSeekAm1KHz));
      break;
    case 1:
      g_tft.drawString("USAGE", 240 + xOffset, 40);
      drawSetupCheckbox     ("RDS only FMbutton", 40,  !g_pendingRdsAlwaysOn, (g_isRdsAlwaysOn != g_pendingRdsAlwaysOn));
      drawSetupCheckbox     ("Digit backlight  ", 80,  g_pendingDigitBacklight, (g_isDigitBacklightEnabled != g_pendingDigitBacklight));
      drawSetupCheckbox     ("Memory in preset ", 120, g_pendingMemoryInPresets, (g_isMemoryInPresetsEnabled != g_pendingMemoryInPresets));
      break;
    case 2:
      g_tft.drawString("DISPLAY", 240 + xOffset, 40);
      drawSetupCheckbox     ("Screen saver     ", 40,  g_pendingScreenSaver, (g_isScreenSaverEnabled != g_pendingScreenSaver));
      drawSetupCheckbox     ("Display light off", 80,  g_pendingBacklightOffOnIdle, (g_isBacklightOffOnIdle != g_pendingBacklightOffOnIdle));
      drawSetupValue("Saver time in min", 120, String(g_pendingSaverTimeoutMin), (g_saverTimeoutMin != g_pendingSaverTimeoutMin));
      drawSetupCheckbox     ("Vertical screen  ", 160, g_pendingScreenVertical, (g_isScreenVertical != g_pendingScreenVertical));
      break;
    case 3:
      g_tft.drawString("SCOPE", 240 + xOffset, 40);
      drawSetupValue("Minimum span     ", 40,  String("x" + String(int(1 / g_pendingScanMinStep))), (g_scanMinStepSetting != g_pendingScanMinStep));
      drawSetupValue("Maximum span     ", 80,  String("1:" + String(int(g_pendingScanMaxStep))), (g_scanMaxStepSetting != g_pendingScanMaxStep));
      drawSetupCheckbox     ("Auto span        ", 120, g_pendingScanAutoScale, (g_isScanAutoScaleEnabled != g_pendingScanAutoScale));
      drawSetupCheckbox     ("Scope accuracy   ", 160, g_pendingScanAccurate, (g_isScanAccurate != g_pendingScanAccurate));
      break;
    case 4:
      g_tft.drawString("HARDWARE", 240 + xOffset, 40);
      drawSetupCheckbox     ("Battery show     ", 80,  g_pendingBatteryShown, (g_isBatteryShown != g_pendingBatteryShown));
      drawSetupCheckbox     ("Beeper On        ", 120, g_pendingBeeper, (g_isBeeperEnabled != g_pendingBeeper));
      drawSetupCheckbox     ("Dimmer disabled  ", 160, g_pendingBrightnessControlDisabled, (g_isBrightnessControlDisabled != g_pendingBrightnessControlDisabled));
      break;
    case 5:
      g_tft.drawString("RESET", 240 + xOffset, 40);
      drawSetupCheckbox     ("Default memories ", 80,  g_pendingLoadDefaultMemories, (g_shouldLoadDefaultMemories != g_pendingLoadDefaultMemories));
      drawSetupCheckbox     ("Reset to factory ", 120, g_pendingFactoryReset, (g_shouldFactoryReset != g_pendingFactoryReset));
      break;
  }
}

//=======================================================================================
void drawSetupCheckbox(String itemName, int rowY, bool isChecked, bool isChanged) {
  //=======================================================================================
  int xOffset = !g_isScreenVertical * 40;
  if (isChanged) drawStippledRect(xOffset, rowY + 2, 240, 36, 0xC000);
  g_tft.drawRect(xOffset, rowY + 5, 30, 30, TFT_WHITE);
  if (isChecked) g_tft.fillRect(xOffset + 5, rowY + 10, 20, 20, TFT_WHITE);
  tftTextSetSize(1);
  tftTextSetStyle(TEXT_STYLE_DENSE_BOLD);
  tftTextSetDatum(TEXT_ALIGN_LEFT);
  tftTextSetFont(TEXT_FONT_15X16);
  tftTextSetColor(TFT_WHITE, TEXT_TRANSPARENT);
  g_textCharWidth = 12;
  tftTextPrint(itemName, xOffset + 40, rowY + 30);
}

//=======================================================================================
void drawSetupValue(String itemName, int rowY, String valueText, bool isChanged) {
  //=======================================================================================
  int xOffset = !g_isScreenVertical * 40;
  if (isChanged) drawStippledRect(xOffset, rowY + 2, 280, 36, 0xC000);
  g_tft.drawRect(xOffset, rowY + 5, 30, 30, TFT_WHITE);
  g_tft.setTextSize(1);
  g_tft.setTextDatum(BC_DATUM);
  g_tft.setTextColor(TFT_WHITE, TFT_BLACK);
  g_tft.drawString(valueText, xOffset + 15, rowY + 25);
  tftTextSetSize(1);
  tftTextSetStyle(TEXT_STYLE_DENSE_BOLD);
  tftTextSetDatum(TEXT_ALIGN_LEFT);
  tftTextSetFont(TEXT_FONT_15X16);
  tftTextSetColor(TFT_WHITE, TEXT_TRANSPARENT);
  g_textCharWidth = 12;
  tftTextPrint(itemName, xOffset + 40, rowY + 30);
}

//=======================================================================================
void resetSetupToDefaults() {
  //=======================================================================================
  if (askConfirmation("MENU CLEAR?") == 1) {
    g_pendingExtendedFm = true;
    g_pendingSeekAm1KHz = false;

    g_pendingRdsAlwaysOn = false;
    g_pendingDigitBacklight = true;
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
  }
  drawList(LAYOUT_SETUP,"SETUP");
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
          g_pendingDigitBacklight = !g_pendingDigitBacklight;
          break;
        case 2:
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
    case 5:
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
  }
}

//=======================================================================================
void saveSetup() {
  //=======================================================================================
  if (g_isExtendedFmEnabled != g_pendingExtendedFm or g_isBeeperEnabled != g_pendingBeeper or g_isDigitBacklightEnabled != g_pendingDigitBacklight or g_shouldLoadDefaultMemories != g_pendingLoadDefaultMemories or
      g_isBatteryShown != g_pendingBatteryShown or g_isMemoryInPresetsEnabled != g_pendingMemoryInPresets or g_shouldFactoryReset != g_pendingFactoryReset or g_isScreenSaverEnabled != g_pendingScreenSaver or g_saverTimeoutMin != g_pendingSaverTimeoutMin or
      g_isScreenVertical != g_pendingScreenVertical or g_isBacklightOffOnIdle != g_pendingBacklightOffOnIdle or g_scanMinStepSetting != g_pendingScanMinStep or g_scanMaxStepSetting != g_pendingScanMaxStep or
      g_isScanAutoScaleEnabled != g_pendingScanAutoScale or g_isScanAccurate != g_pendingScanAccurate or g_isBrightnessControlDisabled != g_pendingBrightnessControlDisabled or g_isRdsAlwaysOn != g_pendingRdsAlwaysOn or
      g_isSeekAm1KHz != g_pendingSeekAm1KHz) {
    int answer = askConfirmation("SAVE CHANGES?");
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
      g_isDigitBacklightEnabled = g_pendingDigitBacklight;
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
        if (askConfirmation("REBOOT NOW?") == 1) {
          g_tft.fillRect(!g_isScreenVertical * 40, 40, 240, 120, TFT_BLACK);
          g_tft.setTextSize(2);
          g_tft.setTextDatum(BC_DATUM);
          g_tft.setTextColor(TFT_WHITE, TFT_BLACK);
          g_tft.drawString("REBOOTING...", 160 - (g_isScreenVertical * 40), 100);
          saveSettings();
          ESP.restart();
        }
      }
    } else if (answer == -1) {
      drawList(LAYOUT_SETUP,"SETUP");
      g_isSetupShown = true;
    }
  }
}

//=======================================================================================
int askConfirmation(String text) {
  //=======================================================================================
  int xOffset = !g_isScreenVertical * 40;
  if (!g_isScreenVertical) drawStippledRect(0, 0, 320, 240, TFT_MAROON); else drawStippledRect(0, 0, 240, 320, TFT_MAROON);
  g_tft.fillRect(xOffset, 40, 240, 120, TFT_BLACK);
  g_tft.setTextSize(2);
  g_tft.setTextDatum(BC_DATUM);
  g_tft.setTextColor(TFT_WHITE, TFT_BLACK);
  g_tft.drawString(String(text), 120 + xOffset, 80);
  drawButtons(LAYOUT_CONFIRM);
  int answer = -1;
  while (answer < 0 and millis() - g_lastActivityMs < 120000) {
    g_isDialogTouched = readTouch(&g_touchX, &g_touchY);
    answer = pressTouchedButton(LAYOUT_CONFIRM);
  }
  if (answer >= 0) {
    g_lastActivityMs = millis();
    g_touchX = g_touchY = 0;
  }
  g_encoderSteps = 0; // turns made on the dialog are not applied after it
  return answer;
}

//=======================================================================================
void handleSetupScreen() {
  //=======================================================================================
        if (g_touchX > (!g_isScreenVertical * 40) and g_touchX < (240 + (!g_isScreenVertical * 40)) and g_touchY > 40 and g_touchY < 200) {
          beep(1, 0);
          toggleSetupItem(int(g_touchY / 40) - 1);
          drawSetupPage();
        }
       //Check which button is pressed
          int n = pressTouchedButton(LAYOUT_SETUP);
          if (n >= 0) {
            if (n == 0) { //PREV
              if (!g_setupPage) {
                errorBeep();
              } else {
                g_setupPage--;
                drawSetupPage();
                drawButton(LAYOUT_SETUP, 0, BUTTON_STATE_NORMAL);
                drawButton(LAYOUT_SETUP, 1, BUTTON_STATE_NORMAL);
              }
            }

            if (n == 1) { //NEXT
              if (g_setupPage == g_lastSetupPage) {
                errorBeep();
              } else {
                g_setupPage++;
                drawSetupPage();
                drawButton(LAYOUT_SETUP, 1, BUTTON_STATE_NORMAL);
                drawButton(LAYOUT_SETUP, 0, BUTTON_STATE_NORMAL);
              }
            }

            if (n == 2) { //RESET
              resetSetupToDefaults();
              drawSetupPage();
              drawButton(LAYOUT_SETUP, 2, BUTTON_STATE_NORMAL);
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
            g_setupPage = 0; // before drawList: it decides which of PREV/NEXT is blocked
            drawList(LAYOUT_SETUP,"SETUP");
            
            g_pendingExtendedFm = g_isExtendedFmEnabled;
            g_pendingBeeper = g_isBeeperEnabled;
            g_pendingDigitBacklight = g_isDigitBacklightEnabled;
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
            
            drawSetupPage();
            g_isSecondPageShown = false;
            g_isSubScreenShown  = true;
}
