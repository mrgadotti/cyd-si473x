#pragma once

#include "state.h"

extern const uint16_t BUTTON_WIDTH;
extern const uint16_t BUTTON_HEIGHT;
extern const unsigned short buttonImageStandard[3200];
extern const unsigned short buttonImagePage[3200];
extern const unsigned short buttonImageActive[3200];
extern const unsigned short buttonImageSelected[3200];
extern const unsigned short buttonImageBlocked[3200];
extern const ButtonDef buttons[];
extern const int LAST_BUTTON_INDEX;

bool isButtonBlocked(uint8_t lay, uint8_t id);
void handleKeypadKey(int keyval);
void redrawCurrentScreen();
void expireVolumeAdjust();
void showMainPage();
void showSecondPage();
void drawMainPageButtons();
void drawSecondPageButtons();
void drawList(uint8_t lay, String text);
void drawListButtons(uint8_t lay);
void drawButtons(uint8_t lay);
void drawButton(uint8_t lay, uint8_t num, uint8_t state);
void drawButton(uint8_t lay, uint8_t num, uint8_t state, String altText);
int pressTouchedButton(uint8_t lay);
void drawButtonAt(uint8_t id, uint8_t state, String alt);
void scrollPresetName();
void handleMainPageButtons();
void handleModeList();
void handleBandWidthList();
void handleStepList();
void handleBandList();
void handleHamList();
void handleFreqKeypad();
void handleSecondPageButtons(boolean PRESoff);
