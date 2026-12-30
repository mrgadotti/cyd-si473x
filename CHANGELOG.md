# Changelog

All notable changes to the CYD port of the SI4735 radio firmware.
The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).

## [5.0 CYD] - Unreleased

Port of `SI4735_2.8_TFT_QEXTeam_V4.05_Dark` to the ESP32-2432S028R "Cheap Yellow Display".

### Fixed

- Boot splash: the status lines no longer touch the e-mail line above them.
- In SSB the STEP key and readouts showed 1 kHz whatever the step; they show 1 kHz, 100 Hz or 10 Hz.
- With AGC off the web page reported the stored attenuation; it reports 0, as applied.
- `tools/uitest.py http` asks again while the web server is still starting.
- The RDS data of the last station no longer stays after a seek, or after tuning away outside the FM screen.
- FM screen: the radio text no longer overlaps the station name and is in a readable font, and PTY, PI, time and date are captioned and aligned.
- RDS: the chip's buffer is emptied as fast as the station sends, instead of one group every 350 ms. Only confirmed
  names and texts are shown, without the garbled characters and half-built names of before; the date is now right. The
  data survives a short drop of the signal, goes as a whole 20 s after it is lost, and no longer stays frozen on the
  main page when "RDS only FM button" is ticked.

### Added

- DIGI (FT8/FT4) and CW receive screens on the third key page. They listen on GPIO35 (audio input, wiring in docs/digi-and-cw.md,
  "Audio input"; not yet tested with a radio). DIGI decodes with ft8_lib and keeps the last 100 messages; slot timing
  uses UTC from NTP. CW decodes Morse on an adjustable tone. Both show a 0-3 kHz waterfall. Wi-Fi and the web page are
  off while one of them is open.
- CYD port, LVGL interface and web page: PP5MGT - Marcelo Gadotti.
- `original` and `original-uitest` environments: the firmware on the hardware of the V4.05 sketch (see docs/original-radio.md).
- LOCK key on the second key page: one tap locks the touch screen and the encoder, a hold of 5 s on the key unlocks.
  The web page keeps working and the lock is not kept across a power cycle.
- SLEEP key on the third key page: light sleep of the ESP32 while the radio goes on playing, woken by a touch or the
  encoder.
- FM screen: the RSSI screen with the RDS data of the station in place of the S-meter (station name, radio text,
  programme type, PI code, clock and date, SYNC, STEREO or MONO). Opened by the FM RDS key on the third page, which is
  greyed out off FM. NEW, RSSI and FM come back after a power cycle, FM only when the radio starts on FM.
- SETUP "Theme" (page USAGE): YAESU (the look so far, default) or ICOM (the colours of the Icom IC-7300), on every
  screen and dialog. Applies at once and is kept in NVS.
- The adjust popups and dialogs follow the Yaesu FT-710: AF, SQL, ATT and DIMMER open a framed one-row popup with a
  level bar; BFO, WIDTH, STEP and the confirmations are dark framed windows, with the offset on a scale in BFO and the
  current value in the WIDTH and STEP headers. The confirmation keys read OK and CANCEL.
- The slanted frequency of the RSSI and NEW screens is smooth: its downscale averages the area of each pixel and the
  slant moves by fractions of a pixel, instead of point samples and whole pixel steps. Its last digit is no longer cut on the right.
- Every RSSI and SNR readout and threshold shows its unit (dBuV, dB); the landscape main page puts them on two lines.
- SETUP > WI-FI: the network name and password can be typed on the radio (LVGL keyboard, password masked with a show
  key), and turning Wi-Fi on opens a live status window (state, network, address, signal).
- SETUP > WI-FI NAME (page 11, the reset page moved to 12) and the web page change the `.local` address of the radio
  (default `si473x`).
