# Credits and licences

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
- Schematic and wiring notes: [docs/README.md](README.md).
