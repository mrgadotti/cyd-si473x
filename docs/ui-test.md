# UI test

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
  both tasks, the heap, and the most of the LVGL pool ever used (`lv_mem_max`), the stored blocks changed since boot (`storage_writes`: it must not grow while tuning), the largest free block (`block8_max`)
  and the decoder counters (`digi_slots`, `decode_ms`, `decode_max_ms`, `decodes`, `digi_stack_free`).
- `stress SECONDS` (`--seed N` repeats a run): random touches (60%) and encoder turns, with pauses of 0.02 to 0.8 s.
  It fails on a reboot, a panic, or 30 s without a reply, and prints a `PERF` line at the end. It never presses NAME,
  STORE or ERASE on the memory screen, the RESET key of SETUP, a YES, or LOCK. Other settings do change. `hold` is too short
  to unlock: that needs a finger or a reboot.
- `selftest`: checks the script itself, no board needed.

The FM screen is reached from the main page in FM: NEXT, NEXT, then FM RDS on the third page. For example, in landscape
`touch 280 218 touch 280 218 touch 200 218 shot fm.png`; in portrait tap 200 298, 200 298 and 200 210 (key centres).

