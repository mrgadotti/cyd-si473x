// Host self-check of include/battery.h:
//     g++ -Wall -I include tools/test_battery.cpp -o /tmp/test_battery && /tmp/test_battery
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "battery.h"

int main() {
  assert(parseBatteryMv("7.42") == 7420 && parseBatteryMv("12") == 12000);
  assert(!parseBatteryMv("") && !parseBatteryMv("7,4") && !parseBatteryMv("1.2.3") && !parseBatteryMv("2.49"));
  assert(!parseBatteryMv("31") && !parseBatteryMv("nan") && !parseBatteryMv("-4"));

  assert(fabsf(batteryRatio(4100, 2000) - 2.05f) < 0.001f);
  assert(!batteryRatio(0, 2000) && !batteryRatio(4100, 0) && !batteryRatio(4100, 199) && !batteryRatio(4100, 3001));
  assert(!batteryRatio(2500, 2900) && !batteryRatio(30000, 1000));  // ratio below 1, above 16
  assert(isBatteryRatio(BATTERY_RATIO_DEFAULT) && !isBatteryRatio(NAN) && !isBatteryRatio(0));

  for (int type = BATTERY_LI_1; type <= BATTERY_LI_3; type++) {
    int cells = type + 1;
    assert(batteryPercent(type, 3300 * cells) == 0 && batteryPercent(type, 4150 * cells) == 100);
    assert(batteryPercent(type, 3725 * cells) == 50);
    assert(batteryPercent(type, 0) == 0 && batteryPercent(type, 5000 * cells) == 100);
  }
  assert(batteryPercent(BATTERY_CUSTOM, 3000) == BATTERY_NO_PERCENT);
  puts("battery OK");
}
