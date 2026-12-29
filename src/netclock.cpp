#include <Arduino.h>
#include <esp_sntp.h>
#include "netclock.h"

static bool isStarted;  // stopping before the network stack exists aborts: "Invalid mbox" in tcpip_callback

void clockStart() {
  configTime(0, 0, "pool.ntp.org", "time.google.com");
  isStarted = true;
}

void clockStop() {
  if (isStarted) esp_sntp_stop();
  isStarted = false;
}
bool clockIsSet() { return time(nullptr) > 1700000000; }  // 1970 until something sets it
