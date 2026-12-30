#pragma once

#include "state.h"

void clearCwShift();
void switchBand(uint8_t bandIndex);
void selectBandMode(uint8_t bandIndex, uint8_t mode);
void recallStation(uint8_t bandIndex, uint8_t mode, uint16_t frequency);
void applyBand();
void configureReceiver();
void applyBandwidth();
void loadSsbPatch();
void applyAgcMode();
void updateRds();
void updateSignalQuality();
void applyStepChange();
void readRds();
bool shouldStopSeeking();
void showSeekFrequency(uint16_t freq);
void startTransientMute();
void endTransientMute();
int measureScanSignal(bool g_rssi);
void tuneScanFrequency(float f);
void stepScanFrequencyUp();
void updateSquelch();
void handleMainPageRecallTap();
void handleSecondPageRecallTap();
void onFmButton(boolean wasPresetModeExited);
void seekStationAndTune(uint8_t direction, bool isSpacing1KHz);
void onSquelchButton();
void applyBfo();
void tuneToPreset();
// src/vfo.cpp
Vfo captureVfo();
void tuneVfo(const Vfo &vfo);
void swapVfos();
void copyVfo();
void stepBandStack();
void rememberScreen();
void loadVfos();
void loadTheme();     // and the UTC offset and the battery settings
void setBatteryType(uint8_t type);
void setBatteryRatio(float ratio);
void setTheme(uint8_t theme);
void setUtcOffset(int8_t hours);
void forgetVfos();
void setCbGrid(uint8_t grid);
bool isCbChannelMode();
void stepCbChannel(int steps);
void onChannelKey();
void applyVolume();
void applySquelch();
void applyAttenuator();
