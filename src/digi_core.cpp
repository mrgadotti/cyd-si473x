#include "digi_core.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
extern "C" {
#include <ft8/decode.h>
#include <ft8/encode.h>
}

Decimator::Decimator(int rest) {
  float sum = 0;
  for (int i = 0; i < TAPS; i++) {
    float x = i - (TAPS - 1) * 0.5f;  // never 0: TAPS is even
    taps[i] = sinf(3.14159265f / FACTOR * x) / x * (0.54f - 0.46f * cosf(6.2831853f * i / (TAPS - 1)));
    sum += taps[i];
  }
  for (float &tap : taps) tap /= sum;  // unity gain at DC
  for (int16_t &value : history) value = rest;
}

bool Decimator::push(int in, float &out) {
  history[at] = history[at + TAPS] = in;
  at = (at + 1) % TAPS;
  if (++phase < FACTOR) return false;
  phase = 0;
  float sum = 0;
  for (int i = 0; i < TAPS; i++) sum += taps[i] * history[at + i];
  out = sum;
  return true;
}

int digiBins(bool isFt4, int spanHz) { return int(spanHz * (isFt4 ? FT4_SYMBOL_PERIOD : FT8_SYMBOL_PERIOD) + 0.001f); }

monitor_config_t digiMonitorConfig(bool isFt4, int spanHz) {
  float period = isFt4 ? FT4_SYMBOL_PERIOD : FT8_SYMBOL_PERIOD;
  monitor_config_t config = {};
  // half a bin inside, so that the float to int of monitor_init() cannot fall on the wrong side
  config.f_min = 0.5f / period;
  config.f_max = (digiBins(isFt4, spanHz) - 0.5f) / period;
  config.sample_rate = DIGI_SAMPLE_RATE;
  config.time_osr = DIGI_TIME_OSR;
  config.freq_osr = DIGI_FREQ_OSR;
  config.protocol = isFt4 ? FTX_PROTOCOL_FT4 : FTX_PROTOCOL_FT8;
  return config;
}

// Signal power from the tones the message must have used, noise from the median of the grid
static int estimateSnr(const monitor_t &monitor, const ftx_candidate_t &at, const ftx_message_t &message) {
  const ftx_waterfall_t &wf = monitor.wf;
  bool isFt4 = wf.protocol == FTX_PROTOCOL_FT4;
  uint8_t tones[FT4_NN];
  if (isFt4) ft4_encode(message.payload, tones);
  else ft8_encode(message.payload, tones);
  auto power = [](int value) { return powf(10, (value * 0.5f - 120) / 10); };

  uint32_t histogram[256] = {};
  int count = wf.num_blocks * wf.block_stride;
  for (int i = 0; i < count; i++) histogram[wf.mag[i]]++;
  int median = 0;
  for (uint32_t seen = 0; median < 255 && (seen += histogram[median]) < uint32_t(count) / 2;) median++;

  float signal = 0;
  int symbols = 0;
  int length = isFt4 ? FT4_NN : FT8_NN;
  for (int i = isFt4; i < length - isFt4; i++) {  // FT4 ramps carry nothing
    int block = at.time_offset + i, bin = at.freq_offset + tones[i];
    if (block < 0 || block >= wf.num_blocks || bin >= wf.num_bins) continue;
    signal += power(wf.mag[block * wf.block_stride + bin]);
    symbols++;
  }
  float noise = power(median) / 0.693f;  // noise power is exponentially distributed
  float ratio = symbols ? signal / symbols / noise - 1 : 0;
  float binHz = 1 / monitor.symbol_period;
  float snr = 10 * log10f(fmaxf(ratio, 0.1f) * 1.5f * binHz / 2500);  // 1.5 bins: noise width of the Hann window
  return int(lroundf(fminf(fmaxf(snr, -24), 30)));
}

