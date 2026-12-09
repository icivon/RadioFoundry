#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The RadioFoundry Authors
"""capture_serial: listen on a serial port and write what arrives, with a timestamp. It never writes a byte to the
radio: the port is opened, read, and closed, so it can watch a stock radio's debug output or one side of an update
mode exchange while the vendor tool does the talking.

    capture_serial.py --port COM4 --out out/com4.log                  until Ctrl+C
    capture_serial.py --port COM4 --out out/com4.log --seconds 20     for 20 seconds
    capture_serial.py --port COM4 --out out/com4.raw --baud 115200    the bytes as they came, no line joining

Needs Python 3 and pyserial. A CH340 cable has no baud setting of its own on the USB side, but the radio's UART does,
so --baud must be the radio's (115200 on the HR_C7000 platform's programming UART; a debug UART is unmeasured).

The file is written whether lines end in CR LF, LF or nothing (the idle gap of --gap-ms starts a new line). The console
shows the text and, for bytes outside printable ASCII, their hex.
"""
import argparse
import sys
import time

try:
    import serial
except ImportError:  # pragma: no cover
    sys.exit("capture_serial: needs pyserial (pip install pyserial)")


def printable(b):
    """The byte as readable text: a tab as a tab, CR and LF dropped (they end a line), other control bytes and high
    bytes as \\xNN."""
    if b == 0x09:
        return "\t"
    if b in (0x0A, 0x0D):
        return ""
    if 0x20 <= b < 0x7F:
        return chr(b)
    return "\\x%02x" % b


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[1], formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", required=True, help="serial port (COM4 on Windows, /dev/ttyUSB0 on Linux)")
    ap.add_argument("--baud", type=int, default=115200, help="the radio's UART rate (default 115200)")
    ap.add_argument("--out", required=True, help="the capture file")
    ap.add_argument("--seconds", type=float, help="stop after this many seconds (default: until Ctrl+C)")
    ap.add_argument("--gap-ms", type=float, default=200.0, help="an idle gap this long starts a new line")
    ap.add_argument("--raw", action="store_true", help="write the bytes as they came, no lines or timestamps")
    a = ap.parse_args(argv)

    try:
        port = serial.Serial(a.port, a.baud, timeout=0.05)
    except serial.SerialException as e:
        sys.exit("capture_serial: %s: %s. Close the vendor tool and the other program using it first" % (a.port, e))

    t0 = time.monotonic()
    deadline = t0 + a.seconds if a.seconds else None
    gap = a.gap_ms / 1000.0
    line, last = [], t0
    total = lines = 0
    print("capture_serial: %s at %d baud, into %s%s. Nothing is sent to the port"
          % (a.port, a.baud, a.out, "" if not a.seconds else " for %.0f s" % a.seconds))
    try:
        with open(a.out, "wb" if a.raw else "w", encoding=None if a.raw else "utf-8") as f:
            while deadline is None or time.monotonic() < deadline:
                data = port.read(256)
                now = time.monotonic()
                if data:
                    total += len(data)
                    if a.raw:
                        f.write(data)
                        f.flush()
                        sys.stdout.write("".join(printable(b) for b in data))
                        sys.stdout.flush()
                    else:
                        line.extend(data)
                    last = now
                elif line and now - last >= gap:
                    text = "".join(printable(b) for b in line)
                    f.write("%10.3f  %s\n" % (last - t0, text))
                    f.flush()
                    print("%10.3f  %s" % (last - t0, text))
                    line = []
                    lines += 1
            if line and not a.raw:
                text = "".join(printable(b) for b in line)
                f.write("%10.3f  %s\n" % (last - t0, text))
                f.flush()
                print("%10.3f  %s" % (last - t0, text))
                lines += 1
    except KeyboardInterrupt:
        pass
    finally:
        port.close()
    print("capture_serial: %d bytes, %d lines, %.1f s" % (total, lines, time.monotonic() - t0))
    if total == 0:
        print("capture_serial: nothing arrived: wrong port, wrong baud, or the radio was silent for the window")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
