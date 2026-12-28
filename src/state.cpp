#include "state.h"

//defaults
float g_textSize          = 1;        //font size
uint16_t g_textColor      = 0xFFFF;   //font colour white
int32_t g_textBackColor        = 0x0000;   //background colour black
int g_textAlign           = 0;        //centre alignment
int g_textStyle           = 0;        //regular font
int g_textFont            = 0;        //font
int g_textStartChar       = 0;        //start output at character number
int g_textMaxChars        = 0;        //number of characters to output. 0 - all

int g_textCharWidth           = 10;       //current character width
//-----------------------------END TFT TEXT-------------------------------

#include "Preset.h"

const int LAST_STATION_PRESET_INDEX = (sizeof stationPresets / sizeof (StationPreset)) - 1;

int g_lastPresetIndex;

// SCROLL TEXT
int g_presetNameScrollOffset;
uint32_t g_presetNameScrollMs;
int g_presetNameScrollDirection = 0;
//==========================================================================================================
bool g_isBfoTransitionPending          = false;
bool g_isBfoActive          = false;
bool g_isSsbPatchLoaded      = false;
bool g_isMainPageShown     = true;
bool g_isFirstRun      = true;
bool g_isSubScreenShown    = false;
bool g_isSecondPageShown     = false;
bool g_isFourthPageShown     = false;
bool g_isHamBandListShown        = false;
bool g_isModeListShown        = false;
bool g_isKeypadShown        = false;
bool g_hasDecimalPoint      = false;
bool g_isStepListShown        = false;
bool g_isEncoderSwitchPressed          = false;
bool g_isBandListShown;
bool g_isBandwidthListShown;
bool g_isMiscButtonActive        = false;
bool g_isFmPresetModeActive        = false;
bool g_isVolumeAdjustActive         = false;
bool g_isTransientMuteActive       = false;
bool g_isMuted       = false;
bool g_isAttenuatorAdjustActive     = false;

// =============== Squelch Functionality ============ LWH
bool g_isSquelchOnRssi = true; // When true, the squelch uses RSSI, when false the squelch uses SNR
bool g_isSquelchAdjustActive = false;
uint32_t g_squelchAdjustStartMs       = millis();
int g_previousSquelchThreshold;
int g_squelchThreshold;
int g_squelchSignalLevel = 0;
uint32_t g_lastSquelchOpenMs            = 0;
bool g_isSquelchButtonActive = false;
uint8_t g_squelchStep     =  1;
uint8_t g_maxSquelchThreshold             = 50;
uint8_t g_minSquelchThreshold             =  0;
uint8_t g_encoderClickCycle        =  0;
// ==================================================
//Battery info
bool g_isBatteryShownInVolts        = true;
uint32_t g_lastBatteryUpdateMs     = 0;

//SCAN
bool  g_isScanShown             = false;
int   g_scanOriginFrequency;
int   g_scanTunedFrequency;
int   g_scanColumn;
int   g_lastScanColumn;
float g_scanStepPerColumn;
bool  g_isScanPaused = true; // LWH - g_isScanPaused must be initialized to a value else the squelch function will not work correctly.
float g_scanCursorColumn;
int16_t   g_scanRssiY[320];
uint8_t   g_scanSnr[320];
bool  g_isScanColumnMarked[320];
uint8_t g_scanGridLineType[320];
uint8_t g_scanMarkSnrThreshold       = 3;
int   g_scanBandStartColumn;
int   g_scanBandEndColumn;
uint8_t g_agcModeBeforeScan;
bool  g_isScanFirstSweep           = true;
float g_scanOffsetColumns       = 0;
float g_scanZoomMinStep;
float g_scanZoomMaxStep;
int   g_scanSampleCount     = 3;
float g_scanRssiPixelsPerDbuv;
bool  g_wasPreviousColumnGridLine       = false;
//===========================================
//MEMO
bool  g_isMemoryScreenShown             = false;
int   g_memoryIndex         = 0;
bool  g_isMemoryEditActive             = false;
bool  g_isMemoryDeletePending             = false;
char  g_editMemoryLabel[21];
uint16_t g_editMemoryFrequency;
uint8_t g_editMemoryBand;
uint8_t g_editMemoryMode;
uint8_t g_editCursorPosition;
uint8_t g_editCharCode;
uint32_t g_cursorBlinkMs        = millis();
bool  g_isPresetBankShown          = false;
//===========================================
//SETUP
bool    g_isSetupShown          = false;
int     g_setupPage         = 0;
uint8_t g_lastSetupPage      = 5;
//===========================================
//PRE
bool      g_isRecallTapPending          = false;
bool      g_hasRecallEntry             = false;
uint16_t  g_recallFrequency;
uint8_t   g_recallBandIndex;
uint8_t   g_recallMode;
int       g_recallBfoHz;
uint8_t   g_recallStep;
uint8_t   g_recallBandwidthIndex;
uint32_t      g_recallTapMs      = millis();
//===========================================
//OPTIONS
bool g_isExtendedFmEnabled;
bool g_isDigitBacklightEnabled;
bool g_isBeeperEnabled;
bool g_isMemoryInPresetsEnabled;
bool g_isBatteryShown;
bool g_shouldLoadDefaultMemories;
bool g_shouldFactoryReset;
bool g_isScreenSaverEnabled;
uint8_t g_saverTimeoutMin;
bool g_isBacklightOffOnIdle;
float g_scanMinStepSetting;
float g_scanMaxStepSetting;
bool  g_isScanAutoScaleEnabled;
int  g_scanScaleCode;
bool g_isScanAccurate;
bool g_isScreenVertical;
bool g_isBrightnessControlDisabled;
uint16_t g_optionFlags;
bool g_isRdsAlwaysOn;
bool g_isSeekAm1KHz;

