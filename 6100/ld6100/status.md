<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->

# LD6100 status: verified facts, open work, hardware follow-up

**This note is a 2026-12-09 handoff. It is not current.** A RadioFoundry image has run on the radio since 2026-12-16:
boot and debug link, SPI0 mux restored, settings in the `0x900000` tail, a panel that shows content, three direct keys,
and an FD6818 receive path with transmit still blocked. Use
[docs/testing/ld6100-bringup.md](../../docs/testing/ld6100-bringup.md) and
[docs/spec/hardware-ld6100.md](../../docs/spec/hardware-ld6100.md) for the live state. Sections below keep the
2026-12-09 measurement record.

This is the status handoff for the LD6100 port as of 2026-12-09. It records what had been measured then, what was still
open, what had been checked in the tree, and what had to happen before a RadioFoundry image was written to the radio.

Scope and boundaries of that session:

- No code was committed in that session. The tree had the uncommitted LD6100 changes listed in section 4.
- No RadioFoundry image had run on the radio yet. No write or erase had been done by this project.
- The radio was back on stock firmware after the read-only measurement sessions.
- The stock flash dumps stay in ignored `build/ld6100-stock/`. They contain vendor code and third-party contact data.
  Never commit or publish them.
- The owner-reported factory backup and restore work. That is the tested recovery route.
- The owner reports that `C7000 IAP Tool` can write and erase but has no read-back operation. This was not independently
  tested, and no IAP write session was captured.

The older note `LD6100-固件能力与问题.md` in the parent `6100` folder is a code-review of the compile-only skeleton.
This document
is the measurement and handoff record. Hardware facts are in
[docs/spec/hardware-ld6100.md](../../docs/spec/hardware-ld6100.md); the first-image checklist is in
[docs/testing/ld6100-bringup.md](../../docs/testing/ld6100-bringup.md).

## 1. Verified facts

### 1.1 Serial link and boot ROM

| Item | Result |
|---|---|
| Cable | CH340 USB-serial, `COM4`, VID `0x1A86`, PID `0x7523`. The radio's UART0 runs 115200 8N1 on it. |
| Stock firmware | Silent in passive captures at 9600, 19200, 38400, 57600, 115200, 230400, 460800 and 921600 baud, and during key presses. |
| Boot greeting | At a normal power-on, a passive 115200 capture receives `02 24 00 03`, then `00 10 00 03` ("no answer in the window, start the firmware"). Seen three times on three power-ons. |
| Stub route | `stub/stubtool.py COM4 --probe` works with no board profile: stub v7, 24 MHz APB, loaded at `0x10000`, run area `0x30000-0x37C90`, 115200 then 750000 baud, 0 retries. |
| Factory update mode | Holding SK1 + PTT1 + PTT2 while powering on gives a black screen and a red LED. The owner's factory backup and restore work. |
| Update loader | A capture already listening before power-on saw no `IAPReady` banner and no other byte in 75 s / 90 s windows at 115200. The loader protocol is unknown. A passive capture is therefore not a read route into the loader. |

### 1.2 Flash chips and layout

| Item | Result |
|---|---|
| Program flash | GigaDevice SPI NOR, JEDEC `C8 40 15`, 2 MiB. XIP window `0x03000000-0x031FFFFF` maps 1:1 to chip offsets. |
| Boot flag | At offset 0: `74 68 64 0C`, entry `0x03001000`. |
| Application | Factory IAP writes the application at flash offset `0x00C000` = `0x0300C000`. This matches this board's `APP_BASE`. |
| Data flash | GigaDevice SPI NOR, JEDEC `C8 40 18`, 16 MiB, on platform SPI0. Chip select is GPIOA18 (`PIN_FLASH_CS = 0x12`); idle GPIOA data register was `0x00040000`. |
| SFDP | Both parts answer SFDP v1.6 with 4 KiB sector erase. Status register is `00` on both. |
| Data flash layout | Stock configuration records occupy `0x20000-0x93FFF`. A printable DMR ID contact database occupies `0xA0000-0x8F2FFF`. The erased tail begins near `0x8F3000`. |
| Read result | `build/ld6100-stock/progmem.bin`: 2,097,152 B, SHA-256 `3031ab0c59d961780b4c8483b37a478a551a18bf006c9b72da928c51fff79653`. `build/ld6100-stock/data16.bin`: 16,777,216 B, SHA-256 `261627fbf10ffe890b68d3c05f99c0c5120e6291538cd782868ace4ab0fe70f8`. |

The program flash was read through the stub's XIP memory window because the stub's own program-flash path stops at
1 MiB. The data flash went through the platform SPI0 path. Both reads had 0 retries.

The proposed write floor in `boards/ld6100/flash_ld6100.c` is `0x900000`. It sits above the measured stock records and
contact database, but the write path and the IO mux have not been verified on the radio. Do not treat it as a safe
flash route until an image has been built and tested.

### 1.3 Memory, IO and keys

