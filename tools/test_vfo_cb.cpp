// Host self-check of include/cb.h and include/vfo.h:
//     g++ -Wall -I include tools/test_vfo_cb.cpp -o /tmp/test_vfo_cb && /tmp/test_vfo_cb
#include <assert.h>
#include <initializer_list>
#include <stdio.h>
#include "cb.h"
#include "vfo.h"

int main() {
  assert(cbCount(CB_GRID_COUNT) == 0 && cbCount(CB_40) == 40 && cbCount(CB_EU) == 80 && cbCount(CB_BR) == 80);
  assert(cbFrequency(CB_40, 1) == 26965 && cbFrequency(CB_40, 9) == 27065 && cbFrequency(CB_40, 19) == 27185);
  assert(cbFrequency(CB_40, 23) == 27255 && cbFrequency(CB_40, 24) == 27235 && cbFrequency(CB_40, 40) == 27405);
  assert(cbFrequency(CB_EU, 41) == 26565 && cbFrequency(CB_EU, 80) == 26955);
  assert(cbFrequency(CB_BR, 41) == 27415 && cbFrequency(CB_BR, 63) == 27705 && cbFrequency(CB_BR, 80) == 27855);
  // every channel of every grid is found again, so no frequency is listed twice
  for (int grid = CB_40; grid < CB_GRID_COUNT; grid++)
    for (int channel = 1; channel <= cbCount(grid); channel++)
      assert(cbChannel(grid, cbFrequency(grid, channel)) == channel);
  assert(cbChannel(CB_40, 26995) == 0 && cbChannel(CB_40, 27415) == 0 && cbChannel(CB_GRID_COUNT, 27065) == 0);

  // the knob goes by channel number, and wraps
  assert(cbStepped(CB_40, 27225, 1) == 27255 && cbStepped(CB_40, 27255, 1) == 27235);
  assert(cbStepped(CB_40, 27405, 1) == 26965 && cbStepped(CB_40, 26965, -1) == 27405);
  assert(cbStepped(CB_BR, 27405, 1) == 27415 && cbStepped(CB_EU, 27405, 1) == 26565);
  // from between channels: the neighbour in that direction
  assert(cbStepped(CB_40, 27000, 1) == 27005 && cbStepped(CB_40, 27000, -1) == 26985);
  assert(cbStepped(CB_40, 27000, 2) == 27015);
  assert(cbStepped(CB_40, 27990, 1) == 27405 && cbStepped(CB_40, 26200, -1) == 26965);  // beyond the grid
  assert(cbNearest(CB_40, 27025) == 6 && cbNearest(CB_40, 27990) == 40);
  assert(cbStepped(CB_GRID_COUNT, 27000, 1) == 27000);

  // an SSB dial between two kHz: the channel next to it, on either side, is not skipped
  assert(cbStepped(CB_40, cbDialKHz(27154700, 1), 1) == 27155);
  assert(cbStepped(CB_40, cbDialKHz(27155300, -1), -1) == 27155);
  assert(cbDialKHz(27155000, 1) == 27155 && cbDialKHz(27155000, -1) == 27155);

  Vfo am = {27, 3, 1, 1, 27065, 0, 0};
  assert(isVfoValid(am, false, 26200, 27990));
  assert(!isVfoValid(am, true, 26200, 27990));       // AM on the FM band
  assert(!isVfoValid(am, false, 520, 1710));         // outside its band
  Vfo bad = am;
  bad.bandwidth = 7;
  assert(!isVfoValid(bad, false, 26200, 27990));
  bad = am;
  bad.step = 0;
  assert(!isVfoValid(bad, false, 26200, 27990));
  Vfo fm = {0, 0, 10, 0, 9370, 0, 0};
  assert(isVfoValid(fm, true, 6400, 10800));
  assert(!isVfoValid(Vfo{}, false, 150, 375));

  // the band stack: three stations of a band come round in the order they were left
  Vfo behind[STACK_BEHIND] = {};
  Vfo current = am;
  for (uint16_t kHz : {27065, 27185, 27275}) {
    current.frequency = kHz;
    Vfo next = rotateStack(behind, current);
    if (isVfoValid(next, false, 26200, 27990)) current = next;
  }
  assert(current.frequency == 27065);
  assert(rotateStack(behind, current).frequency == 27185);

  puts("vfo and cb OK");
}
