# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The RadioFoundry Authors
# LD6100 (handheld): HR_C7000 SoC (C-SKY CK803S + DMR modem) + an FD6818 RF chip, per the owner's teardown
# (docs/spec/hardware-ld6100.md). Bring-up skeleton: the display controller, the keypad wiring, the RF profile and
# the flash roles are not measured yet, so the first image is receive-only with transmit disabled. The owner verified
# a factory backup and restore and authorised test flashing through the boot ROM stub (see board.toml [flash.stub]).
# The PC link is assumed to be the programming cable's UART0; the cable's interface is reported to match another
# radio's, which the report alone does not prove (platform/hrc7000/uart.c)
PLATFORM   := hrc7000
# The factory IAP tool writes the application at 0x0300C000 (hardware-ld6100.md 2.2), the same address the other
# HR_C7000 radios' images start at. Unverified: no image has been written to the radio
APP_BASE   := 0x0300C000
# 2 MB program flash assumed (the 25Q16 of the two flash packages; hardware-ld6100.md): the debug link's READ_MEM
# window over it (platform/hrc7000/mem_window.h). Which chip is the program flash is unverified
MCU_DEFS   := -DHRC_XIP_FLASH_SIZE=0x200000u
# Where the flash map (flash_ld6100.c) puts the codeplug images, built in for the tools that have no map. Both
# areas are in the data flash's erased tail; the stock records and ID database stay below the write floor
MCU_DEFS   += -DCODEPLUG_OPENFW_EEPROM_BASE=0x910000u -DCODEPLUG_OPENFW_FLASH_BASE=0x930000u
BOARD_DIRS := boards/ld6100 drivers/modem/hrc7000 drivers/flash/spi_nor
# No display driver yet: the panel is a color TFT driven RGB565, 128x160 portrait-native (hardware-ld6100.md 2.3),
# but its controller is unidentified, so nothing is driven. The core draws into a 128x64 1 bpp placeholder frame
# buffer (display_ld6100.c), read only by the debug link, the way a board without a working panel does. The panel's
# own frame buffer is 40,960 B at that geometry, which the board's RAM placeholder (memory.ld) has room for once the
# geometry is measured
MCU_DEFS   += -DGFX_FB_BYTES=1024u -DGFX_MAX_ROWS=64u
