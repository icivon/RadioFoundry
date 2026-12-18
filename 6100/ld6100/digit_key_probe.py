#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The RadioFoundry Authors
"""Read-only digit-key probe for the LD6100 (HR_C7000 DesignWare GPIO banks).

gpio_key_watch.py treats only high-to-low as a press and keeps a sliding
baseline taken after the previous prompt. A key held across prompts, or a pad
wired active-high, is missed that way. This probe rebuilds the idle baseline
before every key and records BOTH edge directions, with timestamps, in a press
window and a release window.

It polls GPIO_EXT and takes full DR/DDR snapshots only. It never drives a pin,
arms a write, or keys the transmitter. A matrix whose scan lines are not driven
stays silent; that is a result, not a keymap.

    6100/ld6100/digit_key_probe.py --keys '1,2,3,4,5,6,7,8,9,*,0,#' \
        --out 6100/ld6100/digit-key-probe.json
    6100/ld6100/digit_key_probe.py --watch --out 6100/ld6100/digit-watch.json
    6100/ld6100/digit_key_probe.py --self-test
"""
import argparse
import json
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, "tools"))

import gpio_key_watch as gw  # noqa: E402
import rfoundry_debug as dl  # noqa: E402

DEFAULT_KEYS = ("1", "2", "3", "4", "5", "6", "7", "8", "9", "*", "0", "#")


def edge_lines(before, after, base_pin, ddr):
    """One line per GPIO_EXT bit that moved, labelled with its direction."""
    out = []
    changed = before ^ after
    for bit in range(32):
        if not (changed & (1 << bit)):
            continue
        pin = base_pin + bit
        direction = "falling 1->0" if (before >> bit) & 1 else "rising 0->1"
        parts = [gw.pin_name(pin), direction]
        if ddr & (1 << bit):
            parts.append("output")
        if pin in gw.BUSY_PINS:
            parts.append("occupied: %s" % gw.BUSY_PINS[pin])
        out.append(" ".join(parts))
    return out


def sample_window(link, seconds, hz, base_full):
    """Poll EXT for a fixed time; every change becomes a timestamped edge."""
    delay = 1.0 / hz
    ext = {n: {"ext": base_full[n]["ext"]} for n, _, _ in gw.BANKS}
    edges = []
    t0 = time.monotonic()
    end = t0 + seconds
    while time.monotonic() < end:
        time.sleep(delay)
        now = gw.snapshot_ext(link)
        for name, _, base_pin in gw.BANKS:
            before = ext[name]["ext"]
            after = now[name]["ext"]
            changed = before ^ after
            if not changed:
                continue
            edges.append({
                "t": round(time.monotonic() - t0, 3),
                "bank": name,
                "xor": gw.hex32(changed),
                "ext": gw.hex32(after),
                "pins": edge_lines(before, after, base_pin, base_full[name]["ddr"]),
            })
            ext[name]["ext"] = after
    return edges, ext


def prompt(text):
    try:
        return input(text)
    except EOFError:
        return "q"


def window_report(edges, ext, base_full, link):
    full = gw.merge_ext(gw.snapshot_full(link), ext)
    return {
        "edges": edges,
        "stable": {
            "ext": {n: gw.hex32(full[n]["ext"]) for n, _, _ in gw.BANKS},
            "xor_from_baseline": {
                n: gw.hex32(full[n]["ext"] ^ base_full[n]["ext"]) for n, _, _ in gw.BANKS
            },
        },
        "raw_keys": gw.raw_keys(link),
    }


def print_edges(label, edges):
    print("  %s: %d edge(s)" % (label, len(edges)))
    for e in edges:
        print("    %.3f %s xor=%s  %s" %
              (e["t"], e["bank"], e["xor"], ", ".join(e["pins"]) if e["pins"] else "(masked)"))


def capture_key(link, name, args):
    print()
    print("Release every key, then press Enter to set this key's baseline.")
    prompt("> ")
    base = gw.snapshot_full(link)
    print("Baseline: %s" % "  ".join(
        "GPIO%s %s" % (n, gw.fmt_bank(base[n])) for n, _, _ in gw.BANKS))
    print()
    print("Now PRESS and HOLD %s. Sampling %g s..." % (name, args.seconds))
    press_edges, press_ext = sample_window(link, args.seconds, args.hz, base)
    print_edges("press", press_edges)
    print("Release %s. Sampling %g s..." % (name, args.seconds))
    rel_edges, rel_ext = sample_window(link, args.seconds, args.hz, base)
    print_edges("release", rel_edges)
    return {
        "name": name,
        "baseline": {n: {k: gw.hex32(base[n][k]) for k in ("dr", "ddr", "ext")}
                     for n, _, _ in gw.BANKS},
        "press": window_report(press_edges, press_ext, base, link),
        "release": window_report(rel_edges, rel_ext, base, link),
    }


