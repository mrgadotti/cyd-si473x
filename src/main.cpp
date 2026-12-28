//  V5.0 CYD       28-12-2026 PlatformIO port for the Cheap Yellow Display (ESP32-2432S028R). See CHANGELOG.md
//  V4.05 Dark     22-09-2022 QEX Team MOD full rebuilding design and functionaly ( BRAZIL PY Bands) Thanks QEX Team 73!
//  V-Lyle Hancock 17-09-2022 Added a squelch function By Lyle Hancock. Replaced the "CHIP" button with "SQLCH"
//  V-IU4ALH       15-05-2022 Fully RDS services - RDS Station  name - RDS News & info - RDS Time station Mod.by IU4ALH ;
//                     led colors on S-Meter bar
//  V4.0           23-02-2022 Binns MOD full rebuilding design and functionaly. See owerview on youtube channel:
//  V3.4           24-11-2021 Bug support.
//  V3.4           24-11-2021 Memory added for BFO in each band when crystal is in use.
//  V3.3           02-11-2021
//  V3.2.6b        29-10-2021  5351 calibration
//  V3.2.4         03-10-2021 100 Hz & 10 Hz added in SSB. Many changes in control interface. Bug support.
//                    SI5351 added, replacing crystal and also used as BFO. All steps and bandwidth per modulation
//                    are now stored in memory.
//  V3.2.3  29-09-2021 Added Sprite buttons from Jim Yasuda.
//  This sketch is based on the si4735 Library of Ricardo PU2CLR. Thanks for the very nice work.

//  This sketch runs on the ESP32 Cheap Yellow Display (ESP32-2432S028R): 2.8 inch 240*320 ILI9341,
//  XPT2046 touch and ESP32 WROOM-32, plus Si4735 and Rotary Encoder.
//  The radio is fully controlled by the (Touch)Screen and Rotary Encoder
//  This sketch uses the Rotary Encoder Class implementation from Ben Buxton (the source code is included
//  together with this sketch).
//  The TFT_eSPI library is configured by the build_flags in platformio.ini. Touch is handled in CydTouch.h.

//  ABOUT SSB PATCH:
//  First of all, it is important to say that the SSB patch content is not part of this library. The paches used here were made available by Mr.
//  Vadim Afonkin on his Dropbox repository. It is important to note that the author of the SI473x library does not encourage anyone to use the SSB patches
//  content for commercial purposes. In other words, this library only supports SSB patches, the patches themselves are not part of this library.
//  This sketch will download a SSB patch to your SI4735 device (patch_init.h). It will take about 8KB of the Arduino memory.
//  In this context, a patch is a piece of software used to change the behavior of the SI4735 device.
//  There is little information available about patching the SI4735. The following information is the understanding of the author of
//  this project and it is not necessarily correct. A patch is executed internally (run by internal MCU) of the device.
//  Usually, patches are used to fixes bugs or add improvements and new features of the firmware installed in the internal ROM of the device.
//  Patches to the SI4735 are distributed in binary form and have to be transferred to the internal RAM of the device by
//  the host MCU (in this case Arduino). Since the RAM is volatile memory, the patch stored into the device gets lost when you turn off the system.
//  Consequently, the content of the patch has to be transferred again to the device each time after turn on the system or reset the device.

//  ATTENTION: The author of this project does not guarantee that procedures shown here will work in your development environment.
//  Given this, it is at your own risk to continue with the procedures suggested here.
//  This library works with the I2C communication protocol and it is designed to apply a SSB extension PATCH to CI SI4735-D60.
//  Once again, the author disclaims any liability for any damage this procedure may cause to your SI4735 or other devices, like an ATS-25 that you are using.
//  This sketch SHOULD work with the Chinese KIT ATS-25 sold on AliExpress, eBay etc.
//  The author of this sketch and Arduino Library does not know the seller of this kit and does not have a commercial relationship with any commercial product that uses the Arduino Library.
//  It is important you understand that there is no guarantee that this sketch will work correctly in your current product.
//  SO, DO NOT TRY IT IF YOU DON'T KNOW WHAT ARE YOU DOING. YOU MUST BE ABLE TO GO BACK TO THE PREVIOUS VERSION IF THIS SKETCH DOES NOT WORK FOR YOU.