bool g_pendingDigitBacklight;
bool g_pendingExtendedFm;
bool g_pendingBeeper;
bool g_pendingLoadDefaultMemories;
bool g_pendingBatteryShown;
bool g_pendingMemoryInPresets;
bool g_pendingFactoryReset;
bool g_pendingScreenSaver;
uint8_t g_pendingSaverTimeoutMin;
bool g_pendingBacklightOffOnIdle;
float g_pendingScanMinStep;
float g_pendingScanMaxStep;
bool g_pendingScanAutoScale;
bool g_pendingScanAccurate;
bool g_pendingScreenVertical;
bool g_pendingBrightnessControlDisabled;
bool g_pendingRdsAlwaysOn;
bool g_pendingSeekAm1KHz;
//===========================================
//SCREEN SAVER
uint32_t g_lastActivityMs = millis();
bool g_isScreenSaverActive = false;
int g_saverX;
int g_saverY;
int g_saverAnimationStep = 0;
//===========================================
bool g_isScreenTouched;
bool g_isDialogTouched;
bool g_muteCommandOn  = true;
bool g_muteCommandOff = false;
bool g_isRdsEnabled          = true; // RDS on / off
bool g_isSeeking         = false;
bool g_isBrightnessAdjustActive       = false;
bool g_isCwShiftActive      = false;
bool g_isFirstShift     = false;
bool g_isSi5351Calibrated = false;

int g_bfoHz;
int g_manualBfoHz;
int g_previousBfoHz     = 0;
int g_previousManualBfoHz = 0;
int g_previousRssi;
int g_latestRssi;
int g_latestSnr;
uint8_t g_agcMode;

uint32_t g_lastRssiUpdateMs        = millis();
uint32_t g_transientMuteStartMs      = millis();
uint32_t g_lastStationNameMs = millis();
uint32_t g_volumeAdjustStartMs       = millis();

std::atomic<int> g_encoderSteps{0};
bool g_isStereo = false;
float g_batteryVolts = 0;
int g_batteryPercent = 0;

bool g_isAdjustOverlayShown               = false;
bool g_isSquelchOverlayShown               = false;												   

uint16_t g_previousFrequency;
uint8_t g_manualBfoStepHz     = 25;
uint8_t g_presetIndex        =  0;
int     g_previousPresetIndex;
uint8_t g_presetIndexStep    =  1;

uint8_t g_attenuatorIndex     =  1;
uint8_t g_previousAttenuatorIndex    =  1;
uint8_t g_attenuatorStep =  1;
uint8_t g_maxAttenuatorIndex;
uint8_t g_maxAttenuatorIndexFm       = 26;
uint8_t g_maxAttenuatorIndexAm       = 37;
uint8_t g_minAttenuatorIndex         =  1;

int     g_volume         =  0;
int     g_previousVolume        =  0;
uint8_t g_volumeStep     =  1;
uint8_t g_maxVolume             = 63;
uint8_t g_minVolume             =  0;

uint8_t g_ssbBandwidthIndex;
uint8_t g_amBandwidthIndex;
uint8_t g_fmBandwidthIndex;
uint8_t g_mwStepKHz;
uint8_t g_swStepKHz;
uint8_t g_fmStep10KHz;
uint8_t g_bandIndex;
uint8_t g_currentMode        = MODE_FM;
uint8_t g_previousMode       =  0;
uint16_t g_touchX = 0, g_touchY = 0; // To store the touch coordinates
uint8_t g_encoderEvent;
uint16_t g_bfoTuneStepHz;
uint8_t g_bfoTuneDigitIndex         = 0; //1kHz
int g_bfoTuneOffsetHz                = 0;

