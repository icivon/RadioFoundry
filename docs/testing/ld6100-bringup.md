<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->

# LD6100 bring-up checklist

This is the order for the first RadioFoundry image on an LD6100 (`make BOARD=ld6100`), what each step proves, and what
to change when it fails. A boot and debug-link image ran on 2026-12-16. A later image (2026-12-17) restored the boot
ROM's SPI0 mux in `board_early_init`, probed the data flash again, and closed the chip and settings HIL failures of
section 2. The panel shows content. PTT1, PTT2 and SK1 are measured and work in the image; the 12-key digit pad is
still unmeasured. The serial and flash facts below were measured on the radio in 2026-12-09 sessions through the
chip's own boot ROM. The FD6818 bus and RF enable come from the stock image (hardware-ld6100.md 2.5); PA, LNA and TX
supply pins are still unmeasured, so transmit stays disabled. The digit pad is the next hardware gate.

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
| Keys | Stub: 90 s watch of GPIO_DR while every key was pressed. RadioFoundry: `6100/gpio_key_watch.py` on GPIO_EXT, then the keymap image | Stub DR did not move. GPIO_EXT did. Third labelled file (`6100/gpio-key-watch-3.json`): PTT1 PTB7, PTT2 PTC19, SK1 PTC20, idle high / pressed low. After flashing that map (`156a6a8d-dirty`, sha256 `4214d27826a56bf043d45bc10e4fa0d36af7b784d8a8b6eb84bc7e0be633e1da`), `input.raw_keys` was `0x3` on PTT1, `0x5` on PTT2, `0x8` on SK1, and `0` on release. Digit pad: no unmasked high-to-low and no extra bits. Digit pad still needs a driven scan |

## 1. Before the first image

1. **Keep the dumps.** The stock program and data flash dumps are offline; do not use them as write inputs until their
   format and target chip are established. The factory restore is the tested way back, so confirm it once more.
2. **Install the C-SKY toolchain** (`tools/build-csky-toolchain.sh`, `csky-elf-gcc`) and check the build:

   ```
   make BOARD=ld6100
   tools/ci.sh --board ld6100 --steps firmware
   ```

   A later Windows session had no `make` or C compiler, so the FD6818 receive path was not compiled there. Rebuild on a
   machine with `csky-elf-gcc` before the next radio write.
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

The first HIL bring-up run recorded `docs/testing/results/ld6100/20261216-130817-4653a2bd.json`: 14 passed, 13 skipped
(transmit and bench tests correctly skipped without `--allow-rf` / numpy), 3 failed. Those failures were a later
SPI0 mux miss, not boot failures: an image that left `board_early_init` empty had `IO_DIPLEX1 = 0xFFEFFFFF` (bits 8:3
set, SPI0 pads as GPIO), so `hw.flash=-`, `chip` was unavailable, `region=none` and `settings.load=ram`.

