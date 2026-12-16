<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->

# LD6100 preliminary feasibility research

Status: preliminary research, updated 2026-12-09. This is not a complete hardware specification or a supported-radio
claim. It records the supplied firmware's identity, the owner's teardown observations, the owner's static analysis of
a stock image (section 2.3), and two sessions on the radio: the serial facts (section 1.2) and the boot ROM route with
the two flash reads (section 1.3). The physical observations have not yet been checked against schematics or pin
measurements; the serial and flash facts of sections 1.2 and 1.3 were measured on the radio.

## 1. Finding

**The owner's teardown identifies an HR_C7000 and FD6818, so the C7000 port path is now the primary target.** The
firmware starts with `2C 11 01 C0`, matching the application-entry prefix documented for an HR_C7000 radio in
[hardware-db25d.md](hardware-db25d.md) 2. This is corroborating evidence, not a substitute for the teardown
observation or a full board map.

Under these observations, the port has a promising reuse path through `platform/hrc7000` and
`drivers/modem/hrc7000`. The reported FD6818 also has driver code in the repository. Board-specific RF setup, display,
keypad, audio, flash, boot/update and calibration work remain. The reported color display (RGB565, 128×160
portrait-native per the stock-image analysis, mounted landscape) and the numeric/function keys can use the shared
display and input abstractions once their hardware interfaces are known. UHF/VHF operation is also reported.

The owner's observations also identify two 8-pin flash packages, marked `25Q128ESIG` and `25Q16ESIG` (one `1`/`I`
character is unclear), plus other unidentified packages. Their roles are not yet established. The GPS module is not
populated; its board location may allow a later modification, but it is not a current GPS capability. No LD6100 board,
registry entry, or bring-up record exists in the current tree.

### Owner-reported teardown observations

The owner reports these markings and physical observations from dismantling the radio. They are not yet project
measurements or confirmed functional assignments.

