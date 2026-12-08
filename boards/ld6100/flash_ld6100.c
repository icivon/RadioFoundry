// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Compile-only bring-up data flash (docs/spec/hardware-ld6100.md): the radio carries two SPI flash packages
// (25Q128, 25Q16) whose roles, buses and chip-selects are not established, so no flash is driven. The driver offers
// nothing (init fails, size 0): the core's storage runs from RAM only, and the open-firmware CPS is refused the
// areas. The map is the build's placeholder (board.mk CODEPLUG_OPENFW_*): the EEPROM image at 0 and no flash image
// behind it, until the radio's data flash is measured
#include "ld6100.h"

static const hal_flash_map_t flash_map = {
	.openfw_eeprom = 0u,
	.openfw_flash = 0x20000u,
	.openfw_end = 0x20000u,		// no flash image area yet: the data flash's layout is unverified
};

static bool init(void)
{
	return false;			// nothing is probed: the flash wiring isn't measured yet
}

static bool read(uint32_t addr, void *buf, uint32_t len)
{
	(void)addr;
	(void)buf;
	(void)len;
	return false;
}

static bool write(uint32_t addr, const void *buf, uint32_t len)
{
	(void)addr;
	(void)buf;
	(void)len;
	return false;
}

static bool erase(uint32_t addr)
{
	(void)addr;
	return false;
}

hal_flash_t ld6100_flash = {
	.init = init,
	.size = 0,			// set by init on boards that probe it; stays 0: no flash
	.erase_size = 0,
	.read = read,
	.write = write,
	.erase = erase,
	.map = &flash_map,
};