//  Library TFT_eSPI you may download from here : https://github.com/Bodmer/TFT_eSPI
//  Library Rotary is provided with the program
//  Library SI4735 you may download from here   : https://github.com/pu2clr/SI4735
//
//  *********************************
//  **   CYD connections           **
//  *********************************
//  |-----------------|------|--------------------------------------------|
//  | Signal          | GPIO | Where on the board                         |
//  |-----------------|------|--------------------------------------------|
//  | Si4735 SDA      |  27  | connector CN1                              |
//  | Si4735 SCL      |  22  | connector CN1                              |
//  | Si4735 Reset    |   5  | microSD slot CS                            |
//  | Encoder A       |  18  | microSD slot CLK     (common to GND)       |
//  | Encoder B       |  19  | microSD slot MISO                          |
//  | Encoder switch  |  23  | microSD slot MOSI    (switch to GND)       |
//  | Battery sense   |  35  | connector P3, needs an external divider    |
//  | Beeper          |  26  | onboard speaker amplifier                  |
//  | Backlight       |  21  | onboard, active HIGH                       |
//  |-----------------|------|--------------------------------------------|
//  | TFT (onboard)   | MISO 12, MOSI 13, SCK 14, CS 15, DC 2            |
//  | Touch (onboard) | CLK 25, MISO 39, MOSI 32, CS 33, IRQ 36          |
//  |-----------------|--------------------------------------------------|

#include "state.h"
#include "display.h"
#include "radio.h"
#include "input.h"
#include "storage.h"
#include "ui_buttons.h"
#include "ui_scan.h"
#include "ui_memo.h"
#include "ui_setup.h"

//=======================================================================================
void setup() {
  //=======================================================================================
  Serial.begin(115200);
  pinMode(PIN_BACKLIGHT, OUTPUT);
  ledcAttach(PIN_BEEPER, 2000, 10);
  pinMode(PIN_ENCODER_SWITCH, INPUT_PULLUP);
  digitalWrite(PIN_BACKLIGHT, 0);
  // Must precede the library, whose plain Wire.begin() keeps these pins
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL); //I2C for SI4735

  ledcAttach(PIN_BACKLIGHT, BACKLIGHT_PWM_FREQ_HZ, BACKLIGHT_PWM_RESOLUTION_BITS);
  ledcOutputInvert(PIN_BACKLIGHT, true); // the brightness maths assumes an active low backlight

  int16_t si4735Addr = g_si4735.getDeviceI2CAddress(PIN_SI4735_RESET);
  beep(1, 200);
  g_tft.init();
  g_touch.begin();
  
  g_tft.setRotation(1);

#ifdef USE_SI5351
  g_si5351wire.output_enable(SI5351_CLOCK_OUTPUT, 1);
  if (g_si5351wire.init(SI5351wire_CRYSTAL_LOAD_8PF, SI5351_CLOCK_OUTPUT, 0) == false)
  {
    Serial.println ( "SI5351 not found" );
  }
  //g_si5351wire.set_freq(1000000000UL, SI5351_CLOCK_OUTPUT); // used for calibrating 10MHz
  g_si5351wire.set_correction(0, SI5351wire_PLL_INPUT_XO);
  //g_si5351wire.set_correction(26613UL, SI5351wire_PLL_INPUT_XO);  // Calibration example with 10 MHz replace 26613UL with your figure.
  g_si5351wire.set_freq(g_si5351Frequency, SI5351_CLOCK_OUTPUT);
