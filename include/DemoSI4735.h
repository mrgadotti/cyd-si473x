// SI4735 that simulates the radio when no chip answers, so the UI can run without one.
// The library loops forever on a missing chip, so every method the sketch calls that uses I2C
// is shadowed here. Shadowed methods are not virtual: add new ones here before using them.
#pragma once

#include <SI4735.h>
#include "tuning.h"

// Methods with no demo state: forwarded to the chip, ignored in demo mode.
#define DEMO_FORWARD(name) \
  template <class... A> void name(A... a) { if (!isDemo) SI4735::name(a...); }

class DemoSI4735 : public SI4735 {
 public:
  bool isDemo = false;

  int16_t getDeviceI2CAddress(uint8_t pin) {
    int16_t address = SI4735::getDeviceI2CAddress(pin);
    isDemo = (address == 0);
    return address;
  }

  DEMO_FORWARD(setAudioMute)
  DEMO_FORWARD(setBandwidth)
  DEMO_FORWARD(setFmBandwidth)
  DEMO_FORWARD(setFMDeEmphasis)
  DEMO_FORWARD(setGpio)
  DEMO_FORWARD(setGpioCtl)
  DEMO_FORWARD(setRdsConfig)
  DEMO_FORWARD(setRefClock)
  DEMO_FORWARD(setRefClockPrescaler)
  DEMO_FORWARD(setSBBSidebandCutoffFilter)
  DEMO_FORWARD(setSeekAmLimits)
  DEMO_FORWARD(setSeekAmSpacing)
  DEMO_FORWARD(setSeekAmRssiThreshold)
  DEMO_FORWARD(setSeekAmSrnThreshold)
  DEMO_FORWARD(setSeekFmLimits)
  DEMO_FORWARD(setSeekFmSpacing)
  DEMO_FORWARD(setSeekFmRssiThreshold)
  DEMO_FORWARD(setSeekFmSrnThreshold)
  DEMO_FORWARD(setSSBAudioBandwidth)
  DEMO_FORWARD(setSSBAutomaticVolumeControl)
  DEMO_FORWARD(setSSBAvcDivider)
  DEMO_FORWARD(setSSBBfo)
  DEMO_FORWARD(setSSBConfig)
  DEMO_FORWARD(setSSBDspAfc)
  DEMO_FORWARD(setSsbSoftMuteMaxAttenuation)
  DEMO_FORWARD(setAmSoftMuteMaxAttenuation)
  DEMO_FORWARD(setAMSoftMuteSnrThreshold)
  DEMO_FORWARD(setAvcAmMaxGain)
  DEMO_FORWARD(setFmSoftMuteMaxAttenuation)
  DEMO_FORWARD(setFmBlendRssiStereoThreshold)
  DEMO_FORWARD(setFmBLendRssiMonoThreshold)
  DEMO_FORWARD(setTuneFrequencyAntennaCapacitor)
  DEMO_FORWARD(setI2CFastMode)
  DEMO_FORWARD(setI2CFastModeCustom)
  DEMO_FORWARD(setI2CStandardMode)
  DEMO_FORWARD(patchPowerUp)

  template <class... A> bool downloadPatch(A... a) { return isDemo ? true : SI4735::downloadPatch(a...); }

  si47x_firmware_query_library queryLibraryId() {
    if (isDemo) return si47x_firmware_query_library();
    return SI4735::queryLibraryId();
  }

  void setup(uint8_t pin, uint8_t function) {
    if (!isDemo) SI4735::setup(pin, function);
    else setDemoMode(function);
  }
  void setup(uint8_t pin, uint8_t ctsIntEnable, uint8_t function, uint8_t audioMode = SI473X_ANALOG_AUDIO,
             uint8_t clockType = XOSCEN_CRYSTAL, uint8_t gpo2Enable = 0) {
    if (!isDemo) SI4735::setup(pin, ctsIntEnable, function, audioMode, clockType, gpo2Enable);
    else setDemoMode(function);
  }

  void setFM() {
    if (!isDemo) SI4735::setFM();
    else setDemoMode(POWER_UP_FM);
  }
  void setAM() {
    if (!isDemo) SI4735::setAM();
    else setDemoMode(POWER_UP_AM);
  }
  void setSSB(uint8_t usblsb) {
    if (!isDemo) { SI4735::setSSB(usblsb); return; }
    setDemoMode(POWER_UP_AM);
    currentSsbStatus = usblsb;
    lastMode = SSB_CURRENT_MODE;
  }
  void setFM(uint16_t from, uint16_t to, uint16_t initial, uint16_t step) {
    if (!isDemo) { SI4735::setFM(from, to, initial, step); return; }
    setFM();
    setDemoBand(from, to, initial, step);
  }
  void setAM(uint16_t from, uint16_t to, uint16_t initial, uint16_t step) {
    if (!isDemo) { SI4735::setAM(from, to, initial, step); return; }
    setAM();
    setDemoBand(from, to, initial, step);
  }
  void setSSB(uint16_t from, uint16_t to, uint16_t initial, uint16_t step, uint8_t usblsb) {
    if (!isDemo) { SI4735::setSSB(from, to, initial, step, usblsb); return; }
    setSSB(usblsb);
    setDemoBand(from, to, initial, step);
  }

