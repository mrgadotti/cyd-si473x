#pragma once

// Pins, compile-time options, constants, mode, band, layout and button ids.
// Include it through state.h: the library headers come first.

#define FW_VERSION "5.0 CYD"
#define FW_DATE "28/12/2026"

// =====================PINS========================
#ifdef BOARD_ORIGINAL // the radio the sketch was written for: pins of the V4.05 Dark sketch
#define PIN_I2C_SDA          21
#define PIN_I2C_SCL          22
#define PIN_SI4735_RESET     12
#define PIN_ENCODER_A        16
#define PIN_ENCODER_B        17
#define PIN_ENCODER_SWITCH   33  // rests at mid supply (18k/18k divider): read it with isEncoderPressed()
#define PIN_BATTERY_ADC      25  // ADC2: unreadable while Wi-Fi is on
#define PIN_AUDIO_ADC        35  // receiver audio, ADC1: the DIGI and CW decoders
#define PIN_BEEPER           32  // drives a buzzer through a transistor: on/off, not a tone
#define PIN_BACKLIGHT        14  // through a PNP transistor, active LOW
#define PIN_AUDIO_MUTE       27  // HIGH mutes
#else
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
#define PIN_AUDIO_ADC           35  // the same pin (connector P3): receiver audio for DIGI and CW, or the battery
#define PIN_BEEPER           26
#define PIN_BACKLIGHT      21
#endif
// =================================================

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
#define LAYOUT_BFO     	12
#define LAYOUT_MEMORY    	13
#define LAYOUT_SETUP   	14
#define LAYOUT_CONFIRM   15
#define LAYOUT_THIRD_PAGE   16
#define LAYOUT_RSSI   17
#define LAYOUT_NEW   18
#define LAYOUT_NEW2  19 // the second key page of the NEW screen
#define LAYOUT_DIGI  21
#define LAYOUT_CW    22
#ifdef BOARD_ORIGINAL
#include <atomic>
// The switch as the audio sampler of DIGI and CW reads it (it owns ADC1 then), -1 while that does not run
extern std::atomic<int> g_sampledSwitch;
#endif
inline bool isEncoderPressed() {
#ifdef BOARD_ORIGINAL
  int sampled = g_sampledSwitch;
  return (sampled < 0 ? analogRead(PIN_ENCODER_SWITCH) : sampled) < 500; // the original sketch's threshold
#else
  return digitalRead(PIN_ENCODER_SWITCH) == LOW;
#endif
}

#define UTC_OFFSET_DEFAULT  -3 // hours: Brazil
#define LAYOUT_WIFI  20 // the Wi-Fi status window

#define FM_BAND_TYPE 0
#define MW_BAND_TYPE 1
#define SW_BAND_TYPE 2
#define LW_BAND_TYPE 3

#define RSSI_UPDATE_INTERVAL_MS        450
#define TRANSIENT_MUTE_MS        0  // Noise suppression in SSB, mSec. 0: until the next loop pass
#define VOLUME_ADJUST_TIMEOUT_BASE_MS     1000

#define MODE_FM          0
#define MODE_LSB         1
#define MODE_USB         2
#define MODE_AM          3
#define MODE_CW          4
inline bool isSsbMode(int mode) { return mode == MODE_LSB || mode == MODE_USB || mode == MODE_CW; }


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

#define BUTTON_BFO_DOWN    0
#define BUTTON_BFO_STEP    1
#define BUTTON_BFO_UP      2
#define BUTTON_BFO_CLOSE   3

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
#define BUTTON_PAGE2_LOCK      10
#define BUTTON_PAGE2_NEXT     11

#define BUTTON_PAGE3_RSSI      0
#define BUTTON_PAGE3_NEW       1
#define BUTTON_PAGE3_SWAP      2
#define BUTTON_PAGE3_COPY      3
#define BUTTON_PAGE3_SLEEP     4
#define BUTTON_PAGE3_BACK     11
#define BUTTON_PAGE3_FM       5  // the FM screen: greyed out off FM
#define BUTTON_PAGE3_DIGI     6
#define BUTTON_PAGE3_CW       7

#define BUTTON_DIGI_MODE   0
#define BUTTON_DIGI_SCROLL 1  // TUNE on DIGI, SCROLL on CW: what the encoder does
#define BUTTON_DIGI_CLEAR  2
#define BUTTON_DIGI_BACK   3
#define BUTTON_CW_TONE     4  // the encoder moves the decoded tone

#define BUTTON_RSSI_SPAN    0
#define BUTTON_RSSI_SPEED   1
#define BUTTON_RSSI_HOLD    2
#define BUTTON_RSSI_BACK    3

// The NEW screen: its other keys have the ids of the main page keys that do the same
#define BUTTON_NEW_BACK       11
#define BUTTON_NEW_SWAP       12
#define BUTTON_NEW_COPY       13
#define BUTTON_NEW_CHANNEL    14
#define BUTTON_NEW_PAGE       15
//======================================================= THE Band Definitions     ============================
#define BAND_FM     0
#define BAND_MW     2
#define BAND_40M    12
#define BAND_CB     27
#define LONG_PRESS_MS 800 // of a key with a second action
//======================================================= End THE Band Definitions     ========================

#define EEPROM_LAYOUT_MARKER          'A' // EEPROM layout marker: change it when StoredSettings changes
#define EEPROM_SETTINGS_OFFSET       32
#define EEPROM_SIZE        2048
#define SETTINGS_SETTLE_MS 500 // saveSoon(): this long after the last change
#define RDS_PACE_MS 80 // between RDS reads; a station sends a group every 88 ms
#define RDS_GROUPS_PER_PASS 4 // taken from the chip's FIFO in one loop pass, about 3.5 ms each
#define RDS_HOLD_MS 20000 // RDS data stays this long after the last usable group

#define EEPROM_TOUCH_OFFSET        200 // TouchCalibration, in the gap between the settings and the memory bank
#define EEPROM_CHIP_OFFSET         212 // ChipSettings, after the touch calibration
#define EEPROM_MEMORY_OFFSET       248
