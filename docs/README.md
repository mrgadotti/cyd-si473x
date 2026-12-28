# CYD + SI4732 wiring

![Schematic of the ESP32-2432S028R (CYD) wired to an SI4732 module](cyd-si4732-schematic.png)

Schematic by macsbug, dated 2026.04.23 (as printed on the image). Source page: <https://macsbug.wordpress.com/2026/01/27/cyd-2-8-all-band-radio/>. The image belongs to its author. The page states no licence.

## Wiring

| SI4732 pin | ESP32 GPIO | Where on the CYD | Notes                                              |
|------------|------------|------------------|----------------------------------------------------|
| RESET      | GPIO16     | green LED pad of the onboard RGB LED | not on any connector                   |
| SCLK       | GPIO22     | CN1              | I2C clock                                          |
| SDIO       | GPIO27     | CN1              | I2C data                                           |
| VDD        | 3V3        | CN1              |                                                    |
| GND        | GND        | CN1              |                                                    |

Analogue side, from the schematic:

- AM1 through 470 nF to the AM antenna.
- FM1 through 1 nF to the FM antenna.
- L and R through 4.7 µF each into an amplifier.

**I2C address:** 0x11 (17 decimal) with SENB to GND; 0x63 (99 decimal) with SENB open or high. This firmware detects both.

## Assembly notes

- GPIO16 is on no connector, so solder the wire to the green LED pad. The green LED lights briefly during reset.
- The diagram shows no I2C pull-ups. If the module has none, add 4.7 kΩ from SCLK and from SDIO to 3.3 V.
- With a meter, check that both +3.3V pins of the module are joined, and that RFGND is joined to GND.
- Never connect a speaker straight to L or R. Use an amplifier.
- The diagram is for the 2-USB CYD. The source page says its 2-USB board has an ST7789 panel. This firmware is built for the ILI9341, so on an ST7789 board the TFT driver flags in `platformio.ini` must change.

## This project

- Default env `cyd` uses the same SDA (GPIO27) and SCL (GPIO22) on CN1, but its RESET is GPIO5 (microSD slot CS), not GPIO16.
- Env `cyd-si4732` is the build for this schematic: `pio run -e cyd-si4732`. It is `cyd` with RESET on GPIO16.
- The encoder, battery sense and beeper are not in the schematic. Their pins are in the main README, Connections section (GPIO 18, 19, 23, 35 and 26).

## Source page facts

- Title: "CYD 2.8″ All Band Radio", by macsbug, 27 January 2026, revised to Rev.4 (2026.04.23).
- It ports the PU2CLR SI473X_2.8_TFT_V3.5 radio software to the CYD. It credits PU2CLR and pe0mgb through their GitHub links.
- It does not mention pull-up resistors and states no licence or copyright notice.

## Other pinouts on the source page

The page's text lists different pins from the schematic for its own firmware:

| Page text | SDA | SCL | RESET |
|-----------|-----|-----|-------|
| 1-USB board (ILI9341) | GPIO22 | GPIO16 | GPIO27 |
| 2-USB board (ST7789)  | GPIO21 | GPIO22 | GPIO16 |

The `cyd-si4732` env follows the schematic, not these. A radio wired to either row needs its pins changed in
`include/config.h`. GPIO21 is also the CYD backlight, which this firmware drives with PWM, so it cannot be SDA here.
