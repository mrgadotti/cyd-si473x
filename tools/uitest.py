#!/usr/bin/env python3
"""Drive a board flashed with the cyd-uitest environment over serial.

    uitest.py --port PORT touch 30 200 shot out.png hold 40 200 enc 1 enc -1 perf
    uitest.py --port PORT stress 600          # random input for 600 s; "--seed N" repeats a run
    uitest.py --port PORT http GET /api/state "" http POST /api/command '{"cmd":"nudge","value":1}'
                                              # asks the board's own web server: Wi-Fi must be on
    uitest.py --port PORT drag 160 200 140    # a finger dragged along x=160 from y=200 to y=140
    uitest.py selftest
"""
import argparse
import io
import random
import struct
import sys
import time
import zlib


def read_screen(port):
    """Return (width, height, RGB888 bytes) from the board's screen dump."""
    deadline = time.time() + 20
    while True:
        line = port.readline()
        start = line.find(b"SCREEN ")
        if start >= 0:
            break
        if time.time() > deadline:
            sys.exit("no screen dump: is the cyd-uitest firmware running?")
    width, height = map(int, line[start:].split()[1:3])
    size = width * height * 2
    data = port.read(size)
    if len(data) != size or port.read(5) != b"\nEND\n":
        sys.exit("truncated or corrupted screen dump")
    rgb = bytearray()
    for (p,) in struct.iter_unpack(">H", data):  # big-endian RGB565
        r, g, b = p >> 11, (p >> 5) & 0x3F, p & 0x1F
        rgb += bytes((r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2))
    # The panel read is one channel late: a dumped pixel is (previous blue, own red, own green).
    fixed = bytearray(len(rgb))
    fixed[0::3] = rgb[1::3]
    fixed[1::3] = rgb[2::3]
    for x in range(width * height):
        # the last column has no blue source: it repeats its left neighbour's
        fixed[3 * x + 2] = rgb[3 * x + (0 if x % width == width - 1 else 3)]
    return width, height, bytes(fixed)


def http_request(method, path, body, host="si473x.local"):
    """The "H" serial line for one request (0x01 stands for CR LF)."""
    head = [method + " " + path + " HTTP/1.1", "Host: " + host]
    if method == "POST":
        head += ["Content-Type: application/json", "Content-Length: %d" % len(body.encode())]
    return b"H " + "\x01".join(head + ["", body]).encode() + b"\n"


NO_REPLY = "no reply: is Wi-Fi on?"


def read_http_reply(port):
    deadline = time.time() + 30
    while time.time() < deadline:
        line = port.readline()
        if line.startswith(b"REPLY "):
            reply = port.read(int(line.split()[1])).decode(errors="replace")
            return reply or NO_REPLY
    sys.exit("no reply: is the cyd-uitest firmware running?")


def http(port, line, wait=30):
    """Send one request. The server is up about 20 s after boot: an immediate empty reply is asked again."""
    deadline = time.time() + wait
    while True:
        port.reset_input_buffer()
        port.write(line)
        sent = time.time()
        reply = read_http_reply(port)
        # a slow empty reply may have reached the server: not sent twice
        if reply != NO_REPLY or time.time() - sent > 5 or time.time() > deadline:
            return reply
        time.sleep(2)


def read_stats(port):
    """Return the board's "PERF ..." line."""
    deadline = time.time() + 20
    while time.time() < deadline:
        line = port.readline()
        start = line.find(b"PERF ")
        if start >= 0:
            return line[start:].decode().strip()
    sys.exit("no stats: is the cyd-uitest firmware running?")


# what the board prints when it restarts or crashes
CRASHES = (b"rst:0x", b"Guru Meditation", b"Backtrace:", b"abort()", b"assert failed", b"Task watchdog", b"Stack canary")

SCREEN_SECOND, SCREEN_MEMORY, SCREEN_SETUP, SCREEN_THIRD = 2, 5, 6, 12  # UiScreen in include/ui_state.h
WIFI_PAGE, NAME_PAGE, BATTERY_PAGE, RESET_PAGE = 9, 10, 11, 12  # last SETUP pages: Wi-Fi; address; battery; resets
DIALOG_ROTATE, DIALOG_THEME = 6, 7  # UiDialog: the two dialogs that erase nothing
# keys as (landscape, portrait) top left corners, all 80x40: see include/ui_layout.h
MEMORY_WRITE_KEYS = (((0, 200), (0, 280)), ((80, 200), (80, 240)), ((160, 200), (80, 280)))  # NAME, STORE, ERASE
SETUP_PREV, SETUP_BACK, SETUP_RESET = ((0, 200), (0, 240)), ((240, 200), (160, 280)), ((160, 200), (160, 240))
CONFIRM_NO = ((180, 100), (140, 100))
SLEEP_KEY = ((160, 152), (160, 144))  # 44 high
LOCK_KEY = ((80, 196), (80, 232))  # 44 high; only a 5 s hold unlocks, which this script cannot do


