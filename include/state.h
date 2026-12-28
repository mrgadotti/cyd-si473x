#pragma once

// Shared types and globals; the globals are defined in src/state.cpp.

#include <Arduino.h>
#include <atomic>
#include <SPI.h>
#include <TFT_eSPI.h>
#include "CydTouch.h"
#include "DemoSI4735.h"
#include "EEPROM.h"
#include "Rotary.h"
#include "config.h"

struct ButtonDef {
  const uint8_t     id;
  const uint8_t  layout;
  const uint8_t    type;
  const char      *caption;
  const uint16_t  xPortrait;  
  const uint16_t  yPortrait;  
  const uint16_t  xLandscape;  
  const uint16_t  yLandscape;
};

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

//======================================================= Tuning Digit selection ====================
typedef struct // Tuning digit
{
  uint8_t  digit;
  uint16_t xOffset;          //Xoffset
  uint16_t width;          //X size rectang
  uint16_t yOffset;          //Yoffset
  uint16_t height;          //Y size rectang
  uint16_t xShift;          //X next rectang
} DigitBox;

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
  unsigned long si5351Frequency;
  uint16_t backlightDuty;
  uint8_t  attenuatorIndex;
  unsigned long si5351Calibration;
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

extern float g_textSize;
extern uint16_t g_textColor;
extern int32_t g_textBackColor;
extern int g_textAlign;
extern int g_textStyle;
extern int g_textFont;
extern int g_textStartChar;
extern int g_textMaxChars;
extern int g_textCharWidth;
extern const int LAST_STATION_PRESET_INDEX;
extern int g_lastPresetIndex;
extern int g_presetNameScrollOffset;
extern uint32_t g_presetNameScrollMs;
extern int g_presetNameScrollDirection;
extern bool g_isBfoTransitionPending;
extern bool g_isBfoActive;
extern bool g_isSsbPatchLoaded;
extern bool g_isMainPageShown;
extern bool g_isFirstRun;
extern bool g_isSubScreenShown;
extern bool g_isSecondPageShown;
extern bool g_isFourthPageShown;
extern bool g_isHamBandListShown;
extern bool g_isModeListShown;
extern bool g_isKeypadShown;
extern bool g_hasDecimalPoint;
extern bool g_isStepListShown;
extern bool g_isEncoderSwitchPressed;
extern bool g_isBandListShown;
extern bool g_isBandwidthListShown;
extern bool g_isMiscButtonActive;
extern bool g_isFmPresetModeActive;
extern bool g_isVolumeAdjustActive;
extern bool g_isTransientMuteActive;
extern bool g_isMuted;
extern bool g_isAttenuatorAdjustActive;
extern bool g_isSquelchOnRssi;
extern bool g_isSquelchAdjustActive;
extern uint32_t g_squelchAdjustStartMs;
extern int g_previousSquelchThreshold;
extern int g_squelchThreshold;
extern int g_squelchSignalLevel;
extern uint32_t g_lastSquelchOpenMs;
extern bool g_isSquelchButtonActive;
extern uint8_t g_squelchStep;
extern uint8_t g_maxSquelchThreshold;
extern uint8_t g_minSquelchThreshold;
extern uint8_t g_encoderClickCycle;
extern bool g_isBatteryShownInVolts;
extern uint32_t g_lastBatteryUpdateMs;
extern bool g_isScanShown;
extern int g_scanOriginFrequency;
extern int g_scanTunedFrequency;
extern int g_scanColumn;
extern int g_lastScanColumn;
extern float g_scanStepPerColumn;
extern bool g_isScanPaused;
extern float g_scanCursorColumn;
extern int16_t g_scanRssiY[320];
extern uint8_t g_scanSnr[320];
extern bool g_isScanColumnMarked[320];
extern uint8_t g_scanGridLineType[320];
extern uint8_t g_scanMarkSnrThreshold;
extern int g_scanBandStartColumn;
extern int g_scanBandEndColumn;
extern uint8_t g_agcModeBeforeScan;
extern bool g_isScanFirstSweep;
extern float g_scanOffsetColumns;
extern float g_scanZoomMinStep;
extern float g_scanZoomMaxStep;
extern int g_scanSampleCount;
extern float g_scanRssiPixelsPerDbuv;
extern bool g_wasPreviousColumnGridLine;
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
extern uint32_t g_cursorBlinkMs;
extern bool g_isPresetBankShown;
extern bool g_isSetupShown;
extern int g_setupPage;
extern uint8_t g_lastSetupPage;
extern bool g_isRecallTapPending;
extern bool g_hasRecallEntry;
extern uint16_t g_recallFrequency;
extern uint8_t g_recallBandIndex;
extern uint8_t g_recallMode;
extern int g_recallBfoHz;
extern uint8_t g_recallStep;
extern uint8_t g_recallBandwidthIndex;
extern uint32_t g_recallTapMs;
extern bool g_isExtendedFmEnabled;
extern bool g_isDigitBacklightEnabled;
extern bool g_isBeeperEnabled;
extern bool g_isMemoryInPresetsEnabled;
extern bool g_isBatteryShown;
extern bool g_shouldLoadDefaultMemories;
extern bool g_shouldFactoryReset;
extern bool g_isScreenSaverEnabled;
extern uint8_t g_saverTimeoutMin;
extern bool g_isBacklightOffOnIdle;
extern float g_scanMinStepSetting;
extern float g_scanMaxStepSetting;
extern bool g_isScanAutoScaleEnabled;
extern int g_scanScaleCode;
extern bool g_isScanAccurate;
extern bool g_isScreenVertical;
extern bool g_isBrightnessControlDisabled;
extern uint16_t g_optionFlags;
extern bool g_isRdsAlwaysOn;
extern bool g_isSeekAm1KHz;
extern bool g_pendingDigitBacklight;
extern bool g_pendingExtendedFm;
extern bool g_pendingBeeper;
extern bool g_pendingLoadDefaultMemories;
extern bool g_pendingBatteryShown;
extern bool g_pendingMemoryInPresets;
extern bool g_pendingFactoryReset;
extern bool g_pendingScreenSaver;
extern uint8_t g_pendingSaverTimeoutMin;
extern bool g_pendingBacklightOffOnIdle;
extern float g_pendingScanMinStep;
extern float g_pendingScanMaxStep;
extern bool g_pendingScanAutoScale;
extern bool g_pendingScanAccurate;
extern bool g_pendingScreenVertical;
extern bool g_pendingBrightnessControlDisabled;
extern bool g_pendingRdsAlwaysOn;
extern bool g_pendingSeekAm1KHz;
extern uint32_t g_lastActivityMs;
extern bool g_isScreenSaverActive;
extern int g_saverX;
extern int g_saverY;
extern int g_saverAnimationStep;
extern bool g_isScreenTouched;
extern bool g_isDialogTouched;
extern bool g_muteCommandOn;
extern bool g_muteCommandOff;
extern bool g_isRdsEnabled;
extern bool g_isSeeking;
extern bool g_isBrightnessAdjustActive;
extern bool g_isCwShiftActive;
extern bool g_isFirstShift;
extern bool g_isSi5351Calibrated;
extern int g_bfoHz;
extern int g_manualBfoHz;
extern int g_previousBfoHz;
extern int g_previousManualBfoHz;
extern int g_previousRssi;
extern int g_latestRssi;
extern int g_latestSnr;
extern uint8_t g_agcMode;
extern uint32_t g_lastRssiUpdateMs;
extern uint32_t g_transientMuteStartMs;
extern uint32_t g_lastStationNameMs;
extern uint32_t g_volumeAdjustStartMs;
extern bool g_isStereo;          // FM pilot at the last signal reading
extern float g_batteryVolts;     // at the last readBattery()
extern int g_batteryPercent;
extern std::atomic<int> g_encoderSteps;  // detents not yet handled: CW positive
extern bool g_isAdjustOverlayShown;
extern bool g_isSquelchOverlayShown;
extern uint16_t g_previousFrequency;
extern uint8_t g_manualBfoStepHz;
extern uint8_t g_presetIndex;
extern int g_previousPresetIndex;
extern uint8_t g_presetIndexStep;
extern uint8_t g_attenuatorIndex;
extern uint8_t g_previousAttenuatorIndex;
extern uint8_t g_attenuatorStep;
extern uint8_t g_maxAttenuatorIndex;
extern uint8_t g_maxAttenuatorIndexFm;
extern uint8_t g_maxAttenuatorIndexAm;
extern uint8_t g_minAttenuatorIndex;
extern int g_volume;
extern int g_previousVolume;
extern uint8_t g_volumeStep;
extern uint8_t g_maxVolume;
extern uint8_t g_minVolume;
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
extern uint8_t g_encoderEvent;
extern uint16_t g_bfoTuneStepHz;
extern uint8_t g_bfoTuneDigitIndex;
extern int g_bfoTuneOffsetHz;
extern const int BACKLIGHT_PWM_FREQ_HZ;
extern const int BACKLIGHT_PWM_RESOLUTION_BITS;
extern uint16_t g_backlightDuty;
extern uint16_t g_previousBacklightDuty;
extern uint16_t g_brightestBacklightDuty;
extern uint16_t g_dimmestBacklightDuty;
extern uint8_t g_si5351Step;
extern float g_keypadEntry;
extern float g_displayFrequency;
extern float g_currentFrequency;
extern float g_keypadFraction;
extern float g_keypadDecimalDivisor;
extern float g_rssiIntervalFactor;
extern String g_bandwidthText;
extern String g_modeText;
extern String g_attenuatorButtonText;
extern const char *const ssbBandwidthLabels[];
extern const char *const amBandwidthLabels[];
extern const char *const fmBandwidthLabels[];
extern const char *const modeLabels[];
extern char g_textBuffer[64];
extern char *g_rdsStationName;
extern char *g_rdsMessage;
extern char *g_rdsTime;
extern unsigned long g_si5351Frequency;
extern unsigned long g_si5351Calibration;
extern int g_sMeterX;
extern int g_sMeterY;
extern int g_volumeBarX;
extern int g_volumeBarY;
extern int g_freqDisplayX;
extern int g_freqDisplayY;
extern Band g_bands[];
extern const uint8_t g_digitBoxX;
extern const uint8_t g_digitBoxY;
extern const DigitBox digitBoxes[];
extern const int LAST_BAND_INDEX;
extern const int LAST_DIGIT_INDEX;
extern uint8_t g_bandModes[];
extern StoredSettings g_settings;
extern MemorySlot g_memoryBank[75];
extern const int LAST_MEMORY_SLOT;
extern PresetEntry g_presets[];
extern const int LAST_DEFAULT_MEMORY;
extern uint8_t g_rssi;
extern Rotary g_encoder;
extern TFT_eSPI g_tft;
extern CydTouch g_touch;
extern TFT_eSprite g_sprite;
extern DemoSI4735 g_si4735;
#ifdef USE_SI5351
extern Si5351wire g_si5351wire;
#endif
extern const StationPreset stationPresets[];
extern const DefaultMemory defaultMemories[];
