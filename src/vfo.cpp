// The two VFOs, the band stacks and the CB channel grid. The active VFO is the live radio state, saved in the EEPROM
// like every setting; the rest is kept in NVS, as the EEPROM layout is full.
// The behaviour is the FT-710's: its operation manual, pages 35 (A/B) and 66 (band stack).

#include <Preferences.h>
#include "state.h"
#include "control.h"
#include "radio.h"
#include "storage.h"

static const char *const NVS_NAME = "radio";
static Vfo bandStack[64][STACK_BEHIND]; // by band index

//=======================================================================================
static void store()  {
  //=======================================================================================
  Preferences preferences;
  preferences.begin(NVS_NAME);
  preferences.putBytes("vfo", &g_vfoOther, sizeof(g_vfoOther)); // NVS writes only what changed
  preferences.putBool("isB", g_isVfoB);
  preferences.putBytes("stack", bandStack, (LAST_BAND_INDEX + 1) * sizeof(bandStack[0]));
  preferences.putUChar("cbGrid", g_cbGrid);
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
  g_cbGrid = preferences.getUChar("cbGrid", CB_OFF);
  if (preferences.getBytesLength("stack") == (LAST_BAND_INDEX + 1) * sizeof(bandStack[0]))
    preferences.getBytes("stack", bandStack, sizeof(bandStack));
  preferences.end();
  if (g_cbGrid >= CB_GRID_COUNT) g_cbGrid = CB_OFF;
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
  return g_cbGrid != CB_OFF and g_bandIndex == BAND_CB;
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
  tuneChannel(cbStepped(g_cbGrid, g_si4735.getFrequency(), steps));
}

//=======================================================================================
// The CH key: from another band to CB in channel mode; on CB, the next grid, then off.
void onChannelKey()  {
  //=======================================================================================
  uint8_t grid = g_cbGrid;
  if (g_bandIndex == BAND_CB) grid = (grid + 1) % CB_GRID_COUNT;
  else {
    selectBandMode(BAND_CB, g_bands[BAND_CB].preferredMode);
    refreshFrequency();
    if (grid == CB_OFF) grid = CB_40;
  }
  setCbGrid(grid);
  if (grid != CB_OFF) {
    uint16_t kHz = g_si4735.getFrequency();
    tuneChannel(cbFrequency(grid, cbNearest(grid, kHz)));
  }
}
