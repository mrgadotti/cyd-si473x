#include "state.h"
#include "radio.h"
#include "display.h"
#include "input.h"
#include "storage.h"
#include "ui_buttons.h"
//#include "patch_init.h"    // SSB patch for whole SSBRX initialization string
#include "patch_full.h"    // SSB patch for whole SSBRX full download

const uint16_t SSB_PATCH_SIZE = sizeof ssbPatchContent; // see ssbPatchContent in patch_full.h or patch_init.h

//=======================================================================================
void clearCwShift()  {
  //=======================================================================================
  // call before changing band or mode: the shift belongs to the current band's BFO
  if (!g_isCwShiftActive) return;
  g_bfoHz = g_bfoHz - 700;
  g_bands[g_bandIndex].lastBfoHz = g_bfoHz;
  g_bfoTuneOffsetHz = g_bfoHz;
  g_isCwShiftActive = false;
}

//=======================================================================================
void selectBandMode(uint8_t bandIndex, uint8_t mode)  {
  //=======================================================================================
  if (g_bandIndex == bandIndex and g_currentMode == mode) return;
  clearCwShift();
  g_bandIndex = bandIndex;
  g_currentMode = mode;
  applyBand();
}

//=======================================================================================
void applyBand()  {
  //=======================================================================================
  if (g_bandIndex == 0) g_currentMode = MODE_FM;// only mod FM in FM band
  if ((g_currentMode == MODE_AM) or (g_currentMode == MODE_FM)) {
    g_isSsbPatchLoaded = false;
  }
  if ((g_currentMode == MODE_LSB) or  (g_currentMode == MODE_USB))
  {
    if (g_isSsbPatchLoaded == false) {
      loadSsbPatch();
    }
  }
  configureReceiver();
  applyBandwidth();
  applyAgcMode();
}

//=======================================================================================
void configureReceiver()  {
  //=======================================================================================
  if ((g_bands[g_bandIndex].bandType == MW_BAND_TYPE) || (g_bands[g_bandIndex].bandType == LW_BAND_TYPE)) {
    g_bands[g_bandIndex].currentStep = g_mwStepKHz;
  }
  if (g_bands[g_bandIndex].bandType == SW_BAND_TYPE) {
    g_bands[g_bandIndex].currentStep = g_swStepKHz;
  }
  if (g_bands[g_bandIndex].bandType == FM_BAND_TYPE)
  {
    g_isBfoActive = false;
    g_si4735.setTuneFrequencyAntennaCapacitor(0);
    delay(100);
    g_bands[g_bandIndex].currentStep = g_fmStep10KHz;
    // turning extended FM off raises the limit above a frequency already stored
    if (g_bands[g_bandIndex].currentFreq < g_bands[g_bandIndex].minimumFreq) g_bands[g_bandIndex].currentFreq = g_bands[g_bandIndex].minimumFreq;
    g_si4735.setFM(g_bands[g_bandIndex].minimumFreq, g_bands[g_bandIndex].maximumFreq, g_bands[g_bandIndex].currentFreq, g_bands[g_bandIndex].currentStep);
    g_si4735.setFMDeEmphasis(1);
    g_isSsbPatchLoaded = false;
    g_si4735.RdsInit();
    g_si4735.setRdsConfig(1, 2, 2, 2, 2);
  }
  else
  {
    if (g_bands[g_bandIndex].bandType == MW_BAND_TYPE || g_bands[g_bandIndex].bandType == LW_BAND_TYPE) {
      g_si4735.setTuneFrequencyAntennaCapacitor(0);
    } else {
      g_si4735.setTuneFrequencyAntennaCapacitor(1);
    }
    if (g_isSsbPatchLoaded)
    {
      g_si4735.setSSB(g_bands[g_bandIndex].minimumFreq, g_bands[g_bandIndex].maximumFreq, g_bands[g_bandIndex].currentFreq, g_bands[g_bandIndex].currentStep, g_currentMode);
      //g_si4735.setSSBAutomaticVolumeControl(1);
      //g_si4735.setSsbSoftMuteMaxAttenuation(0); // Disable Soft Mute for SSB
      //g_si4735.setSSBDspAfc(0);
      //g_si4735.setSSBAvcDivider(3);
      //g_si4735.setSsbSoftMuteMaxAttenuation(8); // Disable Soft Mute for SSB
      //g_si4735.setSBBSidebandCutoffFilter(0);
      //g_si4735.setSSBBfo(g_bfoHz);
      g_si4735.setSSBBfo(g_bfoHz + g_manualBfoHz);
      int ssbStepKHz = 1; // SSB ONLY 1KHz stepsize
      g_si4735.setFrequencyStep(ssbStepKHz);
      g_bands[g_bandIndex].currentStep = ssbStepKHz;
    }
    else
    {
      g_si4735.setAM(g_bands[g_bandIndex].minimumFreq, g_bands[g_bandIndex].maximumFreq, g_bands[g_bandIndex].currentFreq, g_bands[g_bandIndex].currentStep);
      //g_si4735.setAutomaticGainControl(1, 0);
      //g_si4735.setAmSoftMuteMaxAttenuation(0); // // Disable Soft Mute for AM
      g_isBfoActive = false;
    }
  }
  delay(100);

}// end configureReceiver

