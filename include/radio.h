#pragma once

#include "state.h"

void clearCwShift();
void selectBandMode(uint8_t bandIndex, uint8_t mode);
void applyBand();
void configureReceiver();
void applyBandwidth();
void loadSsbPatch();
void applyAgcMode();
void updateRds();
void updateSignalQuality();
void applyStepChange();
void showRdsStationName();
void showRdsMessage();
void showRdsTime();
void convertRdsTimeToLocal();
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
void onFmButton(boolean PRESoff);
void onSeekUpButton();
void onSeekDownButton();
void onSquelchButton();
void applyBfo();
void tuneToPreset();
void applyVolume();
void applySquelch();
void applyAttenuator();
