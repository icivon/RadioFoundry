<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->

# LD6100 keyboard scan results

**2026-12-17 — RadioFoundry, `radio/ld6100` at `156a6a8d-dirty`**

The third labelled GPIO_EXT capture maps three direct keys (PTT1 PTB7, PTT2 PTC19, SK1 PTC20). Those pins are in `pins.h`; `scan()` reads them and ORs the two PTT pads into `KEY_PTT`. After flashing that map (`156a6a8d-dirty`), `input.raw_keys` on the radio was `0x3` on PTT1, `0x5` on PTT2, `0x8` on SK1, and `0` on release. The 12-key digit pad still produces no GPIO_EXT high-to-low without driven scan lines.

## 2026-12-17 GPIO_EXT watch on the radio

Script: `6100/gpio_key_watch.py`. It only reads GPIO_EXT / DR / DDR through the debug link. It does not drive pins, does not enable pull-ups, and does not write `pins.h` or `input_ld6100.c`.

Idle (no key held, LCD bus occupied):

| Bank | DR | DDR | EXT |
|---|---|---|---|
| GPIOA | `0x00040000` | `0x00048000` | `0x000c03e0` |
| GPIOB | `0x00000000` | `0x00000000` | `0x260518f0` |
| GPIOC | `0x0000000c` | `0x0000007c` | `0x007f600c` |

GPIOB is all inputs. GPIOC bits 2–6 are outputs (LCD). PTA15 and PTA18 are outputs (backlight PWM, flash CS). `IOMGR_REN0..2` = `0xffffffef`, `0x00ffffff`, `0xffffffff`. No unmasked idle chatter in 0.4 s.

The labelled sequential capture (`6100/gpio-key-watch.json`) compared every key to that first idle sample. PTT1 left PTB6 low; later prompts reused that bit, so PTT2 / SK1 / SK2 / digits 1–3 are not a map. By the time digit 3 was released, GPIOB EXT was back at idle `0x260518f0`. Digits 4–9, `*`, `0` and `#` then showed no unmasked GPIO_EXT change.

A later `--watch` run, after those leftover lows, recorded these unmasked edges:

| Edge | Pin | Direction | Reading |
|---|---|---|---|
| 1 | PTB4 | 0→1 input | Return to idle high (left low by the sequential run) |
| 2 | PTB6 | 0→1 input | Same |
| 3 | PTB5 | 0→1 input | Same |
| 4–5 | PTC20 | 1→0, then 0→1 | One press and release, active low |
| 6–7 | PTC19 | 1→0, then 0→1 | One press and release, active low |
| 8–9 | PTB7 | 1→0, then 0→1 | One press and release, active low |

What this establishes:

- Some keys are direct GPIO inputs, idle high, pressed low. They were invisible on the earlier stub watch of GPIO_DR because that register is the output latch, not the pad.
- Candidate input pins seen moving: PTB4, PTB5, PTB6, PTB7, PTC19, PTC20. None of these is a labelled physical key yet.
- The 12-key digit pad still looks like a matrix or another undriven path: those keys produced no GPIO_EXT change once GPIOB had returned to idle.
- Do not assign PTT, SK or digits from the sequential JSON. Do not copy another board's matrix onto PTB4–7 / PTC19–20.

The script now takes each prompted key against the sample after the previous prompt, and only a high-to-low counts as a press. `--watch --out FILE.json` records every edge. Re-run one labelled key at a time, fully released, before writing `pins.h`.

### Second labelled capture, and the physical keys

The owner reports the controls on this radio: **two PTT keys and one side key (SK1). There is no SK2.** The default prompt list had included SK2; that label is dropped.

The second `6100/gpio-key-watch.json` started with GPIOB EXT `0x26051880`, so PTB4, PTB5 and PTB6 were already low. Its "changed" rows are almost all `0→1`:

| Prompt | What the file shows | Reading |
|---|---|---|
| PTT1 | no change | Those three lines were already low; no new high-to-low |
| PTT2 | PTB7 0→1, and the release sample has PTC19 1→0 | PTB7 going high is a release. PTC19 may be the key that was actually held, but the prompt name is not evidence |
| SK1 | PTC19 0→1, release sample PTC20 1→0 | Same pattern: the 0→1 is the previous key coming back |
| SK2 | PTC20 0→1 | There is no SK2. This is the previous line returning high |
| 1, 2, 3, 5, 6, 9 | PTB6, PTB5, PTB4, PTB5, PTB4, PTB4 going 0→1 | Releases of lines left low by the first session, not digit keys |
| 4, 7, 8, `*`, 0, `#` | no high-to-low | Digit pad still not visible on GPIO_EXT |

