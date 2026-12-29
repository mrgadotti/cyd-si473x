#pragma once

// Wi-Fi, mDNS and the web server. Off by default: while off, nothing of the network stack is started.
// The functions below are for the control task and do not wait for the network.

void netBegin();                    // at boot: starts the network task if Wi-Fi was left on
bool netEnabled();
void netSetEnabled(bool enabled);   // remembered
bool netSleep(bool asleep);         // Wi-Fi down, setting kept, or back; true once it is as asked
void netForget();                   // off, and the saved network and passwords erased
bool netSavedNetwork(char (&ssid)[33]);  // "" if none; true if a password is stored, which never leaves this module
void netSaveNetwork(const char *ssid, const char *password, uint32_t delayMs = 0);  // nullptr: keeps that one
void netHostname(char (&name)[33]);     // the <name> of <name>.local
void netSaveHostname(const char *name, uint32_t delayMs = 0);  // already normalized (web_data.h); restarts Wi-Fi
void netDescribe(char (&lines)[5][40]);  // state, network, address and signal, for the screen

#ifdef UI_TEST
void netTestRequest(const char *request);  // sends it to our own web server and prints the reply
#endif
