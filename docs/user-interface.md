# User interface

The screens, keys and gestures of the radio. The SETUP pages are in [settings.md](settings.md).

## Differences from the original sketch

- The "retro" dial interface and its button are gone.
- The interface is English only: no Russian texts or Cyrillic glyphs.
- The presets are the station lists in `include/Preset.h`: FM (`FM SC`), MW (`MW SC`), LW (`LW Europe`) and SW.
- The stored settings changed (`SETTINGS_LAYOUT_MARKER` in `include/config.h`). See [Settings](settings.md#settings).

## Boot

The splash shows the version and build date, `QEX Team MOD`, and the credit `PP5MGT - Marcelo Gadotti` with
`pp5mgt@outlook.com`. It then shows the chip's I2C address, or `Si4735/32 not detected` and `DEMO MODE` (see
[Demo mode](#demo-mode)). Holding the encoder switch at power-up loads the default settings and discards the touch
calibration (see [Touch calibration](#touch-calibration)).

![Boot splash in demo mode](screens/boot-splash.png)

## Key pages

NEXT goes from the main page to the second page, and from there to the third, which holds NEW, RSSI, DIGI, CW, A/B, A=B,
SLEEP and FM RDS. BACK on the third page returns to the main page. FM RDS is greyed out and does nothing off FM.

**LOCK** on the second page locks the screen and the encoder with one tap. The key lights and shows ON, and the page
stays. Touches elsewhere, turns and presses of the encoder then do nothing, while the radio goes on playing, the readouts
go on updating and the [web page](web-page.md#web-page) goes on controlling it. To unlock, hold LOCK for 5 s without lifting: the
radio beeps (if the beeper is on) and the key goes out. The screen saver and the display light off still run, and the
touch or turn that wakes the screen does only that. The lock is not saved: after a power cycle the radio is unlocked.

**SLEEP** stops the ESP32 (light sleep) to reduce the noise it adds to reception. The radio goes on playing. The tuning
screen the pages were opened from (main, NEW, RSSI or FM) stays on the panel, frozen, with the backlight at full brightness.
A touch, a turn of the encoder or its button wakes it, and does nothing else. While it sleeps the squelch, RDS, clock and
readouts stand still, and Wi-Fi is off; Wi-Fi comes back on wake.
On the [original radio](original-radio.md#original-radio), where the touch and the encoder button have no wake line, the ESP32 wakes ten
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

The meter shows the RSSI the chip reports, in dBuV ([`include/smeter.h`](../include/smeter.h)). The main page draws it as a
bar, and the NEW and RSSI screens as a needle on the same scale. The scale has S1 to S9, then +20, +40 and +60 dB.

- Up to S9 each S unit is 6 dB, drawn as 12 pixels. S9 is 34 dBuV on the HF bands (below 30 MHz) and 14 dBuV on FM
  (IARU Region 1 R.1). On AM and SSB the HF reference is used, on FM the VHF one.
- Above S9 each 10 dB is drawn as 16 pixels. The bar stops at the end of the scale, a little over +60 dB.
- An RSSI of 0 (the chip's floor, not a measurement) draws an empty meter.

## Theme

SETUP > USAGE **Theme** opens a window with the themes, the current one marked: YAESU (the default), ICOM (the colours
of the Icom IC-7300) and LIGHT (the ICOM colours on a white background). A tap chooses one, which applies and is saved at
once; a tap on the header above the window closes it without a change. The waterfall of DIGI and CW stays dark in every
theme. The web page has its own dark and light theme, set by its Theme button; it does not follow the radio.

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

## Demo mode

If no Si473x answers at boot, the splash shows "Si4735/32 not detected" and "DEMO MODE". The interface then runs on
simulated data: a signal peak every 400 kHz on FM (every 40 kHz on AM), and the RDS station name "DEMO".
DIGI and CW show a DEMO badge and listen to audio the board generates itself (test FT8 or FT4 messages with invented
Q callsigns, and a Morse text) instead of GPIO35. It goes through the real decoders. Without a clock, UTC counts from
when the screen was opened.

## Touch calibration

Resistive panels differ. If touches land off target, use **SETUP > HARDWARE > Calibrate touch** and touch the four
crosses. A missed cross keeps the old values; an encoder turn or press cancels. The result is stored in NVS and
survives a factory reset. Holding the encoder switch at power-up discards it. The defaults are `TOUCH_DEFAULTS` in
`include/CydTouch.h`.

## BFO

In SSB and CW the BFO key opens a dialog: the encoder or - and + move the offset, the step key cycles 1, 10 and 25 Hz,
and CLOSE or a short encoder press closes it.
While the offset is not zero, the main pages show it beside the TUNE box.

