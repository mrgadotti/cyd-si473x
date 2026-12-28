#include "state.h"
#include "ui_memo.h"
#include "control.h"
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
  } else {
    if (!g_editCharCode) g_editCharCode = 32;
    g_editMemoryLabel[g_editCursorPosition] = char(g_editCharCode);
  }
}

//=======================================================================================
void handleMemoScreen() {
  //=======================================================================================
       if (HEADER_ZONE.contains(g_touchX, g_touchY)) {
          g_isMemoryScreenShown = false;
          showSecondPage(); //Draw third layer
          delay(200);
       } else {
        if (g_touchY > MEMORY_ROWS_Y and g_touchY < (g_isScreenVertical ? 240 : 200)) {
          if ((int(g_touchY / 40) - 3 + g_memoryIndex) >= 0 and (int(g_touchY / 40) - 3 + g_memoryIndex) <= (g_isPresetBankShown ? g_lastPresetIndex : LAST_MEMORY_SLOT)) {
            g_memoryTappedRow = int(g_touchY / 40) - 2;
            publish();
            if (g_isPresetBankShown) {
              int tmpBand = findBandIndex(g_presets[int(g_touchY / 40) - 3 + g_memoryIndex].presetFrequency);
              if (tmpBand == 29 and (g_presets[int(g_touchY / 40) - 3 + g_memoryIndex].presetFrequency < 153 or g_presets[int(g_touchY / 40) - 3 + g_memoryIndex].presetFrequency > 30000)) {
                errorBeep();
              } else {
                beep(1, 0);
                selectBandMode(tmpBand, g_bandModes[tmpBand]);
                if (tmpBand) g_si4735.setFrequency(g_presets[int(g_touchY / 40) - 3 + g_memoryIndex].presetFrequency); else g_si4735.setFrequency(g_presets[int(g_touchY / 40) - 3 + g_memoryIndex].presetFrequency * 100);
                g_bands[g_bandIndex].currentFreq = g_si4735.getFrequency();
                refreshFrequency();
              }
            } else {
              if (g_memoryBank[int(g_touchY / 40) - 3 + g_memoryIndex].freq < 153 or g_memoryBank[int(g_touchY / 40) - 3 + g_memoryIndex].freq > 30000) {
                errorBeep();
              } else {
                beep(1, 0);
                selectBandMode(g_memoryBank[int(g_touchY / 40) - 3 + g_memoryIndex].band & 0x1F, g_memoryBank[int(g_touchY / 40) - 3 + g_memoryIndex].band / 32);
                g_si4735.setFrequency(g_memoryBank[int(g_touchY / 40) - 3 + g_memoryIndex].freq);
                g_bands[g_bandIndex].currentFreq = g_memoryBank[int(g_touchY / 40) - 3 + g_memoryIndex].freq;
                refreshFrequency();
              }
            }
            g_memoryTappedRow = -1;
          }
        }
       //Check which button is pressed
          int n = pressTouchedButton(LAYOUT_MEMORY);
          if (n >= 0) {
            if (n == 0 and !g_isPresetBankShown) { //NAME
              if (g_isMemoryEditActive or g_isMemoryDeletePending) {
                if (g_isMemoryEditActive) {
                  g_isMemoryEditActive = false;
                  g_memoryBank[g_memoryIndex].freq = g_editMemoryFrequency;
                  g_memoryBank[g_memoryIndex].band = g_editMemoryBand + (g_editMemoryMode * 32);
                  for (int i = 0; i < 21; i++) g_memoryBank[g_memoryIndex].label[i] = g_editMemoryLabel[i];
                } else {
                  g_isMemoryDeletePending = false;
                  g_memoryBank[g_memoryIndex].freq = 0;
                }
              } else {
                if (g_memoryBank[g_memoryIndex].freq < 153 or g_memoryBank[g_memoryIndex].freq > 30000) {
                  errorBeep();
                } else {
                  g_isMemoryEditActive = true;
                  g_editMemoryFrequency = g_memoryBank[g_memoryIndex].freq;
                  g_editMemoryBand = g_memoryBank[g_memoryIndex].band & 0x1F;
                  g_editMemoryMode = trunc(g_memoryBank[g_memoryIndex].band / 32);
                  for (int i = 0; i < 21; i++) g_editMemoryLabel[i] = g_memoryBank[g_memoryIndex].label[i];
                  g_editCursorPosition = 0;
                  g_editCharCode = g_editMemoryLabel[0];
                }
              }
            }

            if (n == 1 and !g_isPresetBankShown) { //STORE
              if (!g_isMemoryEditActive and !g_isMemoryDeletePending) {
                g_isMemoryEditActive = true;
                for (int i = 0; i < 20; i++) g_editMemoryLabel[i] = char(32);
                g_editMemoryLabel[20] = '\0';
                g_editMemoryFrequency = uint16_t(g_si4735.getFrequency());
                g_editMemoryBand = g_bandIndex;
                g_editMemoryMode = g_currentMode;
                g_editCursorPosition = 0;
                g_editCharCode = 32;
              } else {
                errorBeep();
              }
            }

            if (n == 2 and !g_isPresetBankShown) { //ERASE
              if (!g_isMemoryEditActive and !g_isMemoryDeletePending) {
                g_isMemoryDeletePending = true;
              } else if (g_isMemoryEditActive) {
                if (g_editCharCode == 32 and g_editCursorPosition) {
                  g_editCursorPosition--;
                } else {
                  g_editCharCode = 32;
                }
              } else {
                errorBeep();
              }
            }
            
            if (n == 3) { //BACK
              if (g_isMemoryEditActive or g_isMemoryDeletePending) {
                g_isMemoryEditActive = false;
                g_isMemoryDeletePending = false;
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
            g_isSecondPageShown = false;
            g_isSubScreenShown  = true;
}
