// Serial test hook and timing stats of the cyd-uitest build (see tools/uitest.py).
#pragma once

#include <Arduino.h>

#ifdef UI_TEST
// Runs at most one serial command. Call once per touch poll: true means an injected touch in x/y.
// An injected touch waits until isScreenReady.
bool uiTestPoll(uint16_t *x, uint16_t *y, bool isScreenReady);
extern uint32_t g_testHoldMs;  // how long the injected touch stays down
extern uint32_t g_testStorageWrites;  // stored blocks changed since boot
#endif
