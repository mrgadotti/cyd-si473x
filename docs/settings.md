# Settings

- Everything is stored in NVS. The settings, touch calibration, chip options and memory bank are in the namespace
  `store`, one key each (`settings`, `touch`, `chip`, `memories`).
- Older builds kept these four in the EEPROM emulation. The first boot of this firmware copies them once. The old data
  stays in place, so going back to an older build finds it as it was at that first boot: what changed since is not in it,
  and what is changed in the older build is not copied again.
- A save that fails beeps once and is tried again every 10 s. If the storage cannot be opened or the copy fails, the
  radio stops at the splash with `failed to initialise storage` and writes no settings.
- At boot, a stored marker that differs from `SETTINGS_LAYOUT_MARKER` (an older build) writes the default settings. The
  memory bank is kept.
- Holding the encoder switch at power-up also writes the defaults.
- The chip options (SETUP pages 6 to 9, stereo/mono) have their own key (`ChipSettings`), so older settings stay
  valid. Whatever writes the default settings resets them too.
- A blank memory bank gets the built-in default memories.
- The inactive VFO, the band stack, the CB settings, the theme, the UTC offset, the battery type and divider ratio, and
  the open screen are kept in NVS
  (namespace `radio`). The web backup does not include them. Reset to factory returns them to their
  defaults.
- SETUP options, stereo/mono, RDS, the VFO swap and memories are saved at once. A capacitor turned with the encoder is
  saved 0.5 s after the last detent.
- Other changes (frequency, volume, band and so on, from the radio or the web page) are saved only after the settings
  have been at rest for 10 s, to spare the flash: nothing is written while the dial keeps turning. Switching off within
  those 10 s loses them.
- The LOCK state is never saved (see [Key pages](user-interface.md#key-pages)).

## SETUP options

PREV and NEXT change the page, a tap on an option toggles it, RESET loads the defaults after a YES, and BACK returns.
Every change applies and is saved at once; Vertical screen first asks with OK and
CANCEL. Every option can be set in any band and mode: one that belongs to another
band or mode applies when you enter it. `DEF` leaves the firmware's usual value.

| Page | Options |
|------|---------|
| 1 | FM start 64 MHz, Seek AM 1 kHz, CB channels |
| 2 USAGE | RDS only FM button, Memory in preset, Theme (YAESU, ICOM or LIGHT), UTC offset (-12 to +14, default -3) |
| 3 | Screen saver, Display light off, Saver time in min, Vertical screen |
| 4 | Minimum span, Maximum span, Auto span, Scope accuracy |
| 5 | Calibrate touch, Battery show, Beeper On, Dimmer disabled |
| 6 TUNING | Ant. cap MW/LW and SW (AM, SSB), AVC max gain (AM, SSB), AM line filter (AM) |
| 7 AUDIO | AM soft mute and its SNR threshold (AM, SSB), FM soft mute, FM de-emphasis 50/75 us |
| 8 SEEK | SNR and RSSI thresholds of the FM and AM seek |
| 9 STEPS/ANT | MW seek step 9/10 kHz, FM seek step 100/200/50 kHz, Tune accel. MED/HIGH/OFF/LOW, Ant switch |
| 10 WI-FI | Wi-Fi on or off, the network name and password, and the status window ([Web page](web-page.md#web-page)) |
| 11 WI-FI NAME | The radio's `.local` address ([Web page](web-page.md#web-page)) |
| 12 BATTERY | Battery type, Set voltage, Default ratio ([Battery](battery.md#battery)) |
| 13 | Default memories, Reset to factory (both ask for a YES, then reboot) |

To set an antenna capacitor, tap its row and turn the encoder (AUTO, then 1 to 6143); the title shows RSSI and SNR
meanwhile. Tap the row again to give the encoder back to the pages. On FM the **MODE** key, on the main page and on the
second key page of the NEW screen, switches between STEREO and MONO (forced) and shows the setting; the STEREO/MONO
badge shows what is received. Off FM it opens the mode list.

**Tune accel.** multiplies the steps of a fast turn, when tuning (SSB dial included) and when turning an antenna
capacitor: up to 4x (LOW), 8x (MED) or 16x (HIGH). A change of direction starts at 1x again, and a fast turn stops on
the band limit instead of wrapping past it.

Source: `fillSetupRows()` in `src/control.cpp`, the chip options in `src/chip_settings.cpp`.

