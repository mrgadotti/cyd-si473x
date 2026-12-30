#pragma once

// Shared types and globals; the globals are defined in src/state.cpp.

#include <Arduino.h>
#include <atomic>
#include <SPI.h>
#include "cb.h"
#include "CydTouch.h"
#include "DemoSI4735.h"
#include "EEPROM.h"
#include "Rotary.h"
#include "config.h"
#include "ui_state.h"
#include "vfo.h"
#include "battery.h"

typedef struct // Preset data
{
  const float    stationFrequency;
  char          *stationLabel;
} StationPreset ;

typedef struct // Preset data
{
  float      presetFrequency;
  char      *displayName;
} PresetEntry ;

typedef struct // Band data
{
  const char *bandName; // Bandname
  uint8_t  bandType;    // Band type (FM, MW or SW)
  uint8_t  preferredMode;     // Pref. modulation
  int16_t  lastManualBfoHz; // Last Manual BFO per band using X-Tal (within +-999)
  uint16_t minimumFreq; // Minimum frequency of the band
  uint16_t maximumFreq; // maximum frequency of the band
  uint16_t currentFreq; // Default frequency or current frequency
  uint8_t  currentStep; // Default step (increment and decrement)
  int          lastBfoHz; // Last BFO per band

} Band;

struct StoredSettings {
  byte     layoutMarker;
  byte     bandIndex;
  uint16_t frequency;
  uint8_t  currentMode;
  uint8_t  ssbBandwidthIndex;
  uint8_t  amBandwidthIndex;
  uint8_t  fmBandwidthIndex;
  uint8_t  mwStepKHz;
  uint8_t  swStepKHz;
  uint8_t  fmStep10KHz;
  int      bfoHz;
  int      manualBfoHz;
  uint8_t  agcMode;
  uint8_t  volume;
  uint8_t  manualBfoStepHz;
  uint8_t  isRdsEnabled;
  unsigned long reserved1;  // reserved: was si5351Frequency, kept for the EEPROM layout
  uint16_t backlightDuty;
  uint8_t  attenuatorIndex;
  unsigned long reserved2;  // reserved: was si5351Calibration, kept for the EEPROM layout
  int  bfoLwHz;
  int  bfoMwHz;
  int  bfoNdbHz;
  int  bfo630mHz;
  int  bfo160mHz;
  int  bfo120mHz;
  int  bfo90mHz;
  int  bfo80mHz;
  int  bfo75mHz;
  int  bfo60mHz;
  int  bfo49mHz;
  int  bfo40mHz;
  int  bfo41mHz;
  int  bfo31mHz;
  int  bfo30mHz;
  int  bfo25mHz;
  int  bfo22mHz;
  int  bfo20mHz;
  int  bfo19mHz;
  int  bfo16mHz;
  int  bfo17mHz;
  int  bfo14mHz;
  int  bfo15mHz;
  int  bfo13mHz;
  int  bfo12mHz;
  int  bfo11mHz;
  int  bfoCbHz;
  int  bfo10mHz;
  int  bfoSwHz;
//V4  
  byte     v4Marker;
  uint8_t  presetIndex;
  uint8_t  saverTimeoutMin;
  uint8_t  scanScaleCode;
  uint16_t optionFlags;
  //V5 by LWH
  byte    v5Marker;
  int     squelchThreshold;
};

typedef struct // Memory bank slot
{
  uint16_t        freq;
  uint8_t         band;
  char            label[21];
} MemorySlot;
typedef struct // Default memory row of Memory.h
{
  uint16_t        freq;
  uint8_t         band;
  uint8_t         mode;
  char           *label;
} DefaultMemory;

// EEPROM layout: these are stored byte for byte
static_assert(sizeof(StoredSettings) == 164, "StoredSettings layout is stored in EEPROM");
static_assert(sizeof(MemorySlot) == 24, "MemorySlot layout is stored in EEPROM");
static_assert(EEPROM_SETTINGS_OFFSET + sizeof(StoredSettings) <= EEPROM_MEMORY_OFFSET, "settings overlap the memory bank");

