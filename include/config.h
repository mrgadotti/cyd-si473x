#pragma once

// Pins, compile-time options, constants, mode, band, layout and button ids.
// Include it through state.h: the library headers come first.

#define FW_VERSION "5.0 CYD"
#define FW_DATE "28/12/2026"

// =====================PINS========================
#define PIN_I2C_SDA    27  // I2C bus pin on ESP32
#define PIN_I2C_SCL    22  // I2C bus pin on ESP32
#ifdef BOARD_CYD_SI4732
#define PIN_SI4735_RESET        16  // green LED pad, the LED is lit while in reset
#else
#define PIN_SI4735_RESET         5
#endif
#define PIN_ENCODER_A    18  // http://www.buxtronix.net/2011/10/rotary-encoders-done-properly.html
#define PIN_ENCODER_B    19
#define PIN_ENCODER_SWITCH   23
#define PIN_BATTERY_ADC         35
#define PIN_BEEPER           26
#define PIN_BACKLIGHT      21
// =================================================

// ====================Display======================
#define SCREEN_VERTICAL      0
#define SCREEN_HORIZONTAL      1
// =================================================

// ==================Oscillator=====================
#define USE_CRYSTAL
//#define USE_SI5351
// =================================================

//text colour
#define TEXT_TRANSPARENT   -1 //transparent colour

//text alignment
#define TEXT_ALIGN_LEFT      -1 //left aligned
#define TEXT_ALIGN_CENTER       0 //centred
#define TEXT_ALIGN_RIGHT       1 //right aligned

//text style
#define TEXT_STYLE_REGULAR      0 //regular
#define TEXT_STYLE_BOLD      1 //bold
#define TEXT_STYLE_DENSE      2 //dense
#define TEXT_STYLE_DENSE_BOLD      3 //dense bold

//text font
#define TEXT_FONT_10X12    0 //Tahoma_10x12 font
#define TEXT_FONT_15X16    1 //Tahoma_15x16 font

#ifdef USE_SI5351
//#include <si5351wire.h>
#endif

#include "TFT_Colors.h"

//======================================================= BUTTON ===========================================
#define BUTTON_STATE_NORMAL  0
#define BUTTON_STATE_ACTIVE     1
#define BUTTON_STATE_SELECTED  2
#define BUTTON_STATE_BLOCKED   3

//types of button
#define BUTTON_TYPE_STANDARD    	0
#define BUTTON_TYPE_PAGE   	1

//layers
#define LAYOUT_MAIN_PAGE   	0
#define LAYOUT_SECOND_PAGE   	1
#define LAYOUT_HAM_BANDS     	2
#define LAYOUT_BANDS    	3
#define LAYOUT_KEYPAD    	4
#define LAYOUT_BANDWIDTH_SSB	5
#define LAYOUT_BANDWIDTH_AM 	6
#define LAYOUT_BANDWIDTH_FM 	7
#define LAYOUT_STEP_AM 	8
#define LAYOUT_STEP_FM  	9
#define LAYOUT_MODES    	10
#define LAYOUT_SCAN    	11
#define LAYOUT_MEMORY    	13
#define LAYOUT_SETUP   	14
#define LAYOUT_CONFIRM   15

#define FM_BAND_TYPE 0
#define MW_BAND_TYPE 1
#define SW_BAND_TYPE 2
#define LW_BAND_TYPE 3

#define MIN_UPDATE_INTERVAL_MS             100
#define RSSI_UPDATE_INTERVAL_MS        150
#define TRANSIENT_MUTE_MS        0  // Noise surpression SSB in mSec. 0 mSec = off //Was 0 (LWH)
#define MIN_RDS_INTERVAL_MS           5
#define DEFAULT_VOLUME                15   // change it for your favorite start sound volume
#define VOLUME_ADJUST_TIMEOUT_BASE_MS     1000
#define SI5351_CLOCK_OUTPUT                    SI5351wire_CLK0

#define MODE_FM          0
#define MODE_LSB         1
#define MODE_USB         2
#define MODE_AM          3
#define MODE_CW          4

#define TFT_GREY 0x5AEB
#define TFT_LIGHTYELLOW 0xFF10

#define SQUELCH_HANG_MS     500  //  1000
#define SQUELCH_ADJUST_TIMEOUT_BASE_MS     1000
#define BUTTON_MAIN_HAM       0
#define BUTTON_MAIN_BFO       1
#define BUTTON_MAIN_FREQ      2
#define BUTTON_MAIN_AGC       3
#define BUTTON_MAIN_MUTE      4
#define BUTTON_MAIN_VOLUME       5
#define BUTTON_MAIN_MODE      6
#define BUTTON_MAIN_BANDWIDTH     7
#define BUTTON_MAIN_STEP      8
#define BUTTON_MAIN_BAND      9
#define BUTTON_MAIN_ATTENUATOR      10
#define BUTTON_MAIN_NEXT     11

#define BUTTON_PAGE2_SEEK_UP    0
#define BUTTON_PAGE2_SEEK_DOWN    1
#define BUTTON_PAGE2_INFO      2
#define BUTTON_PAGE2_RDS       3
#define BUTTON_PAGE2_FM        4
#define BUTTON_PAGE2_MEMORY      5
#define BUTTON_PAGE2_LIGHT     6
#define BUTTON_PAGE2_SETUP     7
#define BUTTON_PAGE2_SQUELCH   8  // LWH - was B_CHIP
#define BUTTON_PAGE2_SCAN      9
#define BUTTON_PAGE2_BACK     11
//======================================================= THE Band Definitions     ============================
#define BAND_FM     0
#define BAND_LW     1
#define BAND_MW     2
#define BAND_NDB    3
#define BAND_630M   4
#define BAND_160M   5
#define BAND_120M   6
#define BAND_90M    7
#define BAND_80M    8
#define BAND_75M    9
#define BAND_60M    10
#define BAND_49M    11
#define BAND_40M    12
#define BAND_41M    13
#define BAND_31M    14
#define BAND_30M    15
#define BAND_25M    16
#define BAND_22M    17
#define BAND_20M    18
#define BAND_19M    19
#define BAND_16M    20
#define BAND_17M    21
#define BAND_14M    22
#define BAND_15M    23
#define BAND_13M    24
#define BAND_12M    25
#define BAND_11M    26
#define BAND_CB     27
#define BAND_10M    28
#define BAND_SW     29
//======================================================= End THE Band Definitions     ========================

#define EEPROM_LAYOUT_MARKER          'A' // EEPROM layout marker: change it when StoredSettings changes
#define EEPROM_SETTINGS_OFFSET       32
#define EEPROM_SIZE        2048
#define SETTINGS_SAVE_INTERVAL_MS 5000

#define EEPROM_MEMORY_OFFSET       248
