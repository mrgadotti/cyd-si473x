# Development

Source layout and tasks of the firmware. The build and test commands, and the rules for changing the code, are in [AGENTS.md](../AGENTS.md).

## Source layout

| File | Contents |
|------|----------|
| `src/main.cpp` | `setup()` and `loop()`, boot sequence |
| `include/config.h` | pins, compile-time options, constants, mode, band and button ids, settings marker |
| `src/state.cpp` | shared globals, band, preset and memory tables, devices |
| `src/control.cpp` | `publish()` builds the `UiState` snapshot; `publishShown()`, `isScreenShown()` |
| `include/hold.h` | the 5 s hold that unlocks the panel (LOCK key) |
| `include/rest.h` | the 10 s rest before changed settings are saved |
| `include/battery.h` | divider ratio from a measured voltage, percent of each battery type |
| `include/rds.h` | the RDS decoder: what of the received groups is trusted and shown |
| `include/smeter.h` | the S-meter scale: RSSI to the bar length (see [S-meter](user-interface.md#s-meter)) |
| `include/ui_state.h` | `UiState`, the snapshot the display draws |
| `src/display.cpp` | builds every screen out of LVGL widgets from `UiState`; TFT_eSPI only pushes the pixels |
| `src/display_new.cpp` | the NEW screen |
| `src/display_rssi.cpp` | the RSSI screen and the signal history of its graph |
| `src/radio_sleep.cpp` | the SLEEP key: light sleep and the wake inputs |
| `src/display_fm.cpp` | the RDS readouts of the FM screen, in place of the S-meter |
| `src/vfo.cpp`, `include/vfo.h`, `include/cb.h` | the VFOs, band stack, CB grids and the stored screen |
| `src/ui_fonts.cpp` | the bitmap fonts as LVGL fonts, scaled and slanted for the NEW and RSSI screens |
| `include/lv_conf.h` | LVGL options: memory pool, widgets, colour formats |
| `src/display_task.cpp` | the display task and its mailbox (declared in `display.h`) |
| `src/ui_widgets.cpp` | keys, S-meter, labels, filter shape and scope graph; colours in `include/ui_theme.h` |
| `include/ui_layout.h` | key positions, shared by drawing and touch |
| `src/chip_settings.cpp` | Si473x options: values, storing and applying them |
| `src/radio.cpp` | Si473x control, squelch, AGC, RDS, seek, SSB patch (`include/patch_full.h`) |
| `src/input.cpp` | touch and encoder input, encoder button gestures, beeper |
| `include/CydTouch.h` | resistive touch on its own SPI bus, calibration |
| `src/storage.cpp` | stored settings, memory bank, option flags, the import of the old EEPROM emulation |
| `include/legacy_eeprom.h` | the stored keys and the layout of the old EEPROM emulation |
| `src/ui_buttons.cpp` | key actions, lists, frequency keypad |
| `src/ui_scan.cpp` | band scope: sweep and cursor |
| `src/ui_memo.cpp` | memory bank screen |
| `src/ui_setup.cpp` | setup, info and confirmation screens |
| `include/DemoSI4735.h` | demo mode: stands in for the Si473x when no chip answers |
| `include/Preset.h`, `include/Memory.h` | station presets and default memories |
| `src/Rotary.cpp`, `include/Rotary.h` | rotary encoder class |
| `src/net.cpp`, `include/net.h` | Wi-Fi, mDNS and the web server |
| `src/web_data.cpp`, `include/web_data.h` | parsing and validation of what the page sends, the backup files |
| `src/web_radio.cpp`, `include/web_radio.h` | carries out web requests on the control task |
| `web/index.html` | the web page, embedded in flash |
| `src/digi.cpp`, `include/digi.h` | the decoder task: audio input, buffers, FT8/FT4 and CW |
| `src/digi_core.cpp`, `include/digi_core.h` | their DSP, without Arduino (host test `tools/test_digi.cpp`) |
| `src/ui_digi.cpp`, `src/display_digi.cpp` | DIGI and CW screens |
| `lib/ft8_lib`, `lib/esp32-fft` | third party, unmodified |
| `src/uitest.cpp`, `include/uitest.h` | serial test hook, `cyd-uitest` only |
| `include/UiFreq.h`, `UiKey.h`, `UiLarge.h`, `UiSmall.h` | 4 bit (smoothed) bitmap fonts, see [Credits](credits.md#credits-and-licences) |

Include `state.h` rather than `config.h`. Shared globals carry a `g_` prefix. `src/main.cpp` has no header.

## Tasks

| Task | Core | Priority | Stack | Does |
|------|------|----------|-------|------|
| `loopTask` (Arduino `loop()`) | 1 | framework default | framework default | touch, encoder, Si473x (I2C), NVS, battery, beeper, backlight, serial |
| `display` | 0 | 1 | 8192 B | LVGL and the TFT: initialisation, rotation, drawing, screen dump (UI test) |
| `net` | 0 | 1 | 4096 B | Wi-Fi and mDNS; only once Wi-Fi was turned on |
| `httpd` | 0 | 1 | 8192 B | web server; only while Wi-Fi is on |
| `digi` | 0 | 1 | 14 kB | audio input, FT8/FT4 and CW decoding; only while DIGI or CW is open |

- `publish()` hands the newest `UiState` to the display through a one-slot mailbox, only when it changed. The newest one
  wins, and control never waits for a repaint. The display task redraws every 20 ms.
- The display reports what it drew. Where the next state would replace the screen at once, control waits up to 500 ms
  for that (`publishShown()`). A touch is taken only once the screen it acts on is shown, or after 1 s.
- The scope columns are shared arrays. Hold `g_scanMux` to copy or move them, never to draw.
- Memory: LVGL renders 24 lines at a time into a 15 kB buffer and takes its widgets from a 32 kB pool, both static.

