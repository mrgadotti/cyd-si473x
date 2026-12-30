# cyd-si473x

SI473x radio firmware for the ESP32 Cheap Yellow Display (ESP32-2432S028R: ILI9341 display, XPT2046 touch).

PlatformIO port of `SI4735_2.8_TFT_QEXTeam_V4.05_Dark`, built on Arduino-ESP32 3.x through the pioarduino platform
(version in `platformio.ini`). Version history: [CHANGELOG.md](CHANGELOG.md).

Base project: [SI4735_2.8_TFT_QEXTeam](https://github.com/mrgadotti/SI4735_2.8_TFT_QEXTeam).

## Screens

Captured from the board in demo mode (no Si473x connected, simulated signal). The full set is in [docs/screens.md](docs/screens.md).

| Main, HF SSB | NEW, page 1 | RSSI |
|---|---|---|
| ![Main page on HF](docs/screens/main-hf-ssb-usb.png) | ![NEW screen, page 1](docs/screens/new-page-1.png) | ![RSSI screen](docs/screens/rssi-screen.png) |
| **DIGI, FT8 (demo)** | **DIGI, FT4 (demo)** | **CW decoder (demo)** |
| ![DIGI screen in FT8](docs/screens/digi-ft8.png) | ![DIGI screen in FT4](docs/screens/digi-ft4.png) | ![CW decoder screen](docs/screens/cw-screen.png) |

## Features

- AM and FM reception, LSB, USB and CW on the Si473x. Bands from LW to 10 m, CB and GEN. FM can start at 64 MHz (setup option).
- FT8 and FT4 receive with a waterfall and a decode table, and a CW decoder (see [DIGI and CW](docs/digi-and-cw.md#digi-and-cw)).
- Station presets (FM, MW, LW, SW) and a memory bank with names.
- RDS station name, text and clock.
- Tuning by encoder, touch keypad or seek. SSB tuning digits, BFO, bandwidth and step selection.
- Squelch, volume, attenuator, AGC and a dimmer.
- A [LOCK key](docs/user-interface.md#key-pages) that locks the touch screen and the encoder, and a [SLEEP key](docs/user-interface.md#key-pages) that stops the ESP32
  to reduce the noise it adds to reception.
- Encoder acceleration, and an output for an external [antenna switch](docs/hardware.md#antenna-switch).
- Band scope (SCOPE) with span and auto scale.
- Two VFOs and a band stack (see [VFOs](docs/user-interface.md#vfos)), and [CB channels](docs/user-interface.md#cb-channels).
- A [NEW screen](docs/user-interface.md#new-screen) with a needle S-meter, both VFOs and function keys, an [RSSI screen](docs/rssi-and-fm.md#rssi-screen)
  with a signal graph, and an [FM screen](docs/rssi-and-fm.md#fm-screen) that shows the RDS data of the station.
- Interface drawn with LVGL 9, in the YAESU, ICOM or LIGHT colours ([Theme](docs/user-interface.md#theme)).
- Adjust popups for volume, squelch, attenuator and dimmer, and framed dialogs in the FT-710 style ([Popups](docs/user-interface.md#popups-and-dialogs)).
- Portrait or landscape screen, screen saver, battery readout, beeper.
- Optional Wi-Fi, set up on the radio with a status window, and a [web page](docs/web-page.md#web-page): control, memory editor, backup
  and restore. Off by default. With Wi-Fi joined, the main pages show a clock from NTP.
- Demo mode when no Si473x answers (see [Demo mode](docs/user-interface.md#demo-mode)).

## Build and upload

Source code only, no binaries. Step by step with VS Code: [docs/INSTALL.md](docs/INSTALL.md).

    pio run -e cyd                   # firmware (default environment)
    pio run -e cyd -t upload --upload-port PORT
    pio run -e cyd-si4732            # radio wired as in docs/README.md
    pio run -e cyd-uitest -t upload --upload-port PORT  # test build, see UI test
    pio run -e original              # the original radio, not a CYD
    pio run -e original-uitest       # its test build
    pio device monitor               # 115200 baud

With GNU make, `make` lists the shortcuts: `make all`, `make <env>`, `make upload ENV=<env> PORT=<port>`, `make doc` (manual
PDFs) and `make erase ENV=<env> PORT=<port>`, which deletes everything on the board.

The environments, and the radio RESET pin of each, are in [docs/INSTALL.md](docs/INSTALL.md#environments).

## Documentation

- [Installation and environments](docs/INSTALL.md): PlatformIO in VS Code, the build environments, troubleshooting.
- [Hardware](docs/hardware.md): pins of the CYD environments and the antenna switch. The SI4732 wiring and the schematic are in [docs/README.md](docs/README.md).
- [Original radio](docs/original-radio.md): the `original` environment on the hardware of the V4.05 sketch.
- [Battery](docs/battery.md): the divider, the battery type and the readout.
- [User interface](docs/user-interface.md): boot, key pages, VFOs, CB channels, NEW and S-meter, theme, popups, gestures, BFO, demo mode, touch calibration.
- [RSSI and FM screens](docs/rssi-and-fm.md): the signal graph and the RDS data.
- [DIGI and CW](docs/digi-and-cw.md): the FT8, FT4 and CW decoders and the audio input.
- [Web page and Wi-Fi](docs/web-page.md): Wi-Fi setup, the address, the web page, backups and security.
- [Settings](docs/settings.md): what is saved and where, the memory bank, the SETUP options.
- [Screens](docs/screens.md): every screenshot.
- [UI test](docs/ui-test.md): the serial test script for the board.
- [Development](docs/development.md): source layout and tasks. For coding agents: [AGENTS.md](AGENTS.md).

## Credits and licences

This project is licensed under the GNU General Public License v3.0: see [LICENSE](LICENSE).

The licence does **not** cover:

- the SSB patch in `include/patch_full.h`;
- the schematic `docs/cyd-si4732-schematic.png`, which belongs to its author (see [docs/README.md](docs/README.md)).

CYD port, LVGL interface and web page: PP5MGT - Marcelo Gadotti <pp5mgt@outlook.com>