- The access point password is now the fixed, public `12345678` instead of a random one.
- The battery readout (when shown) has a place of its own: left of TUNE in portrait, above "MHz" in landscape.
- The portrait STEREO/MONO badge is no longer cramped against the keys.
- A clock on the main pages, next to TUNE, once the time is read by NTP, and SETUP "UTC offset" (page USAGE, default -3).
- Web page to control the radio, edit the memory bank, configure Wi-Fi, and download and import the stations and the
  settings as JSON files; for phones and computers, with dark and light themes. Changes show on the radio screen, and the
  page follows the radio.
- Wi-Fi, off by default: SETUP page WI-FI (the factory reset page moved from 10 to 11). Without a saved network, or when
  it cannot be joined, the radio opens the access point `si473x-setup`; otherwise it answers at `http://si473x.local`.
- The partition table is `min_spiffs.csv` (two 1.9 MB app slots): the firmware no longer fits the default 1.25 MB. NVS
  keeps its place, so saved data survives the upgrade.
- PlatformIO project with two environments: `cyd` (firmware) and `cyd-uitest`, which adds a serial UI test hook used by `tools/uitest.py`.
- Support for the CYD board: ILI9341 display, XPT2046 touch on its own SPI bus, backlight PWM on GPIO 21.
- Pin map for the CYD in `include/config.h`: encoder A/B and switch on GPIO 18/19/23, I2C SDA/SCL on GPIO 27/22, radio reset on GPIO 5, battery ADC on GPIO 35, beeper on GPIO 26.
- `cyd-si4732` environment for macsbug's SI4732 wiring: same as `cyd`, with the radio reset on GPIO 16 (green LED pad).
- Si473x options that were fixed before: SETUP pages TUNING (antenna capacitor, AVC maximum gain, AM power line filter), AUDIO (AM and FM soft mute, FM de-emphasis), SEEK (SNR and RSSI thresholds) and STEPS/ANT (seek steps), and a forced mono setting for FM.
- A third key page with RSSI (needle S-meter, RSSI and SNR numbers and graph) and NEW (needle S-meter, both VFOs and two
  pages of function keys). Both come back after a power cycle.
- Two VFOs (A/B: tap swaps, hold copies; A=B) and a band stack of three stations per band, as on the FT-710.
- CB channel readout and tuning on the CB band, with the 40, EU and Brazilian 80 channel grids.
- Demo mode: when no Si473x answers at boot, the UI opens normally on simulated radio data (`include/DemoSI4735.h`).
- Encoder acceleration for frequency tuning and the antenna capacitor (SETUP "Tune accel.": OFF, LOW, MED, HIGH; default MED).
- SETUP "Ant switch" (OFF, FM HIGH, FM LOW): drives GPO1 of the Si473x for an external antenna switch.
- The BFO offset is shown beside TUNE in SSB and CW.

### Changed

- Changed settings are saved once, 10 s after the last change, instead of every 5 s: turning the dial no longer writes
  the flash. Memories stored, renamed or erased on the radio are now saved at once.
- On FM the MODE key, greyed out before, switches between stereo and forced mono and shows STEREO or MONO; the MONO key
  of the second page is gone and its place is empty.
- SETUP "Vertical screen" asks for confirmation before it turns the display.
- Screen changes take about half the time (main screen 330 to 160 ms): the program flash runs in quad mode at
  80 MHz, the TFT SPI clock is 80 MHz (was 40), and LVGL invalidation is off while a screen is being rebuilt.
- The SCOPE graph is written straight into the draw buffer: a full repaint takes about a third of the time, with the
  same picture.
- Less memory and flash: LVGL pool of 32 kB (was 40), libc `sprintf` and string functions in LVGL, one copy of the key
  table, 8 kB display task stack.
- The default memories dialog asks "DEFAULT MEMORIES?", like its SETUP row.
- SETUP options apply and are saved at once; BACK no longer asks "SAVE CHANGES?". "Default memories" and "Reset to factory" ask for a YES and reboot.
- No SETUP row is greyed by the current band or mode.
- Arduino-ESP32 core 3.x, through the pioarduino platform 55.03.313.
- The interface is drawn with LVGL 9.4 (widgets, partial 24 line buffer, 32 kB pool); TFT_eSPI only drives the panel.
  Static RAM rose from 35 to 93 kB and flash from 540 to 657 kB.