//=======================================================================================
void applyBandwidth()  {
  //=======================================================================================
  if (g_currentMode == MODE_LSB || g_currentMode == MODE_USB)
  {
    g_si4735.setSSBAudioBandwidth(g_ssbBandwidthIndex);
    // If audio bandwidth selected is about 2 kHz or below, it is recommended to set Sideband Cutoff Filter to 0.
    if (g_ssbBandwidthIndex == 0 || g_ssbBandwidthIndex == 4 || g_ssbBandwidthIndex == 5)
      g_si4735.setSBBSidebandCutoffFilter(0);
    else
      g_si4735.setSBBSidebandCutoffFilter(1);
  }
  if (g_currentMode == MODE_AM)
  {
    g_si4735.setBandwidth(g_amBandwidthIndex, 0);
  }
  if (g_currentMode == MODE_FM)
  {
    g_si4735.setFmBandwidth(g_fmBandwidthIndex);
  }
}

//=======================================================================================
void loadSsbPatch()  {
  //=======================================================================================
  g_si4735.reset();
  g_si4735.queryLibraryId(); // Is it really necessary here? I will check it.
  g_si4735.patchPowerUp();
  delay(50);
  g_si4735.setI2CFastMode(); // Recommended
  //g_si4735.setI2CFastModeCustom(500000); // It is a test and may crash.
  g_si4735.downloadPatch(ssbPatchContent, SSB_PATCH_SIZE);
  g_si4735.setI2CStandardMode(); // goes back to default (100KHz)

  // delay(50);
  // Parameters
  // AUDIOBW - SSB Audio bandwidth; 0 = 1.2KHz (default); 1=2.2KHz; 2=3KHz; 3=4KHz; 4=500Hz; 5=1KHz;
  // SBCUTFLT SSB - side band cutoff filter for band passand low pass filter ( 0 or 1)
  // AVC_DIVIDER  - set 0 for SSB mode; set 3 for SYNC mode.
  // AVCEN - SSB Automatic Volume Control (AVC) enable; 0=disable; 1=enable (default).
  // SMUTESEL - SSB Soft-mute Based on RSSI or SNR (0 or 1).
  // DSP_AFCDIS - DSP AFC Disable or enable; 0=SYNC MODE, AFC enable; 1=SSB MODE, AFC disable.
  g_si4735.setSSBConfig(g_ssbBandwidthIndex, 1, 0, 1, 0, 1);
  delay(25);
  g_isSsbPatchLoaded = true;
}

//=======================================================================================

//=======================================================================================
void applyAgcMode()  {
  //=======================================================================================
  g_si4735.getAutomaticGainControl();
  if (g_si4735.isAgcEnabled()) {
    if (g_agcMode == 2) g_si4735.setAutomaticGainControl(1, g_attenuatorIndex);
    if (g_agcMode == 0) g_si4735.setAutomaticGainControl(1, 0); // disabled
  } else if (g_agcMode == 1) g_si4735.setAutomaticGainControl(0, 0); // enabled
}

//=====================================================================
void updateRds()  {
  //=======================================================================================
  if (( g_currentMode == MODE_FM) and ((g_isMainPageShown) or (g_isSecondPageShown))) {
    if ( g_currentFrequency != g_previousFrequency ) {
      g_previousFrequency = g_currentFrequency;
      g_tft.fillRect(g_freqDisplayX + 70, g_freqDisplayY + 57, 115, 16, TFT_BLACK);  // clear RDS g_rdsStationName
      g_tft.fillRect(0, g_freqDisplayY + 75, 240, 16, TFT_BLACK);// clear RDS g_rdsMessage
   //   g_tft.fillRect(0, g_freqDisplayY + 59, 80, 20, TFT_BLACK);// clear RDS g_rdsTime
    }
    if ((g_isRdsEnabled) and  (g_latestSnr >= 9) and !g_isVolumeAdjustActive and !g_isAttenuatorAdjustActive) readRds();
    else g_tft.fillRect(g_freqDisplayX + 70, g_freqDisplayY + 57, 115, 16, TFT_BLACK); // clear RDS text

  }
}

