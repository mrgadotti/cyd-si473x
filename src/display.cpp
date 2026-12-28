#include "state.h"
#include "display.h"
#include "input.h"
#include "ui_buttons.h"
#include "ui_scan.h"
#include "Tahoma_10x12.h"
#include "Tahoma_15x16.h"
#include "DSEG7_Classic_Mini_Regular_34.h"
#include "logo.h"
#include "smeter.h"

//=======================================================================================
void drawSMeter() {
  //=======================================================================================
  int barLength = sMeterBarPixels(g_rssi, g_currentMode == MODE_FM);

  int segmentCount = 0;
  int remainingPixels = barLength + 2;
  while (remainingPixels > 11 and segmentCount < 9) {
    if (segmentCount) g_tft.fillRect(g_sMeterX + 20 + (segmentCount * 12), g_sMeterY + 38 , 10, 6, TFT_ORANGE); else g_tft.fillRect(g_sMeterX + 15, g_sMeterY + 38 , 15, 6, TFT_RED);
    remainingPixels -= 12;
    segmentCount++;
  }
  while (remainingPixels > 15 and segmentCount < 15) {
    g_tft.fillRect(g_sMeterX + 20 + ((segmentCount - 9) * 16) + 108, g_sMeterY + 38 , 14, 6, TFT_GREEN);
    remainingPixels -= 16;
    segmentCount++;
  }
  if (segmentCount == 15 and remainingPixels > 4) {
    g_tft.fillRect(g_sMeterX + 20 + 204, g_sMeterY + 38, 3, 6, TFT_ORANGE);
  } else {
    // the first segment starts 5 px left of the others' grid
    int clearX = segmentCount ? 22 + barLength - remainingPixels : 15;
    g_tft.fillRect(g_sMeterX + clearX, g_sMeterY + 38, 227 - clearX, 6, TFT_BLACK);
  }
}

//=======================================================================================
void readBattery() {
  //=======================================================================================
  g_batteryVolts = 3.324 * analogRead(PIN_BATTERY_ADC) / 2047; //3.3v
  g_batteryPercent = constrain(map(int(g_batteryVolts * 100), 270, 405, 0, 100), 0, 100);
}

//=======================================================================================
void updateBatteryReadout() { //battery info
  //=======================================================================================
  if (millis() - g_lastBatteryUpdateMs <= 10000) return;
  readBattery();
  if (g_isMainPageShown or g_isSecondPageShown) drawBatteryReadout();
  g_lastBatteryUpdateMs = millis();
  if (g_batteryPercent < 5) errorBeep();
}

//=======================================================================================
void drawBatteryReadout() {
  //=======================================================================================
  float supplyVolts = g_batteryVolts;
  int batteryPercent = g_batteryPercent;
  int batteryColor = TFT_WHITE;
  if (batteryPercent < 15) batteryColor = TFT_ORANGE;
  if (batteryPercent < 5) batteryColor = 64528;
  g_tft.drawRect(g_volumeBarX + 175, g_volumeBarY + 4, 48, 18, batteryColor);
  g_tft.drawRect(g_volumeBarX + 224, g_volumeBarY + 8, 2, 10, batteryColor);
  tftTextSetFont(TEXT_FONT_10X12);
  tftTextSetSize(1);
  tftTextSetColor(TFT_WHITE, TFT_NAVY);
  tftTextSetDatum(TEXT_ALIGN_CENTER);
  tftTextSetStyle(TEXT_STYLE_DENSE);
  if (g_isBatteryShownInVolts) {
    tftTextPrint(String(supplyVolts, 2) + "V", g_volumeBarX + 199, g_volumeBarY + 19);
  } else {
    int tmp = (46 - tftTextWidth(String(batteryPercent) + "%")) / 2;
    g_tft.fillRect(g_volumeBarX + 176, g_volumeBarY + 5, tmp, 16, TFT_NAVY);
    g_tft.fillRect(g_volumeBarX + 221 - tmp, g_volumeBarY + 5, tmp, 16, TFT_NAVY);
    tftTextPrint(String(batteryPercent) + "%", g_volumeBarX + 199, g_volumeBarY + 19);
  }
}

//=======================================================================================
void drawVolumeBar(int val) {
  //=======================================================================================
  g_tft.setTextColor(TFT_WHITE, TFT_BLACK);
  g_tft.setTextSize(1);
  g_tft.setCursor(g_volumeBarX + 57, g_volumeBarY + 3);
  g_tft.print("AF GAIN");
  val = map(val, g_minVolume, g_maxVolume, 0, 128);
  g_tft.fillRect(g_volumeBarX + 15, g_volumeBarY + 16 , (2 + val), 6, TFT_GREEN);
  g_tft.fillRect(g_volumeBarX + 17 + val, g_volumeBarY + 16 , 130 - (2 + val), 6, TFT_NAVY);
}

//=======================================================================================
void drawBrightnessBar(int val) {
  //=======================================================================================
  g_tft.setTextColor(TFT_WHITE, TFT_BLACK);
  g_tft.setTextSize(1);
  g_tft.setCursor(g_volumeBarX + 57, g_volumeBarY + 3);
  g_tft.print("DIMMER ");
  val = map(val, g_dimmestBacklightDuty, g_brightestBacklightDuty, 0, 128);
  g_tft.fillRect(g_volumeBarX + 15, g_volumeBarY + 16 , (2 + val), 6, TFT_CYAN);
  g_tft.fillRect(g_volumeBarX + 17 + val, g_volumeBarY + 16 , 130 - (2 + val), 6, TFT_MAROON);
}

