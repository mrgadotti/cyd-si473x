#include "digi.h"

#include <atomic>
#include <esp_adc/adc_continuous.h>
#include <sys/time.h>
#include "config.h"
extern "C" {
#include "fft.h"
}
#include "net.h"
#include "netclock.h"

DigiShared g_digi;

namespace {

const uint32_t STACK_BYTES = 14 * 1024;  // monitor_process() alone keeps 7.7 kB of FFT buffers on it
const int ADC_RATE = 24000;              // the DMA driver takes 20 kHz or more
#ifdef BOARD_ORIGINAL
const int ADC_CHANNELS = 2;              // the audio and the encoder switch, which is on ADC1 too
#else
const int ADC_CHANNELS = 1;
#endif
const int CHUNK = 96;                    // samples of one read: 16 ms
const int CW_FFT = 512;
static_assert(ADC_RATE == Decimator::FACTOR * DIGI_SAMPLE_RATE, "the filter is made for this ratio");

SemaphoreHandle_t mutex, done;
std::atomic<bool> isStopping;
std::atomic<uint8_t> status, wpm;
std::atomic<int> cwTone{700};
std::atomic<bool> isKeyDown;
bool isRunning;
DigiMode mode;
bool isDemo;
int spanHz;

// ---------------------------------------------------------------------------------------- time

// Microseconds of UTC; without a clock, since the start of the demo
int64_t demoStartUs;
int64_t nowUs() {
  if (!clockIsSet()) return esp_timer_get_time() - demoStartUs;
  timeval now;
  gettimeofday(&now, nullptr);
  return now.tv_sec * 1000000LL + now.tv_usec;
}

// ---------------------------------------------------------------------------------------- audio

// The receiver audio, or in demo mode the generated signals, paced like it
class Audio {
public:
  bool open() {
    if (isDemo) {
      cursorUs = nowUs();
      return true;
    }
#ifdef BOARD_ORIGINAL
    g_sampledSwitch = 4095;  // from here on isEncoderPressed() must not use analogRead()
#endif
    adc_continuous_handle_cfg_t handleConfig = {};
    handleConfig.max_store_buf_size = 8192;
    handleConfig.conv_frame_size = 512;
    if (adc_continuous_new_handle(&handleConfig, &adc) != ESP_OK) return false;
    adc_digi_pattern_config_t pattern[] = {
        {ADC_ATTEN_DB_12, ADC_CHANNEL_7 /* GPIO35 */, ADC_UNIT_1, SOC_ADC_DIGI_MAX_BITWIDTH},
        {ADC_ATTEN_DB_12, ADC_CHANNEL_5 /* GPIO33 */, ADC_UNIT_1, SOC_ADC_DIGI_MAX_BITWIDTH},
    };
    adc_continuous_config_t config = {};
    config.pattern_num = ADC_CHANNELS;
    config.adc_pattern = pattern;
    config.sample_freq_hz = ADC_RATE * ADC_CHANNELS;
    config.conv_mode = ADC_CONV_SINGLE_UNIT_1;
    config.format = ADC_DIGI_OUTPUT_FORMAT_TYPE1;
    static_assert(PIN_AUDIO_ADC == 35, "the ADC channel is GPIO35's");
    return adc_continuous_config(adc, &config) == ESP_OK && adc_continuous_start(adc) == ESP_OK;
  }

  void close() {
#ifdef BOARD_ORIGINAL
    if (!adc) g_sampledSwitch = -1;
#endif
    if (!adc) return;
    adc_continuous_stop(adc);
    adc_continuous_deinit(adc);
    adc = nullptr;
#ifdef BOARD_ORIGINAL
    g_sampledSwitch = -1;
#endif
  }

  // What piled up while nobody read is of no use
  void flush() {
    if (isDemo) cursorUs = nowUs();
    else {
      uint32_t bytes;
      for (int i = 0; i < 64 && adc_continuous_read(adc, raw, sizeof(raw), &bytes, 0) == ESP_OK; i++) {}
    }
    have = used = 0;
  }