- The last key of the second page is NEXT (was BACK): the third page has BACK.
- The single sketch is split into modules in `src/`: `control`, `display`, `display_task`, `input`, `radio`, `state`, `storage`, `ui_buttons`, `ui_memo`, `ui_scan`, `ui_setup` and `ui_widgets` (with `display_new` and `ui_fonts`), plus the `Rotary` encoder class and the `uitest` hook. Headers are in `include/`.
- Remaining non-English text is translated to English.
- New interface in the style of the Yaesu FT-710: palette, fonts (Lato, Noto Sans), keys with caption and value, filter shape, and key names. The S-meter keeps its style. Several keys moved.
- Drawing is separate from control: `control.cpp` builds a `UiState` snapshot and `display.cpp` draws it, the only module that uses the display.
- The display has its own FreeRTOS task on core 0; touch, encoder and radio stay responsive while the screen repaints. A touch is taken only once the screen it acts on is shown.
- RDS reading and the end of a seek no longer stall the input.
- `tools/uitest.py stress SECONDS` sends random input and checks for reboots; the `perf` line reports the display task's stack margin.
- Letters and digits have smoothed edges (4 bit fonts); the 6x8 font of the meter scale, radio text and INFO does not.
- Key, list and dialog bitmaps and the old fonts are gone.
- The EEPROM settings marker changed (`EEPROM_LAYOUT_MARKER` in `include/config.h`). The first boot after upgrading resets the settings to defaults; saved memories are kept.
- Settings, touch calibration, chip options and memory bank moved from the EEPROM emulation to NVS keys. The first boot copies them once and leaves the old data in place. INFO shows the NVS use.

### Fixed

- The touch that wakes the screen saver no longer also presses the key under the finger.
- FM and RDS keys are active on FM only.
- Switching from FM to SW no longer sets the antenna capacitor to 256 instead of 1.
- The firmware's seek thresholds and the FM seek limits (64 MHz option included) survive a band or mode change.
- A tuning step off the channel raster no longer goes past a band limit.
- A SETUP or MONO change is no longer lost when the radio is switched off within 5 s.
- BFO is a dialog over the page (encoder, -, +, step, CLOSE) instead of replacing the frequency.
- Touch calibration in SETUP > HARDWARE; holding the encoder switch at power-up discards it.
- A tap acts once: a finger kept down no longer toggles SETUP options, recalls a memory row again or repeats keys
  several times a second.