| Item | Result |
|---|---|
| Main SRAM | Readable through the stub to `0x00057FFF`. |
| System SRAM | Readable through the stub to `0x18007FFF`. |
| Unmapped windows | Reads at `0x01000000` and `0x02000000` stop the CPU and require a power cycle. Do not repeat those probes. |
| IO mux | Under the boot ROM, `IO_DIPLEX1 = 0xFFEFFE07`, one bit different from the `0xFFFFFE07` value used by another board on this platform. Do not copy another board's `io_init` values. |
| Keys | A 90 s passive watch of the three GPIO data registers while the owner pressed keys showed no changes. The stub drives no scan lines, so the key matrix still needs a firmware scan or an electrical measurement. |

### 1.4 Codec

| Item | Result |
|---|---|
| Code | Program flash `0x030A163C..0x030B415C`, 0x12B20 bytes, run address `0x0001795C`, sha256 `078eac07…5ad35b` |
| Tables | Program flash `0x0306E970..0x0306F6C0`, 0x2D50 bytes, run address `0x180032E0`, sha256 `e1e43582…8e219e` |
| Identity | The 2023-07-06 generation of the shared AMBE+2 library, with this radio's literal pools; all 69 table refs and 3 code self-refs were checked, and the table bytes are identical to that generation's |
| Hosting | Profile `ld6100-2307`, a reviewed-generation codec map, slot at `0x030E8000`, code window at `0x00043A00`, table window `0x180032E0..0x180061B0` |

Facts are in [codec-ld6100.md](../../docs/spec/codec-ld6100.md). No codec bytes were added to the repository; the merge tool carves them from the user's local program flash read into `build/`. No codec-merged image has been built or run.

## 2. Confirmed open problems

| Problem | Evidence | Effect |
|---|---|---|
| Vendor loader protocol is unknown | No banner in passive captures; `C7000 IAP Tool` is write/erase only by owner report | No verified read-back or safe write route through the factory loader. Do not inject unknown bytes. |
| Display controller unidentified | Panel is suspected 128x160 RGB565, but no controller was identified | `gallery = "128x64"` is a placeholder. The board only draws into a 128x64 1 bpp frame buffer read by the debug link; the panel is not driven. |
| Key wiring unmeasured | No GPIO data-register changes under the stub | `keymap = NULL`, only `KEY_PTT` is named, and no key is ever pressed in firmware. |
| Power latch and PA pins unmeasured | No board-level hardware measurement yet | `board_rf_safe()` is empty. Safety comes from `tx = false` bands and the core's `TXDENY_BAND`, not from hardware PA control. |
| RF chain unmeasured | FD6818 variant, bus and registers unknown | Radio refuses to tune or transmit. No RF test is allowed until the chain is mapped and the test run passes `--allow-rf`. |
| Codec not run yet | Code and tables are located and mapped from the stock dump, but no merged image has been built or flashed | DMR voice support is written but untested; `CONFIG_DMR` stays off until the build and bench path are verified. |
| Flash write path untested | Probe and read are verified; write and erase are not | Settings, journal and codeplug areas are planned in the erased tail but have never been stored by RadioFoundry. |
| Compile/CI not run locally | `make`, `csky-elf-gcc`, `gcc` and `clang` are missing | No C change has been compiled. All board code is static-checked only. |
| Generated data is provisional | `registry.json` was edited statically | It must be regenerated with the real generator before it is trusted. |

## 3. Decisions already made

- Keep `family = "serial-iap"`: LD6100 has a vendor update mode, but the boot ROM stub is the verified read route.
- Do not add a `[flash.stub]` profile, and do not let any tool write the radio yet.
- Keep `gallery = "128x64"` as a placeholder until the real panel controller is identified.
- Keep RF transmit disabled in the band table. The first image on the radio must not transmit.
- Do not add `boards/ld6100/tests/host.mk` or `docs/testing/results/ld6100/seed.json` yet. There is no board-level host
  algorithm and no RadioFoundry feature has run on the radio.
- Do not commit the flash dumps, `tools/capture_serial.py`, or any unique chip IDs.
- Do not repeat raw probes at `0x01000000` or `0x02000000`.

## 4. Uncommitted tree changes

These files are modified but not committed:

- `boards/ld6100/board.c`: `.flash = &hrc_flash_spi0`, `ld6100_flash_setup()` before `hrc_flash_spi0.init()`, duplicate
  `platform.h` include removed, comments updated.
- `boards/ld6100/flash_ld6100.c`: platform SPI0 configuration, measured chip select, flash map and write floor.
- `boards/ld6100/ld6100.h`: declaration of `ld6100_flash_setup()`.
- `boards/ld6100/pins.h`: measured data-flash chip select.
- `boards/ld6100/board.mk`: `APP_BASE = 0x0300C000`, codeplug base macros, display placeholder macros.
- `boards/ld6100/memory.ld`: SRAM and display placeholder layout.
- `boards/ld6100/board.toml`, `docs/spec/hardware-ld6100.md`, `docs/testing/README.md`,
  `tools/rfoundry/rfoundry/registry.json`: measurement records and registry `bootloader_steps`.