//=======================================================================================
void drawSquelchBar(int val) {
  //=======================================================================================
  g_tft.setTextColor(TFT_WHITE, TFT_BLACK);
  g_tft.setTextSize(1);
  g_tft.setCursor(g_volumeBarX + 57, g_volumeBarY + 3);
  g_tft.print("  SQL  ");
  val = map(val, g_minSquelchThreshold, g_maxSquelchThreshold, 0, 128);
  g_tft.fillRect(g_volumeBarX + 15, g_volumeBarY + 16 , (2 + val), 6, TFT_ORANGE);
  g_tft.fillRect(g_volumeBarX + 17 + val, g_volumeBarY + 16 , 130 - (2 + val), 6, TFT_MAROON);
  }

//=======================================================================================
void runScreenSaver() {
  //=======================================================================================
  float freq;
  g_tft.fillScreen(TFT_BLACK);
  if (g_isBacklightOffOnIdle) {
    if (g_isBrightnessControlDisabled) ledcWrite(PIN_BACKLIGHT, 256); else ledcWrite(PIN_BACKLIGHT, g_dimmestBacklightDuty);
  }
  if (g_isScreenSaverEnabled) {
    g_isScreenSaverActive = true;
    g_isSeeking = false;
    g_isBrightnessAdjustActive = false;
    g_isAttenuatorAdjustActive = false;
    freq = g_si4735.getFrequency();
    if (g_isScanShown) freq = g_scanOriginFrequency + int((g_scanCursorColumn - 159 + (g_isScreenVertical * 40) + g_scanOffsetColumns) * g_scanStepPerColumn);
    else if (g_currentMode == MODE_LSB || g_currentMode == MODE_USB || g_currentMode == MODE_CW) freq -= int(g_bfoHz / 1000);
  }
//WAIT activity
  while ((g_isScreenTouched == false) and (g_encoderSteps == 0) and (digitalRead(PIN_ENCODER_SWITCH) == HIGH)) {  // wait loop
    g_isScreenTouched = readTouch(&g_touchX, &g_touchY);
    if (g_isScreenSaverEnabled) {
      int phase = g_saverAnimationStep;
      g_saverAnimationStep++;
      if (g_saverAnimationStep == 500) g_saverAnimationStep = 0;
      for (int i = 0; i < 63; i++) {
        int shade = 31 - abs(i - 31);
        if (phase < 200) {
          g_tft.drawPixel(g_saverX - 10 + phase, g_saverY - 5, (shade * 64) + shade);
        } else if (phase >= 200 and phase < 250) {
          g_tft.drawPixel(g_saverX + 189, g_saverY - 205 + phase, (shade * 64) + shade);
        } else if (phase >= 250 and phase < 450) {
          g_tft.drawPixel(g_saverX + 439 - phase, g_saverY + 44, (shade * 64) + shade);
        } else {
          g_tft.drawPixel(g_saverX - 10, g_saverY + 494 - phase, (shade * 64) + shade);
        }
        phase += 3;
        if (phase > 499) phase -= 500;
      }
      if (millis() - g_lastActivityMs > 15000) {
        g_lastActivityMs = millis();
        g_tft.fillScreen(TFT_BLACK);
        if (g_isScreenVertical) {
          g_saverX = random(40) + 10;
          g_saverY = random(270) + 5;
        } else {
          g_saverX = random(120) + 10;
          g_saverY = random(190) + 5;
        }
        drawFrequency(freq, 0);
        if (g_isBatteryShown) {
          readBattery();
          int batteryPercent = g_batteryPercent;
          int batteryColor = TFT_DARKCYAN;
          if (batteryPercent < 15) batteryColor = TFT_ORANGE;
          if (batteryPercent < 5) batteryColor = 64528;
          g_tft.drawRect(g_saverX + 145, g_saverY, 38, 18, batteryColor);
          g_tft.drawRect(g_saverX + 184, g_saverY + 4, 2, 10, batteryColor);
          tftTextSetFont(TEXT_FONT_10X12);
          tftTextSetSize(1);
          tftTextSetColor(TFT_CYAN, TEXT_TRANSPARENT);
          tftTextSetDatum(TEXT_ALIGN_CENTER);
          tftTextSetStyle(TEXT_STYLE_DENSE);
          tftTextPrint(String(batteryPercent) + "%", g_saverX + 164, g_saverY + 15);
        }
      }
    }
    if (g_isScanShown and !g_isScanPaused) advanceScan();
  }
//activity  
  g_isScreenSaverActive = false;
  g_isScreenTouched = false;
  g_encoderSteps = 0;  // the turn that woke the screen must not also tune
  if (g_isBacklightOffOnIdle) {
    if (g_isBrightnessControlDisabled) ledcWrite(PIN_BACKLIGHT, 0); else ledcWrite(PIN_BACKLIGHT, g_backlightDuty);
  }
  redrawCurrentScreen();
  g_lastActivityMs = millis();
}