  void setFrequency(uint16_t frequency) {
    if (!isDemo) SI4735::setFrequency(frequency);
    else currentWorkFrequency = frequency;
  }
  uint16_t getFrequency() {
    return isDemo ? currentWorkFrequency : SI4735::getFrequency();
  }
  void frequencyUp() {
    if (!isDemo) SI4735::frequencyUp();
    else if (currentWorkFrequency >= currentMaximumFrequency) currentWorkFrequency = currentMinimumFrequency;
    else currentWorkFrequency += currentStep;
  }
  void frequencyDown() {
    if (!isDemo) SI4735::frequencyDown();
    else if (currentWorkFrequency <= currentMinimumFrequency) currentWorkFrequency = currentMaximumFrequency;
    else currentWorkFrequency -= currentStep;
  }

  // Same result as `steps` calls of frequencyUp() (negative: frequencyDown()), with a single tune.
  void stepFrequency(int steps) {
    setFrequency(steppedFrequency(currentWorkFrequency, steps, currentStep, currentMinimumFrequency, currentMaximumFrequency));
  }

  void setVolume(uint8_t value) {
    if (!isDemo) SI4735::setVolume(value);
    else volume = value;
  }

  void setAutomaticGainControl(uint8_t disable, uint8_t index) {
    if (!isDemo) { SI4735::setAutomaticGainControl(disable, index); return; }
    currentAgcStatus.refined.AGCDIS = disable;
    currentAgcStatus.refined.AGCIDX = index;
  }
  void getAutomaticGainControl() {
    if (!isDemo) SI4735::getAutomaticGainControl();
  }

  template <class... A> void getCurrentReceivedSignalQuality(A... a) {
    if (!isDemo) { SI4735::getCurrentReceivedSignalQuality(a...); return; }
    int rssi = 45 - getPeakDistance() + (int)random(-2, 3);
    currentRqsStatus.resp.RSSI = rssi;
    currentRqsStatus.resp.SNR = rssi / 2;
    currentRqsStatus.resp.PILOT = currentTune == FM_TUNE_FREQ && getPeakDistance() <= 3;
  }

  void seekStationProgress(void (*showFunc)(uint16_t), uint8_t upDown) {
    if (!isDemo) SI4735::seekStationProgress(showFunc, upDown);
    else runDemoSeek(showFunc, nullptr, upDown);
  }
  void seekStationProgress(void (*showFunc)(uint16_t), bool (*stopSeeking)(), uint8_t upDown) {
    if (!isDemo) SI4735::seekStationProgress(showFunc, stopSeeking, upDown);
    else runDemoSeek(showFunc, stopSeeking, upDown);
  }

  template <class... A> void getRdsStatus(A... a) {
    if (!isDemo) { SI4735::getRdsStatus(a...); return; }
    currentRdsStatus.resp.RDSRECV = 1;
    currentRdsStatus.resp.RDSSYNC = 1;
    currentRdsStatus.resp.RDSSYNCFOUND = 1;
  }
  char *getRdsText0A() {
    return isDemo ? strcpy(rds_buffer0A, "DEMO") : SI4735::getRdsText0A();
  }
  char *getRdsText2A() {
    return isDemo ? strcpy(rds_buffer2A, "Si473x not detected - demo data") : SI4735::getRdsText2A();
  }
  char *getRdsTime() {
    if (!isDemo) return SI4735::getRdsTime();
    // Rebuilt on every call because the sketch edits the buffer in place.
    unsigned minutes = millis() / 60000;
    snprintf(rds_time, sizeof(rds_time), "%02u:%02u +00:00", (12 + minutes / 60) % 24, minutes % 60);
    return rds_time;
  }
  // The library's getRdsPI() returns only the low byte of block A: the PI code has its high byte there too
  uint16_t getRdsPiCode() {
    return getRdsNewBlockA() ? uint16_t(currentRdsStatus.resp.BLOCKAH << 8 | currentRdsStatus.resp.BLOCKAL) : 0;
  }

 private:
  void setDemoMode(uint8_t function) {
    bool fm = function == POWER_UP_FM;
    currentTune = fm ? FM_TUNE_FREQ : AM_TUNE_FREQ;
    lastMode = fm ? FM_CURRENT_MODE : AM_CURRENT_MODE;
    currentSsbStatus = 0;
  }
  void setDemoBand(uint16_t from, uint16_t to, uint16_t initial, uint16_t step) {
    currentMinimumFrequency = from;
    currentMaximumFrequency = to;
    currentStep = step;
    currentWorkFrequency = (initial < from || initial > to) ? from : initial;
  }
  // Fake stations every 40 frequency units (400 kHz on FM, 40 kHz on AM); 89.30 MHz is one.
  int getPeakDistance() { return abs(currentWorkFrequency % 40 - 10); }

  void runDemoSeek(void (*showFunc)(uint16_t), bool (*stopSeeking)(), uint8_t upDown) {
    uint16_t step = currentTune == FM_TUNE_FREQ ? 10 : 1;
    for (int i = 0; i < 500; i++) {  // bounded, so it always ends
      if (upDown == SEEK_UP)
        currentWorkFrequency = currentWorkFrequency >= currentMaximumFrequency ? currentMinimumFrequency : currentWorkFrequency + step;
      else
        currentWorkFrequency = currentWorkFrequency <= currentMinimumFrequency ? currentMaximumFrequency : currentWorkFrequency - step;
      if (showFunc) showFunc(currentWorkFrequency);
      delay(30);
      if (getPeakDistance() <= step / 2 || (stopSeeking && stopSeeking())) return;
    }
  }
};

#undef DEMO_FORWARD
