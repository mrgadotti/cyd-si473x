// The two VFOs, the band stacks and the CB channel grid. The active VFO is the live radio state, saved in the EEPROM
// like every setting; the rest is kept in NVS, as the EEPROM layout is full.
// The behaviour is the FT-710's: its operation manual, pages 35 (A/B) and 66 (band stack).

#include <Preferences.h>
#include "state.h"
#include "control.h"
#include "radio.h"
#include "storage.h"
#include "ui_theme.h"

static const char *const NVS_NAME = "radio";
static Vfo bandStack[64][STACK_BEHIND]; // by band index

// The screens the radio comes back to after a power cycle; any other one comes back to the main page. Stored in NVS.
enum : uint8_t { STORED_MAIN, STORED_NEW, STORED_RSSI, STORED_FM };
static uint8_t storedScreen = STORED_MAIN;

//=======================================================================================
static void store()  {
  //=======================================================================================
  Preferences preferences;
  preferences.begin(NVS_NAME);
  preferences.putBytes("vfo", &g_vfoOther, sizeof(g_vfoOther)); // NVS writes only what changed
  preferences.putBool("isB", g_isVfoB);
  preferences.putBytes("stack", bandStack, (LAST_BAND_INDEX + 1) * sizeof(bandStack[0]));
  preferences.putUChar("cbGrid", g_cbGrid);
  preferences.putBool("cbOn", g_isCbOn);
  preferences.end();
}

//=======================================================================================
Vfo captureVfo()  {
  //=======================================================================================
  bool isSsb = g_currentMode == MODE_LSB or g_currentMode == MODE_USB;
  uint8_t bandwidth = g_currentMode == MODE_AM ? g_amBandwidthIndex : g_currentMode == MODE_FM ? g_fmBandwidthIndex : g_ssbBandwidthIndex;
  // the tune offset without the CW shift; the manual BFO belongs to the band
  int16_t bfoHz = isSsb ? g_bfoHz - (g_isCwShiftActive ? 700 : 0) : 0;
  return {g_bandIndex, g_currentMode, g_bands[g_bandIndex].currentStep, bandwidth, g_si4735.getFrequency(), bfoHz, g_isCwShiftActive};
}

//=======================================================================================
void tuneVfo(const Vfo &vfo)  {
  //=======================================================================================
  if (g_bandIndex != vfo.band or g_currentMode != vfo.mode) switchBand(vfo.band);
  g_currentMode = vfo.mode;
  g_isCwShiftActive = vfo.isCw;
  if (g_isCwShiftActive) g_previousMode = MODE_USB; // lets the mode list undo the shift
  Band &band = g_bands[g_bandIndex];
  band.currentFreq = vfo.frequency;
  g_bfoHz = g_bfoTuneOffsetHz = band.lastBfoHz = vfo.bfoHz + (g_isCwShiftActive ? 700 : 0);
  if ((band.bandType == MW_BAND_TYPE or band.bandType == LW_BAND_TYPE) and g_currentMode == MODE_AM) g_mwStepKHz = vfo.step;
  if (band.bandType == SW_BAND_TYPE and g_currentMode == MODE_AM) g_swStepKHz = vfo.step;
  if (g_currentMode == MODE_FM) g_fmStep10KHz = vfo.step;
  if (g_currentMode == MODE_AM) g_amBandwidthIndex = vfo.bandwidth; else if (g_currentMode == MODE_FM) g_fmBandwidthIndex = vfo.bandwidth; else g_ssbBandwidthIndex = vfo.bandwidth;
  if (g_currentMode == MODE_FM and g_attenuatorIndex > g_maxAttenuatorIndexFm) g_attenuatorIndex = g_previousAttenuatorIndex = g_maxAttenuatorIndexFm;
  applyBand();
  refreshFrequency();
}

//=======================================================================================
static bool isUsable(const Vfo &vfo)  {
  //=======================================================================================
  return vfo.band <= LAST_BAND_INDEX and
         isVfoValid(vfo, vfo.band == 0, g_bands[vfo.band].minimumFreq, g_bands[vfo.band].maximumFreq);
}

//=======================================================================================
void swapVfos()  {
  //=======================================================================================
  Vfo other = captureVfo();
  tuneVfo(g_vfoOther);
  g_vfoOther = other;
  g_isVfoB = !g_isVfoB;
  store();
  saveSettings(); // both VFOs at once: a power cut must not leave the same one twice
}

//=======================================================================================
// The inactive VFO becomes the active one
void copyVfo()  {
  //=======================================================================================
  g_vfoOther = captureVfo();
  store();
}

//=======================================================================================
// The band in use was selected again: its next register
void stepBandStack()  {
  //=======================================================================================
  Vfo next = rotateStack(bandStack[g_bandIndex], captureVfo());
  store();
  if (next.band == g_bandIndex and isUsable(next)) tuneVfo(next);
}

