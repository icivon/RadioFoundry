// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// LD6100 RF pin and band helpers, without the SoC. Host tests check the GPIO bank of the RF enable and that
// transmit stays refused (docs/spec/hardware-ld6100.md 2.5).
#ifndef LD6100_RF_H
#define LD6100_RF_H

#include <stdint.h>
#include <stdbool.h>
#include "pins.h"

// HR_C7000 global pins: 0-31 PTA, 32-63 PTB, 64-95 PTC (platform/hrc7000/platform.h, hrc_gpio_bank).
enum { LD6100_GPIO_A, LD6100_GPIO_B, LD6100_GPIO_C };

static inline uint8_t ld6100_gpio_bank(uint8_t pin)
{
	return pin < 32u ? LD6100_GPIO_A : pin < 64u ? LD6100_GPIO_B : LD6100_GPIO_C;
}

// Owner-reported amateur bands (hardware-ld6100.md); receive only until the front end is measured.
#define LD6100_BAND_VHF_LO	136000000u
#define LD6100_BAND_VHF_HI	174000000u
#define LD6100_BAND_UHF_LO	400000000u
#define LD6100_BAND_UHF_HI	480000000u

static inline bool ld6100_in_rx_band(uint32_t hz)
{
	return (hz >= LD6100_BAND_VHF_LO && hz <= LD6100_BAND_VHF_HI) ||
	       (hz >= LD6100_BAND_UHF_LO && hz <= LD6100_BAND_UHF_HI);
}

// Transmit stays off until PA, LNA, TX supply and drive pins are measured on an owner-authorized bench.
static inline bool ld6100_tx_allowed(uint32_t hz)
{
	(void)hz;
	return false;
}

#endif