//=======================================================================================
void showSignalInfo() {
  //=======================================================================================
  if ((  g_currentMode == MODE_FM ) and ((g_isMainPageShown) or (g_isSecondPageShown))) {
    sprintf(g_textBuffer, "%s", g_isStereo ? "STEREO" : "MONO");
    g_tft.setTextColor(TFT_WHITE, TFT_RED);
    g_tft.setTextSize(1);
    g_tft.setTextDatum(BC_DATUM);
    g_tft.setTextPadding(0);
    g_tft.fillRect(g_freqDisplayX + 191, g_freqDisplayY + 60 , 38, 11, TFT_RED); // STEREO MONO
    g_tft.drawString(g_textBuffer, g_freqDisplayX + 210, g_freqDisplayY + 72);
  }
  if ((g_isMainPageShown) or (g_isSecondPageShown)) drawSMeter();
  if ((g_currentMode == MODE_AM or g_currentMode == MODE_LSB or g_currentMode == MODE_USB or g_currentMode == MODE_CW) and (g_isMainPageShown or g_isSecondPageShown))
    {
  g_tft.setTextSize(1);
  g_tft.setTextColor(TFT_GREEN, TFT_BLACK);
  if ((g_isMainPageShown or g_isSecondPageShown) and !g_isFmPresetModeActive) {  // dBuV and dB at freq. display
    g_tft.setTextDatum(TL_DATUM);
    g_tft.drawString("RSSI " + String(g_latestRssi) + " dBuV " , g_freqDisplayX + 8, g_freqDisplayY + 75);
    g_tft.setTextDatum(TR_DATUM);
    g_tft.drawString(" SNR " + String(g_latestSnr) + " dB", g_freqDisplayX + 180, g_freqDisplayY + 75);
    }
  }
}

//=======================================================================================
void drawVolumeBarFrame()  {
  //=======================================================================================
  g_tft.setTextSize(1);
  g_tft.fillRect(g_volumeBarX + 2, g_volumeBarY - 1, 157, 28, TFT_BLACK);
  g_tft.setTextColor(TFT_WHITE, TFT_BLACK);
  g_tft.setCursor(g_volumeBarX +  11, g_volumeBarY + 7);
  g_tft.print("0%");
  g_tft.setCursor(g_volumeBarX + 126, g_volumeBarY + 7);
  g_tft.print("100%");
}

//=======================================================================================
void drawBatteryBackground()  {
  //=======================================================================================
  g_tft.fillRect(g_volumeBarX + 161, g_volumeBarY - 1, 77, 28, TFT_BLACK);
  if (g_isBatteryShown) g_tft.fillRect(g_volumeBarX + 176, g_volumeBarY + 5, 46, 16, TFT_NAVY);
}

//=======================================================================================
void drawSMeterScale()  {
  //=======================================================================================
  String IStr;
  g_tft.setTextSize(1);
  g_tft.fillRect(g_sMeterX + 2, g_sMeterY + 6, 236, 46, TFT_BLACK);
  g_tft.setTextColor(TFT_WHITE, TFT_BLACK);
  g_tft.setTextDatum(BC_DATUM);
  for (int i = 0; i < 10; i++) {
    g_tft.fillRect(g_sMeterX + 15 + (i * 12), g_sMeterY + 24, 2, 8, TFT_WHITE);
    IStr = String(i);
    g_tft.setCursor((g_sMeterX + 14 + (i * 12)), g_sMeterY + 13);
    g_tft.print(i);
  }
  for (int i = 1; i < 7; i++) {
    g_tft.fillRect((g_sMeterX + 123 + (i * 16)), g_sMeterY + 24, 3, 8, TFT_RED);
    IStr = String(i * 10);
    g_tft.setCursor((g_sMeterX + 117 + (i * 16)), g_sMeterY + 13);
    if ((i == 2) or (i == 4) or (i == 6))  {
      g_tft.print("+");
      g_tft.print(i * 10);
    }
  }
  g_tft.fillRect(g_sMeterX + 15, g_sMeterY + 32 , 112, 3, TFT_WHITE);
  g_tft.fillRect(g_sMeterX + 127, g_sMeterY + 32 , 100, 3, TFT_RED);
  // end drawSMeterScale
}

//=======================================================================================
void drawSeekIndicator (int isSeekingDown)  {
  //=======================================================================================
  g_tft.setTextSize(2);
  g_tft.setTextColor(TFT_RED, TFT_BLACK);
  g_tft.setTextDatum(BL_DATUM);
  g_tft.drawString("SEEK", g_freqDisplayX, g_freqDisplayY + 40);
  if (isSeekingDown) g_tft.drawString("<<<<", g_freqDisplayX, g_freqDisplayY + 60); else g_tft.drawString(">>>>", g_freqDisplayX, g_freqDisplayY + 60);
}

