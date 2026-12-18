// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Internal interfaces between the LD6100 board files
#ifndef LD6100_H
#define LD6100_H

#include <stdint.h>
#include <stdbool.h>
#include "board.h"
#include "hal_flash.h"

// Board interfaces. The display drives the stock-image GPIOC path and shows content
// (docs/spec/hardware-ld6100.md 3.2); the FPC pinout is still unmeasured. The FD6818 bus and RF enable come from the
// same image (2.5); transmit stays blocked until the PA and LNA wiring is measured. Three direct keys are measured
// (input_ld6100.h); the digit pad is not.
#include "input_ld6100.h"
#include "rf_ld6100.h"
extern const hal_display_t ld6100_display;
extern const hal_input_t ld6100_input;
extern const hal_radio_t ld6100_radio;
extern const hal_power_t ld6100_power;
// The debug link's CHIP_REG for the FD6818 (board.chip_reg)
bool ld6100_chip_reg(uint8_t chip, uint8_t page, uint8_t reg, uint32_t *val, bool write);
// The debug link's board.* view keys (view_ld6100.c): raw ADC counts A..H
bool ld6100_view_line(uint8_t i, char *buf, uint8_t len);
// The data flash's board configuration (flash_ld6100.c), applied in board_init before hrc_flash_spi0.init
void ld6100_flash_setup(void);

#endif
