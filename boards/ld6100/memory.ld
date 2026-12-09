/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 The RadioFoundry Authors */
/* LD6100, HR_C7000 (CK803S), application behind the factory IAP loader (docs/spec/hardware-ld6100.md 2.2).
 *
 * MEASURED (2026-12-09, hardware-ld6100.md 1.3): the program flash is a 2 MiB SPI NOR (JEDEC C8 40 15), mapped
 * 1:1 at 0x0300_0000. The boot ROM's flag sector at 0 names 0x0300_1000 and the stock application sits at flash
 * offset 0xC000, which is 0x0300_C000 — the address the IAPTool profile writes and this board's APP_BASE. Main
 * SRAM answers to 0x0005_7FFF and the system SRAM to 0x1800_7FFF, the platform's documented sizes.
 *
 * PLACEHOLDER: the codec slot and the codec's SRAM windows are copied from the other HR_C7000 radios; the
 * LD6100's codec location is unknown, and 0x0100_0000 (where the stock image's resource pointers point) does not
 * answer in the boot ROM state. The image must not be flashed until the codec and the write path are verified.
 *
 * Program flash (XIP): the flag and first block 0x0300_0000..0x0300_C000 (never written), the application from
 * 0x0300_C000 (board.mk APP_BASE), the codec slot 0x030E_8000..0x0310_0000 (placeholder). */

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
