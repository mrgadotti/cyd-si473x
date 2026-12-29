#pragma once

// What the web page sends and receives: JSON parsing, validation and serialisation. No Arduino or hardware
// dependency, so tools/test_web_data.cpp runs it on the host. Parsers return nullptr, or why the input is refused.

#include <stddef.h>
#include <stdint.h>

const int WEB_SLOTS = 75;       // memory bank slots
const int WEB_BANDS = 30;
const int WEB_NAME = 20;        // characters of a station name
const int WEB_BAND_BFOS = WEB_BANDS - 1;  // every band but FM
const int WEB_CHIP_MAX = 24;    // room for chip options; ids are append only
const size_t WEB_BODY_MAX = 12 * 1024;  // largest accepted request: a full station file is about 7 kB

enum { WEB_FM, WEB_LSB, WEB_USB, WEB_AM };  // the MODE_* of config.h

struct WebStation {
  uint16_t freq;                // chip units: 10 kHz on FM, else kHz; 0: empty slot
  uint8_t  band, mode;
  char     name[WEB_NAME + 1];  // printable ASCII, no trailing spaces
};

struct WebSettings {
  uint8_t  band, mode;
  uint16_t freq;                // chip units
  uint8_t  ssbBandwidth, amBandwidth, fmBandwidth, mwStep, swStep, fmStep;
  int32_t  bfoHz, manualBfoHz;
  uint8_t  agcMode, volume, manualBfoStep;
  bool     isRdsEnabled;
  uint16_t backlight;
  uint8_t  attenuator, preset, saverMinutes, scanScale, squelch;
  uint16_t options;             // the optionFlags bits of WEB_OPTIONS only
  int16_t  bandBfo[WEB_BAND_BFOS];
  uint8_t  chipCount;
  uint16_t chip[WEB_CHIP_MAX];  // range checked by the firmware, which knows the options
};

struct WebOption { const char *name; uint8_t bit; };
// Bit 0 is reserved and bit 5 ("load the default memories at the next boot") is never exported or imported.
const WebOption WEB_OPTIONS[] = {
  {"batteryShown", 1}, {"beeper", 3}, {"extendedFm", 4}, {"memoriesInPresets", 6}, {"screenSaver", 7},
  {"verticalScreen", 8}, {"lightOffOnIdle", 9}, {"scanAccurate", 10}, {"dimmerDisabled", 11}, {"rdsAlways", 12},
  {"seekAm1kHz", 13}, {"cwShift", 14},
};

enum WebCommandType { CMD_TUNE, CMD_NUDGE, CMD_BAND, CMD_MODE, CMD_STEP, CMD_BANDWIDTH, CMD_VOLUME, CMD_MUTE,
                      CMD_AGC, CMD_ATTENUATOR, CMD_SEEK, CMD_STOP };

struct WebCommand {
  WebCommandType type;
  int32_t value;     // tune: Hz; nudge and seek: +1 or -1; mute and agc: 0 or 1; else the value
  int8_t  band, mode;  // tune only, -1: keep or derive
};

const char *parseCommand(const char *body, size_t length, WebCommand &command);
// {"slot":1,"erase":true} or {"slot":1,"band":..,"mode":..,"khz":..,"name":..}; slot: 0 based in the result
const char *parseStationEdit(const char *body, size_t length, int &slot, WebStation &station);
// A whole station file: slots it does not list come out empty
const char *parseStations(const char *body, size_t length, WebStation (&bank)[WEB_SLOTS]);
const char *parseSettings(const char *body, size_t length, WebSettings &settings);
const char *parseWifi(const char *body, size_t length, char (&ssid)[33], char (&password)[65]);
const char *parseHostname(const char *body, size_t length, char (&host)[33]);  // {"hostname":".."}
// The <name> of <name>.local: 1 to 32 letters, digits and hyphens, none at either end. Lowercased, a typed ".local"
// dropped. False: refused, and host is left alone.
bool normalizeHostname(const char *text, char (&host)[33]);

// malloc'ed JSON text, nullptr when out of memory
char *stationsJson(const WebStation (&bank)[WEB_SLOTS]);
char *settingsJson(const WebSettings &settings);

const char *webModeName(uint8_t mode);
