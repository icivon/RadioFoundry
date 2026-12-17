<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->

# LD6100 keyboard scan results

**2026-12-17 — RadioFoundry, `radio/ld6100` at `df563fe1`**

The LD6100 keyboard driver is a placeholder. The input task polls every 10 ms, but the board scanner always returns zero and the board has no key map. No physical key can generate a UI action through this path. The shared input engine is already available.

This report covers the RadioFoundry source tree and existing hardware notes. The scan did not inspect the firmware binary again or access the radio. All line numbers refer to the revision above.

## Board implementation

| Source | Finding |
|---|---|
| [input_ld6100.c:10–23](../boards/ld6100/input_ld6100.c#L10-L23) | Initialization does nothing. `scan()` returns `0` regardless of key state. |
| [board.c:44–46](../boards/ld6100/board.c#L44-L46) | The board registers `ld6100_input`, but `keymap` is `NULL` and `keymap_len` is zero. |
| [ld6100.h:25](../boards/ld6100/ld6100.h#L25) | Only `KEY_PTT` is named. The declaration does not establish a physical pin. |
| [pins.h](../boards/ld6100/pins.h) | No keypad GPIO assignments are defined. |
| [config.mk:26](../boards/ld6100/config.mk#L26) | Settings, channel lists and other features that require keys are disabled. |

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

1. Record each physical key and trace the wiring with the radio powered off. Determine whether the keypad uses a matrix, direct inputs or a separate controller. Check both PTT buttons and side keys individually.
2. Confirm scan direction, polarity, pull-ups, settling time and shared lines before driving any GPIO. Record the mapping from physical key to electrical position, raw bit and logical action.
3. Define verified pins in `pins.h`, implement the scanner in `input_ld6100.c` and register the logical map in `board.c`. Reuse the shared decoder where applicable. Keep RF transmit disabled.
4. Run `keymatrixTest`, `inputTest` and `keyassignTest`. Add coverage for the measured layout, then check navigation with `uiFlowTest` at 160×128.
5. On an owner-authorized radio, compare `input.raw_keys` with each press and release. Verify that no unrelated bits change, no keys stick, both PTT buttons release cleanly and navigation works without disturbing the display or flash.

See the [keyboard verification plan](../docs/spec/hardware-ld6100.md#31-key-layout-and-count-test-and-adaptation-plan) and [bring-up checklist](../docs/testing/ld6100-bringup.md#3-display-written-keys-still-closed) for the outstanding hardware checks.