//=======================================================================================
void drawSegmentText(String text, String mask, int xOffset) {
  //=======================================================================================
 if (g_isScreenSaverActive) {
  g_sprite.createSprite(140, 38);
  g_sprite.fillScreen(COLOR_BACKGROUND);
  g_sprite.setTextSize(1);
  g_sprite.setTextPadding(0);
  g_sprite.setFreeFont(&DSEG7_Classic_Mini_Regular_34);
  g_sprite.setTextDatum(BR_DATUM);
  g_sprite.setTextColor(TFT_DARKCYAN);
  g_sprite.drawString(text, 140, 38);
  g_sprite.pushSprite(g_saverX, g_saverY);
 } else {
  if (!g_isDigitBacklightEnabled) mask = "";
  if (g_isSeeking) {
    g_sprite.createSprite(194, 38);
    xOffset = 46;
  } else {
#ifdef USE_SI5351
      g_sprite.createSprite(240, 38);
#endif
#ifdef USE_CRYSTAL
      if (g_isBfoActive) g_sprite.createSprite(110, 38); else g_sprite.createSprite(240, 38);
#endif
  }
  g_sprite.fillScreen(COLOR_BACKGROUND);
  g_sprite.setTextSize(1);
  g_sprite.setTextPadding(0);
  g_sprite.setFreeFont(&DSEG7_Classic_Mini_Regular_34);
  g_sprite.setTextDatum(BR_DATUM);
  int textRight = 222;
  if (g_isBfoActive) {
#ifdef USE_CRYSTAL
    textRight = 110;
#endif
    g_sprite.setTextColor(TFT_BROWN);
    g_sprite.drawString(mask, textRight, 38);
    g_sprite.setTextColor(TFT_ORANGE);
    g_sprite.drawString(text, textRight, 38);
  } else {
    if (g_currentMode == MODE_AM || g_currentMode == MODE_FM) textRight = 190;
    if (g_isSeeking) textRight = 144;
    if (g_isBfoActive) g_sprite.setTextColor(TFT_BROWN); else g_sprite.setTextColor(TFT_DARKCYAN);
    g_sprite.drawString(mask, textRight, 38);
    if (g_isRecallTapPending) {
      g_sprite.setTextColor(TFT_LIGHTYELLOW);
    } else {
      if (g_isBfoActive) g_sprite.setTextColor(TFT_ORANGE); else g_sprite.setTextColor(COLOR_INDICATOR_FREQ);
    }
    g_sprite.drawString(text, textRight, 38);
  }
  g_sprite.pushSprite(g_freqDisplayX + xOffset, g_freqDisplayY + 20);
 }
 g_sprite.setFreeFont(NULL);
 g_sprite.deleteSprite();
}

