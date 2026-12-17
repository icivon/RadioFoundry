#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The RadioFoundry Authors
"""Read-only GPIO watch while keys are pressed (HR_C7000 DesignWare banks).

Polls GPIOA/B/C input levels (GPIO_EXT) and, on snapshots, DR and DDR. It never
drives a pin, never arms mem/pin writes, never transmits, and never writes a keymap.

A matrix that needs driven scan lines will show no bit change. That is a result,
not a map. Occupied pins (flash CS, LCD bus, backlight) are labelled and, by
default, ignored for "a key appeared" detection so LCD traffic is not a key.

Each prompted key uses the GPIO_EXT sample taken after the previous sample as
its baseline. Only a high-to-low edge counts as a press. A low-to-high edge is
a release of an earlier key and is not assigned to the prompt. If nothing
falls, the script still prints every EXT/DR/DDR difference from that baseline
(including occupied pins), so a silent digit pad is a recorded result, not an
empty terminal. This radio has two PTT keys and one side key (SK1); there is
no second side key.

    6100/gpio_key_watch.py [--port DEV] [--out FILE.json]
    6100/gpio_key_watch.py --watch [--out FILE.json]
    6100/gpio_key_watch.py --self-test
"""
import argparse
import json
import os
import select
import struct
import sys
import time

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import rfoundry_debug as dl  # noqa: E402

# DesignWare APB GPIO (platform/hrc7000/platform.h). READ_MEM windows cover these.
BANKS = (
    ("A", 0x14020000, 0),
    ("B", 0x14100000, 32),
    ("C", 0x14110000, 64),
)
GPIO_DR, GPIO_DDR, GPIO_EXT = 0x00, 0x04, 0x50
IOMGR_REN0 = 0x11000040

# Measured or stock-image assignments: not spare key lines (hardware-ld6100.md 1.3, 2.4).
BUSY_PINS = {
    15: "LCD backlight, PWM0",
    18: "data-flash chip select",
    66: "LCD reset",
    67: "LCD chip select",
    68: "LCD serial clock",
    69: "LCD serial data",
    70: "LCD command/data select",
}

# Owner, 2026-12-17: two PTT keys and one side key. No second side key. The digit
# labels are the pad, not a measured map (hardware-ld6100.md 2.3).
DEFAULT_KEYS = (
    "PTT1", "PTT2", "SK1",
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "*", "0", "#",
)


def u32(data, off=0):
    return struct.unpack_from("<I", data, off)[0]


def pin_name(global_pin):
    bank, bit = divmod(global_pin, 32)
    return "PT%c%d" % ("ABC"[bank], bit)


