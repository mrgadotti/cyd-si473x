#pragma once

// The display module: the only code that uses LVGL and the TFT. Its task runs on core 0.

#include <atomic>
#include "ui_state.h"

// display.cpp, called by the display task only
void displayInit();
// Draws what differs from the last call; repaints everything when the screen changes. Also runs the animations.
void render(const UiState &state);
#ifdef UI_TEST
void dumpScreen();
#endif

// display_task.cpp, for the control side
void displayStart();                     // creates the task, returns once the panel is initialised
void displaySend(const UiState &state);  // the newest state wins; never blocks
void displayHold();                      // returns between two frames and stops the drawing
void displayRelease();
extern std::atomic<uint32_t> g_shownSeq, g_shownScreenSeq;  // seq and screenSeq of the last state drawn
extern std::atomic<uint32_t> g_maxRenderUs;                 // longest render() since it was last read
extern TaskHandle_t g_displayTask;
#ifdef UI_TEST
extern std::atomic<bool> g_isDumpRequested;  // the task dumps the screen and clears it
extern std::atomic<uint32_t> g_lvglPeakBytes;  // most of LV_MEM_SIZE ever used
#endif
