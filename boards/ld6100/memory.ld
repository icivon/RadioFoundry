/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 The RadioFoundry Authors */
/* LD6100, HR_C7000 (CK803S), application behind the factory IAP loader (docs/spec/hardware-ld6100.md 2.2).
 *
 * COMPILE-ONLY PLACEHOLDER: none of the addresses below is verified on the radio. The layout follows the one the
 * factory IAP tool's write profile names for this radio (0x0300C000, hardware-ld6100.md 2.2) and the other HR_C7000
 * radios' slot boundary, which the supplied stock image's size fits below (hardware-ld6100.md 2.1). The program flash
 * is assumed to be the 2 MiB 25Q16; which chip is the program flash, the erase geometry and the protected ranges are
 * unverified, and the image must not be flashed until they are measured.
 *
 * Program flash (XIP): the IAP loader 0x03000000..0x0300C000 (never written), the application from 0x0300C000
 * (board.mk APP_BASE), the codec slot 0x030E8000..0x03100000 (placeholder).
 *
 * SRAM and modem SRAM: the platform's layout with the codec windows of the other HR_C7000 radios (placeholder).
 *
 * The stock image's font, icon and resource pointers point at a 0x0100_0000 segment outside the image
 * (hardware-ld6100.md 2.3): the panel's fonts and icons live in a second storage bank, presumably the 16 MiB SPI
 * flash. Which chip is which is still unverified. */

__codec_slot = 0x030E8000;
__codec_slot_end = 0x03100000;
/* The codec window (platform/hrc7000/codec_slot.h: the slot's code runs at its start; the size is the largest code
 * among the board's codec maps; tools/boards.py reads these symbols for the codec tools) and the modem SRAM table
 * window. Placeholder values, the other HR_C7000 radios' */
__codec_run_lo = 0x00043A00;
__codec_run_hi = 0x00058000;
__codec_tab_lo = 0x18000E48;
__codec_tab_hi = 0x18003E38;
/* RadioFoundry's part of the modem SRAM (common.ld MODEM_BSS: the cold state, RFOUNDRY_COLD_RAM). Placeholder values */
__modem_bss_lo = 0x18004F90;
__modem_bss_hi = 0x18007EF0;

MEMORY
{
	FLASH  (rx)  : ORIGIN = __app_start, LENGTH = __codec_slot - __app_start
	RAM    (rwx) : ORIGIN = 0x00010000, LENGTH = __codec_run_lo - 0x00010000	/* up to the codec window */
	MODEM_BSS (rw) : ORIGIN = __modem_bss_lo, LENGTH = __modem_bss_hi - __modem_bss_lo
}

INCLUDE common.ld