def is_safe(screen, page, dialog, vertical, x, y):
    """False for a touch that would write the memory bank, reset anything or lock the panel (SETUP options save at once)."""
    def on(key):
        left, top = key[vertical]
        return left <= x < left + 80 and top <= y < top + 40

    if dialog:
        return dialog in (DIALOG_ROTATE, DIALOG_THEME) or on(CONFIRM_NO)
    if screen == SCREEN_SECOND:
        left, top = LOCK_KEY[vertical]
        return not (left <= x < left + 80 and top <= y < top + 44)
    if screen == SCREEN_THIRD:  # a sleeping board reads no serial port
        left, top = SLEEP_KEY[vertical]
        return not (left <= x < left + 80 and top <= y < top + 44)
    if screen == SCREEN_MEMORY:
        return not any(map(on, MEMORY_WRITE_KEYS))
    if screen == SCREEN_SETUP:
        # no random run leaves the radio on the network or changes the battery calibration
        return on(SETUP_PREV) or on(SETUP_BACK) if page in (WIFI_PAGE, NAME_PAGE, RESET_PAGE, BATTERY_PAGE) else not on(SETUP_RESET)
    return True


def stress_point(state, rng):
    """A random touch that is safe on the screen described by a STATE line's values."""
    vertical = state["vertical"]
    while True:
        x, y = rng.randrange(240 if vertical else 320), rng.randrange(320 if vertical else 240)
        if is_safe(state["screen"], state["page"], state["dialog"], vertical, x, y):
            return x, y


def read_reply(port, prefix, log, timeout=30):
    """Return the next line starting with prefix; exit on a reboot, a panic or silence."""
    deadline = time.time() + timeout
    while time.time() < deadline:
        line = port.readline()
        if line:
            log.append(line)
        if any(mark in line for mark in CRASHES):
            for _ in range(30):  # the rest of the report
                log.append(port.readline())
            sys.exit("FAIL: reboot or panic\n" + b"".join(log[-60:]).decode(errors="replace"))
        start = line.find(prefix)
        if start >= 0:
            return line[start:].decode().strip()
    sys.exit("FAIL: no reply from the board for %d s\n%s" % (timeout, b"".join(log[-30:]).decode(errors="replace")))


def stress(port, seconds, seed):
    print("stress %d s, seed %d" % (seconds, seed), flush=True)
    rng = random.Random(seed)
    log, touches, turns, screens = [], 0, 0, set()
    port.timeout = 1
    port.reset_input_buffer()
    port.write(b"P\n")  # the figures at the end cover this run only
    read_reply(port, b"PERF ", log)
    end = time.time() + seconds
    while time.time() < end:
        port.write(b"Q\n")
        reply = read_reply(port, b"STATE ", log)
        state = {name: int(value) for name, value in (word.split("=") for word in reply.split()[1:])}
        screens.add(state["screen"])
        if rng.random() < 0.6:
            port.write(b"T %d %d\n" % stress_point(state, rng))
            touches += 1
        else:
            port.write(b"E %d\n" % (rng.choice((-1, 1)) * rng.choice((1, 1, 1, 2, 3, 8, 30))))
            turns += 1
        time.sleep(rng.choice((0.02, 0.1, 0.3, 0.8)))
    port.write(b"P\n")
    print(read_reply(port, b"PERF ", log))
    print("OK: %d touches, %d encoder turns, screens %s, no reboot" % (touches, turns, sorted(screens)))


def png(width, height, rgb):
    def chunk(tag, body):
        return struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body))

    rows = b"".join(b"\0" + rgb[y * width * 3:(y + 1) * width * 3] for y in range(height))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))