#endif

  if (!EEPROM.begin(EEPROM_SIZE))
  {
    g_tft.fillScreen(TFT_BLACK);
    g_tft.setCursor(0, 0);
    g_tft.println(F("failed to initialise EEPROM"));
    Serial.println(F("failed to initialise EEPROM"));
    while (1);
  }

  g_tft.fillScreen(TFT_BLACK);
  delay(500);
  
  g_tft.setCursor(7, 50);
  g_tft.setTextSize(1);// size changed from 2
  g_tft.setTextColor(TFT_YELLOW, TFT_BLACK);

  Serial.println("     SI4735/32 Radio");
  Serial.println("Version " FW_VERSION " " FW_DATE);

  g_sprite.createSprite(265, 120);
  g_sprite.fillScreen(COLOR_BACKGROUND);
  g_sprite.pushImage(0, 0, 265, 120, (uint16_t *)logo);
 g_sprite.pushSprite(27, 35);
  g_sprite.deleteSprite();
  
  g_tft.println("SI4735/32 DSP Radio");
  g_tft.setCursor(7, 70);
  g_tft.println(" Version " FW_VERSION);
  g_tft.setCursor(7, 95);
  g_tft.println(" " FW_DATE);
  g_tft.setTextColor(TFT_WHITE, TFT_BLACK);
  g_tft.setCursor(7, 120);
  g_tft.println("QEX Team MOD");
  g_tft.setTextColor(TFT_CYAN, TFT_BLACK);
  g_tft.setTextSize(1);
  g_tft.setCursor(0, 220);
  g_tft.println("PRESS & HOLD ENCODER TO LOAD DEFAULT SETTINGS");
  g_tft.setCursor(0, 230);
  g_tft.println("TAP & HOLD ON DISPLAY TO ROTATE SCREEN");
  g_tft.setTextSize(1);// size changed from 2
  g_tft.setCursor(7, 170);
  delay(2000);
  g_tft.setTextColor(TFT_GREEN, TFT_BLACK);
  if ( si4735Addr == 0 ) {
    g_tft.setTextColor(TFT_RED, TFT_BLACK);
    g_tft.print("Si4735/32 not detected");
    Serial.println("Si4735/32 not detected");
    g_tft.setCursor(7, 185);
    g_tft.print("DEMO MODE");
    Serial.println("DEMO MODE");
  } else {
    g_tft.setTextColor(TFT_GREEN, TFT_BLACK);
    g_tft.print("Si473X addr :  ");
    g_tft.println(si4735Addr, HEX);
  }

  delay(1500);

  if (EEPROM.read(EEPROM_SETTINGS_OFFSET) != g_settings.layoutMarker || digitalRead(PIN_ENCODER_SWITCH) == LOW) {
    errorBeep();
    Serial.println(F("Writing defaults...."));
    saveConfig();
  }
  loadConfig();
  printConfig();

  //Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL); //I2C for SI4735

  // Encoder pins
  pinMode(PIN_ENCODER_A , INPUT_PULLUP); //Rotary encoder Freqency/bfo/preset
  pinMode(PIN_ENCODER_B , INPUT_PULLUP);
  // Encoder interrupt
  attachInterrupt(digitalPinToInterrupt(PIN_ENCODER_A), handleEncoderInterrupt, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_ENCODER_B), handleEncoderInterrupt, CHANGE);

  for (int i = 0; i <= LAST_BAND_INDEX; i++) g_bandModes[i] = g_bands[i].preferredMode;

  if (si4735Addr == 17)
  {
    g_si4735.setDeviceI2CAddress(0);
  }
  else
  {
    g_si4735.setDeviceI2CAddress(1);
  }

  // Setup the radio from last setup in EEPROM
  g_bandIndex                   =  g_settings.bandIndex;
  g_bands[g_bandIndex].currentFreq =  g_settings.frequency;
  g_currentMode               =  g_settings.currentMode;
  g_ssbBandwidthIndex                  =  g_settings.ssbBandwidthIndex; // band width
  g_amBandwidthIndex                   =  g_settings.amBandwidthIndex;
  g_fmBandwidthIndex                   =  g_settings.fmBandwidthIndex;
  g_mwStepKHz                   =  g_settings.mwStepKHz; // step size
  g_swStepKHz                   =  g_settings.swStepKHz;
  g_fmStep10KHz                   =  g_settings.fmStep10KHz;
  g_bfoHz                =  g_settings.bfoHz;
  g_manualBfoHz            =  g_settings.manualBfoHz;
  g_agcMode                   =  g_settings.agcMode;
  g_volume                =  g_settings.volume;
  g_manualBfoStepHz            =  g_settings.manualBfoStepHz;
  g_isRdsEnabled                       =  g_settings.isRdsEnabled;
  g_si5351Frequency                =  g_settings.si5351Frequency;
  g_backlightDuty         =  g_settings.backlightDuty;
  g_attenuatorIndex            =  g_settings.attenuatorIndex;
  g_si5351Calibration         =  g_settings.si5351Calibration;
  g_bands[ 1].lastManualBfoHz      =  g_settings.bfoLwHz;
  g_bands[ 2].lastManualBfoHz      =  g_settings.bfoMwHz;
  g_bands[ 3].lastManualBfoHz      =  g_settings.bfoNdbHz;
  g_bands[ 4].lastManualBfoHz      =  g_settings.bfo630mHz;
  g_bands[ 5].lastManualBfoHz      =  g_settings.bfo160mHz;
  g_bands[ 6].lastManualBfoHz      =  g_settings.bfo120mHz;
  g_bands[ 7].lastManualBfoHz      =  g_settings.bfo90mHz;
  g_bands[ 8].lastManualBfoHz      =  g_settings.bfo80mHz;
  g_bands[ 9].lastManualBfoHz      =  g_settings.bfo75mHz;
  g_bands[10].lastManualBfoHz      =  g_settings.bfo60mHz;
  g_bands[11].lastManualBfoHz      =  g_settings.bfo49mHz;
  g_bands[12].lastManualBfoHz      =  g_settings.bfo40mHz;
  g_bands[13].lastManualBfoHz      =  g_settings.bfo41mHz;
  g_bands[14].lastManualBfoHz      =  g_settings.bfo31mHz;
  g_bands[15].lastManualBfoHz      =  g_settings.bfo30mHz;
  g_bands[16].lastManualBfoHz      =  g_settings.bfo25mHz;
  g_bands[17].lastManualBfoHz      =  g_settings.bfo22mHz;
  g_bands[18].lastManualBfoHz      =  g_settings.bfo20mHz;
  g_bands[19].lastManualBfoHz      =  g_settings.bfo19mHz;
  g_bands[20].lastManualBfoHz      =  g_settings.bfo16mHz;
  g_bands[21].lastManualBfoHz      =  g_settings.bfo17mHz;
  g_bands[22].lastManualBfoHz      =  g_settings.bfo14mHz;
  g_bands[23].lastManualBfoHz      =  g_settings.bfo15mHz;
  g_bands[24].lastManualBfoHz      =  g_settings.bfo13mHz;
  g_bands[25].lastManualBfoHz      =  g_settings.bfo12mHz;
  g_bands[26].lastManualBfoHz      =  g_settings.bfo11mHz;
  g_bands[27].lastManualBfoHz      =  g_settings.bfoCbHz;
  g_bands[28].lastManualBfoHz      =  g_settings.bfo10mHz;
  g_bands[29].lastManualBfoHz      =  g_settings.bfoSwHz;

  if (g_settings.v4Marker == '@') {
    g_presetIndex               =  g_settings.presetIndex;
    g_saverTimeoutMin                 =  g_settings.saverTimeoutMin;
    g_scanScaleCode                 =  g_settings.scanScaleCode;
    g_optionFlags                   =  g_settings.optionFlags;
  } else {
    g_settings.v4Marker              =  '@';
    g_presetIndex               =  0;
    g_saverTimeoutMin                 =  10;
    g_scanScaleCode                 =  193;
    g_optionFlags                   =  1177;
  }