- Untracked: `docs/testing/ld6100-bringup.md`, `tools/capture_serial.py`.

`tools/capture_serial.py` is read-only: it opens a serial port, logs bytes and never writes to the radio.

## 5. Checks run on 2026-12-09

### 5.1 Passed

| Check | Result |
|---|---|
| `python tools/check_generic.py` | No radio named outside its own places. |
| `python tools/check_doc_links.py` | 206 files, 0 broken links. |
| `python tools/check_hil_skips.py` | 102 files, 0 skips without a kind. |
| `python tools/check_keys.py` | 20 keys agree. |
| `python tools/check_modes.py` | 9 kinds and system types agree. |
| `python tools/i18n.py --check` | 1157 strings, 4 catalogs ok. |
| `python tools/i18n_changes.py` | 0 strings with changed English and unchanged translations. |
| `tomllib` parse of `boards/ld6100/board.toml` | ok. |
| JSON parse of `tools/rfoundry/rfoundry/registry.json` | ok; only `bootloader_steps` changed. |
| `git diff --check` | ok. |
| `python -m pytest tools -q --ignore=tools/i18n_test.py` | 285 passed, 2 skipped, 407 subtests passed. |

### 5.2 Blocked or pre-existing

| Check | Failure | Classification |
|---|---|---|
| `python tools/boards.py check` | `make print-vars` fails with Windows `WinError 2` on another board | Missing `make`, not a board error. An earlier static substitute checked the LD6100 portion with 0 errors. |
| `python tools/boards.py self-test` | `make print-vars for fixture: [WinError 2]` | Missing `make`. |
| `python -m pytest tools/i18n_test.py -q` | 12 failed, 12 passed; `ValueError: path is on mount 'C:', start on mount 'e:'` | Windows cross-drive temporary directory; unrelated to LD6100. |
| `python tools/glossary.py --check` | 2 generated pages stale | `docs/glossary.json` has no diff. Pre-existing generated-file state; `--write` was not run. |
| Site tests | Node `v14.21.3` has no `--test` | Environment. |
| Firmware build and `tools/ci.sh` | No `make` or C compiler | Not run. |

## 6. Next software work

Do this on a machine with `make` and the C-SKY toolchain. The C changes are not trusted until these commands pass.

```bash
python tools/boards.py json --for rfoundry --out tools/rfoundry/rfoundry/registry.json
python tools/boards.py check
make BOARD=ld6100
make -C tests/host
tools/ci.sh --board ld6100 --steps firmware
rm -rf build/ci
```

If any guarded switch was touched, also run the configuration matrix and remove the temporary build trees:

```bash
tools/ci.sh --board ld6100 --matrix --steps firmware
rm -rf build/t-*
```

Acceptance rules:

- Zero warnings in every configuration that `tools/ci.sh` builds.
- Regenerate the registry with the real generator; do not keep the static edit as the final value.
- Do not flash the resulting image until the first-image checklist in
  [docs/testing/ld6100-bringup.md](../../docs/testing/ld6100-bringup.md) is reviewed again.
- If a board-level algorithm is added later, add the matching host test. If a RadioFoundry feature runs on the radio,
  add `docs/testing/results/ld6100/` records and HIL coverage.

## 7. Hardware follow-up

All items in this section need explicit owner authorization first. No write, erase, RF transmit, or unknown-byte
injection is allowed without it. The safe order is:

1. **Panel and controller identification.** Trace the FPC and part markings. Observe SPI/I2C lines while stock firmware
   boots. Identify the controller before changing the frame-buffer size or adding a driver. Keep the 128x64 placeholder
   until then.
2. **Key matrix electrical mapping.** Measure continuity or scan lines with stock firmware running, or add a read-only
   firmware scan that does not drive output pins. Record each key's GPIO bit before filling `keymap`.
3. **Power latch and PA pins.** Identify the latch and PA control electrically. Keep `board_rf_safe()` empty and
   `tx = false` until the pins are known.
4. **FD6818 and voice path.** Identify the FD6818 variant and bus. The codec is located; build a merged image from the owner's local program flash read, check VERSION reports `ld6100-2307`, then bench-test voice. Do not use or commit vendor codec material.
5. **IAP protocol.** Only if the owner explicitly authorizes a real vendor write session and confirms the backup and
   restore route: capture the serial port and USB traffic started before the tool opens the port. Do not probe with
   unknown bytes. Do not treat the factory tool as a read route.

Rules that stay in force:

- No RadioFoundry write to the radio.
- No IAPTool write or erase probe.
- No repeat of the `0x01000000` / `0x02000000` stub probes.
- Nothing transmits unless the test run passes `--allow-rf`.
- No commit, publish, or copy of stock images, flash dumps, keys, or personal data from the dumps.