extern const int LAST_STATION_PRESET_INDEX;
extern int g_lastPresetIndex;
extern bool g_isBfoActive;
extern bool g_isSsbPatchLoaded;
extern bool g_isMainPageShown;
extern bool g_isSubScreenShown;
extern bool g_isLocked;          // LOCK key: touch and encoder do nothing; never saved
extern bool g_isSecondPageShown;
extern bool g_isThirdPageShown;
extern bool g_isRssiShown;          // the RSSI screen
extern bool g_isFmRdsShown;         // the FM screen: the RSSI screen with RDS in place of the S-meter
extern uint8_t g_rssiSpan;          // its options, not stored
extern uint8_t g_digiScreen;       // SCREEN_DIGI, SCREEN_CW or 0
extern uint8_t g_digiMode;         // DIGI_FT8 or DIGI_FT4, not stored
extern bool g_isEncoderScroll;     // on those screens the encoder scrolls instead of tuning
extern bool g_isEncoderTone;       // CW: it moves the decoded tone; never set together with the above
extern int16_t g_digiScroll;       // CW: detents it has scrolled
extern uint32_t g_digiEnd;         // DIGI: as UiState::digiEnd
extern bool g_isNeedleSlow;
extern bool g_isGraphHeld;
extern bool g_isHamBandListShown;
extern bool g_isModeListShown;
extern bool g_isKeypadShown;
extern bool g_hasDecimalPoint;
extern bool g_isStepListShown;
extern bool g_isBandListShown;
extern bool g_isBandwidthListShown;
extern bool g_isFmPresetModeActive;
extern bool g_isVolumeAdjustActive;
extern bool g_isTransientMuteActive;
extern bool g_isMuted;
extern bool g_isAttenuatorAdjustActive;
extern bool g_isSquelchAdjustActive;
extern uint32_t g_squelchAdjustStartMs;
extern int g_previousSquelchThreshold;
extern int g_squelchThreshold;
extern uint32_t g_lastSquelchOpenMs;
extern bool g_isSquelchButtonActive;
extern const uint8_t g_maxSquelchThreshold;
extern const uint8_t g_minSquelchThreshold;
extern uint8_t g_encoderClickCycle;
extern bool g_isBatteryShownInVolts;
extern uint8_t g_batteryType;    // BatteryType of include/battery.h, chosen in SETUP
extern float g_batteryRatio;     // battery volts per volt at the pin
extern bool g_isScanShown;
extern int g_scanOriginFrequency;
extern int g_scanTunedFrequency;
extern int g_scanColumn;
extern int g_lastScanColumn;
extern float g_scanStepPerColumn;
extern bool g_isScanPaused;
extern float g_scanCursorColumn;
extern const uint8_t g_scanMarkSnrThreshold;
extern int g_scanBandStartColumn;
extern int g_scanBandEndColumn;
extern uint8_t g_agcModeBeforeScan;
extern bool g_isScanFirstSweep;
extern float g_scanOffsetColumns;
extern float g_scanZoomMinStep;
extern float g_scanZoomMaxStep;
extern int g_scanSampleCount;
extern float g_scanRssiPixelsPerDbuv;
extern bool g_isMemoryScreenShown;
extern int g_memoryIndex;
extern bool g_isMemoryEditActive;
extern bool g_isMemoryDeletePending;
extern char g_editMemoryLabel[21];
extern uint16_t g_editMemoryFrequency;
extern uint8_t g_editMemoryBand;
extern uint8_t g_editMemoryMode;
extern uint8_t g_editCursorPosition;
extern uint8_t g_editCharCode;
extern bool g_isPresetBankShown;
extern bool g_isSetupShown;
extern int g_setupPage;
extern uint8_t g_lastSetupPage;
extern bool g_isRecallTapPending;
extern bool g_hasRecallEntry;
extern Vfo g_recall;               // the station a double tap on the meter swaps with
extern Vfo g_vfoOther;             // the inactive VFO: the active one is what the radio is tuned to
extern bool g_isVfoB;              // the active one is VFO-B
extern bool g_isLongPress;         // the key just released was held
extern uint8_t g_cbGrid;           // CbGrid, chosen in SETUP
extern bool    g_isCbOn;           // CB channels: applies on the CB band
extern bool g_isNewShown;          // the NEW screen
extern bool g_isNewSecondPage;     // its second key page is up
extern uint32_t g_recallTapMs;
extern bool g_isExtendedFmEnabled;
extern bool g_isBeeperEnabled;
extern bool g_isMemoryInPresetsEnabled;
extern bool g_isBatteryShown;
extern bool g_shouldLoadDefaultMemories;
extern bool g_isScreenSaverEnabled;
extern uint8_t g_saverTimeoutMin;
extern bool g_isBacklightOffOnIdle;
extern float g_scanMinStepSetting;
extern float g_scanMaxStepSetting;
extern bool g_isScanAutoScaleEnabled;
extern int g_scanScaleCode;
extern bool g_isScanAccurate;
extern bool g_isScreenVertical;
extern uint8_t g_theme;            // UiTheme, kept in NVS
extern bool g_isBrightnessControlDisabled;
extern uint16_t g_optionFlags;
extern bool g_isRdsAlwaysOn;
extern bool g_isSeekAm1KHz;
extern uint32_t g_lastActivityMs;
extern bool g_isScreenSaverActive;
extern bool g_isScreenTouched;
extern bool g_isRdsEnabled;
extern bool g_isBrightnessAdjustActive;
extern bool g_isCwShiftActive;
extern int g_bfoHz;
extern int g_manualBfoHz;
extern int g_previousBfoHz;
extern int g_previousManualBfoHz;
extern int g_latestRssi;
extern int g_latestSnr;
extern uint8_t g_agcMode;
extern uint32_t g_lastRssiUpdateMs;
extern uint32_t g_transientMuteStartMs;
extern uint32_t g_volumeAdjustStartMs;
extern bool g_isStereo;          // FM pilot at the last signal reading
extern float g_batteryVolts;     // at the last readBattery()
extern int g_batteryPercent;
extern std::atomic<int> g_encoderSteps;  // detents not yet handled: CW positive
extern std::atomic<int> g_encoderBoost;  // steps a fast turn adds to them
extern volatile uint8_t g_accelLevel;    // of encoderMultiplier(), for the interrupt
extern uint16_t g_previousFrequency;
extern uint8_t g_manualBfoStepHz;
extern uint8_t g_presetIndex;
extern int g_previousPresetIndex;
extern uint8_t g_attenuatorIndex;
extern uint8_t g_previousAttenuatorIndex;
extern const uint8_t g_maxAttenuatorIndexFm;
extern const uint8_t g_maxAttenuatorIndexAm;
extern const uint8_t g_minAttenuatorIndex;
extern int g_volume;
extern int g_previousVolume;
extern const uint8_t g_maxVolume;
extern const uint8_t g_minVolume;
extern uint8_t g_ssbBandwidthIndex;
extern uint8_t g_amBandwidthIndex;
extern uint8_t g_fmBandwidthIndex;
extern uint8_t g_mwStepKHz;
extern uint8_t g_swStepKHz;
extern uint8_t g_fmStep10KHz;
extern uint8_t g_bandIndex;
extern uint8_t g_currentMode;
extern uint8_t g_previousMode;
extern uint16_t g_touchX;
extern uint16_t g_touchY;
extern uint16_t g_bfoTuneStepHz;
extern uint8_t g_bfoTuneDigitIndex;
extern int g_bfoTuneOffsetHz;
extern const int BACKLIGHT_PWM_FREQ_HZ;
extern const int BACKLIGHT_PWM_RESOLUTION_BITS;
extern uint16_t g_backlightDuty;
extern uint16_t g_previousBacklightDuty;
extern const uint16_t g_brightestBacklightDuty;
extern const uint16_t g_dimmestBacklightDuty;
extern float g_keypadEntry;
extern float g_currentFrequency;
extern float g_keypadFraction;
extern float g_keypadDecimalDivisor;
extern const char *const ssbBandwidthLabels[];
extern const char *const amBandwidthLabels[];
extern const char *const fmBandwidthLabels[];
extern const char *const modeLabels[];
extern Band g_bands[];
extern const int LAST_BAND_INDEX;
extern uint8_t g_bandModes[];
extern StoredSettings g_settings;
extern MemorySlot g_memoryBank[75];
extern const int LAST_MEMORY_SLOT;
extern PresetEntry g_presets[];
extern const int LAST_DEFAULT_MEMORY;
extern uint8_t g_rssi;
extern Rotary g_encoder;
extern CydTouch g_touch;
extern DemoSI4735 g_si4735;
extern const StationPreset stationPresets[];
extern const DefaultMemory defaultMemories[];