  // count samples at DIGI_SAMPLE_RATE in -1..1; false when stopping or the input is dead
  bool read(float *out, int count) {
    if (isDemo) return generate(out, count);
    for (int i = 0; i < count;) {
      if (used == have) {
        uint32_t bytes = 0;
        if (isStopping) return false;
        if (adc_continuous_read(adc, raw, sizeof(raw), &bytes, 500) != ESP_OK) return false;
        have = bytes / SOC_ADC_DIGI_RESULT_BYTES;
        used = 0;
      }
      auto *data = reinterpret_cast<adc_digi_output_data_t *>(raw) + used++;
#ifdef BOARD_ORIGINAL
      if (data->type1.channel == ADC_CHANNEL_5) {
        g_sampledSwitch = data->type1.data;
        continue;
      }
#endif
      float value;
      if (!filter.push(data->type1.data, value)) continue;
      value = value / 2048 - 1;
      bias += (value - bias) * 0.001f;  // the input rides on half the supply
      out[i++] = value - bias;
    }
    return !isStopping;
  }

  FtSynth ft;
  CwSynth cw;

private:
  adc_continuous_handle_t adc = nullptr;
  uint8_t raw[512];
  Decimator filter{2048};  // half the supply
  int have = 0, used = 0;
  float bias = 0;
  int64_t cursorUs = 0;
  uint32_t slot = UINT32_MAX;

