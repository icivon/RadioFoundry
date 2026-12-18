// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// LD6100 RF helpers: GPIO bank of the RF enable, receive bands, and the TX refuse (docs/spec/hardware-ld6100.md 2.5).
#include <stdio.h>
#include "rf_ld6100.h"

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

int main(void)
{
	CHECK(PIN_RF_EN == 0x39);
	CHECK(PIN_FD_CS == 0x3A);
	CHECK(ld6100_gpio_bank(PIN_RF_EN) == LD6100_GPIO_B);
	CHECK(ld6100_gpio_bank(PIN_FD_CS) == LD6100_GPIO_B);
	CHECK(ld6100_gpio_bank(PIN_FD_CLK) == LD6100_GPIO_A);
	CHECK(ld6100_gpio_bank(PIN_FD_DATA) == LD6100_GPIO_A);
	CHECK(ld6100_gpio_bank(PIN_LCD_CS) == LD6100_GPIO_C);
	CHECK((PIN_RF_EN & 31u) == 25u);
	CHECK(ld6100_gpio_bank(PIN_RF_EN) != LD6100_GPIO_C);

	CHECK(ld6100_in_rx_band(145000000u));
	CHECK(ld6100_in_rx_band(LD6100_BAND_VHF_LO));
	CHECK(ld6100_in_rx_band(LD6100_BAND_VHF_HI));
	CHECK(ld6100_in_rx_band(430000000u));
	CHECK(ld6100_in_rx_band(LD6100_BAND_UHF_LO));
	CHECK(ld6100_in_rx_band(LD6100_BAND_UHF_HI));
	CHECK(!ld6100_in_rx_band(135999999u));
	CHECK(!ld6100_in_rx_band(174000001u));
	CHECK(!ld6100_in_rx_band(399999999u));
	CHECK(!ld6100_in_rx_band(480000001u));
	CHECK(!ld6100_in_rx_band(20000000u));

	CHECK(!ld6100_tx_allowed(145000000u));
	CHECK(!ld6100_tx_allowed(430000000u));
	CHECK(!ld6100_tx_allowed(0u));

	if (failures == 0) {
		printf("ld6100RfTest PASSED\n");
	}
	return failures != 0;
}
