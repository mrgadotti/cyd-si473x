# cyd-si473x

SI473x radio firmware for the ESP32 Cheap Yellow Display (ESP32-2432S028R: ILI9341 display, XPT2046 touch).

PlatformIO port of `SI4735_2.8_TFT_QEXTeam_V4.05_Dark`, built on Arduino-ESP32 3.x through the pioarduino platform
(version in `platformio.ini`). Version history: [CHANGELOG.md](CHANGELOG.md).

Base project: [SI4735_2.8_TFT_QEXTeam](https://github.com/mrgadotti/SI4735_2.8_TFT_QEXTeam).

## Screens

Captured from the board in demo mode (no Si473x connected, simulated signal) with the LVGL build. NEW, RSSI, DIGI and CW are
on the third key page. The portrait view is the same screens turned: SETUP 3 DISPLAY, Vertical screen.

| Main, HF SSB | Main, FM in MONO | Main, ICOM theme |
|---|---|---|
| ![Main page on HF](docs/screens/main-hf-ssb-usb.png) | ![Main page on FM, MONO](docs/screens/main-fm-mono.png) | ![Main page, ICOM theme](docs/screens/main-icom-theme.png) |
| **Second page** | **LOCK on** | **Third page** |
| ![Second key page](docs/screens/key-page-2.png) | ![Second page with LOCK on](docs/screens/lock-active-landscape.png) | ![Third key page](docs/screens/key-page-3.png) |
| **FM RDS** | **FM RDS, portrait** | **RSSI** |
| ![FM RDS screen](docs/screens/fm-rds-landscape.png) | ![FM RDS screen in portrait](docs/screens/fm-rds-portrait.png) | ![RSSI screen](docs/screens/rssi-screen.png) |
| **DIGI, FT8 (demo)** | **DIGI, FT4 (demo)** | **CW decoder (demo)** |
| ![DIGI screen in FT8](docs/screens/digi-ft8.png) | ![DIGI screen in FT4](docs/screens/digi-ft4.png) | ![CW decoder screen](docs/screens/cw-screen.png) |
| **NEW, page 1** | **NEW, page 2** | **NEW, ICOM theme** |
| ![NEW screen, page 1](docs/screens/new-page-1.png) | ![NEW screen, page 2](docs/screens/new-page-2.png) | ![NEW screen, ICOM theme](docs/screens/new-icom-page-1.png) |
| **BAND** | **FREQ** | **MODE** |
| ![Band list](docs/screens/band-list.png) | ![Frequency keypad](docs/screens/freq-keypad.png) | ![Mode list](docs/screens/mode-list-ssb.png) |
| **SCOPE** | **M-LIST** | **INFO** |
| ![Band scope](docs/screens/scope.png) | ![Memory list](docs/screens/memory-list.png) | ![Info screen](docs/screens/info.png) |
| **BFO (SSB)** | **STEP (FM)** | **CB band** |
| ![BFO dialog](docs/screens/bfo-dialog-ssb.png) | ![Step list on FM](docs/screens/step-list-fm.png) | ![Main page on the CB band](docs/screens/cb-on-main.png) |
| **Vertical screen dialog** | **Same dialog, portrait** | **Main page, portrait** |
| ![Vertical screen confirmation](docs/screens/vertical-screen-dialog.png) | ![Vertical screen confirmation in portrait](docs/screens/vertical-screen-dialog-portrait.png) | ![Main page in portrait](docs/screens/main-portrait-fm.png) |
| **SETUP 2 USAGE (Theme)** | **SETUP 3 DISPLAY** | **SETUP 6 TUNING** |
| ![Usage page](docs/screens/setup-page-02.png) | ![Display page](docs/screens/setup-page-03.png) | ![Tuning page](docs/screens/setup-page-06.png) |
| **SETUP 7 AUDIO** | **SETUP 8 SEEK** | **SETUP 9 STEPS/ANT** |
| ![Audio page](docs/screens/setup-page-07.png) | ![Seek page](docs/screens/setup-page-08.png) | ![Steps and antenna page](docs/screens/setup-page-09.png) |
| **SETUP 10 WI-FI** | **Wi-Fi status window** | **SETUP 11 WI-FI NAME** |
| ![Wi-Fi page](docs/screens/setup-page-10-wifi.png) | ![Wi-Fi status window](docs/screens/wifi-status-window.png) | ![Radio address page](docs/screens/setup-page-11.png) |

## Features

- AM and FM reception, LSB, USB and CW on the Si473x. Bands from LW to 10 m, CB and GEN. FM can start at 64 MHz (setup option).
- FT8 and FT4 receive with a waterfall and a decode table, and a CW decoder (see [DIGI and CW](#digi-and-cw)).
- Station presets (FM, MW, LW, SW) and a memory bank with names.
- RDS station name, text and clock.
- Tuning by encoder, touch keypad or seek. SSB tuning digits, BFO, bandwidth and step selection.
- Squelch, volume, attenuator, AGC and a dimmer.
- A [LOCK key](#key-pages) that locks the touch screen and the encoder, and a [SLEEP key](#key-pages) that stops the ESP32
  to reduce the noise it adds to reception.
- Encoder acceleration, and an output for an external [antenna switch](#antenna-switch).
- Band scope (SCOPE) with span and auto scale.
- Two VFOs and a band stack (see [VFOs](#vfos)), and [CB channels](#cb-channels).
- A [NEW screen](#new-screen) with a needle S-meter, both VFOs and function keys, an [RSSI screen](#rssi-screen)
  with a signal graph, and an [FM screen](#fm-screen) that shows the RDS data of the station.
- Interface drawn with LVGL 9, in the YAESU or ICOM colours ([Theme](#theme)).
- Adjust popups for volume, squelch, attenuator and dimmer, and framed dialogs in the FT-710 style ([Popups](#popups-and-dialogs)).
- Portrait or landscape screen, screen saver, battery readout, beeper.
- Optional Wi-Fi, set up on the radio with a status window, and a [web page](#web-page): control, memory editor, backup
  and restore. Off by default. With Wi-Fi joined, the main pages show a clock from NTP.
- Demo mode when no Si473x answers (see [Demo mode](#demo-mode)).

## Build and upload

Source code only, no binaries. Step by step with VS Code: [docs/INSTALL.md](docs/INSTALL.md).

    pio run -e cyd                   # firmware (default environment)
    pio run -e cyd -t upload --upload-port PORT
    pio run -e cyd-si4732            # radio wired as in docs/README.md
    pio run -e cyd-uitest -t upload --upload-port PORT  # test build, see UI test
    pio run -e original              # the original radio, not a CYD
    pio run -e original-uitest       # its test build
    pio device monitor               # 115200 baud

| Environment | Radio RESET | Notes |
|-------------|-------------|-------|
| `cyd` (default) | GPIO5 | microSD slot CS |
| `cyd-si4732` | GPIO16 | macsbug's SI4732 wiring, green LED pad |
| `cyd-uitest` | GPIO5 | `cyd` plus the serial UI test hook (`UI_TEST`) |
| `original` | GPIO12 | the hardware of the V4.05 sketch (`BOARD_ORIGINAL`), see [Original radio](#original-radio) |
| `original-uitest` | GPIO12 | `original` plus `UI_TEST` |

## Pins

| Signal         | cyd | cyd-si4732 | Where on the board                              |
|----------------|-----|------------|-------------------------------------------------|
| Si4735 SDA     | 27  | 27         | connector CN1                                   |
| Si4735 SCL     | 22  | 22         | connector CN1                                   |
| Si4735 RESET   | 5   | 16         | microSD slot CS (cyd); green LED pad (cyd-si4732) |
| Encoder A      | 18  | 18         | microSD slot CLK                                |
| Encoder B      | 19  | 19         | microSD slot MISO                               |
| Encoder switch | 23  | 23         | microSD slot MOSI                               |
| Battery sense or audio | 35 | 35 | connector P3: the battery through a divider, or the [audio input](#audio-input) |
| Beeper         | 26  | 26         | onboard speaker amplifier                       |
| Backlight      | 21  | 21         | onboard, active high                            |

The display uses MISO 12, MOSI 13, SCK 14, CS 15, DC 2 (HSPI). The touch controller has its own SPI bus: CLK 25,
MISO 39, MOSI 32, CS 33, IRQ 36 (`include/CydTouch.h`).

- The pins above are those of the CYD environments; see [Original radio](#original-radio) for the others.
- The encoder and its switch connect to GND. There is no hardware mute pin: the chip is muted over I2C.
- The microSD slot cannot be used: its pins carry the radio reset and the encoder.
- GPIO5 is a strapping pin: the radio RESET line must not be held low at power-up.
- The SI4732 wiring, I2C addresses and the schematic are in [docs/README.md](docs/README.md).

## Original radio

The `original` environment runs this firmware on the radio the V4.05 sketch was written for. The pins are those of that
sketch:

| Signal            | GPIO | Notes                                                          |
|-------------------|------|----------------------------------------------------------------|
| Si4735 SDA / SCL  | 21 / 22 |                                                             |
| Si4735 RESET      | 12   |                                                                |
| Encoder A / B     | 16 / 17 |                                                             |
| Encoder switch    | 33   | to GND, on an 18k/18k divider: read as an analog value         |
| Battery sense     | 25   | ADC2: not read while Wi-Fi is on, so hidden then ([Battery](#battery)) |
| Audio input       | 35   | new wiring for DIGI and CW, see [Audio input](#audio-input); untested on this radio |
| Buzzer            | 32   | switched on and off through a transistor                       |
| Backlight         | 14   | through a PNP transistor, active low                           |
| Audio mute        | 27   | high mutes, used by the SI4735 library around a chip power up  |
| TFT (ILI9341)     | MISO 19, MOSI 23, SCK 18, CS 15, DC 2, RST 4 | VSPI, 40 MHz           |
| Touch (XPT2046)   | CS 5 | shares the display's SPI bus, polled (no interrupt line)       |

- The display cannot be read back (no SDO connection), so `shot` of the UI test does not work: it times out.
- Wi-Fi with a weak USB supply may reboot the original radio. Use the battery or a good 2 A supply while Wi-Fi is on.
- After a reset while the firmware was running (a serial adapter opening the port, an upload tool), GPIO12, the radio
  RESET line, can still be high. The ESP32 reads it at reset as "1.8 V flash", fails to load and resets for about 9 s,
  until the RTC watchdog clears the pin and it boots. Wait that long before sending serial commands.
- The first boot after the V4.05 sketch writes the default settings. Its memory bank has the same layout and is kept.
- For the same reason flashing fails ("MD5 of file does not match") unless the flash is forced to 3.3 V first.
  `pio run -e original -t upload --upload-port PORT` does that (`tools/flash_3v3.py`, a volatile register, no eFuse). Run esptool by hand
  the same way, for a backup before the first upload and to restore it:

      esptool --chip esp32 --port PORT --no-stub --after no-reset write-mem 0x3ff48074 0x82e00000
      esptool --chip esp32 --port PORT --before no-reset read-flash 0 0x400000 backup.bin     # or: write-flash 0 backup.bin

## Battery

The battery goes to the sense pin through a resistive divider. **The pin must never see more than 3.3 V**, and readings
above 3.0 V are not usable: choose the divider for the highest voltage of the battery, about 2.5 V at the pin or less.

| Battery           | Divider (top / bottom) | Ratio |
|-------------------|------------------------|-------|
| 1 cell (4.2 V)    | 100k / 100k            | 2     |
| 2 cells (8.4 V)   | 330k / 100k            | 4.3   |
| 3 cells (12.6 V)  | 470k / 100k            | 5.7   |

Set it up once, on **SETUP 13 BATTERY**:

1. **Battery type**: `1 CELL` (0-100 % over 3.30-4.15 V), `2 CELLS` (6.60-8.30 V), `3 CELLS` (9.90-12.45 V) or `CUSTOM`
   (an external supply: volts only, no percent and no low battery beep).
2. **Set voltage**: measure the battery with a multimeter, tap the row, type that voltage (2.5 to 30 V) and press OK.
   The radio computes the divider ratio from it and the pin, and stores it. With another ratio than 2 do this before
   trusting the reading. The row shows the voltage read, `WIFI ON` or `NO ADC`, and a tap does nothing but beep while
   there is no reading (under 0.2 V at the pin).
3. **Default ratio** shows the ratio in use; a tap goes back to 2.0.

Turn the readout on with SETUP 5 HARDWARE, **Battery show**; a tap on it swaps volts and percent. The pin is read at
power-up, before Wi-Fi starts, and then every 30 s, each reading the average of 16 samples. Without a valid reading
nothing is shown and there is no low battery beep. On the **original radio** the whole battery indication is hidden
while Wi-Fi is on; turn Wi-Fi off to set the voltage. The **CYD** keeps showing it with Wi-Fi on.

Type and ratio are kept in NVS: the RESET key of SETUP keeps them, Reset to factory does not.

## Differences from the original sketch

- The "retro" dial interface and its button are gone.
- The interface is English only: no Russian texts or Cyrillic glyphs.
- The presets are the station lists in `include/Preset.h`: FM (`FM SC`), MW (`MW SC`), LW (`LW Europe`) and SW.
- The EEPROM layout changed (`EEPROM_LAYOUT_MARKER` in `include/config.h`). See [Settings](#settings).

## Settings

- At boot, a stored marker that differs from `EEPROM_LAYOUT_MARKER` (an older build) writes the default settings. The
  memory bank is kept.
- Holding the encoder switch at power-up also writes the defaults.
- The chip options (SETUP pages 6 to 9, stereo/mono) have their own EEPROM block (`ChipSettings`), so older settings stay
  valid. Whatever writes the default settings resets them too.
- A blank memory bank gets the built-in default memories.
- The inactive VFO, the band stack, the CB settings, the theme, the UTC offset, the battery type and divider ratio, and
  the open screen are kept in NVS
  (namespace `radio`), not in the EEPROM. The web backup does not include them. Reset to factory returns them to their
  defaults.
- SETUP options, stereo/mono, RDS, the VFO swap and memories are saved at once. A capacitor turned with the encoder is
  saved 0.5 s after the last detent.
- Other changes (frequency, volume, band and so on, from the radio or the web page) are saved only after the settings
  have been at rest for 10 s, to spare the flash: nothing is written while the dial keeps turning. Switching off within
  those 10 s loses them.
- The LOCK state is never saved (see [Key pages](#key-pages)).

## Boot

The splash shows the version and build date, `QEX Team MOD`, and the credit `PP5MGT - Marcelo Gadotti` with
`pp5mgt@outlook.com`. It then shows the chip's I2C address, or `Si4735/32 not detected` and `DEMO MODE` (see
[Demo mode](#demo-mode)). Holding the encoder switch at power-up loads the default settings and discards the touch
calibration (see [Touch calibration](#touch-calibration)).

![Boot splash in demo mode](docs/screens/boot-splash.png)

## Key pages

NEXT goes from the main page to the second page, and from there to the third, which holds NEW, RSSI, DIGI, CW, A/B, A=B,
SLEEP and FM RDS. BACK on the third page returns to the main page. FM RDS is greyed out and does nothing off FM.

**LOCK** on the second page locks the screen and the encoder with one tap. The key lights and shows ON, and the page
stays. Touches elsewhere, turns and presses of the encoder then do nothing, while the radio goes on playing, the readouts
go on updating and the [web page](#web-page) goes on controlling it. To unlock, hold LOCK for 5 s without lifting: the
radio beeps (if the beeper is on) and the key goes out. The screen saver and the display light off still run, and the
touch or turn that wakes the screen does only that. The lock is not saved: after a power cycle the radio is unlocked.

**SLEEP** stops the ESP32 (light sleep) to reduce the noise it adds to reception. The radio goes on playing. The tuning
screen the pages were opened from (main, NEW, RSSI or FM) stays on the panel, frozen, with the backlight at full brightness.
A touch, a turn of the encoder or its button wakes it, and does nothing else. While it sleeps the squelch, RDS, clock and
readouts stand still, and Wi-Fi is off; Wi-Fi comes back on wake.
On the [original radio](#original-radio), where the touch and the encoder button have no wake line, the ESP32 wakes ten
times a second to look at them: hold the touch or the button briefly.

**MODE** on FM (main page, and NEW page 2) toggles STEREO and MONO: the key shows the setting, and the STEREO or MONO
badge shows what is received. Off FM it opens the mode list. The second key page has no MONO key any more.

NEW, RSSI and FM come back after a power cycle if they were open; FM only when the radio starts on FM. Any other screen
comes back to the main page.

## VFOs

There are two VFOs, each with its own band, frequency, mode, step, filter width and BFO. The letter left of the S-meter
on the main screen and the badges of NEW show which one is in use. Keypad entry, seek, memory recall and the band lists
act on it.

| Key | Action |
|-----|--------|
| A/B, tap | Changes to the other VFO |
| A/B, hold | Copies the VFO in use to the other one |
| A=B | The same copy |

Band stack: choosing the band you are already on, in the BAND or HAM list, steps through the last three stations of that
band. The stack is shared by both VFOs.

## CB channels

On the CB band, the CB key of NEW shows the channel number in place of the frequency, and the encoder steps through the
channels. Press it again to see the frequency. Between two channels the readout is `--`, and the first detent goes to
the channel in that direction. SETUP 1 chooses the grid:

| Grid | Channels |
|------|----------|
| 40 | 1 to 40, 26.965 to 27.405 MHz (FCC and CEPT) |
| EU | the 40, and the German 41 to 80, 26.565 to 26.955 MHz |
| BR | 80 channels, 26.965 to 27.855 MHz (ANATEL Resolução 444/2006, table 1) |

The Brazilian table comes from a resolution that has since been revoked; no newer channel table was found.

## NEW screen

The needle S-meter (S1 to S9, then +20, +40 and +60 dB), both VFOs, boxes for ATT, AGC, filter width and step, the
filter passband, and two pages of keys: A/B, A=B, CB, FREQ, HAM and BAND on the first; MODE, WIDTH, STEP, BFO, ATT and
AGC on the second. NEXT changes the key page and BACK returns to the third key page.

## S-meter

The meter shows the RSSI the chip reports, in dBuV ([`include/smeter.h`](include/smeter.h)). The main page draws it as a
bar, and the NEW and RSSI screens as a needle on the same scale. The scale has S1 to S9, then +20, +40 and +60 dB.

- Up to S9 each S unit is 6 dB, drawn as 12 pixels. S9 is 34 dBuV on the HF bands (below 30 MHz) and 14 dBuV on FM
  (IARU Region 1 R.1). On AM and SSB the HF reference is used, on FM the VHF one.
- Above S9 each 10 dB is drawn as 16 pixels. The bar stops at the end of the scale, a little over +60 dB.
- An RSSI of 0 (the chip's floor, not a measurement) draws an empty meter.

## RSSI screen

The needle S-meter with RSSI and SNR as numbers under it, a large frequency with the mode and the recall frequency,
boxes for ATT, AGC, filter width and step, the filter passband, and a graph of RSSI (cyan) and SNR (orange) over time.
The graph holds only what the radio reported; it has a gap for the time spent in SCOPE, INFO, the screen saver or the
calibration. The history is kept while you are on other screens and lost at power off.

| Key | Action |
|-----|--------|
| SPAN | Time window of the graph: 30, 60, 120 or 300 s |
| SPEED | Needle response: FAST or SLOW |
| HOLD | Freezes the graph |
| BACK | Returns to the third key page |

The encoder tunes as on the main page. These options are not saved.

## FM screen

The RSSI screen with the RDS data of the station in place of the needle S-meter: the station name (PS) large at the top,
the radio text (RT) wrapped over up to three lines (scrolling when it needs more), the programme type (PTY) as a word,
the PI code, the clock and date the station sends, a SYNC badge lit while RDS is synchronised, and STEREO or MONO. The
frequency, mode, boxes, graph and keys are those of the RSSI screen. A field with nothing received yet shows `--`.
With RDS switched off on the second page the screen shows `RDS OFF` and no data. The data is cleared when the frequency
or the band changes.

The groups are taken from the chip's FIFO every 80 ms, up to four per pass, so the decoder keeps pace with the station (a
station sends a group about every 88 ms). Only confirmed data is shown, on every screen ([`include/rds.h`](include/rds.h)):

- The station name appears after it has been received whole twice in a row, so that a station that scrolls messages
  through it does not give mixed names. Each part of the radio text must be received twice. In a weak signal the name
  of a scrolling station may never appear, and the radio text can take a minute or more.
- The radio text appears complete, up to its end mark. The clock and date need a time group received without errors.
- The data stays through a short loss of signal, and is cleared as a whole 20 s after the last usable group.
- With the SETUP option "RDS only FM button" ticked, RDS is read on the FM screen and in preset mode only, and nothing
  is kept or shown elsewhere.
- Accented letters are shown without their accents.

The FM RDS key is on the third page, under SLEEP. The screen closes to the main page when the band changes to another
one, from the keys, the encoder, a memory or the web page. The PTY names are the RDS table
(EN 50067); the US RBDS names differ for some codes.

## DIGI and CW

Both screens are on the third key page. They show the dial frequency, a waterfall of the receiver audio and what was
decoded. Tune the radio first, in USB for FT8 and FT4 (for example 14.074 MHz) and in CW for Morse: the screens do not
change the mode. The radio only receives.

**DIGI** decodes FT8 or FT4 with [ft8_lib](https://github.com/kgoba/ft8_lib). From top to bottom: one line with the
mode, the dial frequency and the state; the waterfall; the decode list; the keys.

| Key | Action |
|-----|--------|
| FT8/FT4 | Switches between FT8 and FT4; the top line shows the one in use. It empties the list |
| TUNE | Lit: the encoder tunes. Dark: it scrolls the list |
| CLR | Empties the list |
| BACK | Returns to the third key page and frees the decoder's memory |

On the right the top line shows the UTC time (DEMO in demo mode) and the state: WAIT (for the slot), RX, DECODE,
SYNC (reading the time over Wi-Fi), NO CLOCK, NO MEM (not enough RAM) or NO AUDIO.

The list has the columns UTC (of the slot), dB (SNR in 2500 Hz, estimated), DT (time offset, s), Freq (audio, Hz) and
Message, newest at the bottom: 11 rows in landscape, 19 in portrait. A thin line separates the messages of one slot from
those of the next. A message too long for its column is cut off. The last 100 decodes are kept: drag the list (down goes
back in time) or turn the encoder with TUNE dark (counter-clockwise goes back). While scrolled back, new decodes do not
move the view and "+N new" counts them beside the headings; drag or turn to the end to follow again.

**The waterfall** has a fixed axis from 0 to 3000 Hz. It is painted, and FT8 and FT4 are decoded, only up to the audio
bandwidth selected for the mode when the screen is opened: 2.2 kHz paints 0 to 2200 Hz and leaves the rest blank, 3 and
4 kHz paint the whole axis, 0.5 kHz only the first 500 Hz. In SSB, the mode of these screens, the chip offers 0.5, 1.0,
1.2, 2.2, 3.0 and 4.0 kHz (WIDTH key of the main page); the screens do not change it.

Before that, the audio is low-pass filtered so that what lies above the axis does not appear on it: flat up to 2.7 kHz,
half the voltage at 3 kHz, at least 50 dB down from 3.3 kHz.

The waterfall is 50 rows high, newest on top. On DIGI a row is 0.6 s on FT8 and 0.3 s on FT4, so two whole slots are in
view (30 s and 15 s); each row holds the peaks of the audio in that time. Short white ticks at both edges mark where a
slot begins, when the slots are known (clock set, or demo mode). Time in which no audio was read, such as during a long
decode, is left blank. The CW waterfall scrolls faster, one row every 85 ms.

**What to expect.** To fit the RAM, the audio grid has one row per symbol and one bin per tone spacing (no
oversampling). On the 22 recordings of ft8_lib's tests that come with expected messages, with the 3 kHz span, the host test decodes 145 of 362 messages:
strong and medium signals, not weak ones. A decode takes a moment at the end of each slot and the waterfall stops for
that time, then shows it as blank rows. Callsigns sent as hashes show as `<...>`.

**CW** has the same layout: the line at the top (CW, the frequency, a dot that blinks with the tone, the decoded audio
tone and the speed), the waterfall, the text, and the keys. It listens to one audio tone, 700 Hz at first (the CW offset
of the radio), marked in red on the waterfall: tune until the signal sits on the mark, or move the mark onto the signal.
The speed (5 to 60 WPM) adapts by itself and the text scrolls by touch.

| Key | Action |
|-----|--------|
| SCROLL | Lit: the encoder scrolls the text |
| TONE | Lit: the encoder moves the decoded tone, 10 Hz a detent, from 200 Hz to 2800 Hz or 50 Hz under the filter's bandwidth |
| CLR | Empties the text |
| BACK | Returns to the third key page and frees the decoder's memory |

With neither SCROLL nor TONE lit the encoder tunes; lighting one turns the other off. The tone is kept until power off.
While the filter is too narrow for it, the nearest tone that passes is used and shown; the chosen one comes back with a
wider filter, unless TONE was turned to another.

**Wi-Fi and the web page are off while DIGI or CW is open**: the decoders need that RAM. BACK turns them on again (the
page is back once the radio has rejoined the network). The setting does not change.

FT8 and FT4 slots start on UTC quarter minutes, so live decoding needs the time, which comes from NTP over Wi-Fi (see
[Web page](#web-page)). Turn Wi-Fi on in SETUP > WI-FI and save a network. If the time is not there yet when DIGI is
opened, Wi-Fi stays on and the top line shows SYNC until the time arrives; then Wi-Fi goes off and reception starts.
BACK and FT8/FT4 work meanwhile. The web page can be open during SYNC, but the radio refuses changes from it. The time is
kept until power off. With Wi-Fi off or no saved network, DIGI shows the waterfall and NO CLOCK: leave the screen,
set up Wi-Fi and open it again. CW needs no clock.

### Audio input

The decoders listen on **GPIO35** (connector P3, ADC1). Feed it the receiver audio, before the speaker amplifier,
through this front end:

    audio ──||── 1 uF ──┬── 1K ──┬── GPIO35
                        │        │
             100K to 3V3 and     10 nF to GND
             100K to GND (bias)

The pin must stay between 0 and 3.3 V. The level follows the chip volume: lower it if the waterfall is smeared,
raise it if nothing shows. This front end has not been built and tested with a radio yet.

On the original radio GPIO35 is otherwise unused, so the front end is all that is added. The encoder switch is on the
same converter (ADC1): while DIGI or CW listens, it is sampled together with the audio.

On the CYD the battery sense uses the same pin: wire one or the other. With the audio wired, keep SETUP > HARDWARE
**Battery show** off (the default).

## Web page

Wi-Fi is **off by default**, and while off nothing of the network stack runs. Turn it on in **SETUP > WI-FI** (page 10).

**First access**

1. Turn Wi-Fi on. A status window shows the state, the network and the address (**Status** on the same page reopens it).
   With no saved network the radio opens the access point `si473x-setup`, WPA2 password **`12345678`**.
2. Join `si473x-setup` with a phone or computer and open `http://192.168.4.1`. The device may warn that this network
   has no internet: stay on it.
3. On the **Wi-Fi** tab, tap **Scan for networks**, pick yours, enter its password and tap **Save and connect**.
4. Go back to your own network and open `http://si473x.local`. The Wi-Fi tab of the page shows the network and the
   address; use the IP address from the radio's status window if your device does not resolve `.local` names.

**Address.** `si473x` is the default name. Change it on SETUP > WI-FI NAME (page 11) or in **Radio address** on the
Wi-Fi tab: 1 to 32 letters, digits and hyphens, none at either end (a typed `.local` is dropped). It is also the name the
radio gives the router (DHCP, first 31 characters). Wi-Fi restarts, and the page is then at `http://<name>.local`. The
access point keeps its name, `si473x-setup`. "Reset to factory" returns to `si473x`; backup files do not hold the name.

The network can also be typed on the radio: **SSID** and **Password** on SETUP > WI-FI open a keyboard (SHOW reveals the
password while typing; a stored one is never shown). It is the same stored network the web page saves.

Once the radio has joined a network it reads the time from the internet (NTP) and shows a clock on the main pages, in
the offset of SETUP > USAGE **UTC offset** (default -3). It stays after Wi-Fi is turned off, until power-off; without a
synchronised time there is no clock.

If the saved network cannot be joined (15 s), or is lost for 30 s, the radio opens the access point again. While nobody
is connected to it, it retries the saved network every 2 minutes. MENU CLEAR (the RESET key of SETUP) turns Wi-Fi off;
"Reset to factory" also erases the saved network and passwords.

**The page**

| Tab | Does |
|-----|------|
| Radio | Frequency (MHz for FM and up to 30, else kHz), step up and down, seek, band, mode, step, filter bandwidth, volume, mute, AGC and attenuator |
| Stations | Lists the memory bank; stores, edits, deletes and tunes to a station |
| Backup | Downloads and imports the stations and the settings |
| Wi-Fi | Shows the connection, scans and joins a network |

| Radio, computer, dark | Stations, computer, light |
|---|---|
| ![Radio tab](docs/screens/web-radio-dark-desktop.png) | ![Stations tab](docs/screens/web-stations-light-desktop.png) |
| Backup, phone, dark | Wi-Fi, computer, light |
| ![Backup tab](docs/screens/web-backup-dark-mobile.png) | ![Wi-Fi tab](docs/screens/web-wifi-light-desktop.png) |

The web page screenshots are rendered against a mock server with sample data: the station names, the Wi-Fi networks
and the RDS text are invented, and no password is shown.

It works on phones and computers, with a dark and a light theme. The radio screen follows every change (a list, the
scope or SETUP is closed as BACK would close it), and the page follows changes made on the radio. While the radio asks
for a YES or calibrates the touch panel, changes are answered "the radio is busy".

**Backup files** are JSON:

- **Stations** (`si473x-stations.json`): the used slots of the memory bank. An import **replaces the whole bank**: slots
  not in the file are emptied.
- **Settings** (`si473x-settings.json`): the stored settings and the SI473x chip options. An import writes them and
  restarts the radio. The Wi-Fi network and password and the touch calibration are not in the file.

A file is checked as a whole (format, version, every value) before anything is written: a bad file changes nothing.

**Security**

- The page has **no login**: anyone on the same network can control the radio, read and replace its stations and
  settings, and change the network it joins. Use it on a network you trust.
- It is plain HTTP. In your own network's traffic, a Wi-Fi password typed on the page travels unencrypted inside that
  network.
- The access point password is public (`12345678`): anyone in range can join it while it is open, and then control the
  radio and change the network it joins. Turn Wi-Fi off when you are not using it.
- Other web sites open in your browser cannot drive the radio: requests must carry the radio's own name or address
  (`si473x` or the name you gave it, with or without `.local`, `.lan`, `.home`, `.home.arpa`, or an IP) and origin, and changes must be sent as JSON.
- The Wi-Fi password is never returned by the page nor written to a backup.
- Wi-Fi may add noise to weak signals, LW, MW and SW above all. Turn it off when you do not need it.

**Upgrading** from a build without Wi-Fi changes the partition table (`min_spiffs.csv`): upload with PlatformIO, which
writes the table too. Settings, memories and calibration stay.

## Theme

SETUP > USAGE **Theme** switches the colours of every screen and dialog between YAESU (the default) and ICOM (the
colours of the Icom IC-7300). It applies at once. The web page has its own dark and light theme, set by its Theme button;
it does not follow the radio.

## Popups and dialogs

On the main pages, NEW and RSSI, turning the volume (AF), squelch (SQL), attenuator (ATT) or dimmer shows a framed popup
with a level bar. BFO, WIDTH and STEP open framed dialogs. The confirmations ask with OK and
CANCEL. Changing **Vertical screen** in SETUP asks first: `SWITCH TO PORTRAIT?` or `SWITCH TO LANDSCAPE?`, and CANCEL
keeps the current orientation.

## Encoder gestures

| Gesture | Action |
|---------|--------|
| Turn | Tunes, or changes the active adjustment: volume, squelch, attenuator, dimmer, manual BFO, FM preset, setup page, memory row, or the selected antenna capacitor |
| Short press | Ends an active FM preset, dimmer or attenuator adjustment. Otherwise cycles volume, squelch and off. On the memory screen, recalls the entry |
| Double press | Seek up, on the key pages, the RSSI, NEW and FM screens, not in SSB or CW |
| Triple press | Seek down, same conditions |
| Long press (1 s) | On the memory screen, switches between the memory bank and PRESETS. Otherwise BFO on or off in SSB and CW |
| Long press with a touch | Turns the display between portrait and landscape |

Presses count as one gesture while each follows the last within 400 ms. Source: `src/input.cpp`.

## SETUP options

PREV and NEXT change the page, a tap on an option toggles it, RESET loads the defaults after a YES, and BACK returns.
Every change applies and is saved at once; Vertical screen first asks with OK and
CANCEL. Every option can be set in any band and mode: one that belongs to another
band or mode applies when you enter it. `DEF` leaves the firmware's usual value.

| Page | Options |
|------|---------|
| 1 | FM start 64 MHz, Seek AM 1 kHz, CB channels |
| 2 USAGE | RDS only FM button, Memory in preset, Theme (YAESU or ICOM), UTC offset (-12 to +14, default -3) |
| 3 | Screen saver, Display light off, Saver time in min, Vertical screen |
| 4 | Minimum span, Maximum span, Auto span, Scope accuracy |
| 5 | Calibrate touch, Battery show, Beeper On, Dimmer disabled |
| 6 TUNING | Ant. cap MW/LW and SW (AM, SSB), AVC max gain (AM, SSB), AM line filter (AM) |
| 7 AUDIO | AM soft mute and its SNR threshold (AM, SSB), FM soft mute, FM de-emphasis 50/75 us |
| 8 SEEK | SNR and RSSI thresholds of the FM and AM seek |
| 9 STEPS/ANT | MW seek step 9/10 kHz, FM seek step 100/200/50 kHz, Tune accel. MED/HIGH/OFF/LOW, Ant switch |
| 10 WI-FI | Wi-Fi on or off, the network name and password, and the status window ([Web page](#web-page)) |
| 11 WI-FI NAME | The radio's `.local` address ([Web page](#web-page)) |
| 12 | Default memories, Reset to factory (both ask for a YES, then reboot) |
| 13 BATTERY | Battery type, Set voltage, Default ratio ([Battery](#battery)) |

To set an antenna capacitor, tap its row and turn the encoder (AUTO, then 1 to 6143); the title shows RSSI and SNR
meanwhile. Tap the row again to give the encoder back to the pages. On FM the **MODE** key, on the main page and on the
second key page of the NEW screen, switches between STEREO and MONO (forced) and shows the setting; the STEREO/MONO
badge shows what is received. Off FM it opens the mode list.

**Tune accel.** multiplies the steps of a fast turn, when tuning (SSB dial included) and when turning an antenna
capacitor: up to 4x (LOW), 8x (MED) or 16x (HIGH). A change of direction starts at 1x again, and a fast turn stops on
the band limit instead of wrapping past it.

Source: `fillSetupRows()` in `src/control.cpp`, the chip options in `src/chip_settings.cpp`.

## Antenna switch

**Ant switch** drives GPO1 of the Si473x, to control an external SPDT RF switch such as the 74LVC1G3157 that routes one
antenna to FMI or to AMI.

| Option | GPO1 on FM | GPO1 on LW, MW, SW (AM and SSB) |
|--------|------------|---------------------------------|
| OFF (default) | not driven | not driven |
| FM HIGH | high | low |
| FM LOW | low | high |

- GPO1 is also read by the chip during reset to choose its bus mode, so the external circuit must not pull or drive it
  then: connect it to a high impedance input only, such as the select pin of the switch.
- While GPO1 is not driven (OFF, and during reset) the select pin floats unless the circuit gives it a defined level in
  a way that respects the point above.
- GPO3 is never enabled: it is a crystal pin.

## Source layout

| File | Contents |
|------|----------|
| `src/main.cpp` | `setup()` and `loop()`, boot sequence |
| `include/config.h` | pins, compile-time options, constants, mode, band and button ids, EEPROM marker |
| `src/state.cpp` | shared globals, band, preset and memory tables, devices |
| `src/control.cpp` | `publish()` builds the `UiState` snapshot; `publishShown()`, `isScreenShown()` |
| `include/hold.h` | the 5 s hold that unlocks the panel (LOCK key) |
| `include/rest.h` | the 10 s rest before changed settings are saved |
| `include/battery.h` | divider ratio from a measured voltage, percent of each battery type |
| `include/rds.h` | the RDS decoder: what of the received groups is trusted and shown |
| `include/smeter.h` | the S-meter scale: RSSI to the bar length (see [S-meter](#s-meter)) |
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
| `src/chip_settings.cpp` | Si473x options: values, EEPROM block, applying them |
| `src/radio.cpp` | Si473x control, squelch, AGC, RDS, seek, SSB patch (`include/patch_full.h`) |
| `src/input.cpp` | touch and encoder input, encoder button gestures, beeper |
| `include/CydTouch.h` | resistive touch on its own SPI bus, calibration |
| `src/storage.cpp` | EEPROM settings, memory bank, option flags |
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
| `include/UiFreq.h`, `UiKey.h`, `UiLarge.h`, `UiSmall.h` | 4 bit (smoothed) bitmap fonts, see [Credits](#credits-and-licences) |

Include `state.h` rather than `config.h`. Shared globals carry a `g_` prefix. `src/main.cpp` has no header.

## Tasks

| Task | Core | Priority | Stack | Does |
|------|------|----------|-------|------|
| `loopTask` (Arduino `loop()`) | 1 | framework default | framework default | touch, encoder, Si473x (I2C), EEPROM, battery, beeper, backlight, serial |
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

## Demo mode

If no Si473x answers at boot, the splash shows "Si4735/32 not detected" and "DEMO MODE". The interface then runs on
simulated data: a signal peak every 400 kHz on FM (every 40 kHz on AM), and the RDS station name "DEMO".
DIGI and CW show a DEMO badge and listen to audio the board generates itself (test FT8 or FT4 messages with invented
Q callsigns, and a Morse text) instead of GPIO35. It goes through the real decoders. Without a clock, UTC counts from
when the screen was opened.

## Touch calibration

Resistive panels differ. If touches land off target, use **SETUP > HARDWARE > Calibrate touch** and touch the four
crosses. A missed cross keeps the old values; an encoder turn or press cancels. The result is stored in EEPROM and
survives a factory reset. Holding the encoder switch at power-up discards it. The defaults are `TOUCH_DEFAULTS` in
`include/CydTouch.h`.

## BFO

In SSB and CW the BFO key opens a dialog: the encoder or - and + move the offset, the step key cycles 1, 10 and 25 Hz,
and CLOSE or a short encoder press closes it.
While the offset is not zero, the main pages show it beside the TUNE box.

## UI test

    pio run -e cyd-uitest -t upload
    python3 tools/uitest.py --port PORT shot before.png touch 30 200 enc 1 shot after.png

The script needs pyserial. Commands run in order:

- `shot FILE`: saves the screen as PNG. A dump takes about 14 s at 115200 baud.
- `clock EPOCH`: sets the board's clock, in seconds since 1970, for a board without a network.
- `touch X Y`, `hold X Y` and `enc N` (negative N turns counter-clockwise): one touch, one long touch or N detents.
- `drag X Y1 Y2`: a finger dragged along x=X from Y1 to Y2 (the decode list, the CW text). `wait S`: pauses.
- `http METHOD PATH BODY`: asks the board's web server over loopback and prints the reply (Wi-Fi on, `""` for no
  body).
- `perf`: prints a `PERF` line with the longest loop pass and render time since the last `perf`, the stack margins of
  both tasks, the heap, and the most of the LVGL pool ever used (`lv_mem_max`), the EEPROM blocks written since boot (`eeprom_writes`: it must not grow while tuning), the largest free block (`block8_max`)
  and the decoder counters (`digi_slots`, `decode_ms`, `decode_max_ms`, `decodes`, `digi_stack_free`).
- `stress SECONDS` (`--seed N` repeats a run): random touches (60%) and encoder turns, with pauses of 0.02 to 0.8 s.
  It fails on a reboot, a panic, or 30 s without a reply, and prints a `PERF` line at the end. It never presses NAME,
  STORE or ERASE on the memory screen, the RESET key of SETUP, a YES, or LOCK. Other settings do change. `hold` is too short
  to unlock: that needs a finger or a reboot.
- `selftest`: checks the script itself, no board needed.

The FM screen is reached from the main page in FM: NEXT, NEXT, then FM RDS on the third page. For example, in landscape
`touch 280 218 touch 280 218 touch 200 218 shot fm.png`; in portrait tap 200 298, 200 298 and 200 210 (key centres).

## Credits and licences

This project is licensed under the GNU General Public License v3.0: see [LICENSE](LICENSE).

The licence does **not** cover:

- the SSB patch in `include/patch_full.h`;
- the schematic `docs/cyd-si4732-schematic.png`, which belongs to its author (see [docs/README.md](docs/README.md)).

Third-party parts keep their own licences, listed below. The upstream sketch this port comes from states no licence.

- [ft8_lib](https://github.com/kgoba/ft8_lib) (commit 9fec6ca) by Karlis Goba, MIT: `lib/ft8_lib/LICENSE`. It includes
  KISS FFT by Mark Borgerding, BSD-3-Clause: `lib/ft8_lib/LICENSE-kissfft`.
- [esp32-fft](https://github.com/fakufaku/esp32-fft) (commit 4cbea56) by Robin Scheibler, MIT (notice in
  `lib/esp32-fft/fft.c`): the CW waterfall.
- The CW timing and code table follow [WB7FHC's Morse Code Decoder](https://github.com/kareiva/wb7fhc-cw-decoder) v1.1,
  (c) 2014 Budd Churchward, MIT (notice in `src/digi_core.cpp`).
- [PU2CLR SI4735 Library for Arduino](https://github.com/pu2clr/SI4735), by Ricardo Caratti. The sketch is based on it.
- [SI4735-Radio-ESP32 touchscreen firmware](https://github.com/pe0mgb/SI4735-Radio-ESP32-Touchscreen-Arduino), by Gert Baak (PE0MGB).
- Redesign by Binns (V4.0), V4.05 Dark by the QEX Team. Squelch by Lyle Hancock, RDS services by IU4ALH (sketch
  history in `src/main.cpp`).
- Rotary encoder class by Ben Buxton, GNU GPL v3 (`src/Rotary.cpp`).
- SSB patch in `include/patch_full.h`, adapted from the patch by Vadim Afonkin. The patch is not part of the library,
  and the library's author does not encourage commercial use of it.
- Fonts, both under the SIL Open Font License 1.1 (licence texts in `include/`):
  - Lato, copyright 2010-2011 Lukasz Dziedzic: `include/LICENSE-Lato.txt`, bitmaps in `include/UiFreq.h`.
  - Noto Sans, copyright Google: `include/LICENSE-NotoSans.txt`, bitmaps in `include/UiKey.h`, `UiLarge.h` and `UiSmall.h`.
- Schematic and wiring notes: [docs/README.md](docs/README.md).
- CYD port, LVGL interface and web page: PP5MGT - Marcelo Gadotti <pp5mgt@outlook.com>