  bool generate(float *out, int count) {
    int64_t endUs = cursorUs + count * 1000000LL / DIGI_SAMPLE_RATE;
    while (nowUs() < endUs && !isStopping) vTaskDelay(1);
    if (nowUs() - endUs > 1000000) cursorUs = nowUs() - (endUs - cursorUs);  // fell behind, or the clock was set
    int64_t slotUs = mode == DIGI_FT4 ? 7500000 : 15000000;
    for (int i = 0; i < count; i++) {
      if (mode == DIGI_CW) {
        out[i] = cw.sample();
        continue;
      }
      int64_t at = cursorUs + i * 1000000LL / DIGI_SAMPLE_RATE;
      uint32_t now = at / slotUs;
      if (now != slot) {
        slot = now;
        ft.newSlot(mode == DIGI_FT4, slot);
      }
      out[i] = ft.sample((at % slotUs) * DIGI_SAMPLE_RATE / 1000000);
    }
    cursorUs += count * 1000000LL / DIGI_SAMPLE_RATE;
    return !isStopping;
  }
};

// ---------------------------------------------------------------------------------------- shared results

// The waterfall and the rings of the results
bool allocateShared() {
  uint8_t *water = static_cast<uint8_t *>(calloc(DIGI_WATER_ROWS, DIGI_WATER_COLS / 2));
  DigiRow *rows = static_cast<DigiRow *>(calloc(DIGI_ROWS, sizeof(DigiRow)));
  char *text = static_cast<char *>(calloc(DIGI_CW_TEXT, 1));
  digiLock();
  g_digi.rows = rows;
  g_digi.text = text;
  g_digi.water = water;
  g_digi.waterCount = 0;
  g_digi.slotPhase = -1;
  digiUnlock();
  return water && rows && text;
}

// magnitudes nullptr: a blank row, for time without audio
void addWaterRow(const uint8_t *magnitudes, int bins, float &floor, int slotPhase = -1) {
  uint8_t levels[DIGI_WATER_COLS] = {}, row[DIGI_WATER_COLS / 2];
  if (magnitudes) digiWaterfallColumns(magnitudes, bins, spanHz, floor, levels);
  for (int i = 0; i < DIGI_WATER_COLS / 2; i++) row[i] = levels[2 * i] | levels[2 * i + 1] << 4;
  digiLock();
  memcpy(g_digi.water + (g_digi.waterCount % DIGI_WATER_ROWS) * sizeof(row), row, sizeof(row));
  g_digi.waterCount++;
  g_digi.slotPhase = slotPhase;
  digiUnlock();
}

// ---------------------------------------------------------------------------------------- FT8 and FT4

// monitor_init() does not check its allocations: try the same ones first
bool fitsInHeap(const monitor_config_t &config) {
  float period = config.protocol == FTX_PROTOCOL_FT4 ? FT4_SYMBOL_PERIOD : FT8_SYMBOL_PERIOD;
  int samples = int(config.sample_rate * period);
  size_t fft = 0;
  kiss_fftr_alloc(samples, 0, nullptr, &fft);
  int bins = int(config.f_max * period) + 1 - int(config.f_min * period);
  int blocks = int((config.protocol == FTX_PROTOCOL_FT4 ? FT4_SLOT_TIME : FT8_SLOT_TIME) / period);
  const size_t sizes[] = {samples * sizeof(float), samples * sizeof(float), fft, size_t(blocks) * bins};
  void *probe[4] = {};
  bool isFitting = true;
  for (int i = 0; i < 4; i++) isFitting &= (probe[i] = malloc(sizes[i])) != nullptr;
  for (void *p : probe) free(p);
  return isFitting;
}

void slotName(char (&text)[7], int64_t startUs) {
  time_t seconds = startUs / 1000000;
  tm utc;
  gmtime_r(&seconds, &utc);
  strftime(text, sizeof(text), "%H%M%S", &utc);
}

void addDecodes(const DigiDecode *decodes, int count, int64_t slotStartUs) {
  char time[7];
  slotName(time, slotStartUs);
  digiLock();
  for (int i = 0; i < count; i++) {
    DigiRow &row = g_digi.rows[g_digi.decodeCount % DIGI_ROWS];
    memcpy(row.time, time, sizeof(row.time));
    row.decode = decodes[i];
    g_digi.decodeCount++;
  }
  digiUnlock();
}

DigiStatus runFt(Audio &audio) {
  bool isFt4 = mode == DIGI_FT4;
  int64_t slotUs = isFt4 ? 7500000 : 15000000;
  int captureBlocks = isFt4 ? FT4_CAPTURE_BLOCKS : FT8_CAPTURE_BLOCKS;
  monitor_config_t config = digiMonitorConfig(isFt4, spanHz);
  if (!fitsInHeap(config)) return DIGI_NO_MEMORY;
  monitor_t monitor;
  monitor_init(&monitor, &config);
  float *frame = static_cast<float *>(malloc(monitor.block_size * sizeof(float)));
  DigiDecode *decodes = static_cast<DigiDecode *>(malloc(sizeof(DigiDecode) * DIGI_MAX_DECODES));
  uint8_t *held = static_cast<uint8_t *>(calloc(monitor.wf.num_bins, 1));  // peak of the frames of a waterfall row
  DigiStatus result = DIGI_NO_MEMORY;
  // only the captured symbols are ever filled: give the rest of the slot back, the grid is the largest buffer
  if (void *grid = realloc(monitor.wf.mag, size_t(captureBlocks) * monitor.wf.block_stride)) {
    monitor.wf.mag = static_cast<uint8_t *>(grid);
    monitor.wf.max_blocks = captureBlocks;
  }
  if (frame && decodes && held && allocateShared()) {
    int64_t rowUs = slotUs / DIGI_SLOT_ROWS, blockUs = monitor.block_size * 1000000LL / DIGI_SAMPLE_RATE;
    DigiRowClock rows;
    result = DIGI_NO_AUDIO;
    float floor = 0;
    int fill = 0;
    bool isCapturing = false;
    bool hasSlots = isDemo || clockIsSet();  // live signals need UTC to find their slots
    int64_t slot = nowUs() / slotUs, captureStartUs = 0;
    status = hasSlots ? DIGI_WAITING : DIGI_NO_CLOCK;
    audio.flush();
    while (!isStopping) {
      if (!audio.read(frame + fill, min(CHUNK, monitor.block_size - fill))) break;
      int64_t now = nowUs() / slotUs;
      if (now != slot && hasSlots) {
        slot = now;
        captureStartUs = slot * slotUs;
        isCapturing = true;
        status = DIGI_RECEIVING;
        monitor_reset(&monitor);
        fill = 0;
        continue;
      }
      fill += min(CHUNK, monitor.block_size - fill);
      if (fill < monitor.block_size) continue;
      fill = 0;
      if (!isCapturing) monitor_reset(&monitor);  // only the waterfall wants it
      monitor_process(&monitor, frame);
      int64_t row = (nowUs() - blockUs / 2) / rowUs;  // of the middle of the frame
      for (int i = 0, over = rows.advance(row, DIGI_WATER_ROWS); i < over; i++) {
        int phase = hasSlots ? (row - over + i) % DIGI_SLOT_ROWS : -1;
        addWaterRow(i ? nullptr : held, monitor.wf.num_bins, floor, phase);
        if (!i) memset(held, 0, monitor.wf.num_bins);
      }
      const uint8_t *magnitudes = monitor.wf.mag + (monitor.wf.num_blocks - 1) * monitor.wf.block_stride;
      for (int i = 0; i < monitor.wf.num_bins; i++) held[i] = max(held[i], magnitudes[i]);
      if (!isCapturing || monitor.wf.num_blocks < captureBlocks) continue;
      status = DIGI_DECODING;
#ifdef BOARD_ORIGINAL
      g_sampledSwitch = 4095;  // nothing samples the switch during the decode: it must not stay pressed
#endif
      uint32_t startMs = millis();
      int count = digiDecode(monitor, *reinterpret_cast<DigiDecode(*)[DIGI_MAX_DECODES]>(decodes));
#ifdef UI_TEST
      g_digiDecodeMs = millis() - startMs;
      g_digiDecodeMaxMs = max(g_digiDecodeMaxMs, g_digiDecodeMs);
      g_digiSlots++;
      g_digiStackFree = uxTaskGetStackHighWaterMark(nullptr);
#endif
      (void)startMs;
      addDecodes(decodes, count, captureStartUs);
      isCapturing = false;
      status = DIGI_WAITING;
      audio.flush();
    }
    if (isStopping) result = DIGI_STARTING;
  }
  free(frame);
  free(decodes);
  free(held);
  monitor_free(&monitor);
  return result;
}

// ---------------------------------------------------------------------------------------- CW

DigiStatus runCw(Audio &audio) {
  const int bins = spanHz * CW_FFT / DIGI_SAMPLE_RATE;  // at most 256: all of them
  float *input = static_cast<float *>(calloc(CW_FFT, sizeof(float)));
  float *output = static_cast<float *>(malloc(CW_FFT * sizeof(float)));
  // fft_init() does not check its own two allocations either
  void *probe = malloc(2 * CW_FFT * sizeof(float) + 64);
  free(probe);
  fft_config_t *fft = input && output && probe ? fft_init(CW_FFT, FFT_REAL, FFT_FORWARD, input, output) : nullptr;
  DigiStatus result = DIGI_NO_MEMORY;
  if (fft && allocateShared()) {
    result = DIGI_NO_AUDIO;
    int tone = digiCwTone();
    CwDecoder decoder(tone);
    float samples[CwDecoder::STEP], recent[CW_FFT] = {}, floor = 0;
    int at = 0;
    status = DIGI_LISTENING;
    audio.flush();
    while (!isStopping && audio.read(samples, CwDecoder::STEP)) {
      char out[4];
      if (tone != digiCwTone()) decoder.setTone(tone = digiCwTone());
      int count = decoder.feed(samples, out);
      isKeyDown = decoder.isKeyDown();
      wpm = decoder.wpm();
      if (count) {
        digiLock();
        for (int i = 0; i < count; i++) g_digi.text[g_digi.textCount++ % DIGI_CW_TEXT] = out[i];
        digiUnlock();
      }
      for (float s : samples) {
        recent[at++] = s;
        if (at < CW_FFT) continue;
        at = 0;
        for (int i = 0; i < CW_FFT; i++) input[i] = recent[i] * (0.5f - 0.5f * cosf(6.2831853f * i / CW_FFT));
        fft_execute(fft);
        uint8_t magnitudes[CW_FFT / 2];
        for (int k = 0; k < bins; k++) {
          float re = output[2 * k], im = k ? output[2 * k + 1] : 0;  // [1] holds the Nyquist bin
          float db = 10 * log10f((re * re + im * im) * (16.0f / CW_FFT / CW_FFT) + 1e-12f);
          magnitudes[k] = constrain(int(2 * db + 240), 0, 255);  // the scale of the FT grid
        }
        addWaterRow(magnitudes, bins, floor);
      }
    }
    if (isStopping) result = DIGI_STARTING;
  }
  if (fft) fft_destroy(fft);
  free(input);
  free(output);
  return result;
}

// ---------------------------------------------------------------------------------------- the task

// The decoder buffers do not fit beside Wi-Fi and the web server: they are off while the screen is open (netSleep(false)
// by whoever leaves it). FT8 and FT4 cannot work without the time, so they first wait for it, for as long as the screen
// is open; SNTP keeps it after the network is gone.
void releaseNetwork() {
  if (!netEnabled()) return;
  char ssid[33];
  netSavedNetwork(ssid);
  if (mode != DIGI_CW && !clockIsSet() && ssid[0]) {
    netSleep(false);  // whatever left it asleep: the time needs the network
    status = DIGI_SYNCING;
    while (!clockIsSet() && !isStopping) delay(100);
  }
  // not when leaving: a toggle would drop the network the next task waits on
  while (!isStopping && !netSleep(true)) delay(20);
}

void digiTask(void *) {
  releaseNetwork();
  demoStartUs = esp_timer_get_time() - (mode == DIGI_FT4 ? 6500000 : 14000000);  // the first slot starts in 1 s
  Audio *audio = isStopping ? nullptr : new (std::nothrow) Audio();  // left during SYNC: Wi-Fi may be on
  DigiStatus result = DIGI_NO_MEMORY;
  if (audio) {
    if (!audio->open()) result = DIGI_NO_AUDIO;
    else result = mode == DIGI_CW ? runCw(*audio) : runFt(*audio);
    audio->close();
    delete audio;
  }
  digiLock();
  free(g_digi.water);
  g_digi.water = nullptr;
  digiUnlock();
  if (!isStopping) status = result;  // shown until the screen is left
  while (!isStopping) delay(20);
  digiLock();  // the display may still be drawing the screen being left: no results before no rings
  g_digi.decodeCount = g_digi.textCount = 0;
  free(g_digi.rows);
  free(g_digi.text);
  g_digi.rows = nullptr;
  g_digi.text = nullptr;
  digiUnlock();
  xSemaphoreGive(done);
  vTaskDelete(nullptr);
}

}  // namespace

