// Host test of src/digi_core.cpp: the demo signals through the real decoders. From the repository root:
//   for f in lib/ft8_lib/ft8/*.c lib/ft8_lib/fft/*.c lib/ft8_lib/common/monitor.c; do
//     gcc -O2 -Ilib/ft8_lib -c $f -o /tmp/$(basename $f .c).o; done
//   g++ -O2 -Wall -Iinclude -Ilib/ft8_lib tools/test_digi.cpp src/digi_core.cpp /tmp/{constants,crc,decode,encode,ldpc,message,text,kiss_fft,kiss_fftr,monitor}.o -o /tmp/td && /tmp/td
// With arguments (12 kHz 16 bit mono WAV files with a .txt of expected messages beside them) it reports how many of
// them the grid decodes.
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include "digi_core.h"
extern "C" {
#include <ft8/encode.h>
}

static int decodeAudio(const std::vector<float> &audio, bool isFt4, DigiDecode (&out)[DIGI_MAX_DECODES],
                       int spanHz = DIGI_SPAN_MAX_HZ) {
  monitor_config_t config = digiMonitorConfig(isFt4, spanHz);
  monitor_t monitor;
  monitor_init(&monitor, &config);
  assert(monitor.wf.num_bins == digiBins(isFt4, spanHz) && monitor.min_bin == 0);
  int blocks = isFt4 ? FT4_CAPTURE_BLOCKS : FT8_CAPTURE_BLOCKS;
  for (size_t at = 0; at + monitor.block_size <= audio.size() && monitor.wf.num_blocks < blocks; at += monitor.block_size)
    monitor_process(&monitor, &audio[at]);
  int count = digiDecode(monitor, out);
  monitor_free(&monitor);
  return count;
}

static void testDemoSlots(bool isFt4) {
  for (int slot = 0; slot < 2; slot++) {
    static FtSynth synth;
    synth.newSlot(isFt4, slot);
    std::vector<float> audio(DIGI_SAMPLE_RATE * (isFt4 ? 75 : 150) / 10);
    for (size_t n = 0; n < audio.size(); n++) audio[n] = synth.sample(n);
    DigiDecode out[DIGI_MAX_DECODES];
    int count = decodeAudio(audio, isFt4, out);
    for (const char *expected : DEMO_MESSAGES[slot]) {
      bool isFound = false;
      for (int i = 0; i < count; i++)
        if (!strcmp(out[i].text, expected)) {
          isFound = true;
          printf("%s slot %d: snr %3d dt %+.1f %4u Hz  %s\n", isFt4 ? "FT4" : "FT8", slot, out[i].snr,
                 out[i].dtTenths / 10.0, out[i].freq, out[i].text);
        }
      if (!isFound) printf("MISSING %s\n", expected);
      assert(isFound);
    }
    assert(count == DEMO_STATIONS);
  }
}

static void testCw() {
  CwSynth synth;
  CwDecoder decoder;
  std::string text;
  for (int step = 0; step < 90 * DIGI_SAMPLE_RATE / CwDecoder::STEP; step++) {
    float samples[CwDecoder::STEP];
    for (float &s : samples) s = synth.sample();
    char out[4];
    for (int i = 0, n = decoder.feed(samples, out); i < n; i++) text += out[i];
  }
  printf("CW %d WPM: %s\n", decoder.wpm(), text.c_str());
  assert(text.find("CQ CQ DE Q1DEMO Q1DEMO DEMO SIGNAL 73 K CQ") != std::string::npos);
  assert(abs(decoder.wpm() - 18) <= 2);
  // noise alone decodes nothing
  CwDecoder quiet;
  uint32_t state = 1;
  int characters = 0;
  for (int step = 0; step < 60 * DIGI_SAMPLE_RATE / CwDecoder::STEP; step++) {
    float samples[CwDecoder::STEP];
    for (float &s : samples) s = ((state = state * 1664525 + 1013904223) >> 8) / 16777216.0f * 0.1f - 0.05f;
    char out[4];
    characters += quiet.feed(samples, out);
  }
  printf("CW noise: %d characters in 60 s\n", characters);
  assert(characters < 20);
}