//=======================================================================================
void updateFrequencyDisplay() {
  //=======================================================================================
  if (g_isMainPageShown or g_isSecondPageShown or g_isSubScreenShown) {
    int xOffset = 0;
    if ((g_isScanShown or g_isHamBandListShown or g_isModeListShown or g_isStepListShown or g_isBandwidthListShown or g_isMemoryScreenShown) and !g_isScreenVertical) xOffset = 40;
    g_currentFrequency = g_si4735.getFrequency();
    if (!g_isKeypadShown and !g_isHamBandListShown and !g_isModeListShown and !g_isBandwidthListShown and !g_isBandListShown and !g_isScanShown and !g_isMemoryScreenShown and !g_isStepListShown) {
      drawAgcBox();
      drawBfoStepBox();
    }
    g_tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    g_tft.setTextSize(4);
    g_tft.setTextDatum(BC_DATUM);
    if ((g_isVolumeAdjustActive) or (g_isAttenuatorAdjustActive) or (g_isSquelchAdjustActive)) {  // LWH - Added g_isSquelchAdjustActive
      int clearHeight = 40;
      if ((g_currentMode == MODE_LSB || g_currentMode == MODE_USB  || g_currentMode == MODE_CW ) and (g_isMainPageShown or g_isSecondPageShown)) clearHeight = 48;
      if (g_isAdjustOverlayShown) g_tft.fillRect( g_freqDisplayX + xOffset + 40, g_freqDisplayY + 20 , 55, clearHeight, TFT_BLACK); else g_tft.fillRect( g_freqDisplayX + xOffset, g_freqDisplayY + 20 , 240, clearHeight, TFT_BLACK);
	  if (g_isSquelchOverlayShown) g_tft.fillRect( g_freqDisplayX + xOffset + 40, g_freqDisplayY + 20 , 55, clearHeight, TFT_BLACK); else g_tft.fillRect( g_freqDisplayX + xOffset, g_freqDisplayY + 20 , 240, clearHeight, TFT_BLACK);	
      g_tft.setTextColor(TFT_WHITE, TFT_BLACK);
      g_tft.setTextSize(3);
    //============ Squelch Setting ============ LWH
      if (g_isSquelchAdjustActive) {
        g_tft.drawString(String(g_squelchThreshold), g_freqDisplayX + 80 + xOffset, g_freqDisplayY + 53);
        g_tft.setTextSize(2);
        g_tft.drawString("SQL dB", g_freqDisplayX + 165 + xOffset, g_freqDisplayY + 53);
      }
    // ========================================
      if (g_isVolumeAdjustActive) {
        g_tft.drawString(String(g_volume), g_freqDisplayX + 84 + xOffset, g_freqDisplayY + 53);
        g_tft.setTextSize(2);
        g_tft.drawString("AF GAIN", g_freqDisplayX + 160 + xOffset, g_freqDisplayY + 53);
      }
      if (g_isAttenuatorAdjustActive) {
        g_tft.drawString(String(g_attenuatorIndex), g_freqDisplayX + 60, g_freqDisplayY + 53);
        g_tft.setTextSize(2);
        g_tft.drawString("ATT", g_freqDisplayX + 160, g_freqDisplayY + 53);
      }
      g_isAdjustOverlayShown = true;
    } else {
      g_isAdjustOverlayShown = false;
      if (g_currentMode == MODE_LSB || g_currentMode == MODE_USB  || g_currentMode == MODE_CW ) {
        
       g_displayFrequency = (g_currentFrequency * 1000) - (g_bands[g_bandIndex].lastBfoHz);
       if (g_isCwShiftActive) g_displayFrequency = g_displayFrequency + 700;
       int mhz = trunc(g_displayFrequency / 1000000);
       int khz = g_displayFrequency - (mhz * 1000000);
       khz = trunc(khz / 1000);
       int hz = g_displayFrequency - (mhz * 1000000) - (khz * 1000);
       char frequencyText[12] = {'\0'};
       if (mhz > 0) sprintf(frequencyText, "%i %03i.%02i", mhz, khz, hz / 10); else sprintf(frequencyText, "%i.%02i", khz, hz / 10);
       
       if (!g_isBfoActive or g_isBfoTransitionPending) {
        g_tft.setTextDatum(BR_DATUM);
        g_tft.setTextColor(COLOR_INDICATOR_FREQ, COLOR_BACKGROUND);
        if (g_isBfoTransitionPending) {
          g_isBfoTransitionPending = false;
          for (int i = 4; i > 1; i--) {
            if (g_isBfoActive) g_tft.setTextSize(i); else g_tft.setTextSize(6 - i);
            g_tft.fillRect( g_freqDisplayX + xOffset, g_freqDisplayY + 20 , 240, 48, TFT_BLACK);
            g_tft.drawString(String(frequencyText), g_freqDisplayX + 230 + xOffset, g_freqDisplayY + 62);
            delay(100);
          }
        }
        if (!g_isBfoActive) drawSegmentText(String(frequencyText), "88 888.88", xOffset);
        g_tft.setTextSize(2);
        if (g_isKeypadShown or g_isHamBandListShown or g_isModeListShown or g_isBandwidthListShown or g_isBandListShown or g_isScanShown or g_isMemoryScreenShown or g_isStepListShown) {
          g_tft.fillRect(g_freqDisplayX + xOffset, g_freqDisplayY + 60, 240, 20, TFT_GREY);
          g_tft.setTextColor(TFT_YELLOW, TFT_GREY);
          g_tft.drawString("kHz", g_freqDisplayX + 234 + xOffset, g_freqDisplayY + 78);
        } else {
          g_tft.setTextColor(TFT_YELLOW, TFT_BLACK);
          g_tft.drawString("kHz", g_freqDisplayX + 229 + xOffset, g_freqDisplayY + 84);
        }
        if (g_isBfoActive == false and (g_isKeypadShown or g_isHamBandListShown or g_isModeListShown or g_isBandwidthListShown or g_isBandListShown or g_isScanShown or g_isMemoryScreenShown) == false) {
          g_tft.fillRect(g_freqDisplayX + 141 + xOffset, g_freqDisplayY + 60, 81, 5, TFT_BLACK);
          if (g_bfoTuneDigitIndex == 0)  g_tft.fillRect(g_freqDisplayX + 141 + xOffset, g_freqDisplayY + 60, 21, 5, TFT_ORANGE);
          if (g_bfoTuneDigitIndex == 1)  g_tft.fillRect(g_freqDisplayX + 171 + xOffset, g_freqDisplayY + 60, 21, 5, TFT_ORANGE);
          if (g_bfoTuneDigitIndex == 2)  g_tft.fillRect(g_freqDisplayX + 200 + xOffset, g_freqDisplayY + 60, 21, 5, TFT_ORANGE);
        }
       }
        if (g_isBfoActive) {
#ifdef USE_CRYSTAL
          drawSegmentText(String(g_manualBfoHz), "-888", xOffset);
          g_tft.setTextSize(2);
          g_tft.setTextDatum(BL_DATUM);
          g_tft.setTextColor(TFT_ORANGE, TFT_BLACK);
          g_tft.drawString("Hz", g_freqDisplayX + 120 + xOffset, g_freqDisplayY + 40);
          g_tft.setTextColor(TFT_BLACK, TFT_ORANGE);
          g_tft.fillRect(g_freqDisplayX + 156 + xOffset, g_freqDisplayY + 21, 42, 20, TFT_ORANGE);
          g_tft.drawString("BFO", g_freqDisplayX + 160 + xOffset, g_freqDisplayY + 40);
          g_tft.setTextDatum(BR_DATUM);
          if (g_isRecallTapPending) g_tft.setTextColor(TFT_LIGHTYELLOW, COLOR_BACKGROUND); else g_tft.setTextColor(COLOR_INDICATOR_FREQ, COLOR_BACKGROUND);
          g_tft.drawString(String(frequencyText), g_freqDisplayX + 230 + xOffset, g_freqDisplayY + 62);
#endif
#ifdef USE_SI5351
          float temp = g_si5351Frequency + g_si5351Calibration;
          drawSegmentText(String((temp / 100), 2), "88 888.88", xOffset);
          if (g_si5351Step == 10)  g_tft.fillRect(g_freqDisplayX + 171 + xOffset, g_freqDisplayY + 60, 21, 5, TFT_ORANGE);
          if (g_si5351Step ==  1)  g_tft.fillRect(g_freqDisplayX + 200 + xOffset, g_freqDisplayY + 60, 21, 5, TFT_ORANGE);
#endif
        }
        g_tft.setTextDatum(BC_DATUM);        
      } else {
        drawFrequency(g_currentFrequency, xOffset);
        if (g_isKeypadShown or g_isHamBandListShown or g_isModeListShown or g_isBandwidthListShown or g_isBandListShown or g_isScanShown or g_isMemoryScreenShown or g_isStepListShown) g_tft.fillRect(g_freqDisplayX + xOffset, g_freqDisplayY + 60, 240, 20, TFT_GREY);
      }
    }
  }
}

