<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->

# LD6100 bring-up checklist

This is the order for the first RadioFoundry image on an LD6100 (`make BOARD=ld6100`), what each step proves, and what
to change when it fails. A boot and debug-link image ran on 2026-12-16; the display driver added after that run is
untested on the radio. The serial and flash facts below were measured on the radio in 2026-12-09 sessions through the
chip's own boot ROM; step 3 is the next hardware gate.

Hardware facts: [hardware-ld6100.md](../spec/hardware-ld6100.md), especially 1.2 (serial) and 1.3 (boot ROM, flash
layout). The feature checklist is `tools/bringup.py list --radio ld6100`; runs are recorded with
`tools/bringup.py run --radio ld6100` ([tests/hil/README.md](../../tests/hil/README.md#bring-up-mode)).

## 0. What is already measured

These steps were done on the radio and need no repeat before the image exists. The dumps they produced stay local
(`build/`, ignored) and are never committed: the data flash holds a contact database of third parties.

| Step | Evidence | Result |
|---|---|---|
| The CH340 cable reaches UART0 | Port `COM4`, VID 0x1A86 PID 0x7523; a passive capture at every baud from 9600 to 921600 | Only the boot ROM's greeting at 115200: `02 24 00 03`, then `00 10 00 03`. The running stock firmware is silent |
| The factory update mode exists | Hold SK1 + PTT1 + PTT2 at power-on | Black screen, red LED; the owner's factory backup and restore both work. The loader sends no `IAPReady` and its protocol is unknown, so this is only the recovery path |
| The boot ROM accepts the project's stub | `stub/stubtool.py` on the cable, no board profile | Stub v7 answers; 24 MHz APB; both flashes read in full with 0 retries |
| Program flash and its map | 2 MiB JEDEC `C8 40 15`, XIP at 0x0300_0000; SFDP 4 KiB sectors | Boot flag at 0 names 0x0300_1000; the application region begins at 0x0300_C000, the IAPTool address and this board's `APP_BASE` |
| Data flash and its select | 16 MiB JEDEC `C8 40 18` on SPI0, GPIOA18 select, 4 KiB sectors, status register `00` | Configuration records below 0x94000, a DMR ID database at 0xA0000–0x8F2FFF, and an erased tail from 0x8F3000. `boards/ld6100/pins.h` and `flash_ld6100.c` use those facts |
| SRAM and the unmapped windows | Read through the stub, one window at a time | Main SRAM to 0x0005_7FFF, system SRAM to 0x1800_7FFF, both the platform's sizes. Reads at 0x0100_0000 and 0x0200_0000 stop the CPU, so do not probe them again |
| Keys | A 90 s passive watch of the three GPIO data registers while the owner pressed every key | No bit changed: the stub drives no scan lines and the ports have no pull-ups. The key map still needs a firmware scan or an electrical measurement |

## 1. Before the first image

1. **Keep the dumps.** The stock program and data flash dumps are offline; do not use them as write inputs until their
   format and target chip are established. The factory restore is the tested way back, so confirm it once more.
2. **Install the C-SKY toolchain** (`tools/build-csky-toolchain.sh`, `csky-elf-gcc`) and check the build:

   ```
   make BOARD=ld6100
   tools/ci.sh --board ld6100 --steps firmware
   ```

   This machine has no `make` or C compiler, so none of the C changes has been compiled yet. That is the first gate.
3. **Regenerate the registry** after `board.toml` / `board.mk` / `memory.ld` change:

   ```
   python3 tools/boards.py json --for rfoundry --out tools/rfoundry/rfoundry/registry.json
   python3 tools/boards.py check
   ```

4. **Enter the stub, not the factory IAP mode.** Radio off, cable in, run a stub tool, then switch the radio on when
   the tool asks. The boot ROM answers on UART0; no key combination is needed. For a read-only check, run without
   `--board` so the generic profile drives no pins. The owner verified the stock backup and restore byte for byte and
   authorised test flashing, so `boards/ld6100/board.toml` now has a `[flash.stub]` profile (id 8) and the write path
   is exercised by the first image below. Confirm the stock backup is still available before every write.

## 2. First image: boot and debug link

The first RadioFoundry image was written through the boot ROM stub and ran on the radio (2026-12-16, commit
`4653a2bd`, sha256 `a72bb4c15f100c19982af2b4b958f26686a82149d0ad1676f3eb48b9ffe43610`). `stubtool.py --write-app
--board ld6100 --replace-stage --boot reset` wrote 61 sectors, verified them by CRC, repointed the boot ROM flag to
`0x0300C000` and reset the radio. `--replace-stage` is needed because the stock application at `0xC000` starts with
the same `2C 11 01 C0` prefix stubtool uses to detect a RadioFoundry first stage; this board has no first stage
(`first_stage = null`), so overwriting that sector is correct. The stock backup is the recovery route.

| Look for | Proves | Result (2026-12-16) |
|---|---|---|
| The radio stays on after release | `crt0`, clocks, `board_early_init` | Pass: stable for the whole session (`uptime_ms` kept rising) |
| The board does not power off or drive RF | `board_rf_safe()` and the `tx = false` band table | Pass: `diag` reports `tx 0ms`, no transmit |
| `tools/rfoundry_debug.py --port COM4 version` answers | UART0 host link and the debug link on the programming cable | Pass: `pong in 7.3 ms`; `board=LD6100`, `git=4653a2bd-dirty`, matching image sha256 |
| `... diag` shows the data flash's JEDEC `C8 40 18` | SPI0 init, chip select, IO mux | Pass: `support` reports `hw.flash=C84018`; `settings.saves=1, failures=0` confirms a real settings write |
| `... view` has a live radio and UI | radio core and the then-placeholder display | Pass: `ui.screen=home`, FM channel `Simplex 145.500` 145.50000 IDLE, `codeplug=builtin`. This result predates the ST7735 display driver; the panel path is still untested on the FPC |

The HIL bring-up run recorded `docs/testing/results/ld6100/20261216-130817-4653a2bd.json`: 14 passed, 13 skipped
(transmit and bench tests correctly skipped without `--allow-rf` / numpy), 3 failed. The failures are open adaptation
items, not boot failures: `test_soc_register_matches_read_mem` (the C-SKY platform has no INFO_CHIP command —
`rfoundry_debug.py chip` reports "no ID or option byte registers"); `test_settings_saved` and `test_storage_region`
(the settings area at `0x900000` is reported as `region=none` / `settings.load=ram`: the foreign-region guard has not
been claimed for this board). Resolve those before recording `settings_store` as working.

## 3. Display written, keys still closed

The data flash can be read. The panel path is written from stock-image facts; neither the panel nor the keypad has
been measured on this radio's FPC.

1. **Display (written, untested)**: `display_ld6100.c` drives the stock image's GPIOC three-wire bus with the shared
   ST7735 type-0 path at 160x128 and 4 bpp (hardware-ld6100.md 2.4, 3.2). `ld6100DisplayTest` and `st7735Test` cover
   the byte sequence and the shared driver without hardware. Before the first display image: check continuity from
   PTC2–PTC6 and the backlight pin, then watch the bus with a high-impedance analyzer. With RF transmit disabled, draw
   solid colors, corner markers and a grid; verify orientation, RGB order, offsets, reset, partial rows and backlight.
   One E0 gamma byte differs from the shared type-0 table, so color needs a visual review. Keep any fix in
   `boards/ld6100/` unless another board needs the same driver change.
2. **Keys**: measure the matrix or direct GPIO wiring, then add the pins to `pins.h`, the scan to `input_ld6100.c`
   and the logical actions to `board.c`. Run the UI flows and `tools/svg_keys.py check ld6100` once the drawing exists.

## 4. After the first boot

1. Settings and codeplug reads in the erased data-flash tail (0x900000–0xE00000): check the foreign-region guard
   against the stock records at 0x20000–0x93FFF and the ID database at 0xA0000–0x8F2FFF.
2. FM receive, then FM transmit into a dummy load. The FD6818's variant, bus and register profile are unmeasured.
3. DMR modem and codec receive, then transmit, checked on the SDR bench. The codec is located and its local merge route
   is written ([codec-ld6100.md](../spec/codec-ld6100.md)); put the owner's program flash read in ignored `codecs/`,
   build with `CONFIG_DMR=y`, and check that VERSION reports `codec=ld6100-2307` before voice tests. `CONFIG_DMR` stays
   off by default until that path has run on the radio.
4. The stock codeplug format is not mapped. Writing a native converter needs reads taken before and after single
   changes in the stock menu, compared with `dmrconf decode` of the same codeplug ([CLEANROOM.md](../CLEANROOM.md)).
5. Record each step with `tools/bringup.py run --radio ld6100 --feature <id> -- --radio-port <port>`. The boot and
   debug-link features above were recorded on 2026-12-16; the settings and chip-register failures in section 2 are
   the next items to close.

The boot ROM stub write path and the factory restore are both verified on this radio, and the owner authorised test
flashing, so writing a bring-up image through the stub is supported. Keep a verified stock backup before every write.
Do not transmit without the owner's authorization and a dummy load.
