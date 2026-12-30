#pragma once

// The only way from the network side to the radio and the storage. The HTTP task fills a request and waits; the
// control task (loopTask) carries it out in webPoll(). One request at a time: there is one HTTP task.

#include "web_data.h"

enum WebOp { WEB_STATE, WEB_STATIONS, WEB_COMMAND, WEB_STATION_EDIT, WEB_STATIONS_IMPORT, WEB_SETTINGS, WEB_SETTINGS_IMPORT };

const int WEB_CHOICES = 8;  // most entries of a bandwidth, step or mode list

struct WebRadioState {
  uint32_t    hz;
  uint8_t     band, mode, volume, agcMode, attenuator, attenuatorMax, rssi, snr;
  bool        isCw, isMuted, isStereo, isDemo, isSeeking;
  uint16_t    step, bandwidth;              // step: kHz, FM in 10 kHz, SSB tune step in Hz
  uint16_t    steps[WEB_CHOICES];
  uint8_t     stepCount, bandwidthCount;
  const char *const *bandwidths;            // constant tables
  char        rdsName[9], rdsText[65];
};

struct WebRequest {
  WebOp         op;
  const char   *error;    // result, nullptr: done
  WebCommand    command;
  int           slot;
  WebStation    station;
  WebStation    bank[WEB_SLOTS];  // in: import, out: export
  WebSettings   settings;         // in: import, out: export
  WebRadioState state;
};

// Network side. False: the radio did not take the request in time (busy), and never will.
bool webSubmit(WebRequest &request);

// Control side
enum WebPoll {
  WEB_ALL,    // nothing modal is running: any request
  WEB_DEFER,  // reads only; a change waits, and webHasChange() tells the caller to get out of its way
  WEB_REFUSE  // reads only; a change is answered "busy"
};
void webPoll(WebPoll how);
bool webHasChange();