def run_watch(link, args):
    print("Watching GPIO_EXT; press keys freely, Ctrl-C stops. No pin is driven.")
    base = gw.snapshot_full(link)
    ext = {n: {"ext": base[n]["ext"]} for n, _, _ in gw.BANKS}
    edges = []
    t0 = time.monotonic()
    try:
        while True:
            time.sleep(1.0 / args.hz)
            now = gw.snapshot_ext(link)
            for name, _, base_pin in gw.BANKS:
                before = ext[name]["ext"]
                after = now[name]["ext"]
                if before == after:
                    continue
                rec = {
                    "t": round(time.monotonic() - t0, 3),
                    "bank": name,
                    "xor": gw.hex32(before ^ after),
                    "ext": gw.hex32(after),
                    "pins": edge_lines(before, after, base_pin, base[name]["ddr"]),
                }
                edges.append(rec)
                print("%.3f %s xor=%s  %s" %
                      (rec["t"], name, rec["xor"], ", ".join(rec["pins"])))
                ext[name]["ext"] = after
    except KeyboardInterrupt:
        print("\nwatch stopped (%d edges)" % len(edges))
    return edges


def write_report(report, path):
    text = json.dumps(report, indent=2) + "\n"
    if path:
        with open(path, "w", encoding="utf-8") as f:
            f.write(text)
        print("Wrote %s" % path)
    else:
        print()
        print(text)


def self_test():
    ok = True

    def check(cond, msg):
        nonlocal ok
        if not cond:
            ok = False
            print("FAIL:", msg)
        else:
            print("ok:", msg)

    check(edge_lines(0, 1 << 6, 32, 0) == ["PTB6 rising 0->1"], "rising edge direction")
    check(edge_lines(1 << 6, 0, 32, 0) == ["PTB6 falling 1->0"], "falling edge direction")
    check(edge_lines(0, (1 << 4) | (1 << 5), 32, 0) ==
          ["PTB4 rising 0->1", "PTB5 rising 0->1"], "multiple bits in bit order")
    check(edge_lines(0, 1 << 15, 0, 0) ==
          ["PTA15 rising 0->1 occupied: LCD backlight, PWM0"], "occupied pin labelled")
    check(edge_lines(0, 1 << 6, 32, 1 << 6) == ["PTB6 rising 0->1 output"], "output pin labelled")
    check(edge_lines(5, 5, 32, 0) == [], "no change gives no edge")
    check(DEFAULT_KEYS == ("1", "2", "3", "4", "5", "6", "7", "8", "9", "*", "0", "#"),
          "digit pad labels")
    return 0 if ok else 1


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", help="debug-link port (default: the one radio, or $RFOUNDRY_PORT)")
    ap.add_argument("--seconds", type=float, default=2.0, help="seconds to sample press and release")
    ap.add_argument("--hz", type=float, default=20.0, help="GPIO_EXT poll rate")
    ap.add_argument("--out", help="write the JSON record to this file")
    ap.add_argument("--keys", help="comma-separated key labels (default: the digit pad)")
    ap.add_argument("--watch", action="store_true", help="watch all GPIO_EXT edges until Ctrl-C")
    ap.add_argument("--self-test", action="store_true", help="format helpers only, no radio")
    args = ap.parse_args(argv)
    if args.self_test:
        return self_test()
    if args.seconds <= 0 or args.hz <= 0:
        print("digit_key_probe: --seconds and --hz must be > 0", file=sys.stderr)
        return 2

    port = dl.pick_port(args.port, False)
    with dl.DebugLink(port, timeout=1.0) as link:
        ver = link.version()
        ping = link.ping()
        print("%s: pong in %.1f ms  board=%s git=%s" %
              (port, ping * 1000, ver.get("board", "-"), ver.get("git", "-")))
        print("Read-only: polls GPIO_EXT. No pin is driven. RF is not keyed.")
        report = {
            "read_only": True,
            "drives_gpio": False,
            "rf": False,
            "port": port,
            "version": ver,
            "seconds": args.seconds,
            "hz": args.hz,
        }
        if args.watch:
            report["mode"] = "watch"
            report["edges"] = run_watch(link, args)
        else:
            keys = [k.strip() for k in
                    (args.keys.split(",") if args.keys else DEFAULT_KEYS) if k.strip()]
            print()
            print("For each key: release all, Enter, press and hold, release.")
            print("Both rising and falling edges are recorded. Occupied pins are labelled, not dropped.")
            records = []
            for name in keys:
                records.append(capture_key(link, name, args))
            report["mode"] = "keys"
            report["keys"] = records
            print()
            print("Done. %d key(s) recorded." % len(records))
            for rec in records:
                moved = [p for e in rec["press"]["edges"] for p in e["pins"]]
                print("  %s: %s" % (rec["name"], ", ".join(moved) if moved else "(no edge)"))
        write_report(report, args.out)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except dl.DebugLinkError as e:
        print("digit_key_probe: %s" % e, file=sys.stderr)
        sys.exit(1 if getattr(e, "status", None) is not None else 2)
    except KeyboardInterrupt:
        sys.exit(130)
