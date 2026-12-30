#pragma once

// What loopTask and the display task exchange for the LVGL widgets that take touch: the CW text and the
// keyboard. loopTask reads the panel; LVGL sees it as a pointer input device.

#include <atomic>
#include <stdint.h>

const uint32_t POINTER_DOWN = 1u << 31;
extern std::atomic<uint32_t> g_pointer;  // POINTER_DOWN while touched, x << 16, y

// The keyboard screen: the control side sets these before publishing it, the display answers
const int KEYBOARD_TEXT_SIZE = 64;
extern const char *g_keyboardTitle;
extern bool g_keyboardSecret;
extern bool g_keyboardNumeric;    // the digits keypad
extern char g_keyboardText[KEYBOARD_TEXT_SIZE];  // in: what to edit; out: what was typed
extern int g_keyboardLength;                     // characters it takes
extern std::atomic<int> g_keyboardResult;        // 0 while open, 1 OK, -1 cancelled
