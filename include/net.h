#pragma once

// Wi-Fi, mDNS and the web server. Off by default: while off, nothing of the network stack is started.
// The functions below are for the control task and do not wait for the network.

void netBegin();                    // at boot: starts the network task if Wi-Fi was left on
bool netEnabled();
void netSetEnabled(bool enabled);   // remembered
void netForget();                   // off, and the saved network and passwords erased
void netDescribe(char (&lines)[3][40]);  // network, password and address, for the screen

#ifdef UI_TEST
void netTestRequest(const char *request);  // sends it to our own web server and prints the reply
#endif
