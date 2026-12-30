# Original radio

The `original` environment runs this firmware on the radio the V4.05 sketch was written for. The pins are those of that
sketch:

| Signal            | GPIO | Notes                                                          |
|-------------------|------|----------------------------------------------------------------|
| Si4735 SDA / SCL  | 21 / 22 |                                                             |
| Si4735 RESET      | 12   |                                                                |
| Encoder A / B     | 16 / 17 |                                                             |
| Encoder switch    | 33   | to GND, on an 18k/18k divider: read as an analog value         |
| Battery sense     | 25   | ADC2: not read while Wi-Fi is on, so hidden then ([Battery](battery.md#battery)) |
| Audio input       | 35   | new wiring for DIGI and CW, see [Audio input](digi-and-cw.md#audio-input); untested on this radio |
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
  `pio run -e original -t upload --upload-port PORT` does that, and so does `-t erase` (`tools/flash_3v3.py`, a volatile register, no eFuse). Run esptool by hand
  the same way, for a backup before the first upload and to restore it:

      esptool --chip esp32 --port PORT --no-stub --after no-reset write-mem 0x3ff48074 0x82e00000
      esptool --chip esp32 --port PORT --before no-reset read-flash 0 0x400000 backup.bin     # or: write-flash 0 backup.bin