//=======================================================================================
void drawFrequency (float freq, int xOffset)  {
  //=======================================================================================
  g_tft.fillRect( g_freqDisplayX + 46 + xOffset, g_freqDisplayY + 20 , 194, 48, TFT_BLACK);
  if (g_currentMode == MODE_FM) {
    g_displayFrequency =  freq / 100;
    drawSegmentText(String(g_displayFrequency, 2), "188.88", xOffset);
    g_tft.setTextDatum(BC_DATUM);
    g_tft.setTextSize(2);
    if (g_isScreenSaverActive) {
      g_tft.setTextColor(TFT_DARKCYAN, TFT_BLACK);
      g_tft.drawString("MHz", g_saverX + 165, g_saverY + 38);
    } else {
      g_tft.setTextColor(TFT_YELLOW, TFT_BLACK);
      g_tft.drawString("MHz", g_freqDisplayX + 215 + xOffset, g_freqDisplayY + 50); // 60 position of the MHz label in FM
    }
  } else {
    if (g_bands[g_bandIndex].bandType == MW_BAND_TYPE || g_bands[g_bandIndex].bandType == LW_BAND_TYPE) {
      g_displayFrequency =  freq;
      drawSegmentText(String(g_displayFrequency, 0), "1888", xOffset);
      g_tft.setTextDatum(BC_DATUM);
      g_tft.setTextSize(2);
      if (g_isScreenSaverActive) {
        g_tft.setTextColor(TFT_DARKCYAN, TFT_BLACK);
        g_tft.drawString("MHz", g_saverX + 165, g_saverY + 38);
      } else {
        g_tft.setTextColor(TFT_YELLOW, TFT_BLACK);
        g_tft.drawString("kHz", g_freqDisplayX + 215 + xOffset, g_freqDisplayY + 60);
      }
    } else {
      g_displayFrequency =  freq / 1000;
      drawSegmentText(String(g_displayFrequency, 3), "88.888", xOffset);
      g_tft.setTextDatum(BC_DATUM);
      g_tft.setTextSize(2);
      if (g_isScreenSaverActive) {
        g_tft.setTextColor(TFT_DARKCYAN, TFT_BLACK);
      g_tft.drawString("MHz", g_saverX + 165, g_saverY + 38);
      } else {
        g_tft.setTextColor(TFT_YELLOW, TFT_BLACK);
        g_tft.drawString("MHz", g_freqDisplayX + 215 + xOffset, g_freqDisplayY + 60);
      }
    }
  }
}

//=======================================================================================
void drawFrequencyPanel() {
  //=======================================================================================
  g_tft.fillRect(g_freqDisplayX, g_freqDisplayY, 240, 86, TFT_BLACK);

  g_tft.setTextSize(1);
  g_tft.setTextDatum(BC_DATUM);
  
  // BAND
  g_tft.setTextColor(2031, TFT_BLACK);
  g_tft.drawString(g_bands[g_bandIndex].bandName, g_freqDisplayX + 180, g_freqDisplayY + 15);
  g_tft.drawRect(g_freqDisplayX + 160, g_freqDisplayY + 2, 39, 16, 2031);
  
  // MODE
  g_tft.setTextColor(TFT_YELLOW, TFT_BLACK);
  g_modeText = modeLabels[g_currentMode];
  if ((g_modeText == "USB") and (g_isCwShiftActive == true)) g_modeText = "CW-U";
  g_tft.drawString(g_modeText, g_freqDisplayX + 95, g_freqDisplayY + 15);
  g_tft.drawRect(g_freqDisplayX + 80, g_freqDisplayY + 2, 29, 16, TFT_YELLOW);
  
  //BANDW
  if (g_currentMode == MODE_AM) g_bandwidthText = amBandwidthLabels[g_amBandwidthIndex];
  if (g_currentMode == MODE_LSB || g_currentMode == MODE_USB || g_currentMode == MODE_CW) g_bandwidthText = ssbBandwidthLabels[g_ssbBandwidthIndex];
  if (g_currentMode == MODE_FM) g_bandwidthText = fmBandwidthLabels[g_fmBandwidthIndex];
  g_tft.setTextColor(64799, TFT_BLACK);
  if (g_bandwidthText == "AUTO") {
    g_tft.drawString("W AUTO", g_freqDisplayX + 135, g_freqDisplayY + 15);
  } else g_tft.drawString("W" + g_bandwidthText + "kHz", g_freqDisplayX + 135, g_freqDisplayY + 15);
  g_tft.drawRect(g_freqDisplayX + 110, g_freqDisplayY + 2, 49, 16, 64799);
  
  // STEP
  g_tft.setTextColor(TFT_SKYBLUE, TFT_BLACK);
  if (g_currentMode == MODE_FM) {
    g_tft.drawString(String((g_bands[g_bandIndex].currentStep) * 10) + "kHz", g_freqDisplayX + 220, g_freqDisplayY + 15);
  } else  g_tft.drawString(String(g_bands[g_bandIndex].currentStep) + "kHz", g_freqDisplayX + 220, g_freqDisplayY + 15);
  g_tft.drawRect(g_freqDisplayX + 200, g_freqDisplayY + 2, 39, 16, TFT_SKYBLUE);

  // FREQ
  updateFrequencyDisplay();
}

