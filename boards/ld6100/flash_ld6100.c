// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// LD6100 data flash: the platform's SPI NOR driver on SPI0, with the chip select measured on the radio
// (GPIOA18, boards/ld6100/pins.h) and 4 KiB sectors from its SFDP table (docs/spec/hardware-ld6100.md 1.3).
// The stock configuration records (0x20000-0x93FFF) and the DMR ID database (0xA0000-0x8F2FFF) are read-only
// here: every area the core may write sits in the erased tail above 0x8F3000. board_early_init restores the
// SPI0 mux the boot ROM used. A 2026-12-17 image probed the chip (hw.flash=C84018) and stored settings in the
// 0x900000 ring (ld6100-bringup.md 2). If init's probe fails, hrc_flash_spi0.size stays 0 and nothing is stored.
#include "ld6100.h"
#include "pins.h"
#include "platform.h"

static const hal_flash_map_t flash_map = {
	.settings_addr = 0x900000u,
	.settings_size = 0x008000u,	// 8 sectors
	.journal_addr = 0x908000u,	// 2 sectors
	.openfw_eeprom = 0x910000u,
	.openfw_flash = 0x930000u,
	.openfw_end = 0xE00000u,
	.calibration_addr = 0,
	.calibration_size = 0,		// calibration is not located yet (hardware-ld6100.md 4.1)
	.native_addr = 0xE00000u,
	.native_size = 0x200000u,
};

static const hrc_flash_cfg_t flash_cfg = {
	.cs_pin = PIN_FLASH_CS,
	.write_floor = 0x900000u,	// the erased tail; never rewrite the stock records or the ID database
	.map = &flash_map,
};

void ld6100_flash_setup(void)
{
	hrc_flash_spi0_configure(&flash_cfg);
}