int digiDecode(const monitor_t &monitor, DigiDecode (&out)[DIGI_MAX_DECODES]) {
  static ftx_candidate_t candidates[DIGI_MAX_CANDIDATES];
  static uint8_t seen[DIGI_MAX_DECODES][FTX_PAYLOAD_LENGTH_BYTES];
  int found = ftx_find_candidates(&monitor.wf, DIGI_MAX_CANDIDATES, candidates, DIGI_MIN_SCORE);
  int count = 0;
  for (int i = 0; i < found && count < DIGI_MAX_DECODES; i++) {
    const ftx_candidate_t &c = candidates[i];
    ftx_message_t message;
    ftx_decode_status_t status;
    if (!ftx_decode_candidate(&monitor.wf, &c, DIGI_LDPC_ITERATIONS, &message, &status)) continue;
    bool isRepeat = false;
    for (int k = 0; k < count; k++) isRepeat |= !memcmp(seen[k], message.payload, sizeof(seen[k]));
    if (isRepeat) continue;
    DigiDecode &d = out[count];
    ftx_message_offsets_t offsets;
    // no callsign hash table: a hashed callsign shows as <...>
    if (ftx_message_decode(&message, nullptr, d.text, &offsets) != FTX_MESSAGE_RC_OK) continue;
    memcpy(seen[count], message.payload, sizeof(seen[count]));
    d.freq = uint16_t(lroundf((monitor.min_bin + c.freq_offset + float(c.freq_sub) / monitor.wf.freq_osr) / monitor.symbol_period));
    d.dtTenths = int16_t(lroundf(((c.time_offset + float(c.time_sub) / monitor.wf.time_osr) * monitor.symbol_period - 0.5f) * 10));
    d.snr = estimateSnr(monitor, c, message);
    count++;
  }
  return count;
}

void digiWaterfallRow(const uint8_t *magnitudes, int count, float &floor, uint8_t *out) {
  int sum = 0;
  for (int i = 0; i < count; i++) sum += magnitudes[i];
  float mean = float(sum) / count;
  floor = floor ? floor + (mean - floor) * 0.1f : mean;
  for (int i = 0; i < count; i++) {
    int level = int((magnitudes[i] - floor) / 3);  // 1.5 dB a step
    out[i] = level < 0 ? 0 : level > 15 ? 15 : level;
  }
}

void digiWaterfallColumns(const uint8_t *magnitudes, int count, int spanHz, float &floor, uint8_t (&out)[DIGI_WATER_COLS]) {
  int width = DIGI_WATER_COLS * spanHz / DIGI_SPAN_MAX_HZ;
  uint8_t painted[DIGI_WATER_COLS];
  for (int c = 0; c < width; c++) {
    int first = c * count / width, end = (c + 1) * count / width;
    uint8_t value = magnitudes[first];  // fewer values than columns: one value fills several
    for (int i = first + 1; i < end; i++) value = magnitudes[i] > value ? magnitudes[i] : value;
    painted[c] = value;
  }
  digiWaterfallRow(painted, width, floor, out);
  memset(out + width, 0, DIGI_WATER_COLS - width);
}

int DigiRowClock::advance(int64_t at, int limit) {
  int64_t over = row < 0 ? 0 : at - row;
  row = at;
  return over < 0 ? 0 : over > limit ? limit : int(over);  // negative: the time was set back
}

uint32_t digiViewEnd(uint32_t end, uint32_t count, uint32_t history, uint32_t visible, int rows) {
  int64_t oldest = int64_t(count) - (count < history ? count : history) + visible;  // the furthest back
  int64_t next = int64_t(end ? end : count) - (end && end < oldest ? end - oldest : 0) - rows;
  if (next < oldest) next = oldest;
  return next < count ? uint32_t(next) : 0;
}

// ---------------------------------------------------------------------------------------- demo signals

const char *const DEMO_MESSAGES[2][DEMO_STATIONS] = {
    {"CQ Q1ABC FN42", "Q1ABC Q2XYZ -07", "CQ Q8DMO JN58"},
    {"CQ Q3DX KO85", "Q2XYZ Q1ABC R-12", "Q4TE Q5RX RR73"},
};
const char DEMO_CW_TEXT[] = "CQ CQ DE Q1DEMO Q1DEMO DEMO SIGNAL 73 K   ";

static const float TWO_PI_F = 6.2831853f;
static const float DEMO_NOISE = 0.05f;