//=======================================================================================
void updateSignalQuality() {
  //=======================================================================================
  if ((millis() - g_lastRssiUpdateMs) > RSSI_UPDATE_INTERVAL_MS * g_rssiIntervalFactor) // 150 * 1  = 150 msec refresh time RSSI
  {
    g_si4735.getCurrentReceivedSignalQuality();
    g_latestRssi = g_si4735.getCurrentRSSI();
    g_latestSnr = g_si4735.getCurrentSNR();
   // ======================= Manage Squelch ========================= LWH
    if (g_isSquelchOnRssi) {
      g_squelchSignalLevel = g_latestRssi;
					
    } else {
      g_squelchSignalLevel = g_latestSnr;
													 
    }
    if (!g_isMuted) {
      if (g_squelchSignalLevel >= g_squelchThreshold){
        if (g_isScanPaused == true) {
            g_si4735.setAudioMute(g_muteCommandOff); 
            g_lastSquelchOpenMs = millis();
        }
      } else {
        if (millis() - g_lastSquelchOpenMs > SQUELCH_HANG_MS) {
          g_si4735.setAudioMute(g_muteCommandOn);
        }
      }
   }
   // ================================================================   
    g_previousRssi = g_latestRssi;
    g_rssi = g_latestRssi;
    g_isStereo = g_si4735.getCurrentPilot();
    showSignalInfo();
    if (g_currentMode != MODE_FM) expireVolumeAdjust(); // AF never timed out on FM
    g_lastRssiUpdateMs = millis();
  }
}

//=======================================================================================
void applyStepChange()  {
  //=======================================================================================
  // This command should work only for SSB mode
  if (g_isBfoActive && (g_currentMode == MODE_LSB || g_currentMode == MODE_USB || g_currentMode == MODE_CW))
  {
    if (g_manualBfoStepHz == 1) g_manualBfoStepHz = 10;
    else if (g_manualBfoStepHz == 10) g_manualBfoStepHz = 25;
    else g_manualBfoStepHz = 1;
  }
  if (g_isScanShown == false) {
    configureReceiver();
    applyAgcMode();
    drawFrequencyPanel();
  }
}

//=======================================================================================
void showRdsStationName() {
  //=======================================================================================
  if ((g_isMainPageShown) or (g_isSecondPageShown)) {
    g_tft.setCursor(g_freqDisplayX + 80, g_freqDisplayY + 58);
    g_tft.print(g_rdsStationName);
  }
  delay(150);
}

//=======================================================================================
void showRdsMessage() {
//=======================================================================================
  if ((g_isMainPageShown) or (g_isSecondPageShown)) {
    g_tft.setCursor(0, g_freqDisplayY + 75); //at the coordinates of "DSP radio"...
    g_tft.print(g_rdsMessage);
  }
  delay(100);
}

// =====================================
void showRdsTime() {
// =======================================
if ((g_isMainPageShown) or (g_isSecondPageShown)) {
    g_tft.setTextSize(2);  
    g_tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    g_tft.setTextDatum(BC_DATUM);
    g_tft.setCursor(2, g_freqDisplayY + 42); 
    convertRdsTimeToLocal();
    g_tft.print(g_rdsTime);
    g_tft.setTextColor(TFT_GREEN, TFT_BLACK);
    g_tft.setTextDatum(BC_DATUM);
    g_tft.setCursor(3, g_freqDisplayY + 22);
    g_tft.print("Time:");
       delay(100);
  }
 }

