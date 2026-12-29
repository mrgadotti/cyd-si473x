#include <Arduino.h>
#include <esp_sntp.h>
#include "netclock.h"

void clockStart() { configTime(0, 0, "pool.ntp.org", "time.google.com"); }
void clockStop() { esp_sntp_stop(); }
bool clockIsSet() { return time(nullptr) > 1700000000; }  // 1970 until something sets it
