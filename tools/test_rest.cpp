// Host self-check of include/rest.h:
//     g++ -Wall -I include tools/test_rest.cpp -o /tmp/test_rest && /tmp/test_rest
#include <assert.h>
#include <stdio.h>
#include "rest.h"

// Polls every 10 ms from `from` to `to`; returns how often a save was due.
static int run(RestTimer &timer, bool isChanged, uint32_t from, uint32_t to) {
  int count = 0;
  for (uint32_t ms = from; ms != to; ms += 10) count += timer.poll(isChanged, ms);
  return count;
}

int main() {
  RestTimer timer = {};
  assert(run(timer, false, 0, 60000) == 0);          // no change: never
  assert(run(timer, true, 60000, 120000) == 0);      // turning without pause: never
  assert(run(timer, false, 120000, 129990) == 0);    // last change at 119990
  assert(timer.poll(false, 129990));                 // 10 s later
  assert(run(timer, false, 130000, 200000) == 0);    // once
  timer.poll(true, 1000);
  assert(run(timer, false, 1010, 9000) == 0);
  timer.poll(true, 9000);                            // a new change starts over
  assert(run(timer, false, 9010, 19000) == 0);
  assert(timer.poll(false, 19000));
  timer.poll(true, 0xFFFFF000u);                     // millis() wraps
  assert(run(timer, false, 0xFFFFF000u + 10, 0xFFFFF000u + 10000) == 0);
  assert(timer.poll(false, 0xFFFFF000u + 10000));
  puts("rest OK");
  return 0;
}
