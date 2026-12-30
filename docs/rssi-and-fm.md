# RSSI and FM screens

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
station sends a group about every 88 ms). Only confirmed data is shown, on every screen ([`include/rds.h`](../include/rds.h)):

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

