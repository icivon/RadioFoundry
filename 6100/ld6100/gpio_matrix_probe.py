#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The RadioFoundry Authors
"""Driven GPIO probe for the LD6100 digit-pad matrix (HR_C7000 banks).

A read-only probe sees nothing when the keypad is a matrix with no scan line
driven. This tool arms the debug link's memory writes and, for each key, drives
one candidate line low at a time. If the held key connects that line to another
input line, the other line is pulled low and appears in the JSON. Every driven
line is restored to its original direction and latch before the next line, and
the link is disarmed at the end. It never keys the transmitter.

Only lines that are inputs and idle-high are driven. Pins already assigned to
the panel, flash, or backlight, and the three measured keys (PTT1, PTT2, SK1),
are never driven. Inspect the candidate list with --list before a run. Driving
a line that is really an output from another chip can contend with it, so the
candidate list is yours to approve.

    6100/ld6100/gpio_matrix_probe.py --list
    6100/ld6100/gpio_matrix_probe.py --keys '1,2,3,4,5,6,7,8,9,*,0,#' \
        --out 6100/ld6100/gpio-matrix-probe.json
    6100/ld6100/gpio_matrix_probe.py --watch --duration 120 \
        --out 6100/ld6100/gpio-matrix-sweep.json
    6100/ld6100/gpio_matrix_probe.py --self-test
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

# Measured direct keys, never driven: PTB7=39, PTC19=83, PTC20=84
# (docs/spec/hardware-ld6100.md 1.1, 6100/gpio-key-watch-3.json).
NEVER_DRIVE = {39: "PTT1", 83: "PTT2", 84: "SK1"}

# System pins that look like idle-high inputs but cannot be driven. The reference
# pin map (docs/spec/hardware-dm32.md 5) assigns PTA5/6 to I2C0, PTA8 to the
# FD6818 data line, PTA9 to UART1 RXD and PTB29 (global 61) to the modem system
# interrupt. The first driven sweep stalled the LD6100's debug link on
# 2026-12-18; these are excluded until each is checked individually.
# A per-board override gives the owner a way to narrow or widen this set.
SYSTEM_PINS = {
    5: "I2C0 SCL (platform)",
    6: "I2C0 SDA (platform)",
    8: "FD6818 serial data (platform)",
    9: "UART1 RXD (platform)",
    19: "platform pin, role not mapped",
    43: "PTB11: driving it pulled every line low (not a key matrix)",
    44: "PTB12: driving it pulled every line low (not a key matrix)",
    48: "PTB16: driving it stalled the debug link on 2026-12-18",
    61: "modem system interrupt (platform)",
}


def snapshot(link):
    return gw.snapshot_full(link)


def candidates(full, ignore_busy=True):
    """Input, idle-high pins that may be matrix lines, with their bank and bit."""
    out = []
    for name, _, base_pin in gw.BANKS:
        ddr = full[name]["ddr"]
        ext = full[name]["ext"]
        for bit in range(32):
            pin = base_pin + bit
            if ddr & (1 << bit) or not (ext & (1 << bit)):
                continue
            if pin in NEVER_DRIVE:
                continue
            if pin in SYSTEM_PINS:
                continue
            if ignore_busy and pin in gw.BUSY_PINS:
                continue
            out.append({"pin": pin, "name": gw.pin_name(pin), "bank": name, "bit": bit,
                        "latch": (full[name]["dr"] >> bit) & 1})
    return out


def drive_low(link, cand):
    """Output low, then back to input with the original DR latch."""
    link.pin(cand["pin"], "low")


def restore(link, cand):
    link.pin(cand["pin"], "high" if cand["latch"] else "low")
    link.pin(cand["pin"], "in")


def responses(base, now, cands, driving):
    """Idle-high candidate lines, other than the driven one, that went low."""
    out = []
    for c in cands:
        if c["pin"] == driving["pin"]:
            continue
        b = (base[c["bank"]]["ext"] >> c["bit"]) & 1
        a = (now[c["bank"]]["ext"] >> c["bit"]) & 1
        if b == 1 and a == 0:
            out.append(c["name"])
    return out


def parse_raw(text):
    """input.raw_keys as an int, or None when the debug-link view has no such key."""
    try:
        return int(str(text), 0)
    except (TypeError, ValueError):
        return None


def classify(links, raw_idle, raw_held):
    """Distinguish firmware key events from observed GPIO links.

    A new raw bit means the board scanner already sees the key, so only the
    keymap needs work. A GPIO link means a row/column pair is measured. Neither
    means the pad needs a drive this sweep does not provide, another bank, or a
    separate controller.
    """
    before, after = parse_raw(raw_idle), parse_raw(raw_held)
    if before is not None and after is not None and after != before:
        return "firmware raw_keys changed: check the keymap, not the wiring"
    if links:
        return "matrix link found: drive the listed line, sample the pulled-low line"
    return "no link: scan lines need another drive, bank, or controller"


def prompt(text):
    try:
        return input(text)
    except EOFError:
        return "q"


def probe_key(link, name, cands, args):
    print()
    print("Hold key %s, then press Enter. Keep it held through the sweep." % name)
    prompt("> ")
    raw_idle = gw.raw_keys(link)
    link.mem_arm()
    links = []
    sweep_base = snapshot(link)
    try:
        for i, cand in enumerate(cands):
            base = snapshot(link)
            drive_low(link, cand)
            time.sleep(args.settle)
            now = snapshot(link)
            hits = responses(base, now, cands, cand)
            restore(link, cand)
            if hits:
                rec = {"drive": cand["name"], "pulled_low": hits}
                links.append(rec)
                print("  %s -> %s" % (cand["name"], ", ".join(hits)))
            if args.verbose and (i + 1) % 10 == 0:
                print("  ... %d/%d lines" % (i + 1, len(cands)))
        raw_held = gw.raw_keys(link)
    finally:
        link.mem_disarm()
    after = snapshot(link)
    drift = {}
    for n, _, _ in gw.BANKS:
        x = after[n]["ext"] ^ sweep_base[n]["ext"]
        if x:
            drift[n] = gw.hex32(x)
    verdict = classify(links, raw_idle, raw_held)
    print("  verdict: %s" % verdict)
    print("Release %s, then press Enter." % name)
    prompt("> ")
    return {
        "name": name,
        "links": links,
        "raw_keys_idle": raw_idle,
        "raw_keys_held": raw_held,
        "verdict": verdict,
        "ext_after_vs_base": drift,
        "lines_swept": len(cands),
    }


def run_watch(link, drive_cands, sense_cands, args):
    """Sweep each driven line on a loop; watch every sense line for a pull-down."""
    link.mem_arm()
    hits = []
    t0 = time.monotonic()
    cycle = 0
    last = {"pin": "-", "cycle": 0}
    armed_at = time.monotonic()
    try:
        while time.monotonic() - t0 < args.duration:
            if time.monotonic() - armed_at >= 40.0:
                link.mem_arm()
                armed_at = time.monotonic()
            cycle += 1
            for i, cand in enumerate(drive_cands):
                if time.monotonic() - t0 >= args.duration:
                    break
                last = {"pin": cand["name"], "cycle": cycle}
                base = snapshot(link)
                drive_low(link, cand)
                time.sleep(args.settle)
                now = snapshot(link)
                pulled = responses(base, now, sense_cands, cand)
                restore(link, cand)
                if pulled:
                    rec = {"t": round(time.monotonic() - t0, 3), "cycle": cycle,
                           "drive": cand["name"], "pulled_low": pulled}
                    hits.append(rec)
                    print("%.3f %s -> %s" %
                          (rec["t"], cand["name"], ", ".join(pulled)), flush=True)
                if args.verbose and (i + 1) % 10 == 0:
                    print("  ... %d/%d lines" % (i + 1, len(drive_cands)), flush=True)
    except Exception as e:
        print("STOPPED after driving %s (cycle %d): %s" %
              (last["pin"], last["cycle"], e), flush=True)
        print("Keeping %d hit(s) captured so far." % len(hits), flush=True)
    finally:
        try:
            link.mem_disarm()
        except Exception:
            pass
    return hits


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

    full = {
        "A": {"dr": 0, "ddr": 0, "ext": (1 << 7) | (1 << 12)},
        "B": {"dr": 0, "ddr": 0, "ext": (1 << 4) | (1 << 5) | (1 << 7)},
        "C": {"dr": 0, "ddr": 0, "ext": (1 << 19) | (1 << 20)},
    }
    c = candidates(full)
    names = {x["name"] for x in c}
    check("PTA12" in names, "idle-high input is a candidate")
    check("PTA5" not in names and "PTA9" not in names,
          "platform system pins are never driven")
    check("PTB7" not in names and "PTC19" not in names and "PTC20" not in names,
          "measured PTT/SK pins are never driven")
    check("PTB4" in names and "PTB5" in names, "PTB4/PTB5 candidates")
    check(all(not (full[x["bank"]]["ddr"] & (1 << x["bit"])) for x in c),
          "all candidates are inputs")
    base = {"A": {"ext": (1 << 5) | (1 << 6)}, "B": {"ext": 0}, "C": {"ext": 0}}
    now = {"A": {"ext": 1 << 5}, "B": {"ext": 0}, "C": {"ext": 0}}
    driving = {"pin": 5, "name": "PTA5"}
    cands = [{"pin": 5, "bank": "A", "bit": 5, "name": "PTA5"},
             {"pin": 6, "bank": "A", "bit": 6, "name": "PTA6"}]
    check(responses(base, now, cands, driving) == ["PTA6"], "pulled-low partner detected")
    check(responses(base, base, cands, driving) == [], "no change gives no link")
    check(parse_raw("0x00000008") == 8, "raw_keys hex string parses")
    check(parse_raw("") is None, "missing raw_keys parses to None")
    check(classify([], "0x0", "0x8").startswith("firmware"), "firmware layer verdict")
    check(classify([{"drive": "PTB4", "pulled_low": ["PTB6"]}], "0x0", "0x0")
          .startswith("matrix"), "matrix link verdict")
    check(classify([], "0x0", "0x0").startswith("no link"), "no-link verdict")
    return 0 if ok else 1


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", help="debug-link port (default: the one radio, or $RFOUNDRY_PORT)")
    ap.add_argument("--keys", help="comma-separated key labels (default: the digit pad)")
    ap.add_argument("--settle", type=float, default=0.05, help="seconds to wait after driving a line")
    ap.add_argument("--watch", action="store_true", help="sweep until --duration; press keys freely")
    ap.add_argument("--duration", type=float, default=120.0, help="seconds for --watch")
    ap.add_argument("--countdown", type=float, default=0.0,
                    help="seconds to wait (keys released) before sweeping")
    ap.add_argument("--only", help="comma-separated pin names to drive, e.g. PTB4,PTB5 (default: all candidates)")
    ap.add_argument("--out", help="write the JSON record to this file")
    ap.add_argument("--list", action="store_true", help="list candidate lines only; drive nothing")
    ap.add_argument("--verbose", action="store_true", help="print progress during a sweep")
    ap.add_argument("--self-test", action="store_true", help="format helpers only, no radio")
    args = ap.parse_args(argv)
    if args.self_test:
        return self_test()
    if args.settle <= 0 or args.duration <= 0:
        print("gpio_matrix_probe: --settle and --duration must be > 0", file=sys.stderr)
        return 2

    port = dl.pick_port(args.port, False)
    with dl.DebugLink(port, timeout=1.0) as link:
        ver = link.version()
        ping = link.ping()
        print("%s: pong in %.1f ms  board=%s git=%s" %
              (port, ping * 1000, ver.get("board", "-"), ver.get("git", "-")))
        print("This tool DRIVES GPIO lines. No RF is keyed. Lines are restored after each drive.")
        full = snapshot(link)
        sense_cands = candidates(full)
        drive_cands = sense_cands
        if args.only:
            wanted = {x.strip().upper() for x in args.only.split(",") if x.strip()}
            unknown = wanted - {c["name"] for c in sense_cands}
            if unknown:
                print("Refusing pins that are unsafe or not currently idle-high: %s" %
                      ", ".join(sorted(unknown)), file=sys.stderr)
                print("Release all keys and re-run; check --list for the safe set.", file=sys.stderr)
                return 2
            drive_cands = [c for c in sense_cands if c["name"] in wanted]
        print("Drive lines (%d): %s" %
              (len(drive_cands), ", ".join(c["name"] for c in drive_cands) if drive_cands else "(none)"))
        print("Sense lines (%d): %s" %
              (len(sense_cands), ", ".join(c["name"] for c in sense_cands) if sense_cands else "(none)"))
        print("Never driven: %s" % ", ".join("%s (%s)" % (gw.pin_name(p), r)
                                              for p, r in NEVER_DRIVE.items()))
        for pin, role in gw.BUSY_PINS.items():
            print("  excluded %s: %s" % (gw.pin_name(pin), role))
        if args.list:
            return 0
        if not drive_cands or not sense_cands:
            print("No candidate lines. Nothing to probe.", file=sys.stderr)
            return 2

        if args.watch:
            if args.countdown > 0:
                print("Release all keys. Sweeping starts in %g s ..." % args.countdown, flush=True)
                time.sleep(args.countdown)
            print("Sweeping %d drive lines, watching %d sense lines for %g s. "
                  "Press the digit keys freely now." %
                  (len(drive_cands), len(sense_cands), args.duration), flush=True)
            hits = run_watch(link, drive_cands, sense_cands, args)
            print("Watch stopped: %d link(s)." % len(hits))
            write_report({
                "mode": "watch",
                "drives_gpio": True,
                "rf": False,
                "port": port,
                "version": ver,
                "settle": args.settle,
                "duration": args.duration,
                "drive_lines": [c["name"] for c in drive_cands],
                "sense_lines": [c["name"] for c in sense_cands],
                "never_driven": {gw.pin_name(p): r for p, r in NEVER_DRIVE.items()},
                "hits": hits,
            }, args.out)
            return 0

        keys = [k.strip() for k in
                (args.keys.split(",") if args.keys else DEFAULT_KEYS) if k.strip()]
        report = {
            "drives_gpio": True,
            "rf": False,
            "port": port,
            "version": ver,
            "settle": args.settle,
            "drive_lines": [c["name"] for c in drive_cands],
            "sense_lines": [c["name"] for c in sense_cands],
            "never_driven": {gw.pin_name(p): r for p, r in NEVER_DRIVE.items()},
            "keys": [],
        }
        for name in keys:
            report["keys"].append(probe_key(link, name, drive_cands, args))
        print()
        print("Done. %d key(s) probed." % len(keys))
        for rec in report["keys"]:
            found = ["%s->%s" % (l["drive"], "+".join(l["pulled_low"])) for l in rec["links"]]
            print("  %s: %s" % (rec["name"], ", ".join(found) if found else "(no link)"))
            print("      %s" % rec["verdict"])
        write_report(report, args.out)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except dl.DebugLinkError as e:
        print("gpio_matrix_probe: %s" % e, file=sys.stderr)
        sys.exit(1 if getattr(e, "status", None) is not None else 2)
    except KeyboardInterrupt:
        sys.exit(130)