static float gaussian(uint32_t &state) {
  float sum = 0;
  for (int i = 0; i < 3; i++) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    sum += (state >> 8) * (1.0f / 16777216.0f) - 0.5f;
  }
  return sum * 2;  // variance 1
}

void FtSynth::newSlot(bool ft4, uint32_t slot) {
  isFt4 = ft4;
  for (int s = 0; s < DEMO_STATIONS; s++) {
    ftx_message_t message;
    ftx_message_init(&message);
    ftx_message_encode(&message, nullptr, DEMO_MESSAGES[slot & 1][s]);
    if (ft4) ft4_encode(message.payload, tones[s]);
    else ft8_encode(message.payload, tones[s]);
    phase[s] = 0;
  }
}

float FtSynth::sample(uint32_t n) {
  // frequencies on a bin of both grids, starts within a fifth of a symbol of a grid row
  static const float BASE_HZ[DEMO_STATIONS] = {375, 875, 1375};
  static const float LEVEL[DEMO_STATIONS] = {0.1f, 0.05f, 0.03f};
  static const float LATE_SYMBOLS[DEMO_STATIONS] = {0, 1.2f, -0.8f};
  float period = isFt4 ? FT4_SYMBOL_PERIOD : FT8_SYMBOL_PERIOD;
  float out = gaussian(noise) * DEMO_NOISE;
  for (int s = 0; s < DEMO_STATIONS; s++) {
    float t = float(n) / DIGI_SAMPLE_RATE - (roundf(0.5f / period) + LATE_SYMBOLS[s]) * period;
    if (t < 0) continue;
    int symbol = int(t / period);
    if (symbol >= (isFt4 ? FT4_NN : FT8_NN)) continue;
    phase[s] += TWO_PI_F * (BASE_HZ[s] + tones[s][symbol] / period) / DIGI_SAMPLE_RATE;
    if (phase[s] > TWO_PI_F) phase[s] -= TWO_PI_F;
    out += LEVEL[s] * sinf(phase[s]);
  }
  return out;
}

static const struct { char letter; const char *code; } MORSE[] = {
    {'C', "-.-."}, {'Q', "--.-"}, {'D', "-.."}, {'E', "."}, {'1', ".----"}, {'M', "--"}, {'O', "---"}, {'S', "..."},
    {'I', ".."},   {'G', "--."},  {'N', "-."},  {'A', ".-"}, {'L', ".-.."},  {'7', "--..."}, {'3', "...--"}, {'K', "-.-"},
};

float CwSynth::sample() {
  const int DIT = DIGI_SAMPLE_RATE * 1200 / 18 / 1000;  // 18 WPM
  if (--left <= 0) {
    char letter = DEMO_CW_TEXT[at];
    const char *code = "";
    for (const auto &m : MORSE)
      if (m.letter == letter) code = m.code;
    if (!isKeyed && code[element]) {
      isKeyed = true;
      left = code[element] == '-' ? 3 * DIT : DIT;
      element++;
    } else if (isKeyed) {
      isKeyed = false;
      left = code[element] ? DIT : 3 * DIT;
    } else {  // a space in the text: a word gap
      left = 4 * DIT;
    }
    if (!isKeyed && !code[element]) {
      element = 0;
      at = DEMO_CW_TEXT[at + 1] ? at + 1 : 0;
    }
  }
  level += ((isKeyed ? 0.1f : 0) - level) * 0.1f;  // soft keying, no clicks
  phase += TWO_PI_F * toneHz / DIGI_SAMPLE_RATE;
  if (phase > TWO_PI_F) phase -= TWO_PI_F;
  return level * sinf(phase) + gaussian(noise) * 0.015f;
}

// ---------------------------------------------------------------------------------------- CW decoder
// Timing and code table after WB7FHC's Morse Code Decoder v. 1.1, (c) 2014 Budd Churchward - WB7FHC, MIT license:
//
// Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
// documentation files (the "Software"), to deal in the Software without restriction, including without limitation the
// rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit
// persons to whom the Software is furnished to do so, subject to the following conditions:
// The above copyright notice and this permission notice shall be included in all copies or substantial portions of
// the Software. THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED.