const int BACKLIGHT_PWM_FREQ_HZ          = 5000;
const int BACKLIGHT_PWM_RESOLUTION_BITS         = 8;
uint16_t g_backlightDuty;
uint16_t g_previousBacklightDuty = 65535;
uint16_t g_brightestBacklightDuty     = 16;
uint16_t g_dimmestBacklightDuty     = 256;
uint8_t g_si5351Step      = 10;

float g_keypadEntry       = 0;
float g_displayFrequency          = 0;
float g_currentFrequency     = 0;
float g_keypadFraction                = 0;
float g_keypadDecimalDivisor                 = 1;
float g_rssiIntervalFactor             = 3;

String g_bandwidthText;
String g_modeText;
String g_attenuatorButtonText;

//===============================================================================
const char *const ssbBandwidthLabels[] = {"1.2", "2.2", "3.0", "4.0", "0.5", "1.0"};
const char *const amBandwidthLabels[]  = {"6.0", "4.0", "3.0", "2.0", "1.0", "1.8", "2.5"};
const char *const fmBandwidthLabels[]  = {"AUTO", "110", "84", "60", "40"};

const char *const modeLabels[] = {"FM", "LSB", "USB", "AM", "CW-U"};

char g_textBuffer[64]; // Useful to handle string

char *g_rdsStationName;
char *g_rdsMessage;

char *g_rdsTime;

unsigned long g_si5351Frequency = 3276800;
unsigned long g_si5351Calibration;

int g_sMeterX   =   0;
int g_sMeterY   =  80;  // S meter

int g_volumeBarX =   0;
int g_volumeBarY = 135;  // Volume indicator

int g_freqDisplayX  =   0;
int g_freqDisplayY  =   0;  // display

//   Band table
Band g_bands[] = {
  {   "FM", FM_BAND_TYPE,  MODE_FM,  0, 6400, 10800,  9370, 10, 0}, //  FM          0
  {   "LW", LW_BAND_TYPE,  MODE_AM,   0, 150,   375,   183,  9, 0}, //  LW          1
  {   "MW", MW_BAND_TYPE,  MODE_AM,   0, 520,  1710,  1110, 10, 0}, //  MW          2
  {  "NDB", LW_BAND_TYPE,  MODE_AM,   0, 190,   535,   235,  1, 0}, // Ham  800M    3
  { "630M", SW_BAND_TYPE, MODE_LSB,   0, 472,   479,   475,  1, 0}, // Ham  630M    4
  { "160M", SW_BAND_TYPE, MODE_LSB,  0, 1800,  2000,  1825,  1, 0}, // Ham  160M    5
  { "120M", SW_BAND_TYPE,  MODE_AM,  0, 2300,  2495,  2400,  5, 0}, //      120M    6
  {  "90M", SW_BAND_TYPE,  MODE_AM,  0, 3200,  3400,  3300,  5, 0}, //       90M    7
  {  "80M", SW_BAND_TYPE, MODE_LSB,  0, 3500,  4000,  3780,  1, 0}, // Ham   80M    8
  {  "75M", SW_BAND_TYPE,  MODE_AM,  0, 3900,  4000,  3950,  5, 0}, //       75M    9
  {  "60M", SW_BAND_TYPE, MODE_USB,  0, 5351,  5367,  5355,  1, 0}, // Ham   60M   10
  {  "49M", SW_BAND_TYPE,  MODE_AM,  0, 5500,  6500,  6000,  5, 0}, //       49M   11
  {  "40M", SW_BAND_TYPE, MODE_LSB,  0, 6900,  7300,  7120,  1, 0}, // Ham   40M   12
  {  "41M", SW_BAND_TYPE,  MODE_AM,  0, 7200,  7450,  7210,  5, 0}, //       41M   13
  {  "31M", SW_BAND_TYPE,  MODE_AM,  0, 9000, 10000,  9550,  5, 0}, //       31M   14
  {  "30M", SW_BAND_TYPE, MODE_USB, 0, 10100, 10150, 10125,  1, 0}, // Ham   30M   15
  {  "25M", SW_BAND_TYPE,  MODE_AM, 0, 11450, 12450, 11700,  5, 0}, //       25M   16
  {  "22M", SW_BAND_TYPE,  MODE_AM, 0, 13450, 14000, 13700,  5, 0}, //       22M   17
  {  "20M", SW_BAND_TYPE, MODE_USB, 0, 14000, 14350, 14200,  1, 0}, // Ham   20M   18
  {  "19M", SW_BAND_TYPE,  MODE_AM, 0, 14950, 15950, 15700,  5, 0}, //       19M   19
  {  "16M", SW_BAND_TYPE,  MODE_AM, 0, 17050, 18050, 17600,  5, 0}, //       16M   20
  {  "17M", SW_BAND_TYPE, MODE_USB, 0, 18068, 18168, 18100,  1, 0}, // Ham   17M   21
  {  "15M", SW_BAND_TYPE,  MODE_AM, 0, 18900, 19020, 18950,  5, 0}, //       14M   22
  {  "15M", SW_BAND_TYPE, MODE_USB, 0, 21000, 21450, 21250,  1, 0}, // Ham   15M   23
  {  "13M", SW_BAND_TYPE,  MODE_AM, 0, 20950, 21950, 21500,  5, 0}, //       13M   24
  {  "12M", SW_BAND_TYPE, MODE_USB, 0, 24890, 24990, 24940,  1, 0}, // Ham   12M   25
  {  "11M", SW_BAND_TYPE,  MODE_AM, 0, 25670, 26100, 25800,  5, 0}, //       11M   26
  {   "CB", SW_BAND_TYPE,  MODE_AM, 0, 26200, 27990, 27025,  1, 0}, // CB band     27
  {  "10M", SW_BAND_TYPE, MODE_USB, 0, 28000, 29700, 28400,  1, 0}, // Ham   10M   28
  {  "GEN", SW_BAND_TYPE,  MODE_AM,  0, 1700, 30000, 15500,  5, 0}  // Whole SW    29
};