// =====================================
void convertRdsTimeToLocal() {
  // =======================================
  if (strlen(g_rdsTime) > 10) {
    int gmtHour = 0;
    int gmtMinute = 0;
    int gmtHourOffset = 0;
    int gmtMinuteOffset = 0;
    gmtHour = gmtHour + ((g_rdsTime[0] - 48) * 10);
    gmtHour = gmtHour + (g_rdsTime[1] - 48);
    gmtMinute = gmtMinute + ((g_rdsTime[3] - 48) * 10);
    gmtMinute = gmtMinute + (g_rdsTime[4] - 48);
    gmtHourOffset = gmtHourOffset + ((g_rdsTime[7] - 48) * 10);
    gmtHourOffset = gmtHourOffset + (g_rdsTime[8] - 48);
    gmtMinuteOffset = gmtMinuteOffset + ((g_rdsTime[10] - 48) * 10);
    gmtMinuteOffset = gmtMinuteOffset + (g_rdsTime[11] - 48);
    if (g_rdsTime[6] == '-') {
      gmtHour = gmtHour + gmtHourOffset;
      if (gmtHour > 23) gmtHour = gmtHour - 24;
      gmtMinute = gmtMinute + gmtMinuteOffset;
    } else {
      gmtHour = gmtHour - gmtHourOffset;
      if (gmtHour < 0) gmtHour = gmtHour + 24;
      gmtMinute = gmtMinute - gmtMinuteOffset;
    }
    // half hour time zones carry into the hour
    if (gmtMinute > 59) { gmtMinute = gmtMinute - 60; gmtHour++; }
    if (gmtMinute < 0) { gmtMinute = gmtMinute + 60; gmtHour--; }
    gmtHour = (gmtHour + 24) % 24;
    g_rdsTime[0] = (trunc(gmtHour / 10)) + 48;
    g_rdsTime[1] = gmtHour - (trunc(gmtHour / 10) * 10) + 48;
    g_rdsTime[3] = (trunc(gmtMinute / 10)) + 48;
    g_rdsTime[4] = gmtMinute - (trunc(gmtMinute / 10) * 10) + 48;
    g_rdsTime[5] = '\0';
  }
}

//=======================================================================================
void readRds() {
  //=======================================================================================
  g_si4735.getRdsStatus();
  if (g_si4735.getRdsReceived()) {
    if (g_si4735.getRdsSync() && g_si4735.getRdsSyncFound() ) {
      g_rdsStationName = g_si4735.getRdsText0A(); // station name
      g_rdsMessage = g_si4735.getRdsText2A(); // RDS news text
      g_rdsTime = g_si4735.getRdsTime(); // time
      g_tft.setTextSize(2);
      if (g_isFmPresetModeActive) g_tft.setTextColor(TFT_CYAN, TFT_BLACK); else g_tft.setTextColor(TFT_CYAN, TFT_BLACK);
      g_tft.setTextDatum(BC_DATUM);
      if ( g_rdsStationName != NULL )   showRdsStationName();
     g_tft.setTextSize(1);
      g_tft.setTextColor(TFT_WHITE, TFT_BLACK);
      g_tft.setTextDatum(BC_DATUM);
      
      if ( g_rdsMessage != NULL )   showRdsMessage();

       g_tft.setTextSize(1);
      g_tft.setTextColor(TFT_YELLOW, TFT_BLACK);
      g_tft.setTextDatum(BC_DATUM);
      if ( g_rdsTime != NULL )   showRdsTime();
    }
  }
}

/*
   Checks the stop seeking criterias.
   Returns true if the user press the touch or rotates the encoder.
*/
bool shouldStopSeeking() {
  // Checks the touch and encoder
  return g_encoderSteps != 0 || readTouch(&g_touchX, &g_touchY) || digitalRead(PIN_ENCODER_SWITCH) == LOW;   // returns true if the user rotates the encoder or touches on screen
}

//=======================================================================================
void showSeekFrequency (uint16_t freq)  {
  //=======================================================================================
  drawFrequency(float(freq), 0);
}

//=======================================================================================
void startTransientMute() {
  //=======================================================================================
  g_si4735.setAudioMute(g_muteCommandOn);
  g_isTransientMuteActive = true;
  g_transientMuteStartMs = millis();
}

//=======================================================================================
void endTransientMute() {
  //=======================================================================================
  // Stop muting only if this condition has changed
  if (((millis() - g_transientMuteStartMs) > TRANSIENT_MUTE_MS ) and g_isTransientMuteActive)
  {
    g_isTransientMuteActive = false;
    if (!g_isMuted) g_si4735.setAudioMute(g_muteCommandOff); // keep the user mute
  }
}

//=======================================================================================
int measureScanSignal(bool isRssi) {
  //=======================================================================================
  int result = 0;
  for (int i = 0; i < g_scanSampleCount; i++) {
    g_si4735.getCurrentReceivedSignalQuality();
    if (isRssi) result += g_si4735.getCurrentRSSI(); else result += g_si4735.getCurrentSNR();
  }
  if (isRssi) result = 198 + (g_isScreenVertical * 40) - ((result / g_scanSampleCount) * g_scanRssiPixelsPerDbuv); else result /= g_scanSampleCount;
  return (int) result;
}