// A WAV file of the ft8_lib tests, cut to 6 kHz with a short low pass
static std::vector<float> readWav(const char *path) {
  FILE *file = fopen(path, "rb");
  assert(file);
  fseek(file, 44, SEEK_SET);
  std::vector<int16_t> raw;
  int16_t value;
  while (fread(&value, 2, 1, file) == 1) raw.push_back(value);
  fclose(file);
  const int TAPS = 31;
  float taps[TAPS], sum = 0;
  for (int i = 0; i < TAPS; i++) {
    float x = i - TAPS / 2;
    taps[i] = (x ? sinf(float(M_PI) * x / 2) / (float(M_PI) * x) : 0.5f) * (0.54f - 0.46f * cosf(2 * float(M_PI) * i / (TAPS - 1)));
    sum += taps[i];
  }
  std::vector<float> audio;
  for (size_t at = 0; at + TAPS < raw.size(); at += 2) {
    float out = 0;
    for (int i = 0; i < TAPS; i++) out += taps[i] * raw[at + i];
    audio.push_back(out / sum / 32768);
  }
  return audio;
}

// "hhmmss snr dt freq ~  message" lines
static std::vector<std::string> readExpected(const char *path) {
  std::vector<std::string> messages;
  std::string name = std::string(path).substr(0, strlen(path) - 4) + ".txt";
  FILE *file = fopen(name.c_str(), "r");
  char line[200];
  while (file && fgets(line, sizeof(line), file)) {
    char *at = strchr(line, '~');
    if (!at) continue;
    char a[16] = "", b[16] = "", c[16] = "";
    sscanf(at + 1, "%15s %15s %15s", a, b, c);
    messages.push_back(std::string(a) + " " + b + " " + c);
  }
  if (file) fclose(file);
  return messages;
}

// Every filter of the radio gives a grid of its own width, and only that part of the waterfall axis is painted
static void testSpans() {
  for (int hz : {500, 1000, 1200, 2200, 3000}) {
    std::vector<uint8_t> in(hz * 512 / 6000, 100);
    in.back() = 200;  // the loudest of the values a column covers is kept, to the last one
    uint8_t out[DIGI_WATER_COLS];
    float floor = 0;
    digiWaterfallColumns(in.data(), in.size(), hz, floor, out);
    int width = DIGI_WATER_COLS * hz / DIGI_SPAN_MAX_HZ;
    assert(out[width - 1] == 15);
    for (int c = width; c < DIGI_WATER_COLS; c++) assert(!out[c]);
  }
  // a station at 2800 Hz: decoded on the whole axis, not behind a 2.2 kHz filter
  ftx_message_t message;
  ftx_message_init(&message);
  ftx_message_encode(&message, nullptr, "CQ Q1ABC FN42");
  uint8_t tones[FT8_NN];
  ft8_encode(message.payload, tones);
  std::vector<float> audio(DIGI_SAMPLE_RATE * 15);
  float phase = 0;
  uint32_t state = 1;
  for (size_t n = 0; n < audio.size(); n++) {
    int symbol = int((float(n) / DIGI_SAMPLE_RATE - 0.5f) / FT8_SYMBOL_PERIOD);
    audio[n] = ((state = state * 1664525 + 1013904223) >> 8) / 16777216.0f * 0.1f - 0.05f;
    if (n < DIGI_SAMPLE_RATE / 2 || symbol >= FT8_NN) continue;
    phase = fmodf(phase + 2 * float(M_PI) * (2800 + tones[symbol] / FT8_SYMBOL_PERIOD) / DIGI_SAMPLE_RATE, 2 * float(M_PI));
    audio[n] += 0.1f * sinf(phase);
  }
  DigiDecode out[DIGI_MAX_DECODES];
  assert(decodeAudio(audio, false, out) == 1 && !strcmp(out[0].text, "CQ Q1ABC FN42") && out[0].freq == 2800);
  assert(decodeAudio(audio, false, out, 2200) == 0);
}

static void testViewEnd() {
  assert(digiViewEnd(0, 10, 100, 14, 3) == 0);       // all in view: nothing to scroll
  assert(digiViewEnd(0, 50, 100, 14, 3) == 47);      // three back
  assert(digiViewEnd(47, 60, 100, 14, 0) == 47);     // new decodes do not move a held view
  assert(digiViewEnd(47, 60, 100, 14, -20) == 0);    // forward past the newest: follows again
  assert(digiViewEnd(0, 500, 100, 14, 1000) == 414); // stops at the oldest kept, 401..414 in view
  assert(digiViewEnd(47, 500, 100, 14, 0) == 414);   // the ring passed the held view
  assert(digiViewEnd(47, 500, 100, 14, -1) == 415);  // and one step forward from there moves at once
}

