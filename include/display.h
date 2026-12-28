#pragma once

#include "state.h"

extern const unsigned short logo[31800];

void drawSMeter();
void readBattery();
void updateBatteryReadout();
void drawBatteryReadout();
void drawVolumeBar(int val);
void drawBrightnessBar(int val);
void drawSquelchBar(int val);
void runScreenSaver();
void showSignalInfo();
void drawVolumeBarFrame();
void drawBatteryBackground();
void drawSMeterScale();
void drawSeekIndicator(int dir);
void drawSegmentText(String freq, String mask, int d);
void updateFrequencyDisplay();
void drawFrequency(float freq, int d);
void drawFrequencyPanel();
void drawAgcBox();
void drawBfoStepBox();
void drawStippledRect(int g_touchX, int g_touchY, int w, int h, uint16_t c);
void tftTextSetSize(float siz);
void tftTextSetColor(uint16_t color, int32_t back);
void tftTextSetDatum(int datum);
void tftTextSetStyle(int style);
void tftTextSetFont(int font);
void tftTextSetWindow(int beg, int con);
void tftTextPrint(String text, int g_touchX, int g_touchY);
int tftTextLength(String text);
int tftTextWidth(String text);
void applyScreenRotation();
void printDebugText(String text, int g_touchX, int g_touchY);
void handleDigitTap();
void handleBatteryTap();
void onLightButton();
void applyBrightness();