//=======================================================================================
void tuneScanFrequency(float frequency) {
  //=======================================================================================
  g_scanTunedFrequency = frequency;
  g_si4735.setFrequency(frequency);
  if (g_currentMode == MODE_LSB or g_currentMode == MODE_USB or g_currentMode == MODE_CW) g_si4735.setAutomaticGainControl(1, 0);     //AGC disabled
}

//=======================================================================================
void stepScanFrequencyUp() {
  //=======================================================================================
  g_scanTunedFrequency++;
  g_si4735.frequencyUp();
  if (g_currentMode == MODE_LSB or g_currentMode == MODE_USB or g_currentMode == MODE_CW) g_si4735.setAutomaticGainControl(1, 0);     //AGC disabled
}

//=======================================================================================
void updateSquelch() {
  //=======================================================================================
// ======================= Manage Squelch ========================= LWH
 
   if (!g_isMuted) {
    g_si4735.getCurrentReceivedSignalQuality();
    if (g_isSquelchOnRssi){
      g_squelchSignalLevel = g_si4735.getCurrentRSSI();
    } else {
      g_squelchSignalLevel = g_si4735.getCurrentSNR();
    }
    if (g_squelchSignalLevel >= g_squelchThreshold){
      if (g_isScanPaused == true) {
        g_si4735.setAudioMute(g_muteCommandOff); 
        g_lastSquelchOpenMs = millis();
      }
    } else {
										   
      if (millis() - g_lastSquelchOpenMs > SQUELCH_HANG_MS) {
        g_si4735.setAudioMute(g_muteCommandOn);
     }
    }
   }
// ================================================================   
}

//=======================================================================================
void handleMainPageRecallTap() {
  //=======================================================================================
// PRE selection
      if (g_touchX < (150 + (g_isBfoActive * 80)) and g_touchY > 25 and g_touchY < 60 and !g_isVolumeAdjustActive and !g_isAttenuatorAdjustActive and !g_isSquelchAdjustActive) { // LWH - Added "and !g_isSquelchAdjustActive"
        beep(1, 0);
        delay(200);
        if (g_isRecallTapPending) {
          beep(1, 0);
          g_isRecallTapPending = false;
          uint16_t  tmpFreq = g_recallFrequency;
          uint8_t   tmpBand = g_recallBandIndex;
          uint8_t   tmpMode = g_recallMode;
          int       tmpBfo  = g_recallBfoHz;
          uint8_t   tmpStep = g_recallStep;
          uint8_t   tmpBw   = g_recallBandwidthIndex;

          g_recallFrequency = g_si4735.getFrequency();
          g_recallBandIndex = g_bandIndex;
          g_recallMode = g_currentMode;
          if (g_currentMode == MODE_LSB or g_currentMode == MODE_USB or g_currentMode == MODE_CW) g_recallBfoHz  = g_manualBfoHz; else g_recallBfoHz  = 0;
          g_recallStep = g_bands[g_bandIndex].currentStep;
          if (g_currentMode == MODE_AM) g_recallBandwidthIndex = g_amBandwidthIndex; else if (g_currentMode == MODE_FM) g_recallBandwidthIndex = g_fmBandwidthIndex; else g_recallBandwidthIndex = g_ssbBandwidthIndex;
          
          if (g_hasRecallEntry) {
            if (g_bandIndex != tmpBand or g_currentMode != tmpMode) clearCwShift();
            g_bandIndex = tmpBand;
            g_si4735.setFrequency(tmpFreq);
            g_bands[g_bandIndex].currentFreq = tmpFreq;
            g_currentMode = tmpMode;
            g_manualBfoHz = tmpBfo;
            g_bands[g_bandIndex].currentStep = tmpStep;
            g_si4735.setFrequencyStep(tmpStep);
            if (((g_bands[g_bandIndex].bandType == MW_BAND_TYPE) or (g_bands[g_bandIndex].bandType == LW_BAND_TYPE)) and ( g_currentMode == MODE_AM)) g_mwStepKHz = tmpStep;
            if ((g_bands[g_bandIndex].bandType == SW_BAND_TYPE) and ( g_currentMode == MODE_AM)) g_swStepKHz = tmpStep;
            if (g_currentMode == MODE_FM) g_fmStep10KHz = tmpStep;
            if (g_currentMode == MODE_AM) g_amBandwidthIndex = tmpBw; else if (g_currentMode == MODE_FM) g_fmBandwidthIndex = tmpBw; else g_ssbBandwidthIndex = tmpBw;
            applyBand();
          } else g_hasRecallEntry = true;
          drawFrequencyPanel();
          delay(200);
        } else {
          g_isRecallTapPending = true;
          g_recallTapMs = millis();
          updateFrequencyDisplay();
        }
      }
}

