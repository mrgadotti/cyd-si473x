# CLAUDE.md

Guidance for coding agents. README.md is the user documentation. This file lists what breaks when ignored.

## Build and test

- Default env `cyd`: `pio run -e cyd`. Upload: `pio run -e cyd -t upload`.
- `cyd-si4732`: same as `cyd`, but the radio RESET is GPIO16 (`BOARD_CYD_SI4732`, macsbug's wiring).
- `cyd-uitest`: `cyd` plus `UI_TEST`, which adds the serial hook used by `tools/uitest.py`.
- `python3 tools/uitest.py selftest` checks the script without a board.
- `platformio.ini` must not let the SI4735 library's `patch_full.h` win: src/radio.cpp includes ours by relative path.
- Host tests: `g++ -Wall -I include tools/test_tuning.cpp -o /tmp/tt && /tmp/tt` (include/tuning.h), and for the web
  data (include/web_data.h): `g++ -Wall -I include -I ~/.platformio/packages/framework-arduinoespressif32-libs/esp32/include/json/cJSON
  tools/test_web_data.cpp src/web_data.cpp -l:libcjson.so.1 -o /tmp/tw && /tmp/tw`. VFO and CB logic (include/vfo.h,
  include/cb.h): `g++ -Wall -I include tools/test_vfo_cb.cpp -o /tmp/tv && /tmp/tv`.
  The UI test (`tools/uitest.py shot|touch|enc|perf|http|stress`) is the automated check on the board. `enc` is never
  accelerated. `http` asks the board's own web server over loopback, so it needs no network, only Wi-Fi on.
- Uploads and serial access need the board. Opening the serial port can reboot it. A screen dump takes about 14 s.
  Do not open the port while another session uses the board.

## Architecture

- `loopTask` (core 1, Arduino `loop()`): touch, encoder, SI473x over I2C, EEPROM, battery, beeper, backlight, serial.
  `publish()` (src/control.cpp) builds a `UiState` snapshot. When it differs from the last one, it goes to the display
  task through a one-slot mailbox (`displaySend`). In UI_TEST builds `publish()` asserts that it runs on core 1.
- `display` task (core 0, src/display_task.cpp): the only user of LVGL and TFT_eSPI. It calls `displayInit()`, `render()` and,
  in UI_TEST builds, `dumpScreen()`. It redraws every 20 ms.
- Feedback: the display records `g_shownSeq` and `g_shownScreenSeq`. `publishShown()` waits up to 500 ms for a state
  that the next one would replace at once. `readTouch()` (src/input.cpp) takes no touch until `isScreenShown()` says
  the screen it acts on is up, or 1 s has passed.
- Web page (web/index.html, embedded in flash): `net` task and `httpd` task on core 0 (src/net.cpp), started only
  when Wi-Fi is on. JSON is parsed and validated in src/web_data.cpp; the radio and the EEPROM are reached only through
  `webSubmit()`, carried out by `webPoll()` on loopTask (src/web_radio.cpp).
- `g_scanMux` guards the scope arrays (`g_scanRssiY`, `g_scanSnr`, `g_isScanColumnMarked`), which the sweep writes.
  Hold it to move several columns or to copy them. Never hold it to draw.
- `saveIfDue()` writes the changed EEPROM bytes at most every 5 s. A user setting does not wait for it: call
  `saveSettings()` after a tap, `saveSoon()` for a value that changes with every detent.

## Rules that break things

- **Web requests:** never touch the radio, the EEPROM or a `g_` global that changes from src/net.cpp. A new loop that
  blocks loopTask for long calls `webPoll()`: `WEB_DEFER` and leave when `webHasChange()`, or `WEB_REFUSE`.
- **Memory with Wi-Fi on:** static DRAM is nearly full (about 12 kB left in the static segment), so put new buffers on
  the heap. `heap` of the `perf` line counts 40 kB of IRAM that `malloc` cannot use: read `heap8` (about 50 kB idle
  with the access point, far less while a request runs). Do not build large cJSON trees.
- **Partitions:** `min_spiffs.csv`. NVS (the EEPROM emulation and the Wi-Fi settings) must keep offset 0x9000 and size
  0x5000.
- **Display:** call LVGL and the TFT only from the display module (src/display.cpp, src/display_new.cpp,
  src/display_rssi.cpp, src/ui_widgets.cpp, src/ui_fonts.cpp), on the display task. It reads no hardware and no `g_` state, except the scope
  arrays copied under `g_scanMux` in display.cpp. Everything it shows comes from `UiState`.
- **Colours:** only the `UI_` names of include/ui_theme.h, which read the theme in use (`g_palette`): evaluate them on the
  display task, never in a static initialiser. A new colour needs a value in every palette.
- **LVGL draws only:** there is no LVGL input device and no event callback. Touch is hit tested on core 1 against
  include/ui_layout.h; a pressed or checked look comes from `UiState`.
  The one exception is the keyboard screen: core 1 forwards the touch to an LVGL pointer device (include/lv_input.h).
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
- **EEPROM:** `StoredSettings` (164 bytes) and `MemorySlot` (24 bytes) are frozen by static_asserts in include/state.h.
  Keep the field order and sizes, and keep the reserved fields (`reserved1`, `reserved2`) and bit 0 of `optionFlags`.
  Any layout change needs a new `EEPROM_LAYOUT_MARKER` in include/config.h. The next boot then writes the default
  settings, and the memory bank is kept.
- **NVS `radio` namespace** (src/vfo.cpp): what did not fit the EEPROM. `Vfo` and the band stack are stored as raw
  bytes: a change of layout or size drops the old value. `CbGrid` values are append only. A factory reset clears it.
- **Touch calibration:** `TouchCalibration` sits at `EEPROM_TOUCH_OFFSET`, between the settings and the memory bank.
- **Chip options:** `ChipSettings` (include/chip_settings.h) follows it at `EEPROM_CHIP_OFFSET`. Its ids are append only,
  index 0 is always the default, and a chip power up clears every property and GPIO: `applyBand()` calls
  `applyChipSettings()`. The block ends where the memory bank starts: there is no room for another id.
- **Keys:** key positions live only in include/ui_layout.h, and `buttonRect()` serves both drawing and touch.
  tools/uitest.py repeats some positions (`MEMORY_WRITE_KEYS`, `SETUP_*`, `CONFIRM_NO`): change them together.
- **Pins:** only in include/config.h. Touch pins only in include/CydTouch.h. Traps:
  - GPIO5 is a strapping pin: the radio RESET line must not be held low at power-up.
  - The microSD slot cannot be used: its pins carry the radio RESET and the encoder.
  - GPIO35 (battery sense) is input only and needs an external voltage divider.
  - GPIO21 (backlight) is active high. `setup()` inverts the PWM (`ledcOutputInvert`), so duty 0 is the brightest.
  - Touch runs on its own SPI bus (VSPI). `TOUCH_CS` and `TFT_BL` stay undefined in platformio.ini on purpose.
  - The TFT runs on HSPI (`USE_HSPI_PORT`).
- **Names:** key names follow the Yaesu FT-710. No Yaesu name or logo is shown on the screen.
- **Includes:** include `state.h`, not `config.h`. Shared globals carry the `g_` prefix.
- **TFT readback:** the panel read is shifted by one colour channel. tools/uitest.py corrects it. Do not change the
  firmware for it.

## Conventions

- Line endings: src/ and include/ are CRLF, and so is README.md. Keep each file's ending. Other files are LF.
- Code, comments, identifiers and commit messages are in English.
- Commits: plain message only. No AI co-author trailer and no "generated with" line.
