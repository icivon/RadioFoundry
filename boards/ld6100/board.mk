# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The RadioFoundry Authors
# LD6100 (handheld): HR_C7000 SoC (C-SKY CK803S + DMR modem) + an FD6818 RF chip, per the owner's teardown
# (docs/spec/hardware-ld6100.md). Compile-only bring-up skeleton: the display controller, the keypad wiring, the RF
# profile and the flash roles are not measured yet, so this builds but must not be flashed. The PC link is assumed to
# be the programming cable's UART0, as on the DM-32 the interface is reported to match (platform/hrc7000/uart.c)
PLATFORM   := hrc7000
# The factory IAP tool writes the application at 0x0300C000 (hardware-ld6100.md 2.2), the same address the other
# HR_C7000 radios' images start at. Unverified: no image has been written to the radio
APP_BASE   := 0x0300C000
# 2 MB program flash assumed (the 25Q16 of the two flash packages; hardware-ld6100.md): the debug link's READ_MEM
# window over it (platform/hrc7000/mem_window.h). Which chip is the program flash is unverified
MCU_DEFS   := -DHRC_XIP_FLASH_SIZE=0x200000u
# Where the flash map (board.c) puts the flash image: built in for the DMR ID database's areas. Placeholder, the
# board's data flash and its layout are unverified
MCU_DEFS   += -DCODEPLUG_OPENFW_EEPROM_BASE=0u -DCODEPLUG_OPENFW_FLASH_BASE=0x20000u
BOARD_DIRS := boards/ld6100 drivers/modem/hrc7000
# No display driver yet: the core draws into a 128x64 1 bpp frame buffer (display_ld6100.c), read only by the debug
# link, like the RT10's
MCU_DEFS   += -DGFX_FB_BYTES=1024u -DGFX_MAX_ROWS=64u
