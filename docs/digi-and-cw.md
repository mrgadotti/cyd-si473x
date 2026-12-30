# DIGI and CW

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
[Web page](web-page.md#web-page)). Turn Wi-Fi on in SETUP > WI-FI and save a network. If the time is not there yet when DIGI is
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