// =============================================== LWH
  if (g_settings.v5Marker == '@') {
    g_squelchThreshold =  g_settings.squelchThreshold; 
  } else {
    g_settings.v5Marker              = '@';
    g_settings.squelchThreshold        = 0;
  }
// ===============================================
  unpackOptionFlags();
  unpackScanOptions();
  if (g_isCwShiftActive) g_previousMode = MODE_USB; // lets the mode list undo a restored shift

  g_isScreenTouched = readTouch(&g_touchX, &g_touchY);
  if (g_isScreenTouched) {
    errorBeep();
    g_isScreenVertical = !g_isScreenVertical;
  }
  applyScreenRotation();

  if (g_isExtendedFmEnabled) g_bands[0].minimumFreq = 6400; else g_bands[0].minimumFreq = 8750;  

  for (int i = 0; i <= LAST_MEMORY_SLOT; i++) {
    if (i > LAST_DEFAULT_MEMORY) {
      g_memoryBank[i].freq = 0;
      g_memoryBank[i].band = 0;
      for (int j = 0; j < 20; j++) g_memoryBank[i].label[j] = char(32);
    } else {
      g_memoryBank[i].freq = defaultMemories[i].freq;
      g_memoryBank[i].band = defaultMemories[i].band + (defaultMemories[i].mode * 32);
      int n = 0;
      int j = 0;
      while (defaultMemories[i].label[j] != NULL and n < 20) {
        if (defaultMemories[i].label[j] >= ' ' and defaultMemories[i].label[j] <= '~') { // printable ASCII
          g_memoryBank[i].label[n] = defaultMemories[i].label[j];
          n++;
        }
        j++;
      }
      if (n < 20) for (int j = n; j < 20; j++) g_memoryBank[i].label[j] = char(32);
    }
    g_memoryBank[i].label[20] = 0;
  }
  if (g_shouldLoadDefaultMemories) {
    saveMemoryBank();
    g_shouldLoadDefaultMemories = false;
  }
  loadMemoryBank();