Do not copy any of those prompt names onto PTB4–7 or PTC19–20.

### Third labelled capture (`6100/gpio-key-watch-3.json`)

Idle GPIOB EXT was already `0x26051880` (PTB4/5/6 low, not the clean idle `0x260518f0`). Each prompt used the previous sample as its baseline and only a high-to-low counted as a press. The dump on timeout is in this file (`held.pins_all`).

| Prompt | Result | GPIO_EXT vs that prompt's baseline |
|---|---|---|
| PTT1 | high-to-low | PTB7 `1→0`, then back |
| PTT2 | high-to-low | PTC19 `1→0`, then back |
| SK1 | high-to-low | PTC20 `1→0`, then back |
| 1 | no high-to-low | PTB6 `0→1` (a leftover line going high) |
| 2 | no high-to-low | PTB5 `0→1` |
| 3 | no high-to-low | PTB4 `0→1` |
| 4–9, `*`, 0, `#` | no high-to-low | GPIO_EXT matched the previous sample, or only leftover `0→1` bits moved. None is a digit-key falling edge |

What this capture establishes:

- Three direct inputs, idle high, pressed low: PTT1 = PTB7, PTT2 = PTC19, SK1 = PTC20. Those three pins are in `pins.h`. `scan()` ORs the two PTT pads into `KEY_PTT` so releasing one does not unkey the other.
- The 12-key digit pad produced no unmasked high-to-low on GPIOA/B/C. That is the expected read-only result for a matrix that needs driven scan lines, or for keys that are not on these banks. It is not in the keymap.
- PTA15 going low during a digit prompt is the backlight PWM, not a key. Occupied pins stay masked.

## Board implementation

| Source | Finding |
|---|---|
| [input_ld6100.c](../boards/ld6100/input_ld6100.c) | Direct GPIO scan of PTB7, PTC19 and PTC20. Two consecutive equal samples debounce. Digit pad still returns no bits. |
| [board.c](../boards/ld6100/board.c) | `KEY_PTT` → `ACT_PTT` (raw edges). `KEY_SK1` → `ACT_MONITOR` (raw edges). No SK2. |
| [input_ld6100.h](../boards/ld6100/input_ld6100.h) | `KEY_PTT` is the OR of `KEY_PTT1` and `KEY_PTT2`; those two bits stay in `input.raw_keys` for diagnostics. |
| [pins.h](../boards/ld6100/pins.h) | `PIN_PTT1` PTB7, `PIN_PTT2` PTC19, `PIN_SK1` PTC20. |
| [config.mk](../boards/ld6100/config.mk) | Settings, channel lists and other screens that need the digit pad stay off. |

## Hardware evidence