const uint8_t g_digitBoxX = 139;
const uint8_t g_digitBoxY = 25;

//  Tuning digit table

const DigitBox digitBoxes[] = {
  { 0 , g_digitBoxX, 21, g_digitBoxY, 35,  0},
  { 1 , g_digitBoxX, 21, g_digitBoxY, 35, 30},
  { 2 , g_digitBoxX, 21, g_digitBoxY, 35, 59}

};
//======================================================= End Tuning Digit selection     ===============================
const int LAST_BAND_INDEX      = (sizeof g_bands / sizeof(Band)) - 1;
const int LAST_DIGIT_INDEX    = (sizeof digitBoxes / sizeof(DigitBox)) - 1;

uint8_t g_bandModes[(LAST_BAND_INDEX + 1)];

StoredSettings g_settings = {
  EEPROM_LAYOUT_MARKER,  //layoutMarker  first time check
  0,  //bandIndex
  8930,  //frequency
  0,  //currentMode
  1,  //ssbBandwidthIndex
  1,  //amBandwidthIndex
  0,  //fmBandwidthIndex
  9,  //mwStepKHz
  5,  //swStepKHz
  10,  //fmStep10KHz
  0,  //bfoHz
  0,  //manualBfoHz
  0,  //agcMode
  45,  //volume
  25,  //manualBfoStepHz
  1,  //isRdsEnabled
  3276800,  //si5351Frequency
  0,  //backlightDuty
  1,  //attenuatorIndex
  0,  //si5351Calibration
  0,  //bfoLwHz
  0,  //bfoMwHz
  0,  //bfoNdbHz
  0,  //bfo630mHz
  0,  //bfo160mHz
  0,  //bfo120mHz
  0,  //bfo90mHz
  0,  //bfo80mHz
  0,  //bfo75mHz
  0,  //bfo60mHz
  0,  //bfo49mHz
  0,  //bfo40mHz
  0,  //bfo41mHz
  0,  //bfo31mHz
  0,  //bfo30mHz
  0,  //bfo25mHz
  0,  //bfo22mHz
  0,  //bfo20mHz
  0,  //bfo19mHz
  0,  //bfo16mHz
  0,  //bfo17mHz
  0,  //bfo14mHz
  0,  //bfo15mHz
  0,  //bfo13mHz
  0,  //bfo12mHz
  0,  //bfo11mHz
  0,  //bfoCbHz
  0,  //bfo10mHz
  0,  //bfoSwHz
  
  '@',  //v4Marker  V4 or higher build first time check
  0,  //presetIndex
  10,   //saverTimeoutMin
  193,  //scanScaleCode
  1177,    //optionFlags
// ========================================== LWH
  '@',  //v5Marker  V5 or higher build first time check
  0,    //squelchThreshold
// ==========================================  
};
//MEMO BANK===============================================================
MemorySlot g_memoryBank[75];                                                     // 75 slots for Memory Station
const int LAST_MEMORY_SLOT = (sizeof g_memoryBank / sizeof(MemorySlot)) - 1;
PresetEntry g_presets [LAST_STATION_PRESET_INDEX + 1 + LAST_MEMORY_SLOT + 1];   // every table row plus every memo slot

#include "Memory.h"
const int LAST_DEFAULT_MEMORY = (sizeof defaultMemories / sizeof(DefaultMemory)) - 1;
//========================================================================
uint8_t g_rssi = 0;

// Devices class declarations
Rotary g_encoder = Rotary(PIN_ENCODER_A, PIN_ENCODER_B);

TFT_eSPI g_tft;
CydTouch g_touch;
TFT_eSprite g_sprite = TFT_eSprite(&g_tft);
DemoSI4735 g_si4735;

#ifdef USE_SI5351
Si5351wire g_si5351wire;
#endif

//=======================================================================================
