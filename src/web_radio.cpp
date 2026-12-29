// The control side of the web page: carries out a WebRequest on loopTask, the owner of the radio and the EEPROM.

#include <atomic>
#include "state.h"
#include "web_radio.h"
#include "chip_settings.h"
#include "control.h"
#include "input.h"
#include "radio.h"
#include "storage.h"
#include "ui_buttons.h"
#include "ui_scan.h"

static_assert(WEB_SLOTS == sizeof(g_memoryBank) / sizeof(MemorySlot), "web and memory bank sizes differ");
static_assert(WEB_NAME == sizeof(MemorySlot::label) - 1, "web and memory name sizes differ");
static_assert(CS_COUNT <= WEB_CHIP_MAX, "raise WEB_CHIP_MAX");
static_assert(WEB_FM == MODE_FM and WEB_LSB == MODE_LSB and WEB_USB == MODE_USB and WEB_AM == MODE_AM, "mode ids differ");

const uint32_t WAIT_MS = 3000;

enum Phase { PHASE_IDLE, PHASE_PENDING, PHASE_RUNNING };
static std::atomic<int> phase{PHASE_IDLE};
static WebRequest *pending;
static SemaphoreHandle_t done;

//=======================================================================================
bool webSubmit(WebRequest &request) {
  //=======================================================================================
  if (!done) done = xSemaphoreCreateBinary();
  request.error = nullptr;
  pending = &request;
  phase = PHASE_PENDING;
  if (xSemaphoreTake(done, pdMS_TO_TICKS(WAIT_MS))) return true;
  int expected = PHASE_PENDING;
  if (phase.compare_exchange_strong(expected, PHASE_IDLE)) return false;  // withdrawn
  xSemaphoreTake(done, portMAX_DELAY);                              // already running
  return true;
}

static bool isChange(WebOp op) { return op != WEB_STATE and op != WEB_STATIONS; }

bool webHasChange() { return phase == PHASE_PENDING and isChange(pending->op); }

//=======================================================================================
// Back to a main page with no adjustment active, as the BACK keys would, so a change from the web is what shows.
static void leaveSubScreens() {
  //=======================================================================================
  if (g_isScanShown) closeScanScreen();
  bool isFromMain = g_isHamBandListShown or g_isBandListShown or g_isModeListShown or g_isBandwidthListShown or
                    g_isStepListShown or g_isKeypadShown;
  g_isHamBandListShown = g_isBandListShown = g_isModeListShown = g_isBandwidthListShown = false;
  g_isStepListShown = g_isKeypadShown = false;
  bool isFromSecond = g_isSetupShown or g_isMemoryScreenShown;
  g_isSetupShown = g_isMemoryScreenShown = g_isMemoryEditActive = g_isMemoryDeletePending = false;
  g_selectedSetting = -1;
  g_isBfoActive = g_isFmPresetModeActive = g_isRecallTapPending = false;
  g_isVolumeAdjustActive = g_isAttenuatorAdjustActive = g_isBrightnessAdjustActive = false;
  g_isSquelchAdjustActive = g_isSquelchButtonActive = false;
  if (isFromMain) showMainPage();
  if (isFromSecond) showSecondPage();
}

//=======================================================================================
static bool isInBand(int band, int32_t kHz) {
  //=======================================================================================
  int32_t unit = band == 0 ? 10 : 1;
  return kHz >= g_bands[band].minimumFreq * unit and kHz <= g_bands[band].maximumFreq * unit;
}

//=======================================================================================
static const char *tune(const WebCommand &command) {
  //=======================================================================================
  int32_t hz = command.value, kHz = (hz + 500) / 1000;
  int band = command.band;
  if (band < 0 and isInBand(g_bandIndex, kHz)) band = g_bandIndex;
  if (band < 0)
    for (int i = 0; i <= LAST_BAND_INDEX and band < 0; i++)
      if (isInBand(i, kHz)) band = i;
  if (band < 0 or !isInBand(band, kHz)) return "frequency is outside the band";
  int mode = command.mode >= 0 ? command.mode : band == g_bandIndex ? g_currentMode : g_bands[band].preferredMode;
  if (band == 0) mode = MODE_FM;
  else if (mode == MODE_FM) mode = MODE_AM;
  if (mode == MODE_CW) mode = MODE_USB;
  leaveSubScreens();
  recallStation(band, mode, band == 0 ? (kHz + 5) / 10 : kHz);
  if (mode == MODE_LSB or mode == MODE_USB) {  // the Hz below the tuned kHz are the dial offset
    g_bfoHz = g_bfoTuneOffsetHz = kHz * 1000 - hz + (g_isCwShiftActive ? 700 : 0);
    g_bands[g_bandIndex].lastBfoHz = g_bfoHz;
    g_si4735.setSSBBfo(g_bfoHz + g_manualBfoHz);
  }
  applyAgcMode();
  return nullptr;
}