//=======================================================================================
void handleSecondPageRecallTap() {
  //=======================================================================================
      if (g_touchX < (150 + (g_isBfoActive * 80)) and g_touchY > 25 and g_touchY < 60 and !g_isVolumeAdjustActive and !g_isFmPresetModeActive) {    // PRE selection
        beep(1, 0);
        delay(200);
        if (g_isRecallTapPending) {
          beep(1, 0);
          g_isRecallTapPending = false;
          uint16_t  tmpFreq = g_recallFrequency;
          uint8_t   tmpBand = g_recallBandIndex;
          uint8_t   tmpMode = g_recallMode;
          int       tmpBfo  = g_recallBfoHz;
          uint8_t   tmpStep = g_recallStep;
          uint8_t   tmpBw   = g_recallBandwidthIndex;

          g_recallFrequency = g_si4735.getFrequency();
          g_recallBandIndex = g_bandIndex;
          g_recallMode = g_currentMode;
          if (g_currentMode == MODE_LSB or g_currentMode == MODE_USB or g_currentMode == MODE_CW) g_recallBfoHz  = g_manualBfoHz; else g_recallBfoHz  = 0;
          g_recallStep = g_bands[g_bandIndex].currentStep;
          if (g_currentMode == MODE_AM) g_recallBandwidthIndex = g_amBandwidthIndex; else if (g_currentMode == MODE_FM) g_recallBandwidthIndex = g_fmBandwidthIndex; else g_recallBandwidthIndex = g_ssbBandwidthIndex;
          
          if (g_hasRecallEntry) {
            if (g_bandIndex != tmpBand or g_currentMode != tmpMode) clearCwShift();
            g_bandIndex = tmpBand;
            g_si4735.setFrequency(tmpFreq);
            g_bands[g_bandIndex].currentFreq = tmpFreq;
            g_currentMode = tmpMode;
            g_manualBfoHz = tmpBfo;
            g_bands[g_bandIndex].currentStep = tmpStep;
            g_si4735.setFrequencyStep(tmpStep);
            if (((g_bands[g_bandIndex].bandType == MW_BAND_TYPE) or (g_bands[g_bandIndex].bandType == LW_BAND_TYPE)) and ( g_currentMode == MODE_AM)) g_mwStepKHz = tmpStep;
            if ((g_bands[g_bandIndex].bandType == SW_BAND_TYPE) and ( g_currentMode == MODE_AM)) g_swStepKHz = tmpStep;
            if (g_currentMode == MODE_FM) g_fmStep10KHz = tmpStep;
            if (g_currentMode == MODE_AM) g_amBandwidthIndex = tmpBw; else if (g_currentMode == MODE_FM) g_fmBandwidthIndex = tmpBw; else g_ssbBandwidthIndex = tmpBw;
            applyBand();
          } else g_hasRecallEntry = true;
          drawFrequencyPanel();
          delay(400);
        } else {
          g_isRecallTapPending = true;
          g_recallTapMs = millis();
          updateFrequencyDisplay();
        }
      }
}

//=======================================================================================
void onFmButton(boolean wasPresetModeExited) {
  //=======================================================================================
            if (!wasPresetModeExited) {
              if (g_currentMode != MODE_FM) {
                selectBandMode(0, MODE_FM);
                drawFrequencyPanel();
                drawSecondPageButtons();
              }
              g_isFmPresetModeActive = true;
              drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_FM, BUTTON_STATE_SELECTED);
              g_isPresetBankShown = false;
              loadPresets();
              sortPresets();
              bool hasFmPreset = false;
              for (int i = 0; i <= g_lastPresetIndex; i++) if ((g_presets[i].presetFrequency * 100) >= g_bands[0].minimumFreq and (g_presets[i].presetFrequency * 100) <= g_bands[0].maximumFreq) hasFmPreset = true;
              if (hasFmPreset) {
                g_tft.fillRect(g_freqDisplayX, g_freqDisplayY + 20 , 239, 65, TFT_DARKCYAN);
                g_previousPresetIndex = -1;
                g_previousFrequency = 0;
              } else {
                delay(200);
                g_isFmPresetModeActive = false;
                drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_FM, BUTTON_STATE_NORMAL);
              }
            }
}

