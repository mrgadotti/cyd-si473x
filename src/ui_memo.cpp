#include "state.h"
#include "ui_memo.h"
#include "display.h"
#include "radio.h"
#include "input.h"
#include "ui_buttons.h"

//=======================================================================================
bool cancelEmptyDelete() {
  //=======================================================================================
  // an empty slot has nothing to erase
  if (!g_isMemoryDeletePending or g_isPresetBankShown or g_isMemoryEditActive) return false;
  if (g_memoryBank[g_memoryIndex].freq >= 153 and g_memoryBank[g_memoryIndex].freq <= 30000) return false;
  g_isMemoryDeletePending = false;
  errorBeep();
  return true;
}

//=======================================================================================
void drawMemoryList() {
  //=======================================================================================
  int xOffset = !g_isScreenVertical * 40;
  g_tft.setTextSize(2);
  g_tft.setTextDatum(BC_DATUM);        
  g_tft.setTextColor(TFT_YELLOW, TFT_GREY);
  if (g_isPresetBankShown) g_tft.drawString("PRESETS", g_freqDisplayX + xOffset + 120, g_freqDisplayY + 78); else g_tft.drawString("       ", g_freqDisplayX + xOffset + 120, g_freqDisplayY + 78);
  g_tft.setTextSize(1);
  tftTextSetSize(1);
  tftTextSetStyle(TEXT_STYLE_DENSE_BOLD);
  for (int i = -1; i < (2 + g_isScreenVertical); i++) {
    if (g_isMemoryDeletePending) {
      drawStippledRect(xOffset, 120, 240, 40, TFT_RED);
    } else {
      if (i) {
        if (g_isPresetBankShown) g_tft.fillRect(xOffset, (i * 40) + 120, 240, 40, TFT_NAVY); else g_tft.fillRect(xOffset, (i * 40) + 120, 240, 40, TFT_BLACK);
      } else g_tft.fillRect(xOffset, 120, 240, 40, TFT_DARKCYAN);
    }
    if (g_isPresetBankShown) {
      if ((g_memoryIndex + i) >= 0 and (g_memoryIndex + i) <= g_lastPresetIndex ) {
        tftTextSetDatum(TEXT_ALIGN_LEFT);
        tftTextSetFont(TEXT_FONT_15X16);
        tftTextSetColor(TFT_YELLOW, TEXT_TRANSPARENT);
        tftTextPrint(String(g_memoryIndex + i + 1), xOffset, (i * 40) + 141);
        tftTextSetColor(TFT_WHITE, TEXT_TRANSPARENT);
        tftTextSetWindow(0, 20);
        g_textCharWidth = 12;
        tftTextPrint(String(g_presets[g_memoryIndex + i].displayName), xOffset, (i * 40) + 157);
        tftTextSetWindow(0, 0);
        tftTextSetDatum(TEXT_ALIGN_RIGHT);
        tftTextSetColor(TFT_CYAN, TEXT_TRANSPARENT);
        if (g_presets[g_memoryIndex + i].presetFrequency < 109) tftTextPrint(String(g_presets[g_memoryIndex + i].presetFrequency, 2) + " MHz", xOffset + 155, (i * 40) + 141); else tftTextPrint(String(g_presets[g_memoryIndex + i].presetFrequency, 0) + " kHz", xOffset + 155, (i * 40) + 141);
  // BAND
        if (i) g_tft.setTextColor(2031, TFT_NAVY); else g_tft.setTextColor(2031, TFT_DARKCYAN);
        g_tft.drawString(g_bands[findBandIndex(g_presets[g_memoryIndex + i].presetFrequency)].bandName, xOffset + 175, (i * 40) + 137);
        g_tft.drawRect(xOffset + 155, (i * 40) + 124, 39, 16, 2031);
  // MODE
        if (i) g_tft.setTextColor(TFT_YELLOW, TFT_NAVY); else g_tft.setTextColor(TFT_YELLOW, TFT_DARKCYAN);
        g_tft.drawString(modeLabels[g_bandModes[findBandIndex(g_presets[g_memoryIndex + i].presetFrequency)]], xOffset + 215, (i * 40) + 137);
        g_tft.drawRect(xOffset + 195, (i * 40) + 124, 39, 16, TFT_YELLOW);
      }
    } else {
      if ((g_memoryIndex + i) >= 0 and (g_memoryIndex + i) <= LAST_MEMORY_SLOT ) {
        tftTextSetDatum(TEXT_ALIGN_LEFT);
        tftTextSetFont(TEXT_FONT_15X16);
        tftTextSetColor(TFT_YELLOW, TEXT_TRANSPARENT);
        tftTextPrint(String(g_memoryIndex + i + 1), xOffset, (i * 40) + 141);
        if ((g_memoryBank[g_memoryIndex + i].freq < 153 or g_memoryBank[g_memoryIndex + i].freq > 30000) and !(!i and g_isMemoryEditActive))  {
          tftTextSetColor(TFT_WHITE, TEXT_TRANSPARENT);
          tftTextPrint("empty", xOffset, (i * 40) + 157);
        } else {
          tftTextSetColor(TFT_WHITE, TEXT_TRANSPARENT);
          tftTextSetWindow(0, 20);
          g_textCharWidth = 12;
          if (g_isMemoryEditActive and !i) tftTextPrint(String(g_editMemoryLabel), xOffset, 157); else tftTextPrint(String(g_memoryBank[g_memoryIndex + i].label), xOffset, (i * 40) + 157);
          tftTextSetWindow(0, 0);
          tftTextSetDatum(TEXT_ALIGN_RIGHT);
          tftTextSetColor(TFT_CYAN, TEXT_TRANSPARENT);
          if (g_isMemoryEditActive and !i) {
            if (g_editMemoryBand == MODE_FM) tftTextPrint(String(float(g_editMemoryFrequency) / 100, 2) + " MHz", xOffset + 155, 141); else tftTextPrint(String(g_editMemoryFrequency) + " kHz", xOffset + 155, 141);
          } else {
            if (g_memoryBank[g_memoryIndex + i].band == MODE_FM) tftTextPrint(String(float(g_memoryBank[g_memoryIndex + i].freq) / 100, 2) + " MHz", xOffset + 155, (i * 40) + 141); else tftTextPrint(String(g_memoryBank[g_memoryIndex + i].freq) + " kHz", xOffset + 155, (i * 40) + 141);
          }
  // BAND
          if (i) g_tft.setTextColor(2031, TFT_BLACK); else g_tft.setTextColor(2031, TFT_DARKCYAN);
          if (g_isMemoryEditActive and !i) g_tft.drawString(g_bands[g_editMemoryBand].bandName, xOffset + 175, 137); else g_tft.drawString(g_bands[(g_memoryBank[g_memoryIndex + i].band & 0x1F)].bandName, xOffset + 175, (i * 40) + 137);
          g_tft.drawRect(xOffset + 155, (i * 40) + 124, 39, 16, 2031);
  // MODE
          if (i) g_tft.setTextColor(TFT_YELLOW, TFT_BLACK); else g_tft.setTextColor(TFT_YELLOW, TFT_DARKCYAN);
          if (g_isMemoryEditActive and !i) g_tft.drawString(modeLabels[g_editMemoryMode], xOffset + 215, 137); else g_tft.drawString(modeLabels[int(g_memoryBank[g_memoryIndex + i].band / 32)], xOffset + 215, (i * 40) + 137);
          g_tft.drawRect(xOffset + 195, (i * 40) + 124, 39, 16, TFT_YELLOW);
        }
      }
    }
  }
}

