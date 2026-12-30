# Battery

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

