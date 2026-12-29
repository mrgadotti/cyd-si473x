// When the periodic path saves: once, after the settings have been at rest. No hardware: tools/test_rest.cpp runs it
// on the host.
#pragma once

#include <stdint.h>

const uint32_t SETTINGS_REST_MS = 10000;

struct RestTimer {
  uint32_t changedMs;
  bool isPending;

  // Once true per burst of changes: SETTINGS_REST_MS after the last one.
  bool poll(bool isChanged, uint32_t nowMs) {
    if (isChanged) {
      changedMs = nowMs;
      isPending = true;
      return false;
    }
    if (!isPending or nowMs - changedMs < SETTINGS_REST_MS) return false;
    isPending = false;
    return true;
  }
};
