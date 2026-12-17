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
// (docs/spec/hardware-ld6100.md 3.2); radio and power remain bring-up placeholders (section 4).
// Three direct keys are measured (input_ld6100.h); the digit pad is not.
#include "input_ld6100.h"
extern const hal_display_t ld6100_display;
extern const hal_input_t ld6100_input;
extern const hal_radio_t ld6100_radio;
extern const hal_power_t ld6100_power;
// The data flash's board configuration (flash_ld6100.c), applied in board_init before hrc_flash_spi0.init
void ld6100_flash_setup(void);

#endif