//=======================================================================================
// The choices the STEP list offers in this band and mode; SSB: the tuning digit.
static int stepChoices(uint16_t (&steps)[WEB_CHOICES]) {
  //=======================================================================================
  int count = 0;
  auto add = [&](std::initializer_list<uint16_t> list) { for (uint16_t step : list) steps[count++] = step; };
  if (isSsbMode(g_currentMode)) add({1000, 100, 10});
  else if (g_currentMode == MODE_FM) add({1, 10});
  else add({1, 5, 9, 10});
  return count;
}

static uint16_t currentStepChoice() {
  if (isSsbMode(g_currentMode)) return g_bfoTuneStepHz;
  if (g_currentMode == MODE_FM) return g_fmStep10KHz;
  uint8_t type = g_bands[g_bandIndex].bandType;
  return (type == MW_BAND_TYPE or type == LW_BAND_TYPE) ? g_mwStepKHz : g_swStepKHz;
}

static const char *const *bandwidthChoices(int &count) {
  count = g_currentMode == MODE_FM ? 5 : g_currentMode == MODE_AM ? 7 : 6;
  return g_currentMode == MODE_FM ? fmBandwidthLabels : g_currentMode == MODE_AM ? amBandwidthLabels : ssbBandwidthLabels;
}

//=======================================================================================
static const char *runCommand(const WebCommand &command) {
  //=======================================================================================
  int value = command.value;
  switch (command.type) {
    case CMD_TUNE: return tune(command);
    case CMD_NUDGE: // one detent of the knob
      leaveSubScreens();
      g_encoderBoost = 0; // none left by turns the locked panel dropped
      g_encoderSteps = value;
      handleEncoderRotation();
      return nullptr;
    case CMD_BAND:
      leaveSubScreens();
      selectBandMode(value, value == g_bandIndex ? g_currentMode : g_bands[value].preferredMode);
      if (g_bandIndex == 0 and g_attenuatorIndex > g_maxAttenuatorIndexFm) g_attenuatorIndex = g_maxAttenuatorIndexFm;
      refreshFrequency();
      return nullptr;
    case CMD_MODE:
      if (g_currentMode == MODE_FM) return "FM has no other mode";
      leaveSubScreens();
      setMode(value);
      refreshFrequency();
      return nullptr;
    case CMD_STEP: {
      uint16_t steps[WEB_CHOICES];
      int count = stepChoices(steps), i = 0;
      while (i < count and steps[i] != value) i++;
      if (i == count) return "no such step here";
      leaveSubScreens();
      if (isSsbMode(g_currentMode)) {
        g_bfoTuneStepHz = value;
        g_bfoTuneDigitIndex = i;
      } else {
        setTuneStep(value);
      }
      return nullptr;
    }
    case CMD_BANDWIDTH: {
      int count;
      bandwidthChoices(count);
      if (value >= count) return "no such filter here";
      leaveSubScreens();
      if (g_currentMode == MODE_AM) g_amBandwidthIndex = value;
      else if (g_currentMode == MODE_FM) g_fmBandwidthIndex = value;
      else g_ssbBandwidthIndex = value;
      applyBand();
      refreshFrequency();
      return nullptr;
    }
    case CMD_VOLUME:
      g_volume = value;
      applyVolume();
      return nullptr;
    case CMD_MUTE:
      g_isMuted = value;
      g_si4735.setAudioMute(g_isMuted);
      return nullptr;
    case CMD_AGC:
      leaveSubScreens();
      g_agcMode = value;
      applyAgcMode();
      return nullptr;
    case CMD_ATTENUATOR:
      leaveSubScreens();
      g_attenuatorIndex = value;
      applyAttenuator(); // clamps to the mode's maximum and sets manual gain
      return nullptr;
    case CMD_SEEK:
      if (isSsbMode(g_currentMode)) return "no seek in SSB";
      leaveSubScreens();
      return nullptr; // runs after the reply: it can take a while
    case CMD_STOP: return nullptr; // its arrival stopped the seek
  }
  return "unknown command";
}