//=======================================================================================
void drawAgcBox() {
  //=======================================================================================
  uint16_t col = TFT_SILVER;
  if (g_agcMode) col = 64528;
  g_tft.setTextSize(1);
  g_tft.setTextColor(col, TFT_BLACK);
  g_tft.setTextDatum(BC_DATUM);
  if (g_agcMode > 1) {
    if (g_attenuatorIndex > 9) g_tft.drawString("ATT" + String(g_attenuatorIndex), g_freqDisplayX + 60, g_freqDisplayY + 15); else g_tft.drawString("ATT " + String(g_attenuatorIndex), g_freqDisplayX + 60, g_freqDisplayY + 15);
  } else g_tft.drawString(" AGC ", g_freqDisplayX + 60, g_freqDisplayY + 15);
  g_tft.drawRect(g_freqDisplayX + 40, g_freqDisplayY + 2, 39, 16, col);
}

//=======================================================================================
void drawBfoStepBox() {
  //=======================================================================================
  uint16_t col = TFT_SILVER;
  if ((g_currentMode == MODE_LSB || g_currentMode == MODE_USB || g_currentMode == MODE_CW) and g_manualBfoHz) col = TFT_ORANGE;
  g_tft.setTextSize(1);
  g_tft.setTextColor(col, TFT_BLACK);
  g_tft.setTextDatum(BC_DATUM);
  if (g_isBfoActive) {
#ifdef USE_CRYSTAL
    g_tft.drawString(String(g_manualBfoStepHz) + " Hz", g_freqDisplayX + 20, g_freqDisplayY + 15);
#endif
  } else {
    g_tft.drawString(" BFO ", g_freqDisplayX + 20, g_freqDisplayY + 15);
  }
  g_tft.drawRect(g_freqDisplayX, g_freqDisplayY + 2, 39, 16, col);
}

//=======================================================================================
void drawStippledRect(int x, int y, int w, int h, uint16_t color) {
  //=======================================================================================
  bool rowPhase = 0;
  for (int i = x; i < x + w; i++) {
    for (int j = y; j < y + h; j += 2) {
      g_tft.drawPixel(i, j + rowPhase, color);
    }
    rowPhase = !rowPhase;
  }
}

/* Text output library for TFT_eSPI
 *  23.01.2022 Bernard Binns
 */

//=======================================================================================
void tftTextSetSize(float size) {
  //=======================================================================================
  g_textSize = size;
}

//=======================================================================================
void tftTextSetColor(uint16_t color, int32_t back) {
  //=======================================================================================
  g_textColor = color;
  g_textBackColor = back;
}

//=======================================================================================
void tftTextSetDatum(int datum) {
  //=======================================================================================
  g_textAlign = datum;
}

//=======================================================================================
void tftTextSetStyle(int style) {
  //=======================================================================================
  g_textStyle = style;
  g_textCharWidth = 8 + (g_textFont * 4) + (2 * !(g_textStyle & 0x02)) + g_textFont;
}

//=======================================================================================
void tftTextSetFont(int font) {
  //=======================================================================================
  g_textFont = font;
  g_textCharWidth = 8 + (g_textFont * 4) + (2 * !(g_textStyle & 0x02)) + g_textFont;
}

//=======================================================================================
void tftTextSetWindow(int startChar, int maxChars) {
  //=======================================================================================
  g_textStartChar = startChar;
  g_textMaxChars = maxChars;
}