// what the display module is told, besides the radio state
struct InfoValues { // gathered when the info screen opens
  uint8_t  rssi, snr, lnaGain, volume, avcMaxGain;
  uint16_t antennaCapacitor;
  bool     isStereo, isAgcEnabled;
};
extern InfoValues g_info;
extern bool g_isSplashShown;
extern uint8_t g_splash;          // UiSplash
extern uint8_t g_chipAddress;
extern bool g_isInfoShown;
extern int8_t g_calibrationStep; // -1: not calibrating
extern uint8_t g_dialog;          // UiDialog
extern bool g_isKeyboardShown;
extern int8_t g_utcOffset;        // hours, for the clock on the main pages
extern uint8_t g_seek;            // UiSeek
extern int8_t g_pressedKey;       // button id under the finger, -1: none
extern int8_t g_memoryTappedRow;  // -1: none
extern bool g_isKeypadRejected;
extern float g_saverFrequency;
extern uint16_t g_repaintSeq;
extern char g_rdsStationName[9];
extern char g_rdsMessage[65];
extern char g_rdsTime[6];         // local hh:mm
extern char g_rdsDate[11];        // local dd/mm/yyyy, from the RDS group 4A
extern uint16_t g_rdsPi;          // 0: none received yet
extern uint8_t g_rdsProgramType;  // PTY, 0: none received yet
extern bool g_isRdsSynced;        // the last RDS read was synchronised