#ifdef USE_CRYSTAL
  if (g_bandIndex == 0) g_si4735.setup(PIN_SI4735_RESET, FM_BAND_TYPE); //Start in FM
  else g_si4735.setup(PIN_SI4735_RESET, 1);
  if (g_bandIndex != 0) g_si4735.setAM(); // Start in AM
#endif

#ifdef USE_SI5351
  g_si5351wire.set_freq(g_si5351Frequency, SI5351_CLOCK_OUTPUT);
  g_si4735.setRefClock(32768);
  g_si4735.setRefClockPrescaler(1);   // will work with 32768 Hz
  if (g_bandIndex == 0)  g_si4735.setup(PIN_SI4735_RESET, -1, POWER_UP_FM, SI473X_ANALOG_AUDIO, XOSCEN_RCLK); // Start in FM
  else g_si4735.setup(PIN_SI4735_RESET, -1, POWER_UP_AM, SI473X_ANALOG_AUDIO, XOSCEN_RCLK); // Start in AM
  if (g_bandIndex != 0) g_si4735.setAM();
#endif

  if (!g_isBrightnessControlDisabled) ledcWrite(PIN_BACKLIGHT, g_backlightDuty);
  g_bfoTuneStepHz = 1000;//hz
  g_previousBfoHz = -1;
  g_bands[g_bandIndex].lastBfoHz  = g_bfoHz;
  g_bfoTuneOffsetHz = g_bfoHz;
  g_bands[g_bandIndex].preferredMode = g_currentMode;
  g_si4735.setVolume(g_volume);
  g_previousVolume = g_volume;
  g_previousAttenuatorIndex = g_attenuatorIndex;
  applyBand();
  g_currentFrequency = g_previousFrequency = g_bands[g_bandIndex].currentFreq;
  beep(2, 200);
  g_touchX = g_touchY = 0;
  showMainPage();
  g_si4735.setSeekFmSpacing(10);
  g_si4735.setSeekFmLimits(g_bands[0].minimumFreq, g_bands[0].maximumFreq);
  g_si4735.setSeekAmRssiThreshold(50);
  g_si4735.setSeekAmSrnThreshold(20);
  g_si4735.setSeekFmRssiThreshold(5);
  g_si4735.setSeekFmSrnThreshold(5);
}// end setup