//=======================================================================================
void tftTextPrint(String text, int x, int y) {
  //=======================================================================================
  int printLength = tftTextLength(text);
  if (printLength > g_textMaxChars and g_textMaxChars) printLength = g_textMaxChars;
  if (!printLength) return;
  uint8_t glyphIndexes[printLength];
  int textLength = 0;

  for (int i = 0; i < text.length(); i++) {
    uint8_t c = text[i];
    if (c < 32 or c > 127) c = 32; // the glyph tables only cover 32..127
    if (textLength >= g_textStartChar and ((textLength - g_textStartChar) < g_textMaxChars or !g_textMaxChars)) glyphIndexes[textLength - g_textStartChar] = c - 32;
    textLength++;
  }
  textLength -= g_textStartChar;
  if (textLength > g_textMaxChars and g_textMaxChars) textLength = g_textMaxChars;

  if (textLength) {

    y -= (g_textSize * (12 + (g_textFont * 4)));
    if (g_textAlign > 0) x -= g_textSize * g_textCharWidth * textLength;
    if (g_textAlign == 0) x -= g_textSize * g_textCharWidth * textLength / 2;

    for (int i = 0; i < textLength; i++) {
      for (int column = 0; column < g_textCharWidth; column++) {
        for (int byteIndex = 0; byteIndex < 2; byteIndex++ ) {
          
          unsigned short columnBits;
          unsigned short previousColumnBits;
          if (g_textFont) {
            if (column > 10) {
              columnBits = 0x00;
            } else {
              columnBits = tahoma15x16[(glyphIndexes[i] * 22) + (column * 2) + byteIndex];
            }
            if ((g_textStyle & 0x01) and column > 0 and column < 12) previousColumnBits = tahoma15x16[(glyphIndexes[i] * 22) + ((column - 1) * 2) + byteIndex];
          } else {
            if (column > 6) {
              columnBits = 0x00;
            } else {
              columnBits = tahoma10x12[(glyphIndexes[i] * 14) + (column * 2) + byteIndex];
            }
            if ((g_textStyle & 0x01) and column > 0 and column < 8) previousColumnBits = tahoma10x12[(glyphIndexes[i] * 14) + ((column - 1) * 2) + byteIndex];
          }
                
          for (int bit = 0; bit < (8 - (byteIndex * 4 * (1 - g_textFont))); bit++ ) {
            bool isPixelOn = (columnBits >> bit) & 0x01;
            if ((g_textStyle & 0x01) and column > 0 and column < (8 + (4 * g_textFont))) isPixelOn = isPixelOn | ((previousColumnBits >> bit) & 0x01);          
            for (int sy = 0; sy < g_textSize; sy++) {
              for (int sx = 0; sx < g_textSize; sx++) {
              
                if (isPixelOn) {
                  g_tft.drawPixel(x + (i * g_textSize * g_textCharWidth) + (column * g_textSize) + sx, y + (byteIndex * g_textSize * 8) + (bit * g_textSize) + sy, g_textColor);
                } else {
                  if (g_textBackColor >= 0) g_tft.drawPixel(x + (i * g_textSize * g_textCharWidth) + (column * g_textSize) + sx, y + (byteIndex * g_textSize * 8) + (bit * g_textSize) + sy, g_textBackColor);
                }
              
              }
            }
          }
        }
      }
    }
  }
}

//count the characters in a string. returns the number of characters
//=======================================================================================
int tftTextLength(String text) {
  //=======================================================================================
  return (int) text.length();
}

//width of a string with the current settings. returns the number of horizontal pixels
//=======================================================================================
int tftTextWidth(String text) {
  //=======================================================================================
  return (int) (tftTextLength(text) * g_textCharWidth * g_textSize);
}

//=======================================================================================
void applyScreenRotation() {
  //=======================================================================================
  if (g_isScreenVertical) {
    g_tft.setRotation(0);
  } else {
    g_tft.setRotation(1);
  }
  g_touch.setRotation(g_tft.getRotation());
}

//debug output of data to the screen
//=======================================================================================
void printDebugText(String text, int x, int y) {
  //=======================================================================================
  tftTextSetFont(TEXT_FONT_10X12);
  tftTextSetSize(1);
  tftTextSetColor(TFT_WHITE, TFT_BLACK);
  tftTextSetDatum(TEXT_ALIGN_LEFT);
  tftTextSetStyle(TEXT_STYLE_BOLD);
  tftTextPrint(text, x, y);
}

//=======================================================================================
void handleDigitTap() {
  //=======================================================================================
// digit selection
      if ((g_currentMode == MODE_LSB || g_currentMode == MODE_USB || g_currentMode == MODE_CW) and ( g_touchX > 139) and (g_touchX < 219) and (g_touchY > 25) and (g_touchY < 60)) {
        for (int n = 0 ; n <= LAST_DIGIT_INDEX ; n++) {
          if ((g_touchX > (digitBoxes[n].xOffset) + (digitBoxes[n].xShift)) and (g_touchX < ((digitBoxes[n].xOffset) + (digitBoxes[n].width) + (digitBoxes[n].xShift))) and (g_touchY > (digitBoxes[n].yOffset) and (g_touchY < ((digitBoxes[n].yOffset) + (digitBoxes[n].height) )))) {
            beep(1, 0);
            delay(200);
            if (g_isBfoActive == false) {
              g_bfoTuneDigitIndex = n;
              if (g_bfoTuneDigitIndex == 0)  g_bfoTuneStepHz = 1000;
              if (g_bfoTuneDigitIndex == 1)  g_bfoTuneStepHz = 100;
              if (g_bfoTuneDigitIndex == 2)  g_bfoTuneStepHz = 10;
              updateFrequencyDisplay();
            } else {
              if (n == 1) g_si5351Step = 10;
              if (n == 2) g_si5351Step = 1;
              updateFrequencyDisplay();
            }
          }
        }
        g_touchX = g_touchY = 0;
      }
}

//=======================================================================================
void handleBatteryTap() {
  //=======================================================================================
// battery selection
      if (( g_touchX > g_volumeBarX + 161) and (g_touchX < g_volumeBarX + 237) and (g_touchY > g_volumeBarY - 1) and (g_touchY < g_volumeBarY + 26)) {
        beep(1, 0);
        delay(200);
        g_isBatteryShownInVolts = !g_isBatteryShownInVolts;
        g_lastBatteryUpdateMs = 0;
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
                if (g_isFmPresetModeActive) drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_FM, BUTTON_STATE_ACTIVE);
                drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_LIGHT, BUTTON_STATE_SELECTED);
                g_previousBacklightDuty = g_backlightDuty;
              }
              else {
                g_isBrightnessAdjustActive = false;
                if (g_isFmPresetModeActive) drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_FM, BUTTON_STATE_SELECTED);
                drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_LIGHT, BUTTON_STATE_NORMAL);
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