//=======================================================================================
int findBandIndex(float frequency) {
  //=======================================================================================
  int bandIndex = 0;
  if (frequency < 64 or frequency > 108) {
    bandIndex = 1;
    bool isFound = false;
    while (bandIndex < 29 and !isFound) if (frequency >= g_bands[bandIndex].minimumFreq and frequency <= g_bands[bandIndex].maximumFreq) isFound = true; else bandIndex++;
  }
  return bandIndex;
}

//=======================================================================================
void updateMemoryLabelEditor() {
  //=======================================================================================
      if (g_editCursorPosition == 20) {
        g_isMemoryEditActive = false;
        g_memoryBank[g_memoryIndex].freq = g_editMemoryFrequency;
        g_memoryBank[g_memoryIndex].band = g_editMemoryBand + (g_editMemoryMode * 32);
        for (int i = 0; i < 21; i++) g_memoryBank[g_memoryIndex].label[i] = g_editMemoryLabel[i];
        drawButtons(LAYOUT_MEMORY);
        drawMemoryList();
      } else {
        int xOffset = !g_isScreenVertical * 40;
        tftTextSetDatum(TEXT_ALIGN_LEFT);
        tftTextSetFont(TEXT_FONT_15X16);
        tftTextSetColor(TFT_WHITE, TFT_DARKCYAN);
        tftTextSetStyle(TEXT_STYLE_DENSE_BOLD);
        g_textCharWidth = 12;
        if (!g_editCharCode) g_editCharCode = 32;
        tftTextPrint(String(char(g_editCharCode)),(g_editCursorPosition * 12) + xOffset, 157);
        if (millis() - g_cursorBlinkMs < 200) {
          g_tft.fillRect((g_editCursorPosition * 12) + xOffset, 154, 10, 3, TFT_WHITE);
        } else {
          if (millis() - g_cursorBlinkMs > 400) g_cursorBlinkMs = millis();
        }
        if (g_editCursorPosition) tftTextPrint(String(g_editMemoryLabel[g_editCursorPosition - 1]),(g_editCursorPosition * 12) - 12 + xOffset, 157);
        if (g_editCursorPosition < 19) tftTextPrint(String(g_editMemoryLabel[g_editCursorPosition + 1]),(g_editCursorPosition * 12) + 12 + xOffset, 157);
        g_editMemoryLabel[g_editCursorPosition] = char(g_editCharCode);
      }
}

