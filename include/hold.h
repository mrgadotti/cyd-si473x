// The hold that unlocks the panel (LOCK key). No hardware: tools/test_hold.cpp runs it on the host.
#pragma once

#include <stdint.h>

const uint32_t UNLOCK_HOLD_MS = 5000;
const uint32_t UNLOCK_DROPOUT_MS = 50;  // the panel drops out briefly

struct HoldTimer {
  uint32_t startMs, lastMs;
  bool isHeld;

  // Once true per hold: the key has been down for UNLOCK_HOLD_MS without lifting.
  bool poll(bool isOnKey, uint32_t nowMs) {
    if (!isOnKey) {
      if (nowMs - lastMs >= UNLOCK_DROPOUT_MS) isHeld = false;
      return false;
    }
    if (!isHeld) startMs = nowMs;
    isHeld = true;
    lastMs = nowMs;
    if (nowMs - startMs < UNLOCK_HOLD_MS) return false;
    isHeld = false;
    return true;
  }
};