#ifdef UI_TEST
uint32_t g_digiDecodeMs, g_digiDecodeMaxMs, g_digiSlots, g_digiStackFree;
#endif

static void createLock() {
  if (!mutex) {
    mutex = xSemaphoreCreateMutex();
    done = xSemaphoreCreateBinary();
    configASSERT(mutex && done);
  }
}

void digiLock() {
  xSemaphoreTake(mutex, portMAX_DELAY);
}

void digiUnlock() { xSemaphoreGive(mutex); }

void digiClear() {
  createLock();
  digiLock();
  g_digi.decodeCount = g_digi.textCount = 0;
  g_digi.generation++;
  digiUnlock();
}

void digiStart(DigiMode newMode, bool demo, int newSpanHz) {
  digiStop();
  digiClear();
  mode = newMode;
  isDemo = demo;
  spanHz = newSpanHz;
  isStopping = false;
  status = DIGI_STARTING;
  wpm = 0;
  isKeyDown = false;
  isRunning = xTaskCreatePinnedToCore(digiTask, "digi", STACK_BYTES, nullptr, 1, nullptr, 0) == pdPASS;
  if (!isRunning) status = DIGI_NO_MEMORY;
}

void digiStop() {
  if (!isRunning) return;
  isStopping = true;
  xSemaphoreTake(done, portMAX_DELAY);
  isRunning = false;
  delay(10);  // the idle task frees the stack
}

DigiStatus digiStatus() { return DigiStatus(status.load()); }
int digiCwWpm() { return wpm; }
void digiTurnCwTone(int detents) { cwTone = cwToneTurn(cwTone, detents, spanHz); }
int digiCwTone() { return cwToneClamp(cwTone, spanHz); }
bool digiCwKey() { return isKeyDown; }