//=======================================================================================
void handleMemoScreen() {
  //=======================================================================================
       if (g_touchX > 20 and g_touchX < 220 and g_touchY > 20 and g_touchY < 60) {
          g_isMemoryScreenShown = false;
          showSecondPage(); //Draw third layer
          delay(200);
       } else {
        int xOffset = !g_isScreenVertical * 40;
        if (g_touchX > xOffset and g_touchX < (240 + xOffset) and g_touchY > 80 and g_touchY < (240 - xOffset)) {
          if ((int(g_touchY / 40) - 3 + g_memoryIndex) >= 0 and (int(g_touchY / 40) - 3 + g_memoryIndex) <= (g_isPresetBankShown ? g_lastPresetIndex : LAST_MEMORY_SLOT)) {
            drawStippledRect(xOffset, int(g_touchY / 40) * 40, 240, 40, TFT_OLIVE);
            if (g_isPresetBankShown) {
              int tmpBand = findBandIndex(g_presets[int(g_touchY / 40) - 3 + g_memoryIndex].presetFrequency);
              if (tmpBand == 29 and (g_presets[int(g_touchY / 40) - 3 + g_memoryIndex].presetFrequency < 153 or g_presets[int(g_touchY / 40) - 3 + g_memoryIndex].presetFrequency > 30000)) {
                errorBeep();
              } else {
                beep(1, 0);
                selectBandMode(tmpBand, g_bandModes[tmpBand]);
                if (tmpBand) g_si4735.setFrequency(g_presets[int(g_touchY / 40) - 3 + g_memoryIndex].presetFrequency); else g_si4735.setFrequency(g_presets[int(g_touchY / 40) - 3 + g_memoryIndex].presetFrequency * 100);
                g_bands[g_bandIndex].currentFreq = g_si4735.getFrequency();
                updateFrequencyDisplay();
              }
            } else {
              if (g_memoryBank[int(g_touchY / 40) - 3 + g_memoryIndex].freq < 153 or g_memoryBank[int(g_touchY / 40) - 3 + g_memoryIndex].freq > 30000) {
                errorBeep();
              } else {
                beep(1, 0);
                selectBandMode(g_memoryBank[int(g_touchY / 40) - 3 + g_memoryIndex].band & 0x1F, g_memoryBank[int(g_touchY / 40) - 3 + g_memoryIndex].band / 32);
                g_si4735.setFrequency(g_memoryBank[int(g_touchY / 40) - 3 + g_memoryIndex].freq);
                g_bands[g_bandIndex].currentFreq = g_memoryBank[int(g_touchY / 40) - 3 + g_memoryIndex].freq;
                updateFrequencyDisplay();
              }
            }
            drawMemoryList();
          }
        }
       //Check which button is pressed
          int n = pressTouchedButton(LAYOUT_MEMORY);
          if (n >= 0) {
            if (n == 0 and !g_isPresetBankShown) { //NAME
              if (g_isMemoryEditActive or g_isMemoryDeletePending) {
                drawButton(LAYOUT_MEMORY, 0, BUTTON_STATE_NORMAL);
                drawButton(LAYOUT_MEMORY, 3, BUTTON_STATE_NORMAL);
                if (g_isMemoryEditActive) {
                  g_isMemoryEditActive = false;
                  drawButton(LAYOUT_MEMORY, 1, BUTTON_STATE_NORMAL);
                  g_memoryBank[g_memoryIndex].freq = g_editMemoryFrequency;
                  g_memoryBank[g_memoryIndex].band = g_editMemoryBand + (g_editMemoryMode * 32);
                  for (int i = 0; i < 21; i++) g_memoryBank[g_memoryIndex].label[i] = g_editMemoryLabel[i];
                } else {
                  g_isMemoryDeletePending = false;
                  drawButton(LAYOUT_MEMORY, 2, BUTTON_STATE_NORMAL);
                  drawButton(LAYOUT_MEMORY, 1, BUTTON_STATE_NORMAL);
                  g_memoryBank[g_memoryIndex].freq = 0;
                }
                drawMemoryList();
              } else {
                if (g_memoryBank[g_memoryIndex].freq < 153 or g_memoryBank[g_memoryIndex].freq > 30000) {
                  drawButton(LAYOUT_MEMORY, 0, BUTTON_STATE_NORMAL);
                  errorBeep();
                } else {
                  g_isMemoryEditActive = true;
                  drawButton(LAYOUT_MEMORY, 0, BUTTON_STATE_NORMAL, "OK");
                  drawButton(LAYOUT_MEMORY, 3, BUTTON_STATE_NORMAL, "CANCEL");
                  drawButton(LAYOUT_MEMORY, 1, BUTTON_STATE_SELECTED);
                  g_editMemoryFrequency = g_memoryBank[g_memoryIndex].freq;
                  g_editMemoryBand = g_memoryBank[g_memoryIndex].band & 0x1F;
                  g_editMemoryMode = trunc(g_memoryBank[g_memoryIndex].band / 32);
                  for (int i = 0; i < 21; i++) g_editMemoryLabel[i] = g_memoryBank[g_memoryIndex].label[i];
                  g_editCursorPosition = 0;
                  g_editCharCode = g_editMemoryLabel[0];
                  drawMemoryList();
                }
              }
            }

            if (n == 1 and !g_isPresetBankShown) { //STORE
              if (!g_isMemoryEditActive and !g_isMemoryDeletePending) {
                g_isMemoryEditActive = true;
                drawButton(LAYOUT_MEMORY, 0, BUTTON_STATE_NORMAL, "OK");
                drawButton(LAYOUT_MEMORY, 3, BUTTON_STATE_NORMAL, "CANCEL");
                drawButton(LAYOUT_MEMORY, 1, BUTTON_STATE_SELECTED);
                for (int i = 0; i < 20; i++) g_editMemoryLabel[i] = char(32);
                g_editMemoryLabel[20] = '\0';
                g_editMemoryFrequency = uint16_t(g_si4735.getFrequency());
                g_editMemoryBand = g_bandIndex;
                g_editMemoryMode = g_currentMode;
                g_editCursorPosition = 0;
                g_editCharCode = 32;
                drawMemoryList();
              } else {
                errorBeep();
                if (g_isMemoryEditActive) drawButton(LAYOUT_MEMORY, 1, BUTTON_STATE_SELECTED);
              }
            }

            if (n == 2 and !g_isPresetBankShown) { //ERASE
              if (!g_isMemoryEditActive and !g_isMemoryDeletePending) {
                g_isMemoryDeletePending = true;
                drawButton(LAYOUT_MEMORY, 0, BUTTON_STATE_NORMAL, "OK");
                drawButton(LAYOUT_MEMORY, 3, BUTTON_STATE_NORMAL, "CANCEL");
                drawButton(LAYOUT_MEMORY, 1, BUTTON_STATE_NORMAL);
                drawButton(LAYOUT_MEMORY, 2, BUTTON_STATE_SELECTED);
                if (cancelEmptyDelete()) drawButtons(LAYOUT_MEMORY);
                drawMemoryList();
              } else if (g_isMemoryEditActive) {
                if (g_editCharCode == 32 and g_editCursorPosition) {
                  g_editCursorPosition--;
                } else {
                  g_editCharCode = 32;
                }
                drawButton(LAYOUT_MEMORY, 2, BUTTON_STATE_NORMAL);
              } else {
                errorBeep();
                drawButton(LAYOUT_MEMORY, 2, BUTTON_STATE_SELECTED);
              }
            }
            
            if (n == 3) { //BACK
              if (g_isMemoryEditActive or g_isMemoryDeletePending) {
                g_isMemoryEditActive = false;
                g_isMemoryDeletePending = false;
                drawButtons(LAYOUT_MEMORY);
                drawMemoryList();
              } else {
                g_isMemoryScreenShown = false;
                beep(1, 0);
                showSecondPage(); //Draw third layer        
              }
            }
          }
        }
}

//=======================================================================================
void openMemoScreen() {
  //=======================================================================================
            g_isMemoryScreenShown = true;
            drawList(LAYOUT_MEMORY, "MEMORY CH LIST");
            drawMemoryList();
            g_isSecondPageShown = false;
            g_isSubScreenShown  = true;
}
