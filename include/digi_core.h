#pragma once

// DSP of the DIGI and CW screens, without Arduino, so that tools/test_digi.cpp runs it on the host:
// FT8/FT4 on kgoba/ft8_lib, a CW decoder and the generators of the demo signals.

#include <stdint.h>
extern "C" {
#include <common/monitor.h>
#include <ft8/message.h>
}

const int DIGI_SAMPLE_RATE = 6000;

// Audio grid: no time or frequency oversampling, 8 bit, from 0 Hz to the span, which the audio filter sets
const int DIGI_SPAN_MAX_HZ = 3000;  // the waterfall axis, and all that the sample rate holds
const int DIGI_WATER_COLS = 240;    // of the axis
const int DIGI_TIME_OSR = 1, DIGI_FREQ_OSR = 1;
// Symbols captured in each slot before decoding. The signals end by then; the rest of the slot is for the decoder.
const int FT8_CAPTURE_BLOCKS = 85;   // 13.6 s of 15
const int FT4_CAPTURE_BLOCKS = 124;  // 5.95 s of 7.5
const int DIGI_MAX_CANDIDATES = 80, DIGI_MIN_SCORE = 10, DIGI_LDPC_ITERATIONS = 25, DIGI_MAX_DECODES = 16;

// The ADC's 24 kHz down to DIGI_SAMPLE_RATE: a windowed sinc cut at the new Nyquist frequency, computed once per output
// sample. Flat to 2.7 kHz, -6 dB at 3 kHz, at least 50 dB down from 3.3 kHz (what folds to below 2.7 kHz).
class Decimator {
public:
  static const int FACTOR = 4, TAPS = 128;
  explicit Decimator(int rest = 0);  // the input level before the first sample
  bool push(int in, float &out);     // true when in completed an output sample

private:
  float   taps[TAPS];
  int16_t history[2 * TAPS];  // every sample twice, so that the window never wraps
  int     at = 0, phase = 0;
};

int digiBins(bool isFt4, int spanHz);  // 6.25 Hz each on FT8, 20.8 Hz on FT4
monitor_config_t digiMonitorConfig(bool isFt4, int spanHz);

struct DigiDecode {
  int8_t   snr;       // dB in 2500 Hz, estimated from the grid
  int16_t  dtTenths;  // time offset in the slot
  uint16_t freq;      // Hz of the audio
  char     text[FTX_MAX_MESSAGE_LENGTH];
};

// Decodes what the monitor holds; returns how many were written to out
int digiDecode(const monitor_t &monitor, DigiDecode (&out)[DIGI_MAX_DECODES]);

// Palette index 0..15 of one grid value; floor is the running noise level of the caller
void digiWaterfallRow(const uint8_t *magnitudes, int count, float &floor, uint8_t *out);

// One waterfall row over the whole axis from count values that cover 0 to spanHz: blank above spanHz
void digiWaterfallColumns(const uint8_t *magnitudes, int count, int spanHz, float &floor, uint8_t (&out)[DIGI_WATER_COLS]);

// Rows of equal time for the FT waterfall, however many audio frames fall into each
struct DigiRowClock {
  int64_t row = -1;  // the one being gathered
  // For a frame of row `at`: the rows that are over, at most limit. The first is the gathered one, any other had no audio
  int advance(int64_t at, int limit);
};

// The view of the decode list: the decode (counted from 1) in its bottom row, 0 while it follows the newest, moved by
// rows (positive: back in time). count decodes so far, the last history of them kept, visible of them in view.
uint32_t digiViewEnd(uint32_t end, uint32_t count, uint32_t history, uint32_t visible, int rows);

// The audio tone the CW decoder listens to. Below 200 Hz its 100 Hz wide detector takes in the hum and the DC.
const int CW_TONE_MIN_HZ = 200, CW_TONE_MAX_HZ = 2800, CW_TONE_STEP_HZ = 10;
int cwToneClamp(int hz, int spanHz);  // within those and inside the audio that passes
// The chosen tone after turning the encoder from the value in use: unchanged while that value cannot move
int cwToneTurn(int chosen, int detents, int spanHz);

// ---------------------------------------------------------------------------------------- demo signals

const int DEMO_STATIONS = 3;

struct FtSynth {
  uint8_t  tones[DEMO_STATIONS][FT4_NN];
  float    phase[DEMO_STATIONS];
  uint32_t noise = 0x2545F491;
  bool     isFt4;
  void newSlot(bool ft4, uint32_t slot);  // slots alternate between two sets of messages
  float sample(uint32_t n);               // sample n of the slot
};

extern const char *const DEMO_MESSAGES[2][DEMO_STATIONS];
extern const char DEMO_CW_TEXT[];

struct CwSynth {
  float    phase = 0;
  uint32_t noise = 0x1234567;
  uint32_t n = 0;
  int      at = 0, element = 0, left = 0;  // character, dit or dah of it, samples left
  bool     isKeyed = false;
  float    level = 0, toneHz = 700;
  float sample();
};

// ---------------------------------------------------------------------------------------- CW decoder

// Tone detector (Goertzel) and the timing and code table of WB7FHC's Morse decoder.
class CwDecoder {
public:
  static const int STEP = 30;  // samples between decisions: 5 ms
  explicit CwDecoder(float toneHz = 700);
  void setTone(float toneHz);  // at once; the level of the old tone is forgotten
  // Takes STEP samples; writes the characters that are complete now (0 to 3) and returns their number
  int feed(const float *samples, char (&out)[4]);
  bool isKeyDown() const { return isDown; }
  int wpm() const { return int(1200 * 3 / averageDah + 0.5f); }

private:
  float coefficient, previous[STEP] = {}, peak = 0, floor = 0;
  float averageDah = 240;  // ms; a dah is 3 dits
  int code = 1, run = 0, agree = 0;  // code: 1 is the start bit, then 1 per dit and 0 per dah
  bool isDown = false, isSpaceDue = false;
};