| Observation | What the evidence establishes |
|---|---|
| [Firmware research](../docs/spec/hardware-ld6100.md#23-the-owners-static-analysis-of-a-stock-image) | The stock interface supports digits 0–9, `*`, `#`, function keys and two PTT buttons. The key lock distinguishes the keypad from side and top keys. These findings do not establish the electrical layout. |
| [Factory update mode](../docs/testing/ld6100-bringup.md#0-what-is-already-measured) | Holding SK1 and both PTT buttons at power-on produced a black screen and a red indicator. The combination worked, but the individual GPIOs remain unknown. |
| [Passive GPIO observation](../docs/testing/ld6100-bringup.md#0-what-is-already-measured) | No bits changed across the three GPIO ports during 90 seconds of key presses. The test did not drive scan lines or enable pull-ups, so the result does not rule out a matrix. |
| [UART0 observation](../docs/spec/hardware-ld6100.md#12-run-on-the-radio-2026-12-09) | No key events appeared on the programming UART during the recorded session. |

The matrix dimensions, row and column pins, active levels, pull-ups, scan timing and key positions remain unknown. Direct inputs, shared lines and a separate keyboard controller are possibilities, not confirmed hardware features.

## GPIO assignments to account for

Do not treat these pins as spare keyboard lines. The flash select was measured. The display and backlight assignments come from the [documented display path](../docs/spec/hardware-ld6100.md#24-display-path-from-the-local-stock-image) and still need electrical confirmation.

| GPIO | Global pin | Assigned function |
|---|---:|---|
| PTA15 | 15 | LCD backlight, PWM0 |
| PTA18 | 18 | Data flash chip select |
| PTC2 | 66 | LCD reset |
| PTC3 | 67 | LCD chip select |
| PTC4 | 68 | LCD serial clock |
| PTC5 | 69 | LCD serial data |
| PTC6 | 70 | LCD command/data select |

## Reusable input code

| Source | Role |
|---|---|
| [hal/hal_input.h:64–112](../hal/hal_input.h#L64-L112) | Defines key map entries and the board scan contract. |
| [core/input/input_task.c:136–186](../core/input/input_task.c#L136-L186) | Passes raw key bits from the board scanner to the shared input engine. |
| [platform/hrc7000/gpio.c:15–31](../platform/hrc7000/gpio.c#L15-L31) | Configures GPIO directions and output levels. |
| [drivers/input/keymatrix/keymatrix.c:7](../drivers/input/keymatrix/keymatrix.c#L7) | Decodes matrix samples if the measured wiring matches the supported layout. |
| [boards/dm32/input_dm32.c:57–80](../boards/dm32/input_dm32.c#L57-L80) | Shows a matrix scan on the same SoC. The pin assignments are not evidence for the LD6100. |
| [core/debuglink/debuglink_view.c:440](../core/debuglink/debuglink_view.c#L440) | Reports `input.raw_keys` for comparison with physical key presses. |

## Next steps and acceptance criteria

The three direct keys are in the image and match `input.raw_keys` on the radio (2026-12-17). What remains is the digit pad.

1. Record the digit pad and trace its wiring with the radio powered off. Determine whether it uses a matrix, other banks or a separate controller. Do not drive scan lines unless authorised.
2. Confirm scan direction, polarity, pull-ups, settling time and shared lines before driving any GPIO. Record the mapping from physical key to electrical position, raw bit and logical action.
3. Keep the three measured pins in `pins.h`. Add digit-pad pins only after a labelled high-to-low. Keep RF transmit disabled.
4. Run `keymatrixTest`, `inputTest` and `keyassignTest` when a digit-pad layout exists, then check navigation with `uiFlowTest` at 160×128.
5. The three direct keys already match `input.raw_keys` (PTT1 `0x3`, PTT2 `0x5`, SK1 `0x8`, idle `0`). Repeat that check for each digit once a scan exists.

See the [keyboard verification plan](../docs/spec/hardware-ld6100.md#31-key-layout-and-count-test-and-adaptation-plan) and [bring-up checklist](../docs/testing/ld6100-bringup.md#3-display-written-three-direct-keys-checked-on-the-radio) for the outstanding hardware checks.

## 2026-12-18 driven probe (owner-authorized)

`6100/ld6100/gpio_matrix_probe.py` drives one candidate input low at a time and checks the
other inputs for a high-to-low transition. The owner authorized the test. The
firmware was built from `f27ed634`. No transmit was keyed. Pin restoration was
not verified on runs that lost the debug link.

Findings:

- The debug link stopped responding during candidate sweeps and required a
  power cycle. One loss occurred while probing `PTB16`. The sweeps did not
  isolate a cause for every loss or establish the function of each excluded
  pin. Do not drive the excluded pins. `PTC16` was observed configured as an
  output and must not be treated as an idle input in that state.
- **`6100/ld6100/digit-key-probe.json`**: the 12 digit keys produced no observed
  `GPIO_EXT` edge, and `input.raw_keys` stayed `0x0`. That result applies to the
  pins and firmware configuration tested; the electrical topology is unknown.
- One sweep reported transient `PTB6 <-> PTC21` and `PTB6 <-> PTC22` links.
  A 40-second follow-up driving `PTB4`, `PTB5`, `PTC21`, and `PTC22` reported no
  links. That follow-up did not drive `PTB6`, so the original transitions are
  unconfirmed rather than disproven. No pair was added to the pin map.
- The probe uses a fresh baseline before each drive and separates drive and
  sense lines. Neither measure establishes that an idle-looking pin is safe to
  drive or that the host can restore a pin after a link failure.

The digit pad's wiring is still unresolved. The next step is a powered-off
continuity trace from the pad to the SoC pins, or hardware facts extracted by a
spec writer from the stock image. Do not drive the excluded pins again.
