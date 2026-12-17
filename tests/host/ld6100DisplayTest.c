// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// LD6100 display glue: the GPIOC byte sequence the board driver uses, without the hardware.
#include <stdio.h>
#include "../../boards/ld6100/display_ld6100.h"

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

static void run_byte(uint8_t v, bool data)
{
	const uint32_t scl = 1u << (PIN_LCD_SCL & 31u);
	const uint32_t sda = 1u << (PIN_LCD_SDA & 31u);
	const uint32_t dc = 1u << (PIN_LCD_DC & 31u);
	const uint32_t bus_mask = scl | sda | dc;
	const uint32_t other = (1u << 0) | (1u << 7) | (1u << 31);
	const uint32_t base = other | scl | sda;	// the bus lines start high, so the driver must clear them
	uint32_t out[LD6100_LCD_MAX_WRITES];

	uint32_t n = ld6100_lcd_byte_writes(v, data, base, out);
	CHECK(n == LD6100_LCD_MAX_WRITES);
	for (uint32_t i = 0; i < 8u; i++) {
		uint32_t low = out[i * 3u];
		uint32_t rise = out[i * 3u + 1u];
		uint32_t fall = out[i * 3u + 2u];
		bool expected = (v & (0x80u >> i)) != 0;

		CHECK((low & scl) == 0);
		CHECK(((low & sda) != 0) == expected);
		CHECK((rise & scl) != 0);
		CHECK(((rise & sda) != 0) == expected);
		CHECK((fall & scl) == 0);
		CHECK(((fall & sda) != 0) == expected);
		CHECK(((low & dc) != 0) == data);
		CHECK(((rise & dc) != 0) == data);
		CHECK(((fall & dc) != 0) == data);
	}
	CHECK((out[24] & bus_mask) == 0);
	CHECK((out[24] & ~bus_mask) == other);
	for (uint32_t i = 0; i < n; i++) {
		CHECK((out[i] & ~bus_mask) == other);
	}
}

int main(void)
{
	run_byte(0xA5, false);
	run_byte(0xA5, true);
	run_byte(0x00, true);
	run_byte(0xFF, false);
	if (failures == 0) {
		printf("ld6100DisplayTest PASSED\n");
	}
	return failures != 0;
}
