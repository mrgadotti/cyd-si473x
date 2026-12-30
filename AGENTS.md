# AGENTS.md

Guidance for coding agents. README.md is the user documentation. This file says how to build, test and change the code,
and lists what breaks when ignored.

## Build and test

- Environments (platformio.ini): `cyd` (default, radio RESET on GPIO5), `cyd-si4732` (radio RESET on GPIO16,
  `BOARD_CYD_SI4732`, macsbug's wiring), `cyd-uitest` (`cyd` plus `UI_TEST`, the serial hook used by `tools/uitest.py`),
  `original` (`BOARD_ORIGINAL`, the hardware of the V4.05 sketch, not a CYD) and `original-uitest` (`original` plus
  `UI_TEST`).
- Build: `pio run -e cyd`.
- `Makefile`: wrapper for Linux and Windows (`make help`): build, upload, erase, clean, `make doc` (manual PDFs). Keep
  its recipes free of shell-specific commands. `make erase` deletes the whole flash: never run it in a test.
- Upload: always pass the port, for every environment: `pio run -e cyd -t upload --upload-port PORT`.
- Serial monitor: `pio device monitor`, 115200 baud. Opening the serial port can reboot the board. Do not open it while
  another session uses the board. `tools/uitest.py` clears DTR before it opens the port, for the same reason.
- `python3 tools/uitest.py selftest` checks the script without a board. The script needs pyserial.
- The UI test on the board: `python3 tools/uitest.py --port PORT shot|touch|hold|drag|enc|wait|http|perf|stress|clock|selftest`
  (commands are listed in docs/ui-test.md). `enc` is never accelerated. `http` asks the board's own web server over
  loopback, so it needs Wi-Fi on but no network. A screen dump takes about 14 s.
- Host tests, no board needed:
  - `g++ -Wall -I include tools/test_tuning.cpp -o /tmp/tt && /tmp/tt` (include/tuning.h).
  - Web data (include/web_data.h): `g++ -Wall -I include -I ~/.platformio/packages/framework-arduinoespressif32-libs/esp32/include/json/cJSON tools/test_web_data.cpp src/web_data.cpp -l:libcjson.so.1 -o /tmp/tw && /tmp/tw`.
  - FT8/FT4 and CW decoders (src/digi_core.cpp): tools/test_digi.cpp, the build command is in its header.
  - VFO and CB logic (include/vfo.h, include/cb.h): `g++ -Wall -I include tools/test_vfo_cb.cpp -o /tmp/tv && /tmp/tv`.
  - Unlock hold (include/hold.h): `g++ -Wall -I include tools/test_hold.cpp -o /tmp/th && /tmp/th`.
  - Save rest time (include/rest.h): `g++ -Wall -I include tools/test_rest.cpp -o /tmp/tr && /tmp/tr`.
  - Old EEPROM import (include/legacy_eeprom.h): `g++ -Wall -I include tools/test_legacy_eeprom.cpp -o /tmp/tl && /tmp/tl`.
  - Battery math (include/battery.h): `g++ -Wall -I include tools/test_battery.cpp -o /tmp/tb && /tmp/tb`.
  - RDS decoder (include/rds.h): `g++ -Wall -I include tools/test_rds.cpp -o /tmp/trds && /tmp/trds`.
  - Theme contrast (include/ui_theme.h): `g++ -Wall -I include tools/test_theme.cpp -o /tmp/tth && /tmp/tth`.
- Do not claim a test passed unless you ran it and read its output.
- `platformio.ini` must not let the SI4735 library's `patch_full.h` win: src/radio.cpp includes ours by relative path.

## Layout

The file table is in docs/development.md ("Source layout"). In short:

- `src/main.cpp`: `setup()`, `loop()`, boot order.
- loopTask (core 1): `control.cpp` (`publish()` builds the snapshot), `input.cpp`, `radio.cpp`, `storage.cpp`, `vfo.cpp`
  (VFOs, band stack, CB grid, theme and UTC offset in NVS), `netclock.cpp`, `ui_buttons.cpp`, `ui_setup.cpp`,
  `ui_memo.cpp`, `ui_scan.cpp`, `web_radio.cpp`, `radio_sleep.cpp`.
- display task (core 0): `display.cpp`, `display_new.cpp`, `display_rssi.cpp`, `display_task.cpp`, `ui_widgets.cpp`,
  `ui_fonts.cpp`. Colours: `include/ui_theme.h`. Key positions: `include/ui_layout.h`.
- DIGI and CW: `digi.cpp` (task on core 0, audio and buffers), `digi_core.cpp` (DSP, host tested), `ui_digi.cpp`
  (loopTask), `display_digi.cpp` (display task), `lib/ft8_lib`, `lib/esp32-fft`.
- Wi-Fi (core 0): `net.cpp` (Wi-Fi state, mDNS, HTTP server), `web_data.cpp` (parsing and validation), `web/index.html`
  (embedded in flash).
- Chip: `chip_settings.cpp`, `include/DemoSI4735.h` (demo mode), `include/patch_full.h` (SSB patch, not GPL, see below).
- Shared state: `state.cpp` and `include/state.h`. Include `state.h`, not `config.h`. Shared globals carry the `g_` prefix.
- `tools/`: the UI test script and the host tests. `src/uitest.cpp` is the firmware side of the test hook.
- Pure headers, no hardware: `tuning.h`, `vfo.h`, `cb.h`, `hold.h` (LOCK), `rest.h` (save delay), `rds.h` (RDS decoder),
  `battery.h` (ratio and percent), `legacy_eeprom.h` have host tests; `smeter.h` (S-meter scale) has none.

## Architecture

- `loopTask` (core 1, Arduino `loop()`): touch, encoder, SI473x over I2C, NVS, battery, beeper, backlight, serial.
  `publish()` (src/control.cpp) builds a `UiState` snapshot. When it differs from the last one, it goes to the display
  task through a one-slot mailbox (`displaySend`). In UI_TEST builds `publish()` asserts that it runs on core 1.
- `display` task (core 0, src/display_task.cpp): the only user of LVGL and TFT_eSPI. It calls `displayInit()`, `render()`
  and, in UI_TEST builds, `dumpScreen()`. It redraws every 20 ms.
- Feedback: the display records `g_shownSeq` and `g_shownScreenSeq`. `publishShown()` waits up to 500 ms for a state
  that the next one would replace at once. `readTouch()` (src/input.cpp) takes no touch until `isScreenShown()` says
  the screen it acts on is up, or 1 s has passed.
- Web page: the `net` and `httpd` tasks on core 0 (src/net.cpp), started only when Wi-Fi is on. JSON is parsed and
  validated in src/web_data.cpp; the radio and the storage are reached only through `webSubmit()`, carried out by
  `webPoll()` on loopTask (src/web_radio.cpp).
- `g_scanMux` guards the scope arrays (`g_scanRssiY`, `g_scanSnr`, `g_isScanColumnMarked`), which the sweep writes.
  Hold it to move several columns or to copy them. Never hold it to draw.
- `saveIfDue()` writes the settings once they have been unchanged for 10 s (include/rest.h). A value that changes by
  itself must not be in `StoredSettings` or it is never saved. A user setting does not wait: call
  `saveSettings()` after a tap, `saveSoon()` for a value that changes with every detent.

## Rules that break things

- **Web requests:** never touch the radio, the storage or a `g_` global that changes from src/net.cpp. A new loop that
  blocks loopTask for long calls `webPoll()`: `WEB_DEFER` and leave when `webHasChange()`, or `WEB_REFUSE`.
- **Memory with Wi-Fi on:** static DRAM is nearly full (about 5 kB left in the static segment), so put new buffers on
  the heap. `heap` of the `perf` line counts 40 kB of IRAM that `malloc` cannot use: read `heap8` (about 50 kB idle
  with the access point, far less while a request runs). Do not build large cJSON trees.
- **DIGI and CW memory:** they do not fit beside Wi-Fi (heap estimate on the 3 kHz span: FT8 98 kB, FT4 61 kB, CW 44 kB,
  against about 50 kB free with the access point). `releaseNetwork()` (src/digi.cpp) calls `netSleep(true)` after waiting for the
  clock, and BACK (src/ui_digi.cpp) calls `netSleep(false)`. A new way to leave those screens must do both `digiStop()`
  and `netSleep(false)`. While one is open, web changes are refused and the screen saver does not run.
- **ADC1 while DIGI or CW is open:** the sampler owns it. No `analogRead()` of an ADC1 pin then: the CYD battery
  (GPIO35, shared with the audio input) is skipped. On the original radio the encoder switch (GPIO33) is a second
  channel of the sampler, and `isEncoderPressed()` reads `g_sampledSwitch` while it runs.
- **Partitions:** `min_spiffs.csv`. NVS (everything the radio stores) must keep offset 0x9000 and size
  0x5000.
- **Display:** call LVGL and the TFT only from the display module (src/display.cpp, src/display_new.cpp,
  src/display_rssi.cpp, src/ui_widgets.cpp, src/ui_fonts.cpp), on the display task. It reads no hardware and no `g_`
  state, except the scope arrays copied under `g_scanMux` in display.cpp. Everything it shows comes from `UiState`.
- **Colours:** only the `UI_` names of include/ui_theme.h, which read the theme in use (`g_palette`): evaluate them on the
  display task, never in a static initialiser. A new colour needs a value in every palette (YAESU, ICOM and LIGHT); tools/test_theme.cpp checks the
  contrast of LIGHT. Text on a filled badge or key is `UI_ON_FILL`, not `UI_WHITE` (the foreground, dark in LIGHT).
- **LVGL draws only:** there is no LVGL input device and no event callback. Touch is hit tested on core 1 against
  include/ui_layout.h; a pressed or checked look comes from `UiState`.
  The exceptions are the CW text and the keyboard (core 1 forwards the touch to an LVGL
  pointer device) and a draw event of the decode table (slot separators, right aligned numbers). The decode list is not
  scrolled by LVGL: core 1 keeps `g_digiEnd` (`digiViewEnd()`, include/digi_core.h) and the table holds the rows in view
  (include/lv_input.h).
- **LVGL memory:** widgets come from a static pool (`LV_MEM_SIZE`, include/lv_conf.h); running out reboots. After adding
  widgets read `lv_mem_max` in the `perf` line. A new widget type must be enabled in lv_conf.h.
- **Redraw:** set widgets with the `uiSet*` helpers, or compare first. An unconditional LVGL setter in an update
  function repaints every 20 ms.
- **New visible value:** add the field to `UiState` (include/ui_state.h), fill it in `publish()`, and set a widget from
  it in the screen's update function. A value that moves or replaces widgets goes into the `wanted` key of `render()`.
  `publish()` compares the whole struct with memcmp, so a new field also makes a new snapshot. `UiState` holds no
  pointers into mutable buffers.
- **SI473x library calls:** a library method the sketch newly calls and that touches I2C must be shadowed in
  include/DemoSI4735.h first. Without a chip the library waits forever. Shadowed methods are not virtual, so call them
  through `g_si4735`, which is a `DemoSI4735`.
- **No invented data:** simulated signal, RDS and clock values exist only in demo mode (`isDemo`, include/DemoSI4735.h).
- **Stored structs are frozen:** `StoredSettings` (164 bytes), `MemorySlot` (24 bytes), `ChipSettings` and
  `TouchCalibration` are stored as raw bytes in the NVS namespace `store`, one key each (include/legacy_eeprom.h). A
  value of another size is ignored at load, so a size change needs a conversion or the memories are lost. Keep the field
  order, the reserved fields (`reserved1`, `reserved2`) and bit 0 of `optionFlags`. A change of meaning needs a new
  `SETTINGS_LAYOUT_MARKER` (include/config.h): the next boot writes the default settings and keeps the memory bank.
- **Old EEPROM emulation:** `storageBegin()` copies its blob (NVS namespace and key `eeprom`) once, at the offsets of
  include/legacy_eeprom.h, which never change, and writes the `imported` key last. The blob is never erased (rollback).
  Never clear `store`, or the old data comes back. A failed save returns false and is retried by `saveIfDue()`.
- **NVS space:** 504 usable entries of 32 bytes (0x5000, one page reserved). Worst case: the old blob 68, `store` 80,
  `radio` 35, `net` 12, PHY calibration 67, plus 68 while a blob is rewritten: 330. What the Wi-Fi driver keeps is not
  counted (INFO shows the real use). Count again before adding a key.
- **NVS `radio` namespace** (src/vfo.cpp): what is not in `store`. `Vfo` and the band stack are stored as raw
  bytes: a change of layout or size drops the old value. `CbGrid` values are append only. The theme, the UTC offset
  and the battery type and divider ratio are kept here too. A factory reset clears it.
- **Chip options:** the ids of `ChipSettings` (include/chip_settings.h) are append only (a new one changes the size, see
  above), index 0 is always the default, and a chip power up clears every property and GPIO: `applyBand()` calls
  `applyChipSettings()`.
- **Keys:** key positions live only in include/ui_layout.h, and `buttonRect()` serves both drawing and touch.
  tools/uitest.py repeats some positions (`MEMORY_WRITE_KEYS`, `SETUP_*`, `CONFIRM_NO`): change them together.
- **Original radio** (`BOARD_ORIGINAL`): touch shares the display's SPI bus, so every access goes through
  `beginTransaction()`, and the panel is never read back (`readRect()` leaves the bus write only, which reads as a
  touch); upload only through PlatformIO or after the `write-mem` of docs/original-radio.md (tools/flash_3v3.py); the encoder switch rests at mid supply, so read it only with `isEncoderPressed()`; the backlight
  is active low; the battery pin is on ADC2. Its TFT settings are a full copy of `build_flags` in platformio.ini: add a
  new common flag to both. With Wi-Fi on, a weak USB supply may reboot it. docs/original-radio.md has the pins
  and the power note.
- **LOCK:** `g_isLocked` is never saved (include/state.h). While it is set, `pollLockedPanel()` (src/ui_buttons.cpp)
  drops the encoder turns and runs the 5 s unlock hold (`HoldTimer`, include/hold.h).
- **Sleep:** src/radio_sleep.cpp. An output that must keep its level and a new wake input go in its pin lists. In
  `UI_TEST` builds SLEEP wakes by itself after 10 s (`SLEEP` / `WAKE cause=N` lines).
- **Pins:** only in include/config.h. Touch pins only in include/CydTouch.h. CYD traps:
  - GPIO5 is a strapping pin: the radio RESET line must not be held low at power-up.
  - The microSD slot cannot be used: its pins carry the radio RESET and the encoder.
  - GPIO35 is input only: the battery sense (external divider) or the audio input of DIGI and CW, not both.
  - GPIO21 (backlight) is active high. `setup()` inverts the PWM (`ledcOutputInvert`), so duty 0 is the brightest.
  - Touch runs on its own SPI bus (VSPI). `TOUCH_CS` and `TFT_BL` stay undefined in platformio.ini on purpose.
  - The TFT runs on HSPI (`USE_HSPI_PORT`).
- **Names:** key names follow the Yaesu FT-710. The only brand names on screen are the theme names YAESU and ICOM
  (`THEME_NAMES`, SETUP USAGE). No logo.
- **Wi-Fi access point password:** `AP_PASSWORD` in src/net.cpp is public and documented in docs/web-page.md ("First access" and "Security").
  Change it only together with that section.
- **mDNS name:** NVS `net` key `host`, default `si473x` (`DEFAULT_HOSTNAME`, src/net.cpp). Every entry point goes
  through `normalizeHostname()` (src/web_data.cpp). A renamed board needs `tools/uitest.py --host NAME.local` for `http`.
- **TFT readback:** the panel read is shifted by one colour channel. tools/uitest.py corrects it. Do not change the
  firmware for it.

## Traps

- **Frozen stored structs:** a field change that keeps the size and has no new `SETTINGS_LAYOUT_MARKER` misreads the
  stored values. See "Stored structs are frozen" above.
- **DemoSI4735 must shadow every used I2C method:** a method the sketch newly calls and that talks to the chip has to be
  added to include/DemoSI4735.h. Otherwise the firmware waits forever when no radio is connected.
- **Always pass `--upload-port`:** `pio run -e <env> -t upload --upload-port PORT`, for every environment.
- **Never press MENU CLEAR or FACTORY RESET in tests:** MENU CLEAR is the RESET key of SETUP (`resetSetupToDefaults()`:
  default settings, Wi-Fi off). FACTORY RESET is SETUP 13 "Reset to factory" (`DIALOG_FACTORY`: erases the NVS `radio`
  and `net` namespaces, Wi-Fi network and passwords included, then reboots). Neither belongs in a test run, manual or
  scripted. `tools/uitest.py stress` never presses them, nor NAME, STORE, ERASE or a YES (`is_safe()`).
- **Source-only distribution:** the repository ships source code, no binaries (README.md, "Build and upload"). The SSB
  patch in include/patch_full.h is not under the GPL (README.md, "Credits and licences"), so do not add firmware
  binaries, or a build that contains the patch, to the repository or to a release.
- **Wi-Fi secrets:** never write a real Wi-Fi network name or password into a file, a test, a commit or a document.

## Conventions

- Line endings: src/, include/ and README.md are CRLF. Other files are LF. Keep each file's ending.
- Code, comments, identifiers, commit messages and documentation are in English.
- Commits: plain message only. No AI co-author trailer and no "generated with" line.
- Documentation: README.md is the user documentation; this file is for agents.
