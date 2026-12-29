// Host self-check of include/hold.h:
//     g++ -Wall -I include tools/test_hold.cpp -o /tmp/test_hold && /tmp/test_hold
#include <assert.h>
#include <stdio.h>
#include "hold.h"

// Polls every 10 ms from `from` to `to`; returns how often the hold fired.
static int hold(HoldTimer &timer, bool isOnKey, uint32_t from, uint32_t to) {
  int count = 0;
  for (uint32_t ms = from; ms != to; ms += 10) count += timer.poll(isOnKey, ms);
  return count;
}

int main() {
  HoldTimer timer = {};
  assert(hold(timer, true, 1000, 6000) == 0);    // 4990 ms: too short
  assert(timer.poll(true, 6000));                // 5000 ms
  timer = {};
  assert(hold(timer, true, 1000, 4000) == 0);
  assert(hold(timer, false, 4000, 4040) == 0);   // a dropout keeps the hold
  assert(hold(timer, true, 4040, 6010) == 1);
  timer = {};
  assert(hold(timer, true, 1000, 4000) == 0);
  assert(hold(timer, false, 4000, 4100) == 0);   // lifted: starts over
  assert(hold(timer, true, 4100, 9100) == 0);
  assert(timer.poll(true, 9100));
  timer = {};
  assert(hold(timer, true, 0xFFFFF000u, 0xFFFFF000u + 5010) == 1);  // millis() wraps
  puts("hold OK");
  return 0;
}