//=======================================================================================
static void fillState(WebRadioState &s) {
  //=======================================================================================
  int32_t unit = g_currentMode == MODE_FM ? 10000 : 1000;
  s = WebRadioState();
  s.hz = uint32_t(g_currentFrequency) * unit;
  if (isSsbMode(g_currentMode)) s.hz -= g_bands[g_bandIndex].lastBfoHz - (g_isCwShiftActive ? 700 : 0);
  s.band = g_bandIndex;
  s.mode = g_currentMode;
  s.isCw = g_currentMode == MODE_USB and g_isCwShiftActive;
  s.volume = g_volume;
  s.isMuted = g_isMuted;
  s.agcMode = g_agcMode;
  s.attenuator = g_agcMode ? g_attenuatorIndex : 0;  // AGC off applies 0; the index stays stored
  s.attenuatorMax = g_currentMode == MODE_FM ? g_maxAttenuatorIndexFm : g_maxAttenuatorIndexAm;
  s.rssi = g_latestRssi;
  s.snr = g_latestSnr;
  s.isStereo = g_currentMode == MODE_FM and g_isStereo and !chipOption(CS_MONO);
  s.isDemo = g_si4735.isDemo;
  s.isSeeking = g_seek != SEEK_NONE;
  s.step = currentStepChoice();
  s.stepCount = stepChoices(s.steps);
  int count;
  s.bandwidths = bandwidthChoices(count);
  s.bandwidthCount = count;
  s.bandwidth = g_currentMode == MODE_AM ? g_amBandwidthIndex : g_currentMode == MODE_FM ? g_fmBandwidthIndex : g_ssbBandwidthIndex;
  if (g_currentMode == MODE_FM) {
    strlcpy(s.rdsName, g_rdsStationName, sizeof(s.rdsName));
    strlcpy(s.rdsText, g_rdsMessage, sizeof(s.rdsText));
  }
}

//=======================================================================================
static void fillBank(WebStation (&bank)[WEB_SLOTS]) {
  //=======================================================================================
  for (int i = 0; i < WEB_SLOTS; i++) {
    const MemorySlot &slot = g_memoryBank[i];
    WebStation &station = bank[i];
    station = WebStation();
    if (slot.freq < 153 or slot.freq > 30000) continue; // empty, as on the memory screen
    station.freq = slot.freq;
    station.band = slot.band & 0x1F;
    station.mode = slot.band / 32;
    if (station.band == 0) station.mode = MODE_FM;
    else if (station.mode == MODE_FM) station.mode = MODE_AM;
    else if (station.mode == MODE_CW) station.mode = MODE_USB;
    for (int c = 0; c < WEB_NAME and slot.label[c]; c++) station.name[c] = slot.label[c] >= 32 and slot.label[c] <= 126 ? slot.label[c] : ' ';
    for (int c = int(strlen(station.name)) - 1; c >= 0 and station.name[c] == ' '; c--) station.name[c] = 0;
  }
}

static void storeSlot(int i, const WebStation &station) {
  MemorySlot &slot = g_memoryBank[i];
  slot.freq = station.freq;
  slot.band = station.freq ? station.band + station.mode * 32 : 0;
  snprintf(slot.label, sizeof(slot.label), "%-20s", station.name); // space padded, as the radio stores it
}

static const char *saveBank() {
  g_isMemoryEditActive = g_isMemoryDeletePending = false; // the entry under an edit may have changed
  if (!g_isPresetBankShown) { // the presets may list memories
    loadPresets();
    sortPresets();
  }
  return saveMemoryBank() ? nullptr : "could not write the EEPROM";
}

//=======================================================================================
static void fillSettings(WebSettings &s) {
  //=======================================================================================
  saveSettings(); // g_settings now holds the live values
  const StoredSettings &g = g_settings;
  s = WebSettings();
  s.band = g.bandIndex;
  s.mode = g.bandIndex == 0 ? MODE_FM : g.currentMode == MODE_CW ? MODE_USB : g.currentMode == MODE_FM ? MODE_AM : g.currentMode;
  s.freq = g.frequency;
  s.ssbBandwidth = g.ssbBandwidthIndex;
  s.amBandwidth = g.amBandwidthIndex;
  s.fmBandwidth = g.fmBandwidthIndex;
  s.mwStep = g.mwStepKHz;
  s.swStep = g.swStepKHz;
  s.fmStep = g.fmStep10KHz;
  s.bfoHz = constrain(g.bfoHz, -16700, 16700);
  s.manualBfoHz = constrain(g.manualBfoHz, -999, 999);
  s.agcMode = min<int>(g.agcMode, 2);
  s.volume = g.volume;
  s.manualBfoStep = g.manualBfoStepHz == 1 or g.manualBfoStepHz == 10 ? g.manualBfoStepHz : 25;
  s.isRdsEnabled = g.isRdsEnabled;
  s.backlight = g.backlightDuty;
  s.attenuator = g.attenuatorIndex;
  s.preset = g.presetIndex;
  s.saverMinutes = constrain(g.saverTimeoutMin, 1, 60);
  s.scanScale = g.scanScaleCode;
  s.squelch = constrain(g.squelchThreshold, 0, int(g_maxSquelchThreshold));
  uint16_t mask = 0;
  for (const WebOption &option : WEB_OPTIONS) mask |= 1u << option.bit;
  s.options = g.optionFlags & mask;
  const int *bfo = &g.bfoLwHz; // bfoLwHz..bfoSwHz: one int per band from 1
  for (int i = 0; i < WEB_BAND_BFOS; i++) s.bandBfo[i] = constrain(bfo[i], -999, 999);
  s.chipCount = CS_COUNT;
  for (int i = 0; i < CS_COUNT; i++) s.chip[i] = g_chip.value[i];
}
static_assert(offsetof(StoredSettings, bfoSwHz) - offsetof(StoredSettings, bfoLwHz) == (WEB_BAND_BFOS - 1) * sizeof(int),
              "the band BFOs are read as an array");

