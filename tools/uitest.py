#!/usr/bin/env python3
"""Drive a board flashed with the cyd-uitest environment over serial.

    uitest.py --port PORT touch 30 200 shot out.png enc 1 enc -1 perf
    uitest.py selftest
"""
import argparse
import io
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


def read_stats(port):
    """Return the board's "PERF ..." line."""
    deadline = time.time() + 20
    while time.time() < deadline:
        line = port.readline()
        start = line.find(b"PERF ")
        if start >= 0:
            return line[start:].decode().strip()
    sys.exit("no stats: is the cyd-uitest firmware running?")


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
    print("selftest OK")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--port", help="serial port of the board")
    parser.add_argument("commands", nargs=argparse.REMAINDER, help="shot FILE | touch X Y | enc N | perf | selftest")
    args = parser.parse_args()

    words = iter(args.commands)
    steps = []  # parsed up front so a typo does not stop a run half way
    try:
        for cmd in words:
            if cmd == "shot":
                steps.append((cmd, next(words)))
            elif cmd == "touch":
                steps.append((cmd, "T %d %d" % (int(next(words)), int(next(words)))))
            elif cmd == "enc":
                steps.append((cmd, "E %d" % int(next(words))))
            elif cmd == "perf":
                steps.append((cmd, None))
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
            elif cmd == "perf":
                port.reset_input_buffer()
                port.write(b"P\n")
                print(read_stats(port))
            else:
                port.write(value.encode() + b"\n")
                time.sleep(1)  # let the sketch react and redraw


if __name__ == "__main__":
    main()
