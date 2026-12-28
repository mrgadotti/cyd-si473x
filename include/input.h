#pragma once

#include "state.h"

bool readTouch(uint16_t *x, uint16_t *y);
void ignoreTouchUntilReleased();  // readTouch() reports nothing while the finger stays down
void waitForTouchRelease();
void handleEncoderInterrupt();
void handleEncoderRotation();
void handleEncoderButton();
void beep(int cnt, int tlb);
void errorBeep();