A 2026-12-17 image (`156a6a8d-dirty`, sha256 `16e14bb00f88a952b0cb52bce243864433467cd247440eb6a8fb24eba6fc4894`)
clears only `IO_DIPLEX1` bits 8:3 in `board_early_init`. On the radio after that write: `IO_DIPLEX1 = 0xFFEFFE07`
(the boot ROM measurement), `support` `hw.flash=C84018`, `chip` reports the data-flash UID, `storage info` `region=ours`
at `0x900000` / `0x908000`, and `settings.load=loaded`. The foreign-region guard already treated the tail as ours
(blank or holding this firmware's records), so nothing was claimed. `test_settings_saved` then wrote there
(`settings.saves` 0 to 2, `failures=0`). The targeted HIL run is
`docs/testing/results/ld6100/20261217-122052-156a6a8d.json`: `test_soc_register_matches_read_mem`,
`test_settings_saved` and `test_storage_region` passed. `debuglink` and `settings_store` stay partial because
`test_settings_survive_restart` needs `--allow-reboot` and `test_tx_limit` needs `--allow-rf`. Do not transmit
without the owner's authorization and a dummy load.

## 3. Display written; three direct keys checked on the radio

The data flash can be read and the settings ring at `0x900000` is in use. The panel path is written from stock-image
facts and now shows content on the radio. PTT1, PTT2 and SK1 are in the image and match `input.raw_keys` on the radio.
The 12-key digit pad still has no GPIO_EXT high-to-low without a driven scan.

1. **Display (shows content; FPC pinout unmeasured)**: `display_ld6100.c` drives the stock image's GPIOC three-wire bus
   with the shared ST7735 type-0 path at 160x128 and 4 bpp (hardware-ld6100.md 2.4, 3.2). `ld6100DisplayTest` and
   `st7735Test` cover the byte sequence and the shared driver without hardware. The panel already shows content. Still
   open: continuity from PTC2–PTC6 and the backlight pin, then a high-impedance watch of the bus. With RF transmit
   disabled, draw solid colors, corner markers and a grid; verify orientation, RGB order, offsets, reset, partial rows
   and backlight. One E0 gamma byte differs from the shared type-0 table, so color needs a visual review. Keep any fix
   in `boards/ld6100/` unless another board needs the same driver change.
2. **Keys (three direct inputs checked 2026-12-17)**: this radio has PTT1, PTT2 and SK1, not a second side key. The
   third labelled capture maps those three to PTB7, PTC19 and PTC20
   ([LD6100-keyboard-scan.md](../../6100/LD6100-keyboard-scan.md)). `input_ld6100.c` reads them as idle-high inputs;
   both PTT pads share `ACT_PTT`. On the radio after that write: PTT1 `input.raw_keys=0x3`, PTT2 `0x5`, SK1 `0x8`,
   idle `0`. The digit pad still needs a driven scan or an electrical check. Keep RF transmit disabled.

## 3.1 RF receive written; transmit still blocked

The stock image gives an FD6818 three-wire bus on PTA7 / PTA8 / PTB26 and an RF enable on PTB25 (hardware-ld6100.md
2.5). RadioFoundry drives that bus with `fd6818_variant_default`. `board_rf_safe()` now forces PTB25 low through
`hrc_pin_force`; an earlier GPIOC write at bit 25 would have missed that pin. `tx()` returns false and every band
row stays `tx = false`. Do not flip those until PA, LNA, TX supply and drive pins, and the RF-enable polarity, are
measured on an owner-authorized dummy-load bench. `tx_off()` returns to the last `rx()` settings without keying.
`boards/ld6100/tests/ld6100RfTest.c` checks the GPIO bank and the TX refuse without hardware.

The receive check on build `f27ed634` at 145.500 MHz returned `0xFFFF` for several FD6818 registers, including the
lock status and both frequency words. The host bus test reproduces that value when the data line is pulled high and
no device drives a reply. The shared driver now rejects an all-ones status word as evidence of PLL lock. That check
has not been run on the radio. Establish credible register readback before judging lock, RSSI, carrier, or audio.

### Readback check (receive only)

With the radio already receiving at 145.500 MHz, read the frequency words and lock status over the debug link. Set
`RFOUNDRY_PORT` to the programming cable's serial device. These commands do not change the frequency or write RF
registers:

```sh
python3 tools/rfoundry_debug.py reg 0 0x38
python3 tools/rfoundry_debug.py reg 0 0x39
python3 tools/rfoundry_debug.py reg 0 0x0C
```

Repeat the reads. At that frequency, the expected words are `0x03F0` and `0x00DE`, respectively. Matching frequency
words are evidence of a working read path; then check the lock status. If all three reads still return `0xFFFF`,
a successful debug response confirms only that the firmware attempted the bus read.

For an all-ones result, passively capture CS (PTB26), CLK (PTA7), and DATA (PTA8) during the `0x38` read. Look for
CS going low, the address byte `0xB8`, and 16 reply clocks. If the frame is absent or malformed, check GPIO mux,
direction, and the generated waveform. If the frame is correct but DATA stays high, check the FD6818 supply, enable,
and DATA continuity before changing timing. If DATA goes low at a reply sampling edge but the software reads all
ones, check the host input path and sampling. Do not drive unknown pins or enable transmit for this check.

## 4. After the first boot

1. The settings ring at 0x900000 is ours and has taken a save (section 2). The owner confirmed that a manual power
   cycle restored zone index 0 and channel position 4. The automated `test_settings_survive_restart` check was not run.
   The stock records at 0x20000–0x93FFF and the ID database at
   0xA0000–0x8F2FFF stay below the write floor; do not lower that floor.
2. FM receive on the stock-image FD6818 path, then FM transmit into a dummy load only after PA/LNA polarity is
   measured. The chip's default register set and bus pins come from the stock image; lock, audio and the front-end
   pin are untested on the radio.
3. DMR modem and codec receive, then transmit, checked on the SDR bench. The codec is located and its local merge route
   is written ([codec-ld6100.md](../spec/codec-ld6100.md)); put the owner's program flash read in ignored `codecs/`,
   build with `CONFIG_DMR=y`, and check that VERSION reports `codec=ld6100-2307` before voice tests. `CONFIG_DMR` stays
   off by default until that path has run on the radio.
4. The stock codeplug format is not mapped. Writing a native converter needs reads taken before and after single
   changes in the stock menu, compared with `dmrconf decode` of the same codeplug ([CLEANROOM.md](../CLEANROOM.md)).
5. Record each step with `tools/bringup.py run --radio ld6100 --feature <id> -- --radio-port <port>`. The chip and
   settings HIL items of section 2 closed on 2026-12-17; the three direct keys of section 3 closed the same day. The
   digit pad, then on-radio FM receive, are next.

The boot ROM stub write path and the factory restore are both verified on this radio, and the owner authorised test
flashing, so writing a bring-up image through the stub is supported. Keep a verified stock backup before every write.
Do not transmit without the owner's authorization and a dummy load.