//=======================================================================================
void loadVfos()  {
  //=======================================================================================
  // after the radio is tuned: with nothing valid stored, the other VFO starts as this one
  Preferences preferences;
  preferences.begin(NVS_NAME);
  bool isStored = preferences.getBytes("vfo", &g_vfoOther, sizeof(g_vfoOther)) == sizeof(g_vfoOther);
  g_isVfoB = preferences.getBool("isB", false);
  g_cbGrid = preferences.getUChar("cbGrid", CB_40);
  g_isCbOn = preferences.getBool("cbOn", false);
  if (preferences.getBytesLength("stack") == (LAST_BAND_INDEX + 1) * sizeof(bandStack[0]))
    preferences.getBytes("stack", bandStack, sizeof(bandStack));
  storedScreen = preferences.getUChar("screen", STORED_MAIN);
  preferences.end();
  g_isNewShown = storedScreen == STORED_NEW;
  g_isRssiShown = storedScreen == STORED_RSSI;
  g_isFmRdsShown = storedScreen == STORED_FM and g_currentMode == MODE_FM; // a band other than FM opens the main page
  if (g_cbGrid >= CB_GRID_COUNT) g_cbGrid = CB_40;
  if (!isStored or !isUsable(g_vfoOther)) copyVfo();
}

//=======================================================================================
void forgetVfos()  {
  //=======================================================================================
  Preferences preferences;
  preferences.begin(NVS_NAME);
  preferences.clear();
  preferences.end();
  memset(bandStack, 0, sizeof(bandStack));
  g_isVfoB = false;
  g_isCbOn = false;
  g_cbGrid = CB_40;
  g_theme = THEME_YAESU;
  g_utcOffset = UTC_OFFSET_DEFAULT;
  g_batteryType = BATTERY_LI_1;
  g_batteryRatio = BATTERY_RATIO_DEFAULT;
}

//=======================================================================================
void loadTheme()  {
  //=======================================================================================
  // apart from loadVfos(): the splash is drawn with it, and the battery is read before the radio is tuned
  Preferences preferences;
  preferences.begin(NVS_NAME);
  g_theme = preferences.getUChar("theme", THEME_YAESU);
  g_utcOffset = preferences.getChar("utc", UTC_OFFSET_DEFAULT);
  g_batteryType = preferences.getUChar("battType", BATTERY_LI_1);
  g_batteryRatio = preferences.getFloat("battRatio", BATTERY_RATIO_DEFAULT);
  preferences.end();
  if (g_theme >= THEME_COUNT) g_theme = THEME_YAESU;
  if (g_batteryType >= BATTERY_TYPE_COUNT) g_batteryType = BATTERY_LI_1;
  if (!isBatteryRatio(g_batteryRatio)) g_batteryRatio = BATTERY_RATIO_DEFAULT;
}

//=======================================================================================
void setBatteryType(uint8_t type)  {
  //=======================================================================================
  g_batteryType = type;
  Preferences preferences;
  preferences.begin(NVS_NAME);
  preferences.putUChar("battType", type);
  preferences.end();
}

//=======================================================================================
void setBatteryRatio(float ratio)  {
  //=======================================================================================
  g_batteryRatio = ratio;
  Preferences preferences;
  preferences.begin(NVS_NAME);
  preferences.putFloat("battRatio", ratio);
  preferences.end();
}

//=======================================================================================
void setTheme(uint8_t theme)  {
  //=======================================================================================
  g_theme = theme;
  Preferences preferences;
  preferences.begin(NVS_NAME);
  preferences.putUChar("theme", theme);
  preferences.end();
}

//=======================================================================================
void setUtcOffset(int8_t hours)  {
  //=======================================================================================
  g_utcOffset = hours;
  Preferences preferences;
  preferences.begin(NVS_NAME);
  preferences.putChar("utc", hours);
  preferences.end();
}

//=======================================================================================
void setCbGrid(uint8_t grid)  {
  //=======================================================================================
  g_cbGrid = grid;
  store();
}

//=======================================================================================
bool isCbChannelMode()  {
  //=======================================================================================
  return g_isCbOn and g_bandIndex == BAND_CB;
}

//=======================================================================================
// A channel is exact: no dial offset but the CW shift
static void tuneChannel(uint16_t kHz)  {
  //=======================================================================================
  g_si4735.setFrequency(kHz);
  if (g_currentMode == MODE_LSB or g_currentMode == MODE_USB) {
    g_bfoHz = g_bfoTuneOffsetHz = g_bands[g_bandIndex].lastBfoHz = g_isCwShiftActive ? 700 : 0;
    g_si4735.setSSBBfo(g_bfoHz + g_manualBfoHz);
    applyAgcMode();
  }
  g_bands[g_bandIndex].currentFreq = g_si4735.getFrequency();
  refreshFrequency();
}

//=======================================================================================
void stepCbChannel(int steps)  {
  //=======================================================================================
  long hz = g_si4735.getFrequency() * 1000L;
  if (g_currentMode == MODE_LSB or g_currentMode == MODE_USB)
    hz -= g_bands[g_bandIndex].lastBfoHz - (g_isCwShiftActive ? 700 : 0);
  tuneChannel(cbStepped(g_cbGrid, cbDialKHz(hz, steps), steps));
}

//=======================================================================================
// The CB key, blocked off the CB band: the readout shows the channel and the knob steps channels, or not
void onChannelKey()  {
  //=======================================================================================
  g_isCbOn = !g_isCbOn;
  store();
}

//=======================================================================================
void rememberScreen()  {
  //=======================================================================================
  uint8_t screen = g_isNewShown ? STORED_NEW : g_isRssiShown ? STORED_RSSI : g_isFmRdsShown ? STORED_FM : STORED_MAIN;
  if (screen == storedScreen) return;
  storedScreen = screen;
  Preferences preferences;
  preferences.begin(NVS_NAME);
  preferences.putUChar("screen", screen);
  preferences.end();
}
