#pragma once

// The clock: SNTP over the Wi-Fi of src/net.cpp. Once set, the ESP32 keeps the time until power-off.

void clockStart();  // the network is up
void clockStop();   // the network is going down
bool clockIsSet();