//=======================================================================================
// Writes the imported settings to the EEPROM. They take effect at the boot that follows, which checks them again.
static const char *storeSettings(const WebSettings &s) {
  //=======================================================================================
  for (int i = 0; i < s.chipCount and i < CS_COUNT; i++)
    if (!isChipValueValid(i, s.chip[i])) return "bad chip option"; // before anything is written
  StoredSettings &g = g_settings;
  g.bandIndex = s.band;
  g.frequency = s.freq;
  g.currentMode = s.mode;
  g.ssbBandwidthIndex = s.ssbBandwidth;
  g.amBandwidthIndex = s.amBandwidth;
  g.fmBandwidthIndex = s.fmBandwidth;
  g.mwStepKHz = s.mwStep;
  g.swStepKHz = s.swStep;
  g.fmStep10KHz = s.fmStep;
  g.bfoHz = s.bfoHz;
  g.manualBfoHz = s.manualBfoHz;
  g.agcMode = s.agcMode;
  g.volume = s.volume;
  g.manualBfoStepHz = s.manualBfoStep;
  g.isRdsEnabled = s.isRdsEnabled;
  g.backlightDuty = s.backlight;
  g.attenuatorIndex = s.attenuator;
  g.presetIndex = s.preset;
  g.saverTimeoutMin = s.saverMinutes;
  g.scanScaleCode = s.scanScale;
  g.squelchThreshold = s.squelch;
  uint16_t mask = 0;
  for (const WebOption &option : WEB_OPTIONS) mask |= 1u << option.bit;
  g.optionFlags = (g.optionFlags & 1) | (s.options & mask); // never "load default memories"
  int *bfo = &g.bfoLwHz;
  for (int i = 0; i < WEB_BAND_BFOS; i++) bfo[i] = s.bandBfo[i];
  for (int i = 0; i < CS_COUNT; i++) g_chip.value[i] = i < s.chipCount ? s.chip[i] : 0;
  storeChipSettings();
  return saveConfig() ? nullptr : "could not write the EEPROM"; // one commit for both blocks
}

//=======================================================================================
void webPoll(WebPoll how) {
  //=======================================================================================
  if (phase != PHASE_PENDING) return;
  if (how == WEB_DEFER and isChange(pending->op)) return;
  int expected = PHASE_PENDING;
  if (!phase.compare_exchange_strong(expected, PHASE_RUNNING)) return;
  WebRequest &r = *pending;
  bool isRefused = how == WEB_REFUSE and isChange(r.op);
  int seekDirection = 0;
  bool shouldReboot = false;
  if (isRefused) r.error = "the radio is busy";
  else switch (r.op) {
    case WEB_STATE: fillState(r.state); break;
    case WEB_STATIONS: fillBank(r.bank); break;
    case WEB_SETTINGS: fillSettings(r.settings); break;
    case WEB_COMMAND:
      r.error = runCommand(r.command);
      if (!r.error and r.command.type == CMD_SEEK) seekDirection = r.command.value;
      break;
    case WEB_STATION_EDIT:
      storeSlot(r.slot, r.station);
      r.error = saveBank();
      break;
    case WEB_STATIONS_IMPORT: // parsed and checked as a whole: all or nothing
      for (int i = 0; i < WEB_SLOTS; i++) storeSlot(i, r.bank[i]);
      r.error = saveBank();
      break;
    case WEB_SETTINGS_IMPORT:
      r.error = storeSettings(r.settings);
      shouldReboot = !r.error;
      break;
  }
  bool isActivity = !isRefused and isChange(r.op) and r.op != WEB_SETTINGS;
  if (isActivity) g_lastActivityMs = millis();
  phase = PHASE_IDLE;
  xSemaphoreGive(done); // r belongs to the network side again
  if (shouldReboot) { // no saveSettings() from here on: it would write the old values back
    g_dialog = DIALOG_REBOOTING;
    publishShown();
    delay(500); // lets the reply leave
    ESP.restart();
  }
  if (isActivity) publish(); // before the next touch is read
  if (seekDirection) seekStationAndTune(seekDirection > 0 ? SEEK_UP : SEEK_DOWN, g_isSeekAm1KHz);
}