- FM presets: the screen shows the frequency of the preset as soon as it is tuned.
- The last keys of the WIDTH lists stay inside the panel in landscape.
- "Freq. not supported" stays on the keypad for a second instead of flashing by.
- The squelch keeps working while the screen saver is shown.
- After an SW seek the tuning limits follow the GEN band.
- The attenuator setting is no longer lost after leaving the scope.
- Memory and preset recall in SSB lands on the stored frequency, with the band's own BFO calibration.
- Changing band, mode, bandwidth or step no longer unmutes the radio.
- The SSB settings are applied when switching from FM.
- Leaving the memory screen by the title ends edit and delete mode, and the tap no longer reaches the second page.
- FM frequencies such as 64.2 MHz are no longer tuned 10 kHz low.
- The squelch adjustment ends on another key, or 30 s after the last knob turn.
- A keypad entry no longer replaces the saved tuning step.
- Out-of-range saved settings and memory slots fall back to defaults.
- The RCL double tap restores the SSB tune offset and no longer changes the BFO calibration of the band.
- The squelch adjustment no longer writes to the backlight PWM.
- `MuteAud()` tested `AudioMut = true` (an assignment) instead of a comparison.
- The first SCOPE since boot on a narrow band (60M, 630M) no longer freezes.
- Memories: finishing a name past its last character keeps the mode; names are always terminated; tapping below the last preset does nothing; a blank board now gets the default memories.
- FM presets: a preset list that also holds AM memories no longer reads past its end.
- Keypad entries of 10000 kHz and above no longer overflow their buffer.
- SCOPE: no out-of-bounds access when the whole view is outside the band.
- "Default memories" and "Reset to factory" are saved before the reboot.
- CW-U survives a reboot instead of adding another 700 Hz each time it is selected again.
- RDS clock minutes are correct in half-hour time zones.
- The SQL button works with the dimmer disabled, and leaving SQL, BFO or ATT redraws the button of the current page.
- INFO screen: SNR is in dB and the stray ")" before the volume is gone.
- The 18.9-19.02 MHz band is labelled 15M instead of 14M.
- The serial log no longer prints the settings as raw bytes.
- `tools/uitest.py` waits for the board to boot before sending the first command.
- The encoder no longer loses detents while the radio is busy: a fast spin moves by the number of clicks. Tuning applies at most 8 per retune, so it stops when the knob stops.
- Turning the knob to stop a seek only stops it, and turns made on a YES/NO dialog or the INFO screen are no longer applied after it closes.
- Turning extended FM off raises a lower FM frequency to the new limit.
- CW-U is removed cleanly by SCOPE, the FM button, memory and preset selection and the frequency swap, so its 700 Hz no longer stays behind.
- Tapping empty space in the BAND, HAM and frequency keypad screens keeps CW-U.
- Memory names are no longer altered by the preset list.
- The screen saver shows the right scope frequency in portrait.
- The greyed-out seek keys no longer start a seek in SSB.
- Greyed-out keys now always match what they do (BFO/STEP, memory keys on the preset list, SCOPE STEP).
- Portrait FM: the recall (RCL) frequency is no longer erased by the empty station name box or cut by the "MHz" unit.
- ERASE on an empty memory slot is refused again, and scrolling to an empty slot or changing bank cancels a pending erase.
- Panning the scope fills the new columns at the base line.
- A tap on the scope's STEP, MODE, RSSI or SNR boxes no longer closes the scope.
- The RCL double tap remembers CW-U.

### Removed

- SI5351 clock support: the code, its `USE_SI5351` switch and the BFO calibration step. The two EEPROM fields it used are kept as reserved bytes, so the stored layout is unchanged.
- Unused code: the SNR squelch branch, unused globals, defines and functions, commented-out code and empty branches.
- The "retro" dial interface, its button, and its band table.
- The "Digit backlight" option.
- Russian language support: the Cyrillic fonts, the language option and the Russian texts.

## Previous versions

Condensed from the header comment of `SI4735_2.8_TFT_QEXTeam_V4.05_Dark.ino`, with the commit history from `git log`.

- V4.05 Dark, 22-09-2022, QEX Team: full rebuild of design and functionality (BRAZIL PY bands).
- Lyle Hancock, 17-09-2022: squelch function; the "CHIP" button replaced by "SQLCH".
- IU4ALH, 15-05-2022: full RDS services (station name, news and info, time station); LED colors on the S-meter bar.
- V4.0, 23-02-2022, Binns: full rebuild of design and functionality.
- V3.4, 24-11-2021: bug support; memory for the BFO in each band when the crystal is in use.
- V3.3, 02-11-2021: no notes in the header.
- V3.2.6b, 29-10-2021: 5351 calibration.
- V3.2.4, 03-10-2021: 100 Hz and 10 Hz steps in SSB; SI5351 added, replacing the crystal and also used as BFO; steps and bandwidth per modulation stored in memory.
- V3.2.3, 29-09-2021: sprite buttons by Jim Yasuda.
- The sketch is based on the SI4735 library by Ricardo PU2CLR.

Repository history (commit dates):

- 2022-07-08: sources from Bernard Binns added; PP5FMM changes; QEX Team updates.
- 2022-07-15: QEX Team full rebuild.
- 2022-09-23: V4.05 updates from PP5FMM.
