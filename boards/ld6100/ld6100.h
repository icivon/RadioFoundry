// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Internal interfaces between the LD6100 board files
#ifndef LD6100_H
#define LD6100_H

#include <stdint.h>
#include <stdbool.h>
#include "board.h"
#include "hal_flash.h"

// Board interfaces. The display drives the stock-image GPIOC path but is untested on the FPC
// (docs/spec/hardware-ld6100.md 3.2); input, radio and power remain bring-up placeholders (section 4).
extern const hal_display_t ld6100_display;
extern const hal_input_t ld6100_input;
extern const hal_radio_t ld6100_radio;
extern const hal_power_t ld6100_power;
// The data flash's board configuration (flash_ld6100.c), applied in board_init before hrc_flash_spi0.init
void ld6100_flash_setup(void);

// The keys the radio has (it is a handheld): the stock build has a 12-key digit pad (0-9, *, #), function keys and a
// double PTT, with a key lock that treats the keypad and the side/top keys as two groups (docs/spec/hardware-ld6100.md
// 2.3). The wiring is unmeasured, so no bit is assigned and only the PTT has a name: the key scan finds no key
// (input_ld6100.c) and the board has no key map (board.c), so nothing drives any of them. Each key takes its name here,
// before KEY_COUNT, when its physical bit is measured (docs/spec/hardware-ld6100.md 3.1)
enum { KEY_PTT, KEY_COUNT };

#endif
