#pragma once

// Everything the renderer may read: a snapshot taken by publish(), and the scope columns.
// No pointers into mutable buffers (the char pointers point to string literals).

#include <Arduino.h>
#include <stdint.h>

enum UiScreen { SCREEN_SPLASH, SCREEN_MAIN, SCREEN_SECOND, SCREEN_LIST, SCREEN_KEYPAD, SCREEN_MEMORY, SCREEN_SETUP, SCREEN_SCOPE,
                SCREEN_INFO, SCREEN_SAVER, SCREEN_BFO, SCREEN_CALIBRATE, SCREEN_THIRD, SCREEN_RSSI, SCREEN_NEW, SCREEN_KEYBOARD,
                SCREEN_FM, SCREEN_DIGI, SCREEN_CW };
enum UiDialog { DIALOG_NONE, DIALOG_CLEAR, DIALOG_MEMORIES, DIALOG_FACTORY, DIALOG_REBOOTING, DIALOG_WIFI, DIALOG_ROTATE, DIALOG_THEME };
enum UiAdjust { ADJUST_NONE, ADJUST_VOLUME, ADJUST_SQUELCH, ADJUST_ATTENUATOR, ADJUST_DIMMER };
enum UiSeek { SEEK_NONE, SEEK_SHOWN_UP, SEEK_SHOWN_DOWN };
const uint8_t CB_BETWEEN = 255;
enum UiSplash { SPLASH_STARTING, SPLASH_DEMO, SPLASH_CHIP, SPLASH_STORAGE_FAILED };

const int RSSI_SPAN_COUNT = 4;
constexpr uint16_t RSSI_SPAN_SECONDS[RSSI_SPAN_COUNT] = {30, 60, 120, 300};  // time window of the RSSI screen graph

const int UI_MEMORY_ROWS = 4;  // portrait shows one more than landscape

struct UiMemoryRow {
  uint16_t    number;        // 0: no row here
  float       frequency;     // kHz, FM in MHz; 0: empty slot
  bool        isFm;
  const char *band;
  const char *mode;
  char        name[21];
};

struct UiSetupRow {
  const char *name;          // nullptr: no item
  char        value[8];
  bool        isSelected;
};

struct UiState {
  uint32_t seq;              // of this snapshot: the display reports the last one it drew
  uint32_t screenSeq;        // bumped when what a touch would hit changes
  uint8_t  screen, layout, dialog;
  bool     isVertical;
  uint8_t  theme;            // UiTheme
  uint16_t repaintSeq;       // bumped to force a full repaint
  // keys of the layout: bits are button ids
  uint32_t blockedKeys, onKeys, encoderKeys;
  int8_t   pressedKey, selectedKey;
  // radio
  float    frequency;        // chip units: 10 kHz on FM, else kHz
  uint8_t  bandType, mode;
  bool     isBfoActive, isRecallPending;
  uint8_t  calibrationStep;  // target to touch
  int      tuneBfoHz;        // SSB dial offset, CW shift included
  int16_t  manualBfoHz;
  uint8_t  manualBfoStepHz, tuneDigit;
  const char *bandName, *modeName, *bandwidthName;
  uint8_t  agcMode, attenuator, volume, squelch, dimmerPercent, stepKHz10;  // stepKHz10: FM step in 10 kHz, else kHz
  bool     isFmPresetMode, isStereo;
  uint8_t  adjust, seek, adjustPercent;
  uint8_t  rssi, snr, meterRssi;
  bool     isBatteryShown, isBatteryInVolts;
  uint16_t batteryCentivolts;
  uint8_t  batteryPercent;
  bool     hasRecall;
  uint16_t recallFrequency;
  uint8_t  recallBandType, recallMode;
  char     rdsName[9], rdsText[65], rdsClock[6], rdsDate[11];
  // FM screen: RDS as the radio has it; 0 when not received
  uint16_t rdsPi;
  uint8_t  rdsProgramType;   // 0..31
  bool     isRdsSynced, isRdsEnabled;
  char     presetName[21];
  // keypad
  float    keypadEntry, keypadFraction;
  uint16_t keypadDivisor;
  bool     hasDecimalPoint, isKeypadRejected;
  // memory list
  bool     isPresetBank, isMemoryEdit, isMemoryDelete;
  uint8_t  editCursor;
  int8_t   tappedRow;
  UiMemoryRow rows[UI_MEMORY_ROWS];
  // setup
  uint8_t  setupPage, lastSetupPage;
  UiSetupRow setup[4];
  char     clock[6];         // "HH:MM" on the main pages, "" while the time is unknown
  char     netRows[2][44];   // Wi-Fi pages: the network and password rows, or the address row
  char     netLines[5][40];  // Wi-Fi status window
  // scope
  int      scanOrigin;
  float    scanStepPerColumn, scanOffsetColumns, scanPixelsPerDbuv;
  int16_t  scanCursor, scanBandStart, scanBandEnd;
  int      scanRssi;
  uint8_t  scanSnr;
  // info screen
  uint8_t  lnaGain, avcMaxGain, bandIndex, mwStepKHz, swStepKHz, fmStep10KHz;
  uint16_t antennaCapacitor;
  bool     isAgcEnabled;
  const char *preferredModeName, *ssbBandwidthName, *amBandwidthName, *fmBandwidthName;
  uint16_t nvsUsed, nvsFree, settingsSize, memorySize;  // nvs: 32 byte entries
  // splash
  uint8_t  splash, chipAddress;
  // screen saver
  bool     isSaverBlank;     // only the display is dark
  // RSSI screen
  uint8_t  rssiSpan;          // index into RSSI_SPAN_SECONDS
  bool     isNeedleSlow, isGraphHeld;
  // the VFOs and the CB channel mode; the b fields are the inactive VFO
  bool     isVfoB;           // the active one is VFO-B
  uint16_t bFrequency;       // as frequency
  uint8_t  bBandType, bMode;
  int16_t  bBfoHz;
  const char *bModeName;
  uint8_t  cbChannel;        // 0: no channel mode here; CB_BETWEEN: tuned between channels
  // DIGI and CW screens; the decodes, the text and the waterfall are in g_digi (include/digi.h)
  uint8_t  digiMode, digiStatus, cwWpm;
  bool     cwKey, isDigiDemo, isEncoderScroll;
  uint16_t cwToneHz;
  int16_t  digiScroll;       // CW: encoder detents turned while it scrolls
  uint32_t digiEnd;          // DIGI: the decode in the bottom row, counted from 1; 0: the newest, as they come
  char     utcClock[9];
};

// Scope columns, shared with the sweep. Hold the mux to move several of them or to copy them, never to draw.
extern portMUX_TYPE g_scanMux;
extern int16_t g_scanRssiY[320];
extern uint8_t g_scanSnr[320];
extern bool g_isScanColumnMarked[320];
