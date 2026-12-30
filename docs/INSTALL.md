# Flashing with PlatformIO in VS Code

This project is distributed as source code only: no prebuilt binaries are published, because the firmware includes the
SSB patch, which the [GPLv3 licence](../LICENSE) does not cover. You build it on your own computer.

## What you need

- ESP32-2432S028R "Cheap Yellow Display", ILI9341 panel, and a USB **data** cable.
- [Visual Studio Code](https://code.visualstudio.com/) and [Git](https://git-scm.com/).
- An internet connection for the first build (toolchain and libraries are downloaded automatically).
- The radio module is optional: without an SI473x the screen opens with demo values.

## Steps

1. In VS Code, open Extensions (`Ctrl+Shift+X`), install **PlatformIO IDE** and restart VS Code when asked.
   If the platform fails to install, use the **pioarduino IDE** extension instead (the project uses the pioarduino
   platform, see `platformio.ini`).
2. Get the source:

       git clone https://github.com/mrgadotti/cyd-si473x.git

3. **File > Open Folder** and choose `cyd-si473x` (the folder that holds `platformio.ini`). Wait for the project to
   finish configuring.
4. Pick the environment in the status bar at the bottom (`env:...`):
   - `cyd`: radio RESET on GPIO5 (default);
   - `cyd-si4732`: radio RESET on GPIO16, wired as in [README.md](README.md).
5. Plug in the board.
6. Click **Build** (check mark in the status bar), then **Upload** (arrow).
7. Optional: **Serial Monitor** (plug icon), 115200 baud.

Check the wiring in [hardware.md](hardware.md) before connecting the radio and the encoder.

## Environments

| Environment | Radio RESET | Notes |
|-------------|-------------|-------|
| `cyd` (default) | GPIO5 | microSD slot CS |
| `cyd-si4732` | GPIO16 | macsbug's SI4732 wiring, green LED pad |
| `cyd-uitest` | GPIO5 | `cyd` plus the serial UI test hook (`UI_TEST`) |
| `original` | GPIO12 | the hardware of the V4.05 sketch (`BOARD_ORIGINAL`), see [Original radio](original-radio.md#original-radio) |
| `original-uitest` | GPIO12 | `original` plus `UI_TEST` |

## Problems

- **No serial port**: try another cable. The board uses a CH340 USB chip; Windows may need its driver.
- **Permission denied on Linux**: `sudo usermod -aG dialout $USER`, then log out and in.
- **Upload stops or fails to connect**: hold the BOOT button while the upload starts.
- **Blank or wrong colours**: this build is for the ILI9341 panel; CYD boards with an ST7789 panel are not supported.
