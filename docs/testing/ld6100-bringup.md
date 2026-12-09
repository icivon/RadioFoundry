<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->

# LD6100 bring-up checklist

This is the order for the first RadioFoundry image on an LD6100 (`make BOARD=ld6100`), what each step proves, and what
to change when it fails. No RadioFoundry image has run on this radio. The serial and flash facts below were measured
on the radio in 2026-12-09 sessions through the chip's own boot ROM; everything from step 1 on is a plan.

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

4. **Enter the stub, not the factory IAP mode.** Radio off, cable in, run a stub tool without `--board` so the
   generic profile drives no LED pins, then switch the radio on when the tool asks. The tool reads both flashes in
   one boot; no key combination is needed. The unverified part is writing, so do not pass a write option.

## 2. First image: boot and debug link

| Look for | Proves | If not |
|---|---|---|
| The radio stays on after release | `crt0`, clocks, `board_early_init` | The power latch is not wired in `power_ld6100.c`; measure its pin rather than guessing |
| The board does not power off or drive RF | `board_rf_safe()` and the `tx = false` band table | The pin map is empty; keep the bands receive-only until the PA and PTT pins are measured (3) |
| `tools/rfoundry_debug.py --port COM4 version` answers | UART0 host link and the debug link on the programming cable | The cable's data line may share PTT. Check the raw PTT pin while the host sends, as in adding-a-radio.md's bring-up order 3, before any transmit |
| `... diag` shows the data flash's JEDEC `C8 40 18` | SPI0 init, chip select, IO mux | `flash_ld6100.c`'s `PIN_FLASH_CS`, and `board_early_init`'s IO mux: the boot ROM left `IO_DIPLEX1 = 0xFFEFFE07`, one bit off the DM-32's value; measure before copying another board's `io_init` |

## 3. Display and keys: the two gates still closed

The data flash can be read; nothing on the panel or keypad has been measured.

1. **Panel controller**: photograph both sides of the panel and the `SLM680G` package, identify the controller from a
   public datasheet, and trace the FPC pins with continuity measurements. Only then choose a driver from
   `drivers/display/` and replace the 128x64 mono placeholder in `display_ld6100.c` / `board.mk`. The stock image's
   resource pointers name a 0x0100_0000 segment that the boot ROM does not map, so the font location is still open.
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
5. Record each step with `tools/bringup.py run --radio ld6100 --feature <id> -- ...`; a seed record is not useful
   yet because no RadioFoundry feature has run on the radio.

Do not touch the radio's flash with a write option while the stub's write path and the factory restore are both
unverified. Do not transmit without the owner's authorization and a dummy load.
