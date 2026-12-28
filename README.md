# cyd-si473x

SI473x radio for the ESP32 Cheap Yellow Display.

PlatformIO port of `SI4735_2.8_TFT_QEXTeam_V4.05_Dark` for the ESP32-2432S028R (ILI9341, XPT2046).
Arduino core 3.3.x through the pioarduino platform.

## Build and upload

    pio run -e cyd                  # build
    pio run -e cyd -t upload        # upload
    pio device monitor              # 115200 baud

## Differences from the original sketch

- The "retro" dial interface and its city selector are gone.
- The interface is English only (no Russian texts or Cyrillic glyphs).
- The presets (FM button on the second page, PRESETS bank of the memory screen) are the
  Florianopolis FM stations plus the LW, MW and SW list in `include/Preset.h`.
- The EEPROM layout changed (marker `EEPROM_LAYOUT_MARKER` in `include/config.h`): the first boot over an older
  build writes default settings. The memory bank is kept.

## Source layout

| File | Contents |
|------|----------|
| `src/main.cpp` | `setup()` and `loop()` |
| `include/config.h` | pins, compile-time options, constants, mode, band and button ids |
| `src/state.cpp` | shared globals, band, preset and memory tables, devices |
| `src/control.cpp` | builds the `UiState` snapshot from the radio and UI state |
| `src/display.cpp` | draws every screen from `UiState`; the only user of the display |
| `src/display_task.cpp` | the display task and its mailbox |
| `src/ui_widgets.cpp` | keys, meter, frequency, lists and scope drawing; colours in `include/ui_theme.h` |
| `include/ui_layout.h` | key positions, shared by drawing and touch |
| `src/radio.cpp` | SI473x control, squelch, AGC, RDS, seek, SSB patch |
| `src/input.cpp` | encoder, encoder button, beeper |
| `src/storage.cpp` | EEPROM, options, presets |
| `src/ui_buttons.cpp` | key actions, lists, frequency keypad |
| `src/ui_scan.cpp` | band scanner |
| `src/ui_memo.cpp` | memory bank screen |
| `src/ui_setup.cpp` | setup, info and confirmation screens |
| `include/CydTouch.h` | Resistive touch on its own SPI bus |
| `include/DemoSI4735.h` | demo mode |

Each `src/*.cpp` except `main.cpp`, `state.cpp`, `Rotary.cpp` and `display_task.cpp` (declared in `display.h`)
has a header in `include/`;
`include/state.h` declares the shared types and globals. Include `state.h` rather than `config.h`.
Shared globals carry a `g_` prefix.

## Tasks

| Task | Core | Priority | Stack | Does |
|------|------|----------|-------|------|
| `loopTask` | 1 | 1 | 8192 B | touch, encoder, Si473x (I2C), EEPROM, battery, beeper, backlight, serial |
| `display` | 0 | 1 | 8192 B | the TFT, including its initialisation and rotation |

- `publish()` sends a `UiState` snapshot, when it changed, to a one-slot mailbox: the newest one wins and control
  never waits for a repaint. The display task also redraws every 20 ms (5 ms in the saver) for the animations.
- The display reports what it drew (`g_shownSeq`, `g_shownScreenSeq`). Control waits for that, bounded, for states
  the next one would replace at once (`publishShown()`), and takes no touch until the screen it would act on is up.
- The scope columns are shared arrays: `g_scanMux` is held to move several of them or to copy them, not to draw.
- Only `src/display_task.cpp` calls `displayInit()`, `render()` and `dumpScreen()`; the UI test build asserts it.

## Connections

| Signal         | GPIO | Where on the board                               |
|----------------|------|--------------------------------------------------|
| Si4735 SDA     | 27   | connector CN1                                    |
| Si4735 SCL     | 22   | connector CN1                                    |
| Si4735 RESET   | 5    | microSD slot, CS                                 |
| Encoder A      | 18   | microSD slot, CLK                                |
| Encoder B      | 19   | microSD slot, MISO                               |
| Encoder switch | 23   | microSD slot, MOSI                               |
| Battery sense  | 35   | connector P3, needs an external voltage divider  |
| Beeper         | 26   | onboard speaker amplifier                        |
| Backlight      | 21   | onboard, active high                             |

The encoder and its switch connect to GND. There is no hardware mute pin; the chip is muted over I2C.

- The SD card cannot be used: its pins go to the reset line and the encoder.
- GPIO5 is a strapping pin: the radio RESET line must not be held low at power-up.

## Demo mode

If no Si473x answers at boot, the screen shows "Si4735/32 not detected / DEMO MODE" and the
interface runs on simulated data (signal peaks every 400 kHz on FM, RDS station "DEMO").

## Touch calibration

Resistive panels differ. Adjust the `TOUCH_RAW_*` values in `include/CydTouch.h` if touches land off target.

## UI test

    pio run -e cyd-uitest -t upload
    python3 tools/uitest.py --port PORT shot before.png touch 30 200 enc 1 shot after.png

The script needs pyserial. A screenshot takes about 15 s at 115200 baud.

`stress SECONDS` sends random touches and encoder turns and fails on a reboot or a panic. It never touches NAME,
STORE or ERASE of the memory screen, the RESET key or page of SETUP, or a YES. Other settings do change.

## Credits

- [PU2CLR SI4735 Library for Arduino](https://github.com/pu2clr/SI4735), by Ricardo Caratti
- [SI4735-Radio-ESP32 touchscreen firmware](https://github.com/pe0mgb/SI4735-Radio-ESP32-Touchscreen-Arduino), by Gert Baak (PE0MGB)
- Redesign by Binns, and V4.05 Dark by the QEX Team
- Rotary encoder class by Ben Buxton