def selftest():
    dump = b"boot noise\nSCREEN 3 1\n" + b"\x07\xe0\x00\x1f\xf8\x00" + b"\nEND\n"
    assert read_screen(io.BytesIO(dump)) == (3, 1, bytes((255, 0, 0, 0, 255, 255, 0, 0, 255)))
    assert png(1, 1, b"\0\0\0").startswith(b"\x89PNG")
    assert read_stats(io.BytesIO(b"noise\nPERF heap=1\r\n")) == "PERF heap=1"
    class Booting(io.BytesIO):  # the server answers the second request
        sent = 0

        def reset_input_buffer(self):
            pass

        def write(self, line):
            self.sent += 1
            self.seek(0)
            self.truncate()
            super().write(b"REPLY 0\n" if self.sent == 1 else b"REPLY 2\nok")
            self.seek(0)

    assert http(Booting(), b"H\n") == "ok"
    rng = random.Random(1)
    assert http_request("GET", "/", "").startswith(b"H GET / HTTP/1.1\x01Host: si473x.local\x01\x01")
    assert not is_safe(SCREEN_SETUP, WIFI_PAGE, 0, 0, 160, 60)
    assert not is_safe(SCREEN_SETUP, BATTERY_PAGE, 0, 0, 160, 100) and is_safe(SCREEN_SETUP, BATTERY_PAGE, 0, 0, 40, 220)
    for vertical in (0, 1):
        for screen, page, dialog in ((SCREEN_MEMORY, 0, 0), (SCREEN_SETUP, 0, 0), (SCREEN_SETUP, RESET_PAGE, 0), (SCREEN_SETUP, 0, 2)):
            state = dict(screen=screen, page=page, dialog=dialog, vertical=vertical)
            for _ in range(2000):
                x, y = stress_point(state, rng)
                assert is_safe(screen, page, dialog, vertical, x, y)
    assert not is_safe(SCREEN_MEMORY, 0, 0, 0, 120, 220) and not is_safe(SCREEN_MEMORY, 0, 0, 1, 120, 260)  # STORE
    assert not is_safe(SCREEN_MEMORY, 0, 0, 0, 200, 220) and not is_safe(SCREEN_MEMORY, 0, 0, 1, 120, 300)  # ERASE
    assert not is_safe(SCREEN_SETUP, RESET_PAGE, 0, 0, 160, 100) and not is_safe(SCREEN_SETUP, 0, 2, 0, 100, 120)  # YES
    assert is_safe(SCREEN_SETUP, 2, DIALOG_ROTATE, 0, 100, 120) and is_safe(SCREEN_SETUP, 2, DIALOG_ROTATE, 1, 100, 120)  # YES
    assert is_safe(SCREEN_SETUP, 1, DIALOG_THEME, 0, 260, 110) and is_safe(SCREEN_SETUP, 1, DIALOG_THEME, 1, 60, 170)  # LIGHT
    assert not is_safe(SCREEN_THIRD, 0, 0, 0, 200, 195) and not is_safe(SCREEN_THIRD, 0, 0, 1, 200, 187)  # SLEEP
    assert not is_safe(SCREEN_SECOND, 0, 0, 0, 120, 218) and not is_safe(SCREEN_SECOND, 0, 0, 1, 120, 254)  # LOCK
    try:
        read_reply(io.BytesIO(b"rst:0x1 (POWERON_RESET)\n"), b"STATE ", [])
    except SystemExit as failure:
        assert "reboot" in str(failure)
    else:
        raise AssertionError("a reboot went unnoticed")
    print("selftest OK")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--port", help="serial port of the board")
    parser.add_argument("--host", default="si473x.local", help="of http: the board's address, if renamed")
    parser.add_argument("--seed", type=int, help="of stress (default: from the clock)")
    parser.add_argument("commands", nargs=argparse.REMAINDER, help="shot FILE | touch X Y | hold X Y | drag X Y1 Y2 | enc N | wait S | clock EPOCH | perf | http METHOD PATH BODY | stress SECONDS | selftest")
    args = parser.parse_args()

    words = iter(args.commands)
    steps = []  # parsed up front so a typo does not stop a run half way
    try:
        for cmd in words:
            if cmd == "shot":
                steps.append((cmd, next(words)))
            elif cmd == "touch":
                steps.append((cmd, "T %d %d" % (int(next(words)), int(next(words)))))
            elif cmd == "hold":
                steps.append((cmd, "L %d %d" % (int(next(words)), int(next(words)))))
            elif cmd == "drag":
                steps.append((cmd, "G %d %d %d" % (int(next(words)), int(next(words)), int(next(words)))))
            elif cmd == "wait":
                steps.append((cmd, float(next(words))))
            elif cmd == "enc":
                steps.append((cmd, "E %d" % int(next(words))))
            elif cmd == "clock":  # sets the board's time, seconds since 1970
                steps.append((cmd, "C %d" % int(next(words))))
            elif cmd == "perf":
                steps.append((cmd, None))
            elif cmd == "http":
                steps.append((cmd, http_request(next(words), next(words), next(words), args.host)))
            elif cmd == "stress":
                steps.append((cmd, int(next(words))))
            elif cmd == "selftest":
                return selftest()
            else:
                parser.error("unknown command: " + cmd)
    except (StopIteration, ValueError):
        parser.error("bad arguments for " + cmd)
    if not args.port or not steps:
        parser.error("--port and at least one command are required")

    import serial

    port = serial.Serial(baudrate=115200, timeout=30)  # a full dump takes 13.5 s
    port.port = args.port
    port.dtr = False  # set before opening, so the auto-reset circuit does not reboot the board
    port.rts = False
    port.open()
    with port:
        time.sleep(8)  # opening can still reset the board (CH340): wait until the sketch polls serial
        for cmd, value in steps:
            if cmd == "shot":
                port.reset_input_buffer()
                port.write(b"S\n")
                image = png(*read_screen(port))
                with open(value, "wb") as out:
                    out.write(image)
                print("saved", value)
            elif cmd == "stress":
                stress(port, value, args.seed if args.seed is not None else int(time.time()))
                port.timeout = 30
            elif cmd == "http":
                print(http(port, value))
            elif cmd == "wait":
                time.sleep(value)
            elif cmd == "perf":
                port.reset_input_buffer()
                port.write(b"P\n")
                print(read_stats(port))
            else:
                port.write(value.encode() + b"\n")
                time.sleep(3 if cmd == "hold" else 1)  # let the sketch react and redraw


if __name__ == "__main__":
    main()
