# Hardware

## Pins

| Signal         | cyd | cyd-si4732 | Where on the board                              |
|----------------|-----|------------|-------------------------------------------------|
| Si4735 SDA     | 27  | 27         | connector CN1                                   |
| Si4735 SCL     | 22  | 22         | connector CN1                                   |
| Si4735 RESET   | 5   | 16         | microSD slot CS (cyd); green LED pad (cyd-si4732) |
| Encoder A      | 18  | 18         | microSD slot CLK                                |
| Encoder B      | 19  | 19         | microSD slot MISO                               |
| Encoder switch | 23  | 23         | microSD slot MOSI                               |
| Battery sense or audio | 35 | 35 | connector P3: the battery through a divider, or the [audio input](digi-and-cw.md#audio-input) |
| Beeper         | 26  | 26         | onboard speaker amplifier                       |
| Backlight      | 21  | 21         | onboard, active high                            |

The display uses MISO 12, MOSI 13, SCK 14, CS 15, DC 2 (HSPI). The touch controller has its own SPI bus: CLK 25,
MISO 39, MOSI 32, CS 33, IRQ 36 (`include/CydTouch.h`).

- The pins above are those of the CYD environments; see [Original radio](original-radio.md#original-radio) for the others.
- The encoder and its switch connect to GND. There is no hardware mute pin: the chip is muted over I2C.
- The microSD slot cannot be used: its pins carry the radio reset and the encoder.
- GPIO5 is a strapping pin: the radio RESET line must not be held low at power-up.
- The SI4732 wiring, I2C addresses and the schematic are in [docs/README.md](README.md).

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