//=======================================================================================
void onSeekUpButton() {
  //=======================================================================================
              g_isSeeking = true;
              drawSeekIndicator(0);
              drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_SEEK_UP, BUTTON_STATE_SELECTED);
              if (g_currentMode != MODE_FM) {     // No FM
                if (g_bands[g_bandIndex].bandType == MW_BAND_TYPE || g_bands[g_bandIndex].bandType == LW_BAND_TYPE) {
                  if (g_isSeekAm1KHz) g_si4735.setSeekAmSpacing(1); else g_si4735.setSeekAmSpacing(9);
                  g_si4735.setSeekAmLimits(g_bands[g_bandIndex].minimumFreq, g_bands[g_bandIndex].maximumFreq);
                }
                else {
                  g_bandIndex = 29;// all sw
                  if (g_isSeekAm1KHz) g_si4735.setSeekAmSpacing(1); else g_si4735.setSeekAmSpacing(5);
                  g_si4735.setSeekAmLimits(g_bands[g_bandIndex].minimumFreq, g_bands[g_bandIndex].maximumFreq);
                }
              }
              g_si4735.seekStationProgress(showSeekFrequency, shouldStopSeeking,  SEEK_UP);
              delay(300);
              g_isSeeking = false;
              drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_SEEK_UP, BUTTON_STATE_NORMAL);
              g_currentFrequency = g_si4735.getFrequency();
              g_bands[g_bandIndex].currentFreq = g_currentFrequency ;
              g_previousFrequency = g_currentFrequency;
              drawFrequency(g_currentFrequency, 0);
              delay(300);
              g_encoderSteps = 0; // the turn that stopped the seek must not tune too
}

//=======================================================================================
void onSeekDownButton() {
  //=======================================================================================
              g_isSeeking = true;
              drawSeekIndicator(1);
              drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_SEEK_DOWN, BUTTON_STATE_SELECTED);
              if (g_currentMode != MODE_FM) {     // No FM
                if (g_bands[g_bandIndex].bandType == MW_BAND_TYPE || g_bands[g_bandIndex].bandType == LW_BAND_TYPE) {
                  if (g_isSeekAm1KHz) g_si4735.setSeekAmSpacing(1); else g_si4735.setSeekAmSpacing(9);
                  g_si4735.setSeekAmLimits(g_bands[g_bandIndex].minimumFreq, g_bands[g_bandIndex].maximumFreq);
                } else {
                  g_bandIndex = 29;// all sw
                  if (g_isSeekAm1KHz) g_si4735.setSeekAmSpacing(1); else g_si4735.setSeekAmSpacing(5);
                  g_si4735.setSeekAmLimits(g_bands[g_bandIndex].minimumFreq, g_bands[g_bandIndex].maximumFreq);
                }
              }
              g_si4735.seekStationProgress(showSeekFrequency, shouldStopSeeking,  SEEK_DOWN);
              delay(300);
              g_isSeeking = false;
              drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_SEEK_DOWN, BUTTON_STATE_NORMAL);
              g_currentFrequency = g_si4735.getFrequency();
              g_bands[g_bandIndex].currentFreq = g_currentFrequency ;
              g_previousFrequency = g_currentFrequency;
              drawFrequency(g_currentFrequency, 0);
              delay(300);
              g_encoderSteps = 0; // the turn that stopped the seek must not tune too
}

//=======================================================================================
void onSquelchButton() {
  //=======================================================================================
            if (g_isSquelchButtonActive == false)  {
              g_isSquelchButtonActive = true;
              g_isSquelchAdjustActive = true;
              if (g_isBfoActive) g_isBfoActive = false;
              if (g_isFmPresetModeActive) drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_FM, BUTTON_STATE_ACTIVE);
              drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_SQUELCH, BUTTON_STATE_SELECTED);
              g_previousSquelchThreshold = g_squelchThreshold;
              drawFrequencyPanel();
            }
            else {
              g_isSquelchButtonActive = false;
              g_isSquelchAdjustActive = false;
              if (g_isFmPresetModeActive) drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_FM, BUTTON_STATE_SELECTED);
              drawButton(LAYOUT_SECOND_PAGE, BUTTON_PAGE2_SQUELCH, BUTTON_STATE_NORMAL);
              updateFrequencyDisplay();
            }
}