def busy_mask():
    """Per-bank bitmasks of pins that are already assigned, not idle key candidates."""
    masks = {name: 0 for name, _, _ in BANKS}
    for pin in BUSY_PINS:
        name, _, base_pin = BANKS[pin // 32]
        masks[name] |= 1 << (pin - base_pin)
    return masks


def bits_list(mask, base_pin, ddr=0, before=0, after=None):
    """Human pin list for set bits in a 32-bit bank mask."""
    out = []
    for bit in range(32):
        if not (mask & (1 << bit)):
            continue
        pin = base_pin + bit
        name = pin_name(pin)
        role = BUSY_PINS.get(pin)
        direction = "output" if ddr & (1 << bit) else "input"
        if after is None:
            text = "%s %s" % (name, direction)
        else:
            text = "%s %d->%d %s" % (name, (before >> bit) & 1, (after >> bit) & 1, direction)
        if role:
            text += " [%s]" % role
        out.append(text)
    return out


def xor_bits(idle, now, masks, ignore_busy, field="ext"):
    """{bank: xor} of one GPIO field, optionally dropping occupied pins."""
    out = {}
    for name, _, _ in BANKS:
        x = idle[name].get(field, 0) ^ now[name].get(field, 0)
        if ignore_busy:
            x &= ~masks[name]
        out[name] = x
    return out


def any_xor(xors):
    return any(xors.values())


def snapshot_ext(link):
    out = {}
    for name, base, _ in BANKS:
        out[name] = {"ext": u32(link.read_mem(base + GPIO_EXT, 4))}
    return out


def snapshot_full(link):
    out = {}
    for name, base, _ in BANKS:
        # Three short reads stay inside the 0x80 GPIO window and avoid a long READ_MEM.
        out[name] = {
            "dr": u32(link.read_mem(base + GPIO_DR, 4)),
            "ddr": u32(link.read_mem(base + GPIO_DDR, 4)),
            "ext": u32(link.read_mem(base + GPIO_EXT, 4)),
        }
    return out


def snapshot_ren(link):
    return [u32(link.read_mem(IOMGR_REN0 + 4 * i, 4)) for i in range(3)]


def raw_keys(link):
    v = link.view(["link"])
    return v.get("input.raw_keys", "")


def hex32(v):
    return "0x%08x" % (v & 0xFFFFFFFF)


def fmt_bank(rec):
    return "DR=%s DDR=%s EXT=%s" % (hex32(rec["dr"]), hex32(rec["ddr"]), hex32(rec["ext"]))


def describe_change(idle, now, xors, field="ext"):
    lines = []
    for name, _, base_pin in BANKS:
        x = xors[name]
        if not x:
            continue
        ddr = now[name].get("ddr", idle[name].get("ddr", 0))
        lines.extend(bits_list(x, base_pin, ddr, idle[name].get(field, 0), now[name].get(field, 0)))
    return lines


def classify_ext_pin(text, before, after, pin):
    """Tag an EXT pin line: occupied, a release, or a falling edge that was masked."""
    tags = []
    if pin in BUSY_PINS:
        tags.append("occupied, ignored as a key")
    if before == 1 and after == 0:
        tags.append("high-to-low")
    elif before == 0 and after == 1:
        tags.append("low-to-high, not a press")
    if not tags:
        return text
    return "%s (%s)" % (text, "; ".join(tags))


def describe_ext_all(idle, now):
    """Every GPIO_EXT bit that moved, including occupied pins, with why it is not a press."""
    xors = xor_bits(idle, now, busy_mask(), False)
    lines = []
    for name, _, base_pin in BANKS:
        x = xors[name]
        if not x:
            continue
        ddr = now[name].get("ddr", idle[name].get("ddr", 0))
        before = idle[name]["ext"]
        after = now[name]["ext"]
        for bit in range(32):
            if not (x & (1 << bit)):
                continue
            pin = base_pin + bit
            text = bits_list(1 << bit, base_pin, ddr, before, after)[0]
            lines.append(classify_ext_pin(text, (before >> bit) & 1, (after >> bit) & 1, pin))
    return lines


def describe_reg(idle, now, field):
    return describe_change(idle, now, xor_bits(idle, now, busy_mask(), False, field), field)


def print_vs_baseline(idle, now, raw, how, name):
    """What moved when a prompt did not get a high-to-low press."""
    ext_lines = describe_ext_all(idle, now)
    dr_lines = describe_reg(idle, now, "dr")
    ddr_lines = describe_reg(idle, now, "ddr")
    print("  no press (high-to-low) for %s (wait=%s, input.raw_keys=%s)" %
          (name, how, raw or "-"))
    print("  GPIO vs this key's baseline:")
    for bank, _, _ in BANKS:
        x_ext = idle[bank]["ext"] ^ now[bank]["ext"]
        x_dr = idle[bank].get("dr", 0) ^ now[bank].get("dr", 0)
        x_ddr = idle[bank].get("ddr", 0) ^ now[bank].get("ddr", 0)
        print("    GPIO%s DR=%s%s DDR=%s%s EXT=%s%s" % (
            bank,
            hex32(now[bank]["dr"]), "" if not x_dr else " xor %s" % hex32(x_dr),
            hex32(now[bank]["ddr"]), "" if not x_ddr else " xor %s" % hex32(x_ddr),
            hex32(now[bank]["ext"]), "" if not x_ext else " xor %s" % hex32(x_ext),
        ))
    if ext_lines:
        print("  GPIO_EXT moved (including occupied pins):")
        for line in ext_lines:
            print("    %s" % line)
    else:
        print("  GPIO_EXT matches this key's baseline on A/B/C, including occupied pins.")
    if dr_lines:
        print("  GPIO_DR moved (output latch, not the pad): %s" % ", ".join(dr_lines))
    else:
        print("  GPIO_DR matches this key's baseline.")
    if ddr_lines:
        print("  GPIO_DDR moved: %s" % ", ".join(ddr_lines))
    else:
        print("  GPIO_DDR matches this key's baseline.")
    if not ext_lines and not dr_lines and not ddr_lines:
        print("  A digit pad that needs driven scan lines, or keys not on GPIOA/B/C, looks like this.")


def chatter_bits(link, seconds, hz, masks, ignore_busy):
    """Bits that toggle with no key held: LCD SCL/SDA if the panel path is live."""
    first = snapshot_ext(link)
    acc = {name: 0 for name, _, _ in BANKS}
    n = max(2, int(seconds * hz))
    delay = 1.0 / hz
    for _ in range(n):
        time.sleep(delay)
        now = snapshot_ext(link)
        for name, _, _ in BANKS:
            acc[name] |= first[name]["ext"] ^ now[name]["ext"]
    if ignore_busy:
        for name in acc:
            acc[name] &= ~masks[name]
    return acc


def stdin_ready():
    try:
        return bool(select.select([sys.stdin], [], [], 0)[0])
    except (OSError, ValueError):
        return False


def drain_stdin():
    if stdin_ready():
        sys.stdin.readline()


def masked_xor(base, now, masks, ignore_busy, extra_mask):
    xors = xor_bits(base, now, masks, ignore_busy)
    for name in xors:
        xors[name] &= ~extra_mask.get(name, 0)
    return xors


def falling_xor(base, now, masks, ignore_busy, extra_mask):
    """High-to-low bits only. A low-to-high is a release and is not a press."""
    changed = masked_xor(base, now, masks, ignore_busy, extra_mask)
    out = {}
    for name, _, _ in BANKS:
        out[name] = base[name]["ext"] & ~now[name]["ext"] & changed[name]
    return out


def wait_change(link, base_ext, masks, ignore_busy, extra_mask, timeout, hz):
    """Until a high-to-low edge from this key's baseline, timeout, or Enter.

    Returns the EXT sample that decided the wait, not a later one. A short
    pulse is otherwise gone by the next READ_MEM.
    """
    delay = 1.0 / hz
    end = time.monotonic() + timeout
    now = snapshot_ext(link)
    while True:
        if any_xor(falling_xor(base_ext, now, masks, ignore_busy, extra_mask)):
            return now, "change"
        if stdin_ready():
            drain_stdin()
            return now, "enter"
        if time.monotonic() >= end:
            return now, "timeout"
        time.sleep(delay)
        now = snapshot_ext(link)


def wait_release(link, base_ext, masks, ignore_busy, extra_mask, timeout, hz):
    """Until EXT matches this key's baseline again, timeout, or Enter."""
    delay = 1.0 / hz
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        if stdin_ready():
            drain_stdin()
            return snapshot_full(link), "enter"
        now = snapshot_ext(link)
        if not any_xor(masked_xor(base_ext, now, masks, ignore_busy, extra_mask)):
            return snapshot_full(link), "idle"
        time.sleep(delay)
    return snapshot_full(link), "timeout"


def record_from(idle_full, now_full, xors, raw):
    xor_dr = xor_bits(idle_full, now_full, busy_mask(), False, "dr")
    xor_ddr = xor_bits(idle_full, now_full, busy_mask(), False, "ddr")
    return {
        "ext": {name: hex32(now_full[name]["ext"]) for name, _, _ in BANKS},
        "dr": {name: hex32(now_full[name]["dr"]) for name, _, _ in BANKS},
        "ddr": {name: hex32(now_full[name]["ddr"]) for name, _, _ in BANKS},
        "xor_ext": {name: hex32(xors[name]) for name, _, _ in BANKS},
        "xor_dr": {name: hex32(xor_dr[name]) for name, _, _ in BANKS},
        "xor_ddr": {name: hex32(xor_ddr[name]) for name, _, _ in BANKS},
        "pins": describe_change(idle_full, now_full, xors),
        "pins_all": describe_ext_all(idle_full, now_full),
        "raw_keys": raw,
    }


def merge_ext(full, ext_only):
    """Keep DR/DDR from a full snapshot; keep EXT from the wait sample."""
    return {
        name: {
            "dr": full[name]["dr"],
            "ddr": full[name]["ddr"],
            "ext": ext_only[name]["ext"],
        }
        for name, _, _ in BANKS
    }


def print_snapshot(title, rec):
    print("%s:" % title)
    for name, _, _ in BANKS:
        print("  GPIO%s %s" % (name, fmt_bank(rec[name])))


def prompt_line(text):
    try:
        return input(text)
    except EOFError:
        return "q"


def run_watch(link, idle_full, masks, ignore_busy, extra_mask, hz):
    print("Watching GPIO_EXT. Press and release one key at a time; Ctrl-C stops. No pin is driven.")
    last = {name: idle_full[name]["ext"] for name, _, _ in BANKS}
    delay = 1.0 / hz
    edges = []
    t0 = time.monotonic()
    try:
        while True:
            now = snapshot_ext(link)
            prev = {n: {"ext": last[n]} for n, _, _ in BANKS}
            xors = masked_xor(prev, now, masks, ignore_busy, extra_mask)
            if any_xor(xors):
                fake_idle = {n: {"ext": last[n], "ddr": idle_full[n]["ddr"]} for n, _, _ in BANKS}
                fake_now = {n: {"ext": now[n]["ext"], "ddr": idle_full[n]["ddr"]} for n, _, _ in BANKS}
                pins = describe_change(fake_idle, fake_now, xors)
                rec = {
                    "t": round(time.monotonic() - t0, 3),
                    "pins": pins,
                    "xor_ext": {name: hex32(xors[name]) for name, _, _ in BANKS},
                    "ext": {name: hex32(now[name]["ext"]) for name, _, _ in BANKS},
                }
                edges.append(rec)
                print("%.3f  %s" % (rec["t"], ", ".join(pins) if pins else "(masked)"))
                last = {name: now[name]["ext"] for name, _, _ in BANKS}
            time.sleep(delay)
    except KeyboardInterrupt:
        print("\nwatch stopped (%d edges)" % len(edges))
    return edges


def capture_key(link, name, base_full, masks, ignore_busy, extra_mask, timeout, hz):
    """A press is a high-to-low edge from the sample after the previous prompt."""
    base_ext = {n: {"ext": base_full[n]["ext"]} for n, _, _ in BANKS}
    print()
    print("Key %s: press and hold it. Enter skips. A line going high is a release, not this key." % name)
    print("Waiting up to %g s for a high-to-low GPIO_EXT edge (occupied pins masked=%s)..." %
          (timeout, "yes" if ignore_busy else "no"))
    print("A timeout still dumps GPIO vs this baseline. Digit keys with no falling edge look silent until then.")
    wait_ext, how = wait_change(link, base_ext, masks, ignore_busy, extra_mask, timeout, hz)
    held_full = merge_ext(snapshot_full(link), wait_ext)
    xors = xor_bits(base_full, held_full, masks, False)
    fell = falling_xor(base_ext, wait_ext, masks, ignore_busy, extra_mask)
    raw = raw_keys(link)
    if not any_xor(fell):
        print_vs_baseline(base_full, held_full, raw, how, name)
        print("  Release anything still held, then Enter.")
        prompt_line("> ")
        rel_full = snapshot_full(link)
        return {
            "name": name,
            "result": "no_change",
            "wait": how,
            "held": record_from(base_full, held_full, xors, raw),
            "released": None,
        }, rel_full
    pins = describe_change(base_full, held_full, fell)
    print("  pressed (%s): %s" % (how, ", ".join(pins)))
    print("  input.raw_keys=%s" % (raw or "-"))
    print("Release %s and wait, or Enter if it does not return." % name)
    rel_full, rel_how = wait_release(link, base_ext, masks, ignore_busy, extra_mask, timeout, hz)
    rel_ext = {n: {"ext": rel_full[n]["ext"]} for n, _, _ in BANKS}
    rel_xors = xor_bits(base_full, rel_full, masks, False)
    rel_raw = raw_keys(link)
    stuck = masked_xor(base_ext, rel_ext, masks, ignore_busy, extra_mask)
    if any_xor(stuck):
        print("  after release (%s), still differs from this key's baseline: %s" %
              (rel_how, ", ".join(describe_change(base_full, rel_full, stuck))))
    else:
        print("  released (%s): unmasked EXT matches this key's baseline" % rel_how)
    return {
        "name": name,
        "result": "changed",
        "wait": how,
        "release_wait": rel_how,
        "held": record_from(base_full, held_full, xors, raw),
        "press": pins,
        "released": record_from(base_full, rel_full, rel_xors, rel_raw),
    }, rel_full


def self_test():
    ok = True

    def check(cond, msg):
        nonlocal ok
        if not cond:
            ok = False
            print("FAIL:", msg)
        else:
            print("ok:", msg)

    check(pin_name(15) == "PTA15" and pin_name(18) == "PTA18" and pin_name(66) == "PTC2",
          "global pin names")
    m = busy_mask()
    check(m["A"] == (1 << 15) | (1 << 18) and m["C"] == (0x1F << 2) and m["B"] == 0,
          "occupied-pin masks (PTA15/18, PTC2-6)")
    idle = {"A": {"ext": 0, "ddr": 0}, "B": {"ext": 0, "ddr": 0}, "C": {"ext": 0, "ddr": 0}}
    now = {"A": {"ext": 1 << 3, "ddr": 0}, "B": {"ext": 0, "ddr": 0}, "C": {"ext": 1 << 4, "ddr": 0x3C}}
    x_all = xor_bits(idle, now, m, False)
    x_mask = xor_bits(idle, now, m, True)
    check(x_all["A"] == 8 and x_all["C"] == 16 and x_mask["A"] == 8 and x_mask["C"] == 0,
          "busy mask drops PTC4, keeps PTA3")
    pins = describe_change(idle, now, x_mask)
    check(pins == ["PTA3 0->1 input"], "describe unmasked change")
    extra = {"A": 0, "B": 0, "C": 0}
    mx = masked_xor(idle, now, m, True, extra)
    check(mx["A"] == 8 and mx["C"] == 0, "masked_xor drops PTC4")
    high = {"A": {"ext": 1 << 3, "ddr": 0}, "B": {"ext": 0, "ddr": 0}, "C": {"ext": 0, "ddr": 0}}
    low = {"A": {"ext": 0, "ddr": 0}, "B": {"ext": 0, "ddr": 0}, "C": {"ext": 0, "ddr": 0}}
    check(falling_xor(low, high, m, True, extra) == {"A": 0, "B": 0, "C": 0},
          "a low-to-high is not a press")
    check(falling_xor(high, low, m, True, extra)["A"] == 8, "a high-to-low is a press")
    check("SK2" not in DEFAULT_KEYS and DEFAULT_KEYS[:3] == ("PTT1", "PTT2", "SK1"),
          "default prompts are two PTT and one side key")
    idle_full = {
        "A": {"ext": 0x000c83e0, "dr": 0x00048000, "ddr": 0x00048000},
        "B": {"ext": 0x26051880, "dr": 0, "ddr": 0},
        "C": {"ext": 0x007f600c, "dr": 0x0000000c, "ddr": 0x0000007c},
    }
    digit1 = {
        "A": {"ext": 0x000c03e0, "dr": 0x00048000, "ddr": 0x00048000},
        "B": {"ext": 0x260518c0, "dr": 0, "ddr": 0},
        "C": {"ext": 0x007f600c, "dr": 0x0000000c, "ddr": 0x0000007c},
    }
    all_pins = describe_ext_all(idle_full, digit1)
    check(any("PTA15" in p and "occupied" in p and "high-to-low" in p for p in all_pins),
          "timeout dump still names PTA15 even when it is occupied")
    check(any("PTB6" in p and "low-to-high" in p for p in all_pins),
          "timeout dump names a 0->1 as a release, not a press")
    check(falling_xor(idle_full, digit1, m, True, extra) == {"A": 0, "B": 0, "C": 0},
          "digit 1 sample has no unmasked high-to-low")
    silent = {
        "A": {"ext": 0x000c83e0, "dr": 0x00048000, "ddr": 0x00048000},
        "B": {"ext": 0x260518f0, "dr": 0, "ddr": 0},
        "C": {"ext": 0x007f600c, "dr": 0x0000000c, "ddr": 0x0000007c},
    }
    check(describe_ext_all(silent, silent) == [], "identical EXT prints no pin list")
    check(describe_reg(idle_full, digit1, "dr") == [] and describe_reg(idle_full, digit1, "ddr") == [],
          "digit 1 sample leaves DR and DDR unchanged")
    merged = merge_ext(idle_full, {"A": {"ext": 1}, "B": {"ext": 2}, "C": {"ext": 3}})
    check(merged["A"]["dr"] == idle_full["A"]["dr"] and merged["A"]["ext"] == 1,
          "merge_ext keeps DR/DDR and takes the wait EXT")
    return 0 if ok else 1


def write_report(report, path):
    text = json.dumps(report, indent=2) + "\n"
    if path:
        with open(path, "w", encoding="utf-8") as f:
            f.write(text)
        print("Wrote %s" % path)
    else:
        print()
        print(text)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", help="debug-link port (default: the one radio, or $RFOUNDRY_PORT)")
    ap.add_argument("--timeout", type=float, default=15.0, help="seconds to wait for a key's GPIO_EXT change")
    ap.add_argument("--hz", type=float, default=15.0, help="GPIO_EXT poll rate")
    ap.add_argument("--out", help="write the JSON record to this file")
    ap.add_argument("--keys", help="comma-separated key labels (default: PTT, side keys, digit pad)")
    ap.add_argument("--watch", action="store_true", help="print unmasked GPIO_EXT changes until Ctrl-C")
    ap.add_argument("--include-busy", action="store_true",
                    help="treat flash CS / LCD / backlight pins as candidate key bits")
    ap.add_argument("--self-test", action="store_true", help="format helpers only, no radio")
    args = ap.parse_args(argv)
    if args.self_test:
        return self_test()
    if args.hz <= 0 or args.timeout <= 0:
        print("gpio_key_watch: --hz and --timeout must be > 0", file=sys.stderr)
        return 2

    ignore_busy = not args.include_busy
    masks = busy_mask()
    port = dl.pick_port(args.port, False)
    with dl.DebugLink(port, timeout=1.0) as link:
        ping = link.ping()
        ver = link.version()
        print("%s: pong in %.1f ms  board=%s git=%s" %
              (port, ping * 1000, ver.get("board", "-"), ver.get("git", "-")))
        print("Read-only: GPIO_EXT/DR/DDR and IOMGR_REN. No pin is driven. RF is not keyed.")
        print("Occupied pins (not spare key lines):")
        for pin, role in BUSY_PINS.items():
            print("  %s (%d): %s" % (pin_name(pin), pin, role))

        idle_full = snapshot_full(link)
        ren = snapshot_ren(link)
        raw0 = raw_keys(link)
        print_snapshot("Idle", idle_full)
        print("IOMGR_REN0..2: %s %s %s" % tuple(hex32(v) for v in ren))
        print("input.raw_keys=%s (board scan is a stub until wiring is measured)" % (raw0 or "-"))

        print("Sampling idle chatter (0.4 s)...")
        extra = chatter_bits(link, 0.4, args.hz, masks, ignore_busy)
        chatter_pins = []
        for name, _, base_pin in BANKS:
            chatter_pins.extend(bits_list(extra[name], base_pin, idle_full[name]["ddr"]))
        if chatter_pins:
            print("Idle chatter (also masked for key waits): %s" % ", ".join(chatter_pins))
        else:
            print("No unmasked idle chatter.")

        report = {
            "read_only": True,
            "drives_gpio": False,
            "rf": False,
            "port": port,
            "version": ver,
            "ignore_busy": ignore_busy,
            "busy_pins": {pin_name(p): BUSY_PINS[p] for p in BUSY_PINS},
            "idle": {
                "gpio": {n: {k: hex32(idle_full[n][k]) for k in ("dr", "ddr", "ext")} for n, _, _ in BANKS},
                "iomgr_ren": [hex32(v) for v in ren],
                "raw_keys": raw0,
                "chatter_ext": {n: hex32(extra[n]) for n, _, _ in BANKS},
            },
        }

        if args.watch:
            report["mode"] = "watch"
            report["edges"] = run_watch(link, idle_full, masks, ignore_busy, extra, args.hz)
            write_report(report, args.out)
            return 0

        keys = [k.strip() for k in (args.keys.split(",") if args.keys else DEFAULT_KEYS) if k.strip()]
        print()
        print("This radio: PTT1, PTT2, SK1, then the digit pad. There is no second side key.")
        print("Press one key and release it before the next prompt.")
        print("Only a high-to-low counts. A line going high is a release and is ignored.")
        print("If a prompt times out, the GPIO dump vs that key's baseline is the result.")
        print("After the list, type another label, 'watch', or 'q'.")
        records = []
        edges = []
        base_full = idle_full
        i = 0
        while True:
            if i < len(keys):
                name = keys[i]
                i += 1
            else:
                name = prompt_line("Next key label (Enter=end, watch=free watch, q=quit): ").strip()
                if not name or name.lower() in ("q", "quit", "done"):
                    break
                if name.lower() == "watch":
                    edges.extend(run_watch(link, base_full, masks, ignore_busy, extra, args.hz))
                    continue
            rec, base_full = capture_key(link, name, base_full, masks, ignore_busy, extra,
                                         args.timeout, args.hz)
            records.append(rec)

        changed = [r["name"] for r in records if r["result"] == "changed"]
        silent = [r["name"] for r in records if r["result"] == "no_change"]
        print()
        print("Done. Unmasked high-to-low: %s" % (", ".join(changed) if changed else "(none)"))
        print("No unmasked high-to-low: %s" % (", ".join(silent) if silent else "(none)"))
        if silent:
            print("Those prompts still have a GPIO dump in the JSON (held.pins_all, xor_ext/dr/ddr).")
            print("A digit pad with no falling edge is a result. Do not invent a keymap from this.")

        report["mode"] = "keys"
        report["keys"] = records
        if edges:
            report["edges"] = edges
        write_report(report, args.out)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except dl.DebugLinkError as e:
        print("gpio_key_watch: %s" % e, file=sys.stderr)
        sys.exit(1 if getattr(e, "status", None) is not None else 2)
    except KeyboardInterrupt:
        sys.exit(130)