| Item | Reported information | Still unknown |
|---|---|---|
| DMR SoC/modem | HR_C7000 marking observed | Exact package variant, memory map, clock and board connections |
| RF transceiver | FD6818 marking observed | Exact variant, bus, wiring, RF paths, board-specific register profile and calibration |
| Flash packages | `25Q128ESIG`: SPI, 128 Mbit (16 MiB), rated clock 133 MHz; `25Q16ESIG`: SPI, 16 Mbit (2 MiB), rated clock 133 MHz (owner-provided part information; one marking character may be `1` or `I`). **Measured 2026-12-09:** both read back as GigaDevice SPI NOR, `C8 40 15` (2 MiB) on the program-flash bus and `C8 40 18` (16 MiB) on the data-flash chip select (section 1.3) | Erase geometry, protected/calibration ranges and the actual bus clock; the part markings' suffix and speed grade |
| Flash backups | Owner reports that both SPI flash chips have been backed up. **Measured 2026-12-09:** a complete read-only read of both chips through the SoC's boot ROM succeeded — 2,097,152 and 16,777,216 bytes, no retries (section 1.3) | A tested restore of either dump, and whether an interrupted or invalid write can still be recovered |
| Other packages | `5802N` (24-pin), `TDA2822G`, and `SLM680G` beside the display flex | Their roles and connections. `5802N` may be an RDA5802N marking; `TDA2822G` may be an audio amplifier; neither assignment is confirmed |
| Display | Color, landscape as mounted; flex marked `ZYE018QQ22-S`, `BCX`, and `2018.06.07`; nearby IC marked `SLM680G` with `2020` below. The owner's stock-image static analysis (section 2.3) reads the panel as RGB565 color, 128×160 portrait-native (inferred) | Panel controller identity, bus, pinout and initialization; the measured pixel geometry and mounting orientation; whether nearby markings are model/date codes |
| Controls | Numeric keys and function keys. The stock-image analysis (section 2.3) adds: a 12-key digit pad, double PTT, keypad vs side-key lock groups, and integer key values on the debug output | Key matrix/direct GPIO wiring, key labels and mapping |
| Bands | UHF and VHF | Exact RX/TX ranges, power levels and band-specific RF paths |
| Audio | 8-ohm, 2-watt speaker | Amplifier and codec routing, gain, mute and control connections |
| GPS | No GPS module populated; a board location is available for a possible later modification | Whether pads, power, UART and antenna path are routed and usable; module compatibility and firmware support |
| Programming | CH340 USB-serial K-head cable; owner reports holding SK1 + PTT1 + PTT2 while powering on enters software-update mode. The interface/data lines are reported to match the DM-32. **Measured 2026-12-09:** the cable enumerates as a CH340 (VID 0x1A86, PID 0x7523) and carries the radio's UART0 at 115200 8N1; at a normal power-on the cable received the HR_C7000 boot ROM's greeting `02 24 00 03` followed by `00 10 00 03` (the ROM's "no answer in the window, start the firmware" reply), twice and reproducibly (section 1.2) | Exact IAP protocol, key timing and loader identity: the update-mode entry (below) shows the expected black screen and red LED, but a passive 75 s capture at 115200 received no `IAPReady` banner and no other byte, so whether this loader announces itself like the DB25-D's does is still open |
| IAPTool write profile | `Name=Program`, `Addr=0x0300C000`, `Length=0`, `Select=1`, `IsErase=1`, `Device=MCU_HOST`, `Operate=WRITE` (user-provided) | Meaning of `Length=0`, effective erase range, page size, handshake and checksum |
| Recovery | Owner reports the original firmware can be restored/flashed with the factory process; **confirmed 2026-12-09** that backup and restore both work on this radio, and that both chips can also be read in full through the boot ROM without the factory tool (section 1.3) | Whether either chip backup was restored and verified byte for byte, and whether recovery survives an interrupted or invalid application write; the project has not tested that |
| First test image | Boot and debug link only; RF transmit disabled | Debug UART pins/baud, board power behavior and safe RF-off pin state |

### 1.1 Board identification from teardown photos

The owner-provided PCB photos show the SoC package marked `HR_C7000`. The visible board marking is `LD-504D`,
`20210303`; a sticker reads `LD6100# 22021400282`. These are photo observations, not a complete schematic or revision
history.

### 1.2 Run on the radio (2026-12-09)

The owner connected the radio to a PC through the CH340 K-head cable and confirmed that the factory backup and
restore route works. These are the measured serial facts from that session; nothing was written to the radio.

| Item | Measurement |
|---|---|
| Cable and port | CH340, VID 0x1A86 PID 0x7523, enumerated as `COM4`. The radio's UART0 on the cable runs 115200 8N1, the rate the platform assumes ([hardware-dm32.md](hardware-dm32.md) 3.1) |
| Boot ROM greeting | A passive capture at 115200, sending nothing, received `02 24 00 03` at a normal power-on, then `00 10 00 03`. This is the HR_C7000 boot ROM's serial-boot greeting and its "missed the answer window, start the firmware" reply ([hardware-dm32.md](hardware-dm32.md) 13.3). Seen three times, on three separate power-ons. Unlike the DM-32's measurement, the lone `00` byte the page records just before the greeting did not appear in any of them |
| Answer window | The ROM expects a host `02 14 00 03` within about 48 ms of the greeting ([hardware-dm32.md](hardware-dm32.md) 13.3). Nothing answered in these runs, so the ROM started the stock firmware each time, as it should |
| Stock firmware output | The port is silent while the stock firmware runs: 3 s captures at 9600, 19200, 38400, 57600, 115200, 230400, 460800 and 921600 all received 0 bytes, and a 25 s capture at 115200 during key presses received 0 bytes. The stock build writes no debug text to UART0 in normal operation, so the `KEY_INPUT:` lines of section 2.3 are not on this port |
| Update mode entry | Radio off, hold SK1 + PTT1 + PTT2, power on: **black screen with the indicator LED red**, which the owner confirms is the factory flashing mode. Two passive captures at 115200 during that power-on (one 75 s, one 90 s that was already listening before the power-on) received only the boot ROM's greeting and its give-up reply: the bytes came 6.7 s and 9.3 s after the listener opened, with nothing before them. The loader printed no `IAPReady` banner and sent no other byte |
| What this establishes | UART0 on the programming cable is usable at 115200 and reaches the SoC's boot ROM, so the boot ROM route is a candidate recovery path (it needs a host that answers within 48 ms). The boot ROM and any loader below the application are reachable on this port, as on the platform's other radios |
| What is still open | Whether the update-mode loader announces itself on the port (the DB25-D's prints `IAPReady`, [hardware-db25d.md](hardware-db25d.md) 7), and whether it speaks the IAP protocol or the DM-32 serial loader's. A capture that was already listening before the power-on still saw no banner, so the loader either stays silent until the host speaks first, or it does not print one at all |
| Factory tool capability | The supplied `C7000 IAP Tool` (section 2.3) has no read-back operation: its operations write or erase, so the read-only identification step in section 2.2 cannot be run on this machine as written (owner-reported, 2026-12-09). Observing the loader's protocol without writing therefore means capturing the bytes of a tool-driven write session, which modifies the radio |
| Read-only route | The project's own boot ROM path, `stub/stubtool.py` ([user guide](../../stub/USER-GUIDE.md)), answered the greeting on this radio and loaded its stub without writing anything: section 1.3 has that run and the two complete flash reads it produced |

### 1.3 The boot ROM route and the measured flash layout (2026-12-09)

The greeting of section 1.2 is the one the platform's other radios answer, so the project's own stub route reaches this
radio: `stub/stubtool.py` ([user guide](../../stub/USER-GUIDE.md)) answered it, loaded the universal stub into RAM and
read both flashes with every reply checked. Nothing was written to the radio.

| Item | Measurement |
|---|---|
| Route | `stub/stubtool.py` on `COM4`, no board profile: the generic one, which drives no LED pins and refuses every write. The boot ROM took the answer and the stub came up |
| Stub | Protocol 7 (`C7STUB`), 1,032-byte payload, 8-byte SSI burst; image 7,784 bytes at 0x10000, run area 0x30000–0x37C90, 4 KB stack with 156 bytes used at most |
| Clock | 24 MHz APB under the boot ROM, the rate the platform documents for the ROM ([hardware-dm32.md](hardware-dm32.md) 13.3) |
| Link | 115200 for the load, then 750,000 baud after the stub's own rate search; both full reads ran with 0 retries and no short read |
| Program flash | GigaDevice SPI NOR, JEDEC `C8 40 15` (16 Mbit, 2 MiB): the `25Q16ESIG` marking is the program flash, not the data store. The XIP window 0x0300_0000–0x031F_FFFF covers all 2 MiB at a 1:1 offset, so chip byte 0 is 0x0300_0000 |
| Data flash | GigaDevice SPI NOR, JEDEC `C8 40 18` (128 Mbit, 16 MiB): the `25Q128ESIG` marking, on the second chip select as on the platform's other radios. The stub selected it with **GPIOA18** and the platform's SPI0 bus without any board profile; the idle GPIOA data register read back `0x00040000` (bit 18 high, select inactive). That is the measured data-flash chip select and bus, now in `boards/ld6100/pins.h` |
| Read result | 2,097,152 bytes of program flash and 16,777,216 bytes of data flash, complete. The program flash was read through the stub's memory read on its XIP window, because the tool's own program-flash path stops at the 1 MiB its board profiles carry; the data flash went through the SPI path |
| SFDP | Both parts answer SFDP v1.6 with one parameter header pointing at 0x30. The basic-flash table reports the density as 16 Mbit (2 MiB) and 128 Mbit (16 MiB), and bit 0 of its first DWORD is set: **4 KiB sector erase is supported** on both. The two tables differ only in the density byte and one byte at 0x51 |
| Status register | Read status 1 is `00` on both parts: no block-protect bit set and no status-register write protection, so the chips are not write-protected by their own registers at this moment |
| Unique ID | Both parts answer `4B` (read unique ID) with 8 bytes. They are device identifiers, so this page does not record them; they are in the local dump notes |
| Address space | Measured through the stub, one window at a time: `0x0300_0000` reads as program flash offset 0 at a 1:1 offset; main SRAM answers across `0x0001_0000`–`0x0005_7FFF` (288 KiB) and the system SRAM across `0x1800_0000`–`0x1800_7FFF` (32 KiB), both the sizes the platform documents ([hardware-dm32.md](hardware-dm32.md) 2). The boot ROM's IO mux left `IO_DIPLEX1 = 0xFFEFFE07`, **one bit different** from the `0xFFFFFE07` the DM-32 board sets for SPI0: the boot ROM's state is not the board's final mux, so do not copy that board's `io_init` values into this one. **`0x0100_0000` and `0x0200_0000` do not answer**: a read there takes the CPU down, so the stub stops replying and the radio needs a power cycle. The 0x0100_0000 segment of the owner's static analysis (section 2.3) is therefore not a CPU address the boot ROM maps — it may be a bank number, or a window the stock firmware maps later; it is not readable in this state |
| Keys | Not readable by passive means: with the stub running, the data registers of the three GPIO ports stayed unchanged through a 90 s window in which the owner pressed PTT1, PTT2, both side keys, the digits and `*`/`#`. The stub drives no scan lines and the ports have no pull-ups set, so a matrix cannot be read this way. The key map needs either a RadioFoundry build that scans the matrix or an electrical measurement (section 3.1) |
| Keep the dumps local | Both files hold vendor code, a device identifier and, in the data flash, a contact database of third parties. They are not in Git and must not be published ([CLEANROOM.md](../CLEANROOM.md)) |

#### Program flash layout

| Range (flash offset) | Size | Content |
|---|---|---|
| 0x000000–0x000FFF | 4 KiB | Boot ROM flag `74 68 64 0C` (`thd\x0c`) then the entry address **0x0300_1000**, little endian: the flag sector [hardware-rt10.md](hardware-rt10.md) 2 describes. Eight bytes further, a second record `74 78 64 0F` with a zero entry; its meaning is open |
| 0x001000–0x009FFF | 36 KiB | The block the flag names. It begins with `2C 11 01 C0`, the vendor entry prefix of section 2.1, as does the application below |
| 0x00C000–0x0D9FFF | 824 KiB | The main application. Flash offset 0xC000 is 0x0300_C000, the address in the factory IAP profile of section 1: two independent observations agree |
| 0x00DCF0D–0x00DDFFF | 4.2 KiB | One used area right after the application; what it holds is not established |
| 0x00FF000–0x011AFFF | 112 KiB | Text and tables: the stock UI's strings are here (section 2.3) |
| 0x0140000–0x019AFFF | 364 KiB | An offset-indexed block — a table of increasing 32-bit offsets, then the payload — the shape of a resource bank; whether it carries the panel's fonts and icons is not established |
| 0x01A4000–0x01DCFFF | 228 KiB | A second block of 16-bit values, the shape of bitmap data; its user is not established |
| 0x01F4673–0x01F59D4 | 4.8 KiB | One dense block, 100% non-blank with almost no text: compressed or encrypted, not established |

The rest of the 2 MiB is erased (`FF`).

#### Data flash layout

| Range | Size | Content |
|---|---|---|
| 0x000000–0x000FFF | 4 KiB | Used, no text |
| 0x0020000–0x0093FFF | 464 KiB | Records with erased gaps. The first one starts with an ASCII model-and-version string and a `C_P_S_` marker, the shape of a CPS-written configuration block; another holds text configuration including a public PTT (PoC) service address, so the stock build has a network PTT path beside DMR. The rest are binary records whose roles are not established. None of their contents is reproduced here |
| 0x00A0000–0x08F2FFF | 8.3 MiB | One contiguous block that is printable text throughout (93% printable): a DMR ID contact database, call sign, name and address per record. This is what the 16 MiB part is for, and the reason the data flash is far larger than the program flash |
| rest | 7.1 MiB | Erased |

The layout above is a size-and-position reading of the two chips, not an interpretation of the vendor's code. Where the
panel's fonts and icons live is not settled: the program flash carries two large resource-shaped blocks (0x140000 and
0x1A4000) that would fit them, but section 2.3 saw resource pointers pointing at a 0x0100_0000 segment, and that address
does not answer under the boot ROM (see the address-space row above). The stock firmware may map the data flash — or one
of these blocks — there at run time. Do not treat either candidate as the answer until the display work reads one.

What this establishes: both memories are readable, read-only, through the SoC's own boot ROM, without the factory tool
and without its write-only limitation of section 1.2 — so a complete stock backup needs no vendor application. The
flash roles are measured, not inferred: 2 MiB of program flash holding a flag-named first block and the application at
0x0300_C000, and 16 MiB of data flash holding the configuration and the contact database.

What is still open: whether this route also writes (not attempted — a write needs its own decision and a verified
restore); whether the 36 KiB block at 0x1000 is a first stage that starts the application at 0xC000 or a second
application image; what the second flag record means; what the 4.2 KiB area at 0xDCF0D holds; the calibration regions;
and whether anything protects the first 48 KiB of the program flash.

The erase geometry is partly known: both parts report 4 KiB sector erase in SFDP, so a write can work a sector at a
time, and neither chip's status register blocks writes now. Page size, the erase timing, and whether the stock
firmware sets protection before handing over are still open.

The board's linker still ends RadioFoundry's codec slot at 0x0310_0000, half of the measured 2 MiB; `board.mk` carries
the measured 2 MiB XIP size. The stock codec's own placement is now measured in
[codec-ld6100.md](codec-ld6100.md): code at 0x030A_163C and tables at 0x0306_E970, both in program flash. The slot
boundary is a RadioFoundry hosting choice, not the stock codec's address.

## 2. Firmware file examined

The local file is `codecs/LD6100_V1.01.02.0010.bin`.

| Property | Observation |
|---|---|
| Name/version | The filename identifies it as `LD6100_V1.01.02.0010`; the version has not been authenticated against the image or a vendor source |
| Size | 725,656 bytes (0xB1298) |
| SHA-256 | `7a6a2b75d5c9067a51074d0f940be4e234a4c44adb38081127cbcc7dd234f72f` |
| First four bytes | `2C 11 01 C0`; matches the HR_C7000 application-entry prefix documented in [hardware-db25d.md](hardware-db25d.md) 2, but is not conclusive identification |
| Generic file identification | `file` reports `data`; this does not establish an image format, architecture, load address, or encryption state |
| Limited printable-data check | The tested model and familiar chip-family labels were not found. This narrow check cannot prove that the image contains no such information |

### 2.1 Static image findings with the HR_C7000 teardown observation

The first four bytes are the strongest architecture clue found so far. The image does not begin with the common ELF,
ZIP, GZIP, or LZ4-frame signatures checked. Its prefix is therefore **consistent with** a raw HR_C7000 application
image, but this check is not exhaustive and does not establish that the file has no vendor-specific wrapper or that it
is linked for a particular address.

The file has 6,146 trailing zero bytes; the last nonzero byte is at offset 719,509. This is an observed byte pattern,
not proof that the zeros are padding or that the image is complete.

For a size comparison only, the DM-32's HR_C7000 layout places the application at `0x0300C000` and the codec slot at
`0x030E8000` ([hardware-dm32.md](hardware-dm32.md) 2). That leaves 901,120 bytes for the application. The measured
program flash has the same application address, `0x0300C000` (flash offset 0xC000, section 1.3), but a 2 MiB chip rather
than 1 MiB, so the DM-32's slot arithmetic does not carry over: where the LD6100 keeps its codec slot is unknown. That
the 725,656-byte file would end at `0x030BD298` under the DM-32 boundary is not evidence for any LD6100 boundary, and
the measured application region is larger (824 KiB) than this file, so the local file and the radio's build are not the
same image size.

**Progress assessment:** the owner's teardown identifies HR_C7000 and FD6818, while the firmware prefix agrees with an
existing HR_C7000 image signature. The C7000 platform is therefore the primary implementation target. Both flash parts
and their roles are measured (section 1.3), and the codec's code and tables were located in the read-only program flash
dump by signature and hashes ([codec-ld6100.md](codec-ld6100.md)). The calibration ranges are still not.

The vendor update file above was not used to locate the codec; its hash identifies that local file but does not prove
its origin or authenticity. The codec work used the radio's own program flash read, signature comparison, reference
maps and hashes. No disassembly or code reconstruction was performed, and no codec bytes or stock image entered the
repository. The owner's separate static analysis of another build is recorded in section 2.3, kept to hardware facts.

The file is ignored by `codecs/.gitignore` and is not tracked. Keep the vendor image, any radio readout, extracted
codec, and merged image local; do not commit or publish them.

### 2.2 Serial-IAP and Web flasher fit

The project already maps the `serial-iap` flash family to the HR_C7000 Web Serial backend. Its shared
[IAP writer](../../site/static/js/flasher/iap.js) erases the application range, writes 2 KB pages, and checks the
loader's additive checksum. The owner requests that the LD6100 reuse this backend and reports that its programming
interface/data lines match the DM-32. The DM-32 documentation describes its K-head cable as UART0 at 115200 baud and
its updater as the Baofeng serial-loader route ([hardware-dm32.md](hardware-dm32.md) 3.1, 13.2); the repository also
has a distinct `serial-iap` route used by the DB25-D. Reusing the physical cable/UART path does not prove that the
LD6100 uses the same byte-level IAP protocol. A confirmed loader reply must be recorded before
the Web IAP writer is enabled. The Web Serial layer recognizes CH340 adapters, but the project warns that some CH340
cables fail backup or install operations; this particular cable still needs testing.

#### Read-only IAP identification procedure

1. With the radio off, hold SK1 + PTT1 + PTT2 while powering on, then connect/use the CH340 cable as required by the
   factory tool. Passive capture while entering this mode does not require sending a command.
2. A clearly labeled **Identify**, **Version** or **Read** operation would be the safe probe. The supplied C7000 IAP tool
   has none: every operation it offers writes or erases (owner-reported, 2026-12-09), so this step cannot produce a
   protocol reading on its own. The supplied profile has `IsErase=1` and `Operate=WRITE`; do not execute it for
   protocol identification.
3. The alternative is to capture the host-to-radio bytes of a tool-driven **write** session with a passive listener on
   the same port, or the CH340 USB traffic with USBPcap/Wireshark, both started before the tool opens the port. That
   observes only what the tool itself sends; it does not inject bytes. It does mean the radio is written during the
   test, so it requires a verified backup and the owner's authorization, and the capture should be treated as
   containing firmware data — keep it local and do not commit it. Watch for the DM-32 loader's `Erase      ` command
   ([iap.js](../../site/static/js/flasher/iap.js)) and the DB25-D's textual commands (below) as the first markers.
4. Compare those bytes with the project's DB25-D IAP protocol description in
   [hardware-db25d.md](hardware-db25d.md) 7: an IAP loader identifies itself with `IAPReady`; the known read request
   starts with ASCII `Flash Read ` followed by a 32-bit big-endian address and page count. Its response includes a
   loader-version string, page data, and `ChecksumR`. A matching banner alone is not enough; a match needs a complete
   request/response pair with the same framing.
5. The DB25-D's read request changes nothing on that radio, but the LD6100's update-mode loader has never answered
   anything on this port: what does answer is the SoC's boot ROM, which takes the project's stub (section 1.3) and is a
   different program. Do not send the DB25-D's read packet to the update-mode loader until the factory tool's own
   exchange, or the owner, confirms it is safe here. Never use `Addr=0x0300C000, IsErase=1` as a probe.

The current Web flasher's IAP install is not a direct write of an arbitrary `.bin`. It validates a combined image
containing a board-specific first stage followed by a RadioFoundry application, and the registry gets the first-stage
size and signature from the board build. The DB25-D profile is one example: it uses a 4 KB first stage and signature
`2C 11 01 C0` ([hardware-db25d.md](hardware-db25d.md) 2). The LD6100 prefix makes that signature a candidate to
investigate, but its first-stage size, loader checks, erase range and memory map must be verified before adopting that
profile.

The reported entry combination is SK1 + PTT1 + PTT2 held while powering on, using the CH340 K-head cable. A user-provided
IAPTool write profile names the target `MCU_HOST` at `0x0300C000` and requests erase (`IsErase=1`). This independently
supports `0x0300C000` as the application write address used by the factory tool. `Length=0` does not reveal the
effective image length or erase extent. The owner reports that the factory process can restore the original firmware;
the project has not verified that recovery or the precise IAP protocol. A stock-console path, if one exists, needs its
own confirmed protocol. Before the first RadioFoundry write, confirm the restore procedure and exact loader behavior.

#### Backup feasibility and IAPTool on Ubuntu

The owner expects the factory application image to exclude calibration data. That does not establish that the updater's
erase operation preserves calibration: `Addr=0x0300C000` and `IsErase=1` do not specify the actual erase boundaries,
flash-chip target, or protected regions. Do not rely on presumed partition protection; back up all identified
program/data flash and calibration regions before any write.

The project IAP module has a `Flash Read` packet used for a one-page probe, not a general LD6100 backup workflow. On
the measured DB25-D, that loader command reads NAND rather than program flash ([hardware-db25d.md](hardware-db25d.md)
7); this behavior cannot be assumed for the LD6100. A backup script is feasible once LD6100 read semantics are
verified, including command framing, readable address ranges for both flash chips, page size, checksum, and calibration
locations. The resulting script should be read-only, save raw regions separately, and verify lengths and hashes. Those
facts are not yet known, so a script based on the DB25-D packet today could produce a misleading or incomplete backup.

This computer reports Ubuntu 26.04 x86_64. No `IAPTool`/`iaptool` command or Wine executable is present on its PATH.
The project contains no IAPTool installer, and an official Linux build/download source has not been verified. This does
not rule out a vendor-provided Windows tool or a copy supplied by the owner. The project's Web Serial flasher can run
in Chromium on Linux, but there is no LD6100 flasher profile or validated LD6100 protocol yet; it is not currently a
backup option for this radio.

The two SPI flash capacities make a 2 MiB program flash and 16 MiB data flash a plausible arrangement, but the
assignment is unconfirmed. The supplied 725,656-byte image fits within 2 MiB; that size fit does not prove which chip
stores it or the erase geometry. The stated 133 MHz is each flash part's rated maximum, not a measured board clock.

### 2.3 The owner's static analysis of a stock image

The owner separately analyzed another stock build, `LD6100_V1.01.02.0009.bin` (724,888 bytes, ending at `0xB0F97`;
a different build from the 0010 file in section 2, which is 725,656 bytes), by static inspection only — strings,
tables and byte patterns. The image and the analysis stay outside the repository; this section records only the
hardware facts that came out of it. Confidence here follows the analysis's own grading: A = directly visible in the
image, B = inferred from structure, C = absent from the image, needs the hardware.

| Fact | Value | Confidence |
|---|---|---|
| Platform identity | The IAP tool names itself `C7000 IAP Tool V2.15`; the image carries `C7000` module and version strings. This corroborates the HR_C7000 teardown observation with the vendor's own tooling | A (direct strings) |
| Image base | Every 32-bit pointer in the image lands in `0x0300_0000`–`0x030B_xxxx`, so the image is linked at `0x0300_0000` with the application at `0x0300C000` — matching the IAPTool profile (section 1) and the other HR_C7000 radios' layouts | A (pointer range) |
| Pixel format | Color TFT driven as RGB565 (16 bpp), little-endian: large blocks of 16-bit pixel data (icons, backgrounds) and 16-level grayscale/theme constant pairs that a 1 bpp mono panel would not produce | A (byte patterns) |
| Panel geometry | 128×160 portrait, 40,960-byte frame buffer. Inferred, not measured: the image carries no size constant; the figure comes from the 1.77″ panel class, the 16×16 CJK and 8×16/7×8 latin bitmap fonts, and the 8-characters-per-line text layout. The owner's photo shows the panel mounted landscape, so the final geometry and orientation are still a measurement item | B |
| Fonts | 16×16 CJK and 8×16/7×8 latin, 1 bpp bitmaps, addressed through an `{id, offset, length}` index table | A/B |
| Resource bank | Font, icon and resource pointers point into a `0x0100_0000` segment outside the image: the panel's fonts and icons live in a second storage bank, presumably the 16 MiB SPI flash. This is the first evidence toward the flash-role question (section 4.1) | B (pointer range only) |
| Backlight | No brightness, contrast or backlight-time entry exists in the stock UI's strings: the panel's parameters are fixed in the build, not user-adjustable | A (string search) |
| Keypad | 12 digit keys (`0`–`9`, `*`, `#`), function keys, double PTT; key lock distinguishes the keypad group from the side/top keys; T9 and full-pinyin CJK text input | A (key character and T9 tables) |
| Key events | Keys reach the MMI as plain integers, printed on the debug output as `KEY_INPUT: <decimal>`. The image contains no key-number table and no row×column matrix table: the scan is code. Once the debug UART is up, the number-to-key table is readable by pressing keys; the matrix scale still needs the electrical test | A (string + structure search) |
| RTOS | uC/OS-III; task names include `mmi`, `radio`, `pccom` and `panelcom`, so the panel and keys may sit behind a separate scanner (unconfirmed) | A/B |

The analysis found no panel controller identity, no resolution constant, and no readable key-number enumeration —
those stay with the verification plan (T1/T2/T4/T5 in section 4.1's questions). The analysis document itself stays
with the owner; no menu text, string table, font data or key mapping from the image is reproduced here, and no
implementation derives from the image's structure (section 6).

The selected first test is a boot/debug-link image with RF transmit disabled. It cannot yet be built as a reliable
radio-specific test image because the debug UART pins and baud, power-latch behavior, and safe RF-off pins are unknown.
The reported side-key + PTT entry and CH340 cable are a useful starting point, but a verified protocol match is needed
before the Web flasher can safely write. The likely reuse is the existing HR_C7000 IAP backend plus LD6100-specific
board metadata and image layout; whether a new first-stage implementation is needed depends on the radio's actual
loader.

No LD6100 firmware image or board-specific Web flasher profile has been generated yet. The pin map, memory ownership,
loader behavior, first-stage requirements and tested recovery route are still gating facts; generating an image before
those are known would risk a non-booting radio or an unrecoverable write.

## 3. Reuse paths in RadioFoundry

The project architecture puts radio-specific wiring in `boards/<id>/`, shared chip logic in `drivers/`, and SoC
support in `platform/`. The core should remain radio-independent. See
[Adding a Radio](../dev/adding-a-radio.md) and [Architecture](../dev/architecture.md).

| If verified on the LD6100 | Likely reuse | Still to verify or implement |
|---|---|---|
| HR_C7000 / C-SKY CK803S SoC and modem (owner-reported teardown) | `platform/hrc7000`, `drivers/modem/hrc7000`, and compatible shared drivers | Exact SoC variant and memory; FD6818 bus and exact variant; pin map; display/input/audio; boot path; calibration; on-radio codec-hosting test |
| A different SoC, modem, or incompatible peripheral set | Generic core and any individually compatible drivers | New platform and/or drivers; scope cannot be estimated until the chips and interfaces are identified |

The repository has FD6818 driver code under `drivers/rf/fd6818/`, including variants and setup profiles used by other
boards. This makes RF-driver reuse a reasonable candidate, but does not prove that the LD6100's FD6818 variant, bus,
register profile, or TX/RX sequence matches an existing board. The actual bus and profile must be established first.

The `5802N` marking may identify an RDA5802N broadcast-FM receiver. The repository has an RDA5807M driver; the
project's [broadcast-radio spec](airband-and-broadcast.md) says it may serve the RDA5802N after a bring-up check, not
that it is already compatible. Keep broadcast FM out of the first test image until the chip identity, bus and audio
route are confirmed. No matching `SLM680G` or `TDA2822G` board integration was found; their roles and connections
remain open.

The display controller and bus are unknown, so a landscape orientation alone does not establish that an existing
display driver fits. The shared UI/input model should accommodate the keypad, but the board still needs a measured key
map. GPS support may be kept as an optional future path in the board design, as requested by the owner; do not report
GPS as a working capability until a module is installed and its power, UART and antenna path are verified.

### 3.1 Key layout and count: test and adaptation plan

The owner's observations establish that the LD6100 has numeric and function keys, but not their count, labels,
electrical arrangement or exact locations. The stock-image analysis (section 2.3) narrows the shape: a 12-key digit
pad, double PTT, and a key lock that treats the keypad and the side/top keys as two groups; keys reach the stock MMI
as plain integers, so once the debug UART is up, pressing each key yields the number-to-key table directly. A
different physical layout does not by itself require UI/core changes:
`hal_input_t.scan()` reports board-specific physical key bits, and `board.keymap` maps those bits to logical actions.
The existing input engine handles debounce, short/long presses, repeats and raw PTT edges; the UI acts on logical
actions, not key coordinates. See [Adding a Radio](../dev/adding-a-radio.md) "The key map" and [UI](ui.md) 3.

| Test stage | Method | Pass condition / issue caught |
|---|---|---|
| Inventory and scan map | Photograph the keypad and board; list every printed key, physical location, matrix row/column or direct GPIO, and intended raw bit. In a diagnostic build, press one key at a time and inspect `input.raw_keys` (debug link); also check that release clears the bit | Each physical key yields exactly its documented raw bit, no neighboring key changes, and no stuck bits. Record polarity, repeated scan stability and any shared-line behavior |
| Matrix/electrical behavior | Use the shared `keymatrix` driver when the circuit is a supported matrix; exercise every key plus realistic simultaneous presses and the update-entry chord. Check row/column intersections for ghosting, shorts, or keys that disappear in combinations | All required individual keys are detected; any matrix rollover/ghosting limitation is known. Do not infer the matrix from keypad geometry; confirm it electrically |
| Logical mapping and gestures | Test the exact board `keymap`: short press, long press, repeat for navigation, and down/up edges for PTT/monitor. Exercise digits, side-key assignments and any dedicated keys | Physical labels produce the intended logical actions; PTT releases cleanly; unavailable hardware keys are not advertised or assignable |
| Host input tests | Reuse `keymatrixTest`, `inputTest` and `keyassignTest`. Add a board key-map test only for LD6100-specific mapping invariants or special scan translation; keep it host-runnable | Matrix decoding, debounce/gesture semantics and board key assignment invariants pass without radio hardware |
| UI flows with LD6100 map | Add the verified LD6100 logical map to the UI simulator, then run `uiFlowTest` task flows and screen crawl for its geometry/map pair. Compare to the existing `SIM_MAP_F` few-key fallback if essential actions are absent | Required user tasks remain reachable within expected key presses; no screen depends on a missing QUICK, CONTEXT, digit or directional key |
| On-radio/HIL | With RF transmit inhibited, use the physical keys and debug-link `input.raw_keys` plus visible UI behavior to verify each mapping, debounce, long press and release. Exercise the update-entry combination separately. Review the radio drawing and key labels in the installer/site | The real scanner agrees with the host model, no PTT action transmits, and the drawing/labels identify the correct physical controls |

Adaptation should stay in the narrowest layer:

1. Implement or reuse the board input scanner for the measured electrical wiring: a matrix, direct GPIO keys, or a mixture.
   The project's matrix decoder and examples such as `boards/dm32/input_dm32.c` and
   `boards/dm1801pro/input_dm1801pro.c` can guide the hardware-specific scan. Keep scan bits stable and independent of
   the physical positions printed on the case.
2. In `boards/ld6100/board.c`, map each present key to the shared `input_action_t` actions. Preserve dedicated PTT as
   raw down/up edges. Use the existing short/long actions and key assignment support for available side keys instead
   of adding model-specific behavior to `core/ui`.
3. If the radio has fewer navigation keys, use the project's few-key fallback: Up/Down, Select, Back and PTT remain
   sufficient for the base UI, while optional actions use documented fallbacks. Do not expose assignment slots for
   keys the board does not have. If digits or a key function are absent, verify the affected tasks in flows and add a
   shared generic alternative only if an actual task becomes unreachable.
4. If key coordinates or labels differ, update the LD6100 SVG and tags for visual help and web-flasher key prompts; this
   is separate from changing UI behavior. Run `tools/svg_keys.py tag ld6100` and `tools/svg_keys.py check ld6100` when
   the board artwork and registry entry exist.

The exact LD6100 layout and key map remain unverified. Avoid chord-based shortcuts as a workaround for missing keys
unless a real usability requirement justifies them: they add ambiguity to PTT, key-lock, and update-entry behavior.

### 3.2 Display identification and bring-up plan

The reported `ZYE018QQ22-S` flex marking, the landscape mounting, and the nearby `SLM680G` marking do not identify
the display controller or its bus. The stock-image analysis (section 2.3) narrows the electrical side but not the
controller: a color TFT driven as RGB565, native portrait 128×160 (inferred, 40,960-byte frame buffer), bitmap-font
text with no user backlight control. The `SLM680G` package could be part of the panel or its power circuitry; do not
assume it is the LCD controller without a datasheet or trace evidence. Identify the controller and electrical
interface before choosing a driver or sending initialization commands.

| Step | Evidence / test | Decision |
|---|---|---|
| Identify panel and controller | Photograph both sides of the panel/FPC and all nearby IC top markings. Search the exact markings in public panel/controller datasheets or manufacturer documentation. Record active pixel dimensions, supply and logic voltage, and whether the controller is integrated in the glass/FPC | A verified controller and panel datasheet can select a driver family and permitted interface; a flex model string alone is not enough |
| Trace the interface | With the radio powered off, use continuity measurements to map FPC pins to SoC/power components and identify reset, chip select, command/data, clock/write strobe, data lines, read strobe, and backlight. Check for a serial bus versus 8-bit/16-bit 8080, RGB, or another interface. Use high-impedance probes only for live signals and avoid shorting adjacent FPC pins | Establish pinout, active levels, bus width, read capability, timing and voltage levels before board code is written |
| Optional ID read | If the confirmed controller and wiring support reads, use its documented ID register after the documented reset sequence and compare the result with the datasheet. Some panels are write-only or return unreliable IDs; a failed read is inconclusive | Accept ID as corroboration, not as the only identification evidence. The project's existing panel-detection path reads DCS IDs where supported and can report an unknown controller when the result is unusable |
| Passive bus check | A high-impedance logic analyzer on the known bus can confirm whether traffic is serial or parallel and measure signal timing during normal display activity. Do not short pins or inject commands. Use public datasheets to develop the project's own initialization; do not copy undocumented vendor command tables or firmware code | Verify the proposed interface electrically and make sure the SoC pins and bus timing can support it |
| Minimal display test | In an isolated bring-up build, initialize from the public datasheet and draw solid black/white/red/green/blue screens, then corner markers, a grid and a short text line. Check orientation, RGB/BGR order, address offsets, clipping, reset behavior and color depth | The image is stable, correctly oriented and colored across full-screen and partial-row updates; reset and backlight work independently |
| UI integration | Implement board bus glue and `hal_display_t` (`width`, `height`, `bpp`, insets, `init`, `flush`/`flush_indexed`, backlight) while reusing a matching generic driver where verified. Add the measured display geometry to the UI simulator/gallery and review all screens at that class | The frame buffer fits the board RAM; UI text and controls fit the visible area and bezel safe area |

The repository currently has generic `ST7735`/`HX8353`-class drivers for 8080-style and serial buses, and an `ST7789`
driver for an 8-bit 8080 bus. These are candidates only: matching landscape orientation or pixel dimensions is not
proof that the controller, bus, init sequence, offsets, color order or inversion match. If LD6100 uses a different
controller, add a clean-room driver from its public datasheet under `drivers/display/` and keep pin/bus glue in
`boards/ld6100/`.

The display layer tests are `st7735Test` and `st7789Test` in `tests/host/`; they verify command sequences and pixel
transfer behavior but cannot validate LD6100 wiring. The radio-specific bring-up must check the actual bus on hardware.
For a 16-color panel the project can use a 4-bpp indexed frame buffer (`GFX_INDEXED=1`); `GFX_FB_BYTES` and
`GFX_MAX_ROWS` in `board.mk` must match the measured geometry and fit available RAM. A new UI display class also needs
a gallery entry and a UI key-map pair in the host flows ([Adding a Radio](../dev/adding-a-radio.md) "The display",
[Testing](../dev/testing.md) "The UI simulator and the gallery").

These are conditional reuse options, not confirmed LD6100 hardware support. Similar firmware size or a version string
is not evidence of a shared platform.

## 4. Development readiness and remaining evidence

The reported HR_C7000 makes `platform/hrc7000` the expected starting platform, and the repository already defines its
C-SKY toolchain as `csky-elf-gcc` ([Building](../dev/building.md)). Board code can begin now as a compile-only skeleton
and host-testable modules; a successful link is not evidence that the image is safe to flash or will boot on the LD6100.

Before attempting the first on-radio boot, close the following gates:

1. **Backups and recovery:** the read-only backup is done — both chips in full through the boot ROM, with their JEDEC
   IDs, byte lengths and a per-file SHA-256 recorded locally (section 1.3). Keep the dumps and the vendor image offline
   and separate, and remember the data flash holds third-party contact data. Still open: a tested **restore**, from
   either dump, that returns the radio to stock operation after a write.
2. **Boot and memory map:** the executable flash is now known — the 2 MiB program flash, XIP at 0x0300_0000, flag sector
   at 0, entry `0x0300_1000`, application at 0x0300_C000 (section 1.3), and the stock codec's code and tables
   ([codec-ld6100.md](codec-ld6100.md)). Still open: whether the 36 KiB block at 0x1000 is a first stage for the
   application or a second image, the erase geometry, and the calibration regions. The dump is not a write input until
   the format and the erase behavior are established.
3. **Power-on safe state and RF inhibit:** map the reset/power-latch behavior and the FD6818/PA control pins. Implement
   `board_rf_safe()` so it leaves the transmitter disabled before normal initialization and in fault/reset paths. The
   first test image must have RF transmit disabled; if that state cannot be guaranteed from the measured wiring, do
   not flash or power the image on the radio.
4. **Debug and minimum peripherals:** identify the debug UART pins, baud and levels, plus enough clock/SRAM details to
   bring up the SoC and get a reliable log. Then identify the display and keypad wiring for the first interactive test.
   The detailed display and key plans are in sections 3.1 and 3.2.
5. **Build and validation:** install/check `csky-elf-gcc`, create `boards/ld6100/` with its board descriptor, linker
   memory map and build options, then compile the smallest boot/debug image. Add host tests for any new board-independent
   logic and run the board build and its required switch-off configurations before considering a radio test.

RF receive/transmit behavior, calibration writing, codec hosting, CPS and Web IAP are later milestones. They are not
required to prove that the platform starts and the debug link works, and should not be enabled merely to make the first
image feature-complete.

## 4.1 Evidence needed before implementation

| Question | Minimum useful evidence |
|---|---|
| Exact model and revision | Radio label, manufacturer, FCC ID or equivalent filing, hardware revision, and the intended supported variant |
| MCU / SoC and DMR modem | Record a clear HR_C7000 package marking; identify the exact variant, clocks and memory map from public documentation and non-destructive measurements |
| RF chain | Confirm the FD6818 variant; identify synthesizer, IF and PA parts; establish exact bands, power and receive/transmit paths from public documents or measurements |
| Display and controls | Identify the `SLM680G` function and panel/controller; measure the pixel geometry and mounting orientation (the stock-image analysis puts it at RGB565, 128×160 portrait-native, inferred); map numeric/function keys, LEDs, power switch and battery sensing. The stock build reports key values as integers on its debug output (section 2.3), which gives the number-to-key table once the UART is up |
| Memory and calibration | Done: both parts identified by JEDEC and size through the boot ROM (`C8 40 15`, 2 MiB program; `C8 40 18`, 16 MiB data), roles measured, both read in full, and the program flash's layout mapped (section 1.3). The stock image's resources are in the program flash, not in the data flash as on the DM-32, and the data flash holds the codeplug and a large contact database. Open: memory protection, the actual bus clock, erase geometry and the calibration regions |
| Boot and recovery | Done: SK1 + PTT1 + PTT2 at power-on reaches the factory update mode (black screen, red LED), UART0 runs at 115200 8N1 on the K-head cable, the boot ROM's `02 24 00 03` greeting is seen at every normal power-on, factory backup and restore work, and the boot ROM takes the project's stub, which reads both chips (sections 1.2, 1.3). Open: whether the update-mode loader announces itself (`IAPReady` as the DB25-D's does, [hardware-db25d.md](hardware-db25d.md) 7) and which protocol it speaks — the supplied tool writes and cannot read, so this needs a passive capture of a tool-driven write session (section 2.2); the image format and erase range; and whether the stub route can write, or only read |
| Safe first boot | Map reset/power-latch and FD6818/PA control wiring, then prove `board_rf_safe()` can keep RF transmit disabled before initialization and through fault/reset paths |
| GPS option | Check whether the unpopulated module location has connected power, UART, antenna path and suitable pads; do not enable GPS based on the footprint alone |
| Audio and codec | Audio routing. The local codec is located and its hosting is written ([codec-ld6100.md](codec-ld6100.md)); no codec bytes were committed or shared. Still open: build the merged image and verify voice on the radio |
| Operating behavior | Owner-authorized measurements on the radio; safe receive tests first and transmit tests only on an appropriate bench setup |

The owner verified a complete factory backup and restore byte for byte and authorised test flashing, so the boot ROM
stub route is a write path for this board (a `[flash.stub]` profile in `boards/ld6100/board.toml`). Before the first
write, re-confirm the stock backup is available, and never write based on an image's file size — the stub writes whole
sectors of the application area only, and the factory restore is the way back. The first image has RF transmit
disabled (a `tx = false` band table and an empty `board_rf_safe()`); receive and debug-link checks come before any
transmit experiment.

## 5. Recommended research and bring-up order

1. Use HR_C7000 as the target and aim first for a boot/debug-link image with RF transmit disabled. Confirm the model,
   board revision and full SoC marking against clear PCB photos, and find any applicable public manual or regulatory
   filing. Revisit the platform choice only if new evidence contradicts the teardown observation.
2. Identify the SoC, modem, RF parts, memories, display, and buses from markings, public datasheets, and measurements.
   Record unknowns explicitly; do not infer pins or register behavior from vendor code.
3. Before any write, record and verify the full-chip backups, confirm the K-head loader protocol and SK1 + PTT1 + PTT2
   entry steps, and test that the original updater can restore stock operation. Do not treat an untested recovery route
   as proven.
4. Document reset, boot, recovery, update transport, memory map, calibration, and codec hosting in this hardware page.
   Keep observations and sources separate from hypotheses.
5. Compare the verified hardware against the reuse paths in section 3. Only then create `boards/ld6100/`, select a
   platform, and add board-specific files or shared drivers as needed. Put new flash-costing features behind the
   appropriate `CONFIG_` switches.
6. Follow the project bring-up sequence: platform start-up and logging; display/input; debug link; flash and
   calibration; FM receive; FM transmit; DMR and codec; other modes; then CPS and install/update support. Add host tests
   for new logic and HIL coverage for hardware behavior that can be scripted. See
   [Adding a Radio](../dev/adding-a-radio.md) and [DM-32UV bring-up](../testing/dm32-bringup.md) for project examples.
7. Do not touch connected radio hardware or transmit without the owner's authorization. RF tests require an
   appropriate dummy load or bench setup and must follow the project's `--allow-rf` safeguards.

## 6. Clean-room boundary

This page records hardware facts, not vendor code. Section 2.3's facts come from the owner's static inspection of a
stock image — strings, tables and byte patterns — and are kept to hardware facts: addresses, formats, geometry and
behavior. The image and the analysis stay outside the repository; no menu text, string table, font data or key
mapping from the image is reproduced here, and no implementation derives from the image's structure. Hardware facts
for the implementation itself must still come from measurements, public datasheets, manuals, and standards, following
[CLEANROOM.md](../CLEANROOM.md). Do not add the stock image or codec to Git or share them in a report or pull request.
