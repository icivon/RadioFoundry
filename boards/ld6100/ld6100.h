// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Internal interfaces between the LD6100 board files
#ifndef LD6100_H
#define LD6100_H

#include <stdint.h>
#include <stdbool.h>
#include "board.h"
#include "hal_flash.h"

// The bring-up placeholder interfaces (no hardware is driven: docs/spec/hardware-ld6100.md 4)
extern const hal_display_t ld6100_display;
extern const hal_input_t ld6100_input;
extern const hal_radio_t ld6100_radio;
extern const hal_power_t ld6100_power;
extern hal_flash_t ld6100_flash;

// The keys the radio has (it is a handheld): the PTT is owner-reported, the rest is unmeasured
// (docs/spec/hardware-ld6100.md 3.1), so no other key has a name yet. The key scan finds no key (input_ld6100.c) and
// the board has no key map (board.c): nothing drives any of them. Each measured key takes its name here, before
// KEY_COUNT, and its bit in the scan
enum { KEY_PTT, KEY_COUNT };

#endif
