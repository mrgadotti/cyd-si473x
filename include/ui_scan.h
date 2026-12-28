#pragma once

#include "state.h"

void applyScanPauseState();
void drawScanSignalReadout();
void drawScanScreen();
void updateScanBandEdges();
void restartSweep();
void resetSweep();
void drawScanGraph();
void drawScanColumn(int n);
void advanceScan();
void drawScanLabels(bool all);
void drawScanIndicators();
void handleScanScreen();
void openScanScreen();