// Frames as the board makes them, one a symbol, with 2 s lost to a decode: every row is slotUs / 25 long
static void testRowClock() {
  for (bool isFt4 : {false, true}) {
    int64_t slotUs = isFt4 ? 7500000 : 15000000, rowUs = slotUs / 25, blockUs = isFt4 ? 48000 : 160000;
    DigiRowClock clock;
    int rows = 0;
    for (int64_t at = blockUs; at <= 4 * slotUs; at += blockUs) {
      if (at > slotUs && at < slotUs + 2000000) continue;
      rows += clock.advance((at - blockUs / 2) / rowUs, 50);
    }
    assert(rows == 99);  // 4 slots, the last row still open
    assert(clock.advance(clock.row + 1000, 50) == 50 && clock.advance(0, 50) == 0);
  }
}

// Level of a tone after the decimator, in dB against the input, as the ADC would deliver it
static double decimatedDb(double hz) {
  Decimator filter(2048);
  double power = 0;
  int count = 0;
  for (int n = 0; count < 6000; n++) {
    float out;
    if (!filter.push(int(lround(2048 + 2000 * sin(2 * M_PI * hz * n / 24000))), out)) continue;
    if (n < 2 * Decimator::TAPS) continue;
    power += (out - 2048.0) * (out - 2048.0);
    count++;
  }
  return 10 * log10(power / count / (2000.0 * 2000 / 2) + 1e-20);
}

static void testDecimator() {
  double ripple = 0, leak = -200;
  for (int hz = 25; hz <= 2700; hz += 25) ripple = fmax(ripple, fabs(decimatedDb(hz)));
  for (int hz = 3310; hz < 12000; hz += 25) leak = fmax(leak, decimatedDb(hz));
  printf("Decimator: ripple %.3f dB to 2700 Hz, %.1f dB from 3300 Hz; 2800 %.1f, 2900 %.1f, 3000 %.1f, 3100 %.1f, "
         "3200 %.1f, 3500 %.1f dB\n", ripple, leak, decimatedDb(2800), decimatedDb(2900), decimatedDb(2999),
         decimatedDb(3100), decimatedDb(3200), decimatedDb(3500));
  assert(ripple < 0.1 && leak < -50);
}

static void testCwToneTurn() {
  assert(cwToneTurn(700, 1, 3000) == 710 && cwToneTurn(700, -2, 3000) == 680);
  assert(cwToneTurn(700, 0, 500) == 700 && cwToneTurn(700, 1, 500) == 700);  // narrow filter: the choice is kept
  assert(cwToneTurn(700, -1, 500) == 440);                                  // from the 450 in use
}

// The tone moves: a signal at 1500 Hz is read only once the decoder listens there
static void testCwTone() {
  assert(cwToneClamp(100, 3000) == 200 && cwToneClamp(5000, 3000) == 2800 && cwToneClamp(700, 500) == 450);
  CwSynth synth;
  synth.toneHz = 1500;
  CwDecoder decoder(700);
  std::string text;
  for (int step = 0; step < 90 * DIGI_SAMPLE_RATE / CwDecoder::STEP; step++) {
    if (step == 30 * DIGI_SAMPLE_RATE / CwDecoder::STEP) {
      assert(text.find("DEMO") == std::string::npos);
      decoder.setTone(1500);
    }
    float samples[CwDecoder::STEP];
    for (float &s : samples) s = synth.sample();
    char out[4];
    for (int i = 0, n = decoder.feed(samples, out); i < n; i++) text += out[i];
  }
  assert(text.find("DE Q1DEMO Q1DEMO DEMO SIGNAL 73 K") != std::string::npos);
}

int main(int argc, char **argv) {
  if (argc == 1) {
    testViewEnd();
    testDecimator();
    testCwToneTurn();
    testRowClock();
    testDemoSlots(false);
    testDemoSlots(true);
    testSpans();
    testCw();
    testCwTone();
    puts("OK");
    return 0;
  }
  int expectedCount = 0, matched = 0, printed = 0;
  for (int i = 1; i < argc; i++) {
    DigiDecode out[DIGI_MAX_DECODES];
    int count = decodeAudio(readWav(argv[i]), false, out);
    printed += count;
    for (const std::string &expected : readExpected(argv[i])) {
      expectedCount++;
      for (int k = 0; k < count; k++) {
        char a[16] = "", b[16] = "", c[16] = "";
        sscanf(out[k].text, "%15s %15s %15s", a, b, c);
        if (expected == std::string(a) + " " + b + " " + c) {
          matched++;
          break;
        }
      }
    }
  }
  printf("%d files: %d of %d expected messages (all frequencies), %d printed\n", argc - 1, matched, expectedCount, printed);
  return 0;
}