//=======================================================================================
void loop() {
  //=======================================================================================
  unsigned long now = millis();
  if (((g_isMainPageShown == true) or (g_isSecondPageShown == true)) and (g_isBrightnessAdjustActive == false ) and (g_isSquelchButtonActive == false )) drawVolumeBar(g_si4735.getVolume());
  if ((g_isSecondPageShown == true) and (g_isBrightnessAdjustActive)) drawBrightnessBar(g_backlightDuty);
  if ((g_isSecondPageShown == true) and (g_isSquelchButtonActive)) drawSquelchBar(g_squelchThreshold);																		   

  updateSquelch();

  // Pressed will be set true is there is a valid touch on the screen

  while ((g_isScreenTouched == false) and (g_encoderSteps == 0) and (digitalRead(PIN_ENCODER_SWITCH) == HIGH)) {  // wait loop
    g_isScreenTouched = readTouch(&g_touchX, &g_touchY);
    if (millis() - g_lastActivityMs > uint32_t(g_saverTimeoutMin * 60000) and (g_isScreenSaverEnabled or g_isBacklightOffOnIdle)) runScreenSaver();
    updateSignalQuality();
    if (g_isBatteryShown) updateBatteryReadout();
    if (g_isFmPresetModeActive or g_isRdsAlwaysOn) updateRds();
    if (g_isRecallTapPending and millis() - g_recallTapMs > 500) {
      g_isRecallTapPending = false;
      updateFrequencyDisplay();
    }
    if (g_isScanShown) {
      if (g_isScanPaused) drawScanSignalReadout(); else advanceScan();
    }
    if (g_isFmPresetModeActive) scrollPresetName();
    if (g_isMemoryEditActive) updateMemoryLabelEditor();
    endTransientMute();
    saveIfDue();
//printDebugText(String(),0,230); //debuging
  }
  g_lastActivityMs = millis();
  
  handleEncoderRotation();        // Check if the encoder has moved.
  handleEncoderButton();  // Check if encoderbutton is pressed

  boolean PRESoff = false;
  if (g_isScreenTouched) {
    g_isScreenTouched = false;

    if (g_isMainPageShown) { //==================================================
      handleDigitTap();
      handleBatteryTap();
      handleMainPageRecallTap();
      handleMainPageButtons();
    } // end g_isMainPageShown

    if (g_isSubScreenShown) {  //===============================================================
      if (g_isModeListShown) handleModeList();

      if (g_isBandwidthListShown) handleBandWidthList();

      if (g_isMemoryScreenShown) handleMemoScreen();
          
      if (g_isSetupShown) handleSetupScreen();

      if (g_isScanShown and g_isStepListShown == false) handleScanScreen();

      if (g_isStepListShown) handleStepList();

      if (g_isBandListShown) handleBandList();

      if (g_isHamBandListShown) handleHamList();

      if (g_isKeypadShown) handleFreqKeypad();

      if (g_isVolumeAdjustActive) {
        g_isVolumeAdjustActive = false;
        updateFrequencyDisplay();
        if (g_isScanShown) {
          drawScanIndicators();
          drawScanSignalReadout();
        }
      }

    }// end second layer

    if (g_isSecondPageShown) { //==================================================
      handleDigitTap();    // digit selection
      handleBatteryTap();    // battery selection
      handleSecondPageRecallTap();
      handleSecondPageButtons(PRESoff);
    } // end g_isSecondPageShown

    if (g_isFourthPageShown) { //===============================================================

    }
  }// end pressed

  if (g_currentMode == MODE_LSB || g_currentMode == MODE_USB || g_currentMode == MODE_CW) applyBfo(); // set BFO value in g_si4735

  if (g_presetIndex != g_previousPresetIndex and g_isFmPresetModeActive) tuneToPreset();

  if (g_volume != g_previousVolume) applyVolume();

// ====================== Squelch Adjustment ======================= LWH
  if (g_squelchThreshold != g_previousSquelchThreshold) applySquelch();
// ================================================================

  if (g_backlightDuty != g_previousBacklightDuty) applyBrightness();

  if (g_attenuatorIndex != g_previousAttenuatorIndex) applyAttenuator();

  //=======================================================================================
}// end loop
