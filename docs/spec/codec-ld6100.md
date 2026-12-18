<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->

# LD6100: the AMBE+2 codec in the stock firmware

Status: researched 2026-12-09 from the read-only 2 MiB program flash dump of the owner's radio
(`sha256 3031ab0c59d961780b4c8483b37a478a551a18bf006c9b72da928c51fff79653`). Boot and debug-link RadioFoundry images
have run on the radio since 2026-12-16 ([ld6100-bringup.md](../testing/ld6100-bringup.md)). No codec has been merged
into an image yet.

The rule of [codec-dm32.md](codec-dm32.md) holds: the radio runs the codec its own stock firmware carries. The user
supplies the stock read, and the merge tool carves the codec on the user's machine. No codec bytes, stock image or
derived binary goes into this repository or a release. This page records facts only.

## Where it is

| Item | Value |
| --- | --- |
| Code, flash | `0x030A163C..0x030B415C` (file offset `0xA163C`, 0x12B20 = 76,576 bytes) |
| Code, RAM run address | `0x0001795C..0x0002A47C` |
| First two code words | `0x152514D8`, `0x74C776CD` |
| Code sha256 | `078eac07feb08ea2f433b78008e8f05f29389e8a563a63912441f7500b5ad35b` |
| Tables, flash | `0x0306E970..0x0306F6C0` (file offset `0x6E970`, 0x2D50 = 11,600 bytes) |
| Tables, RAM run address | `0x180032E0..0x18006030` |
| Tables sha256 | `e1e435822471894c437048396f2ea96bea5803acc08446b8f1073714978e219e` |
| CRC-32 of the first 64 table bytes | `0x11475389` |

The code is the 2023-07-06 generation of the same AMBE+2 library described in
[hardware-db25d.md](hardware-db25d.md#82-where-the-codec-is), with this radio's own literal pools. Its three
self-referencing code words and all 69 table references sit at the same offsets as in that build; the table bytes are
byte-identical and the table run addresses are 0x222C higher. The code window has its own SHA-256 because words inside
it differ from that build. The code hash and the table hash identify this build; a merge must check both.

## Entry points and calls

| Function | Offset from code start |
| --- | --- |
| decode | `0x0` |
| encode | `0x260` |
| decoder init | `0xB4` |
| decoder set | `0x84` |
| encoder init | `0x314` |
| encoder set | `0x2E4` |
| FEC init | `0x1DCC` |

The prologues at those offsets match that codec generation. Its init sequence, state offsets and per-frame argument
lists are the ones `platform/hrc7000/vocoder.c` already runs; no new host interface is needed. The 58 distinct table
addresses in the code's literal pools all lie inside the measured table window. No function reachable from the entry
points calls outside the code window.

## Hosting

The board's slot, code window and table window are in [boards/ld6100/memory.ld](../../boards/ld6100/memory.ld):

| Item | What |
| --- | --- |
| Slot | `0x030E8000..0x03100000`, the version 2 slot of [codec-placement.md](codec-placement.md#hr_c7000-radios) |
| Code window | `0x00043A00..0x00058000`; the stock code is copied here and its three self-references are relocated |
| Table window | `0x180032E0..0x180061B0` (the measured tables plus a margin) |
| Modem BSS | Above `0x180061B0`; no RadioFoundry state overlaps the tables |
| Profile | `ld6100-2307` in [boards/ld6100/board.toml](../../boards/ld6100/board.toml) |
| Codec map | `tools/rfoundry/rfoundry/codec_maps/ld6100/ld6100-2307.json`, built by applying the measured table delta to the reviewed 2023-07-06 map and checking every reference against this dump |

To build with voice, put a full program flash read of the radio in the ignored `codecs/` folder and run
`make BOARD=ld6100`. `tools/hrc7000_codec.py --board ld6100 --stock FILE` finds the windows by signature, head CRC and
both hashes, then writes the merged image under `build/`. Without a supported read the firmware reports the codec as
absent and runs FM only. Nothing in that flow writes to the radio.

## Open

- No codec-merged image has been built or run on the radio; RF transmit stays disabled in the board's band table.
- The relocation map was made from the reviewed map of the same codec generation and checked against every reference in
  this dump. The analyzer that makes maps from scratch lives outside this repository; a full run is still needed before
  treating this map as independently derived.
- State block addresses were not independently traced for this radio; the shared host uses the generation's offsets.
- The boot ROM stub has written the application and the settings ring at 0x900000 has taken a save
  ([ld6100-bringup.md](../testing/ld6100-bringup.md) 2). The stock backup remains the recovery route. Program-flash
  erase limits outside that write, and a codec-merged image, are still open.
- `0x01000000`, where the stock image's resource pointers point, is not mapped in the boot ROM state. It is unrelated
  to the codec's RAM windows, but it is still open.