//=======================================================================================
void applyBfo() {
  //=======================================================================================
    if ((g_bfoHz != g_previousBfoHz) or (g_manualBfoHz != g_previousManualBfoHz))
    {
      g_previousBfoHz = g_bfoHz;
      g_previousManualBfoHz = g_manualBfoHz;
      g_si4735.setSSBBfo(g_bfoHz + g_manualBfoHz);
      if (g_isBfoActive) updateFrequencyDisplay();
    }
}

//=======================================================================================
void tuneToPreset() {
  //=======================================================================================
    if (g_presetIndex > g_lastPresetIndex) g_presetIndex = 0;
    while ((g_presets[g_presetIndex].presetFrequency * 100) < g_bands[0].minimumFreq or (g_presets[g_presetIndex].presetFrequency * 100) > g_bands[0].maximumFreq) if (++g_presetIndex > g_lastPresetIndex) g_presetIndex = 0;
      
    g_previousPresetIndex = g_presetIndex;
    g_tft.fillRect(g_freqDisplayX, g_freqDisplayY + 20 , 239, 36, TFT_DARKCYAN);
    g_tft.setTextSize(1);
    g_tft.setTextDatum(BL_DATUM);
    g_tft.setTextColor(TFT_WHITE, TFT_DARKCYAN );
    g_tft.drawString(String(g_presets[g_presetIndex].presetFrequency, 2) + " MHz ", 1, 33);  // 5 , 83 frequency position on the FM (preset) screen
    
    tftTextSetFont(TEXT_FONT_15X16);
    tftTextSetSize(1);
    tftTextSetColor(TFT_WHITE, TEXT_TRANSPARENT);
    tftTextSetDatum(TEXT_ALIGN_CENTER);
    tftTextSetStyle(TEXT_STYLE_DENSE_BOLD);
    tftTextSetWindow(0, 18);
    tftTextPrint(String(g_presets[g_presetIndex].displayName), 120, 50);
    tftTextSetWindow(0, 0);
    if (tftTextLength(String(g_presets[g_presetIndex].displayName)) > 18) {
      g_presetNameScrollOffset = 0;
      g_presetNameScrollMs = millis() + 3000;
      g_presetNameScrollDirection = 1;
    } else g_presetNameScrollDirection = 0;
    
    g_bandIndex = 0;
    g_si4735.setFrequency((g_presets[g_presetIndex].presetFrequency) * 100);
    g_bands[g_bandIndex].currentFreq = g_si4735.getFrequency();
}

//=======================================================================================
void applyVolume() {
  //=======================================================================================
    if (g_volume > g_maxVolume) g_volume = g_maxVolume;
    if (g_volume < g_minVolume) g_volume = g_minVolume;
    if (g_volume == g_minVolume) {
      g_isMuted = true;
      if (g_isMainPageShown) drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_MUTE, BUTTON_STATE_ACTIVE);
      g_si4735.setAudioMute(g_muteCommandOn);
    } else {
      if (g_isMuted) {
        g_isMuted = false;
        if (g_isMainPageShown) drawButton(LAYOUT_MAIN_PAGE, BUTTON_MAIN_MUTE, BUTTON_STATE_NORMAL);
        g_si4735.setAudioMute(g_muteCommandOff);
      }
    }
    g_previousVolume = g_volume;
    g_si4735.setVolume(g_volume);
    updateFrequencyDisplay();
}

//=======================================================================================
void applySquelch() {
  //=======================================================================================
    if (g_squelchThreshold > g_maxSquelchThreshold) g_squelchThreshold = g_maxSquelchThreshold;
    if (g_squelchThreshold < g_minSquelchThreshold) g_squelchThreshold = g_minSquelchThreshold;
    g_previousSquelchThreshold = g_squelchThreshold;
    updateFrequencyDisplay();
}

//=======================================================================================
void applyAttenuator() {
  //=======================================================================================
    g_agcMode = 2;
    if (g_si4735.isCurrentTuneFM())  g_maxAttenuatorIndex = g_maxAttenuatorIndexFm;
    else g_maxAttenuatorIndex = g_maxAttenuatorIndexAm;

    if (g_attenuatorIndex > g_maxAttenuatorIndex) g_attenuatorIndex = g_maxAttenuatorIndex;
    if (g_attenuatorIndex < g_minAttenuatorIndex) g_attenuatorIndex = g_minAttenuatorIndex;

    g_previousAttenuatorIndex = g_attenuatorIndex;
    g_si4735.setAutomaticGainControl(1, g_attenuatorIndex);
    updateFrequencyDisplay();
}