// Indexed by the code; '#' is a copy error
static const char CW_SET[] = "##TEMNAIOGKDWRUS##QZYCXBJP#L#FVH09#8###7#####/-61#######2###3#45";

static int lookUp(int code, char (&out)[4], int count) {
  if (code < 64) {
    out[count++] = CW_SET[code];
    return count;
  }
  switch (code) {
    case 71: out[count++] = ':'; break;
    case 76: out[count++] = ','; break;
    case 84: out[count++] = '!'; break;
    case 94: out[count++] = '-'; break;
    case 97: out[count++] = '\''; break;
    case 101: out[count++] = '@'; break;
    case 106: out[count++] = '.'; break;
    case 115: out[count++] = '?'; break;
    case 122: out[count++] = 's'; out[count++] = 'k'; break;
    case 246: out[count++] = '$'; break;
    default: out[count++] = '#'; break;
  }
  return count;
}

CwDecoder::CwDecoder(float toneHz) { setTone(toneHz); }

void CwDecoder::setTone(float toneHz) {
  coefficient = 2 * cosf(TWO_PI_F * toneHz / DIGI_SAMPLE_RATE);
  peak = 0;  // or it would squelch a weaker signal for seconds
}

int cwToneClamp(int hz, int spanHz) {
  int top = spanHz - 50 < CW_TONE_MAX_HZ ? spanHz - 50 : CW_TONE_MAX_HZ;
  return hz > top ? top : hz < CW_TONE_MIN_HZ ? CW_TONE_MIN_HZ : hz;
}

int cwToneTurn(int chosen, int detents, int spanHz) {
  int shown = cwToneClamp(chosen, spanHz), next = cwToneClamp(shown + detents * CW_TONE_STEP_HZ, spanHz);
  return next == shown ? chosen : next;
}

int CwDecoder::feed(const float *samples, char (&out)[4]) {
  // Goertzel over this step and the one before: 10 ms, 100 Hz wide
  float s1 = 0, s2 = 0;
  for (int i = 0; i < 2 * STEP; i++) {
    float s0 = (i < STEP ? previous[i] : samples[i - STEP]) + coefficient * s1 - s2;
    s2 = s1;
    s1 = s0;
  }
  memcpy(previous, samples, sizeof(previous));
  float magnitude = sqrtf(fmaxf(s1 * s1 + s2 * s2 - coefficient * s1 * s2, 0)) / STEP;

  peak = magnitude > peak ? magnitude : peak * 0.999f;
  // floor: the mean of the noise between the marks; anything far above it barely moves it
  floor = floor ? floor + (magnitude - floor) * (magnitude < 3 * floor ? 0.02f : 0.0005f) : magnitude;
  bool isSignal = peak > 6 * floor && peak > 0.005f;  // squelch: nothing but noise is not a tone
  bool isTone = isSignal && magnitude > floor + (peak - floor) * (isDown ? 0.35f : 0.5f);

  int count = 0;
  float dit = averageDah * 2 / 3;  // the threshold between dits and dahs
  run += 5;
  if (isTone != isDown) {
    if (++agree < 2) return 0;  // 10 ms of it
    agree = 0;
    if (isDown) {
      int downMs = run - 10;
      if (downMs >= dit / 3 && code < 256) {  // shorter is a click
        code <<= 1;
        if (downMs < dit) {
          code |= 1;
          if (downMs * 4 < averageDah) averageDah = (averageDah + downMs * 3) / 2;  // much faster sender
        } else {
          averageDah = (downMs + averageDah) / 2;
        }
        averageDah = fminf(fmaxf(averageDah, 60), 720);  // 60 to 5 WPM
      }
    }
    isDown = isTone;
    run = 10;
    return 0;
  }
  agree = 0;
  if (!isDown) {
    if (code > 1 && run > dit) {
      count = lookUp(code, out, count);
      code = 1;
      isSpaceDue = true;
    }
    if (isSpaceDue && run > averageDah * 1.6f) {
      out[count++] = ' ';
      isSpaceDue = false;
    }
  }
  return count;
}
