// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Pure GPIOC bit sequencing for the LD6100's software 3-wire panel bus (docs/spec/hardware-ld6100.md 3.2). Kept
// separate from the hardware writes so a host test can check the byte order and that unrelated port bits survive.
#ifndef LD6100_DISPLAY_H
#define LD6100_DISPLAY_H

#include <stdint.h>
#include <stdbool.h>
#include "pins.h"

// SDA is set while SCL is low, then SCL is raised and lowered; the final write returns the bus to its idle levels.
#define LD6100_LCD_MAX_WRITES	25u	// 8 bits x 3 writes, plus the idle write

static inline uint32_t ld6100_lcd_byte_writes(uint8_t v, bool data, uint32_t base, uint32_t *out)
{
	const uint32_t scl = 1u << (PIN_LCD_SCL & 31u);
	const uint32_t sda = 1u << (PIN_LCD_SDA & 31u);
	const uint32_t dc = 1u << (PIN_LCD_DC & 31u);
	const uint32_t bus_mask = scl | sda | dc;
	uint32_t idle = base & ~bus_mask;
	uint32_t n = 0;

	if (data) {
		idle |= dc;
	}
	for (uint32_t bit = 0x80u; bit != 0; bit >>= 1) {
		uint32_t low = idle | ((v & bit) ? sda : 0u);
		out[n++] = low;
		out[n++] = low | scl;
		out[n++] = low;
	}
	out[n++] = base & ~bus_mask;
	return n;
}

#endif
