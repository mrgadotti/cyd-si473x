#pragma once

#include "state.h"
#include "ui_layout.h"

bool isButtonBlocked(uint8_t lay, uint8_t id);
void handleKeypadKey(int keyval);
void expireVolumeAdjust();
void expireSquelchAdjust();
void showMainPage();
void showSecondPage();
int pressTouchedButton(uint8_t lay);
void handleMainPageButtons();
void handleBfoDialog();
void handleModeList();
void handleBandWidthList();
void handleStepList();
void handleBandList();
void handleHamList();
void handleFreqKeypad();
void handleThirdPageButtons();
void handleRssiScreen();
void handleNewScreen();
void handleSecondPageButtons();
void pollLockedPanel();
void setMode(uint8_t mode);
void setTuneStep(uint8_t step);
