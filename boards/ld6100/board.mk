# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The RadioFoundry Authors
# LD6100 (handheld): HR_C7000 SoC (C-SKY CK803S + DMR modem) + an FD6818 RF chip, per the owner's teardown
# (docs/spec/hardware-ld6100.md). Bring-up skeleton: the display path is written but untested on the FPC; PTT1, PTT2
# and SK1 are direct GPIO inputs; the digit pad, PA/LNA wiring and flash roles are not measured yet, so the first
# image is receive-only with transmit disabled. The FD6818 bus and RF enable come from the stock image (2.5). The owner
# verified a factory backup and restore and authorised test flashing through the boot ROM stub (see board.toml
# [flash.stub]).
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
BOARD_DIRS := boards/ld6100 drivers/modem/hrc7000 drivers/rf/rfbus drivers/rf/fd6818 drivers/rf/subaudio drivers/flash/spi_nor drivers/display/st7735
# 160x128 ST7735-class color panel on a GPIOC bit-bang (display_ld6100.c; hardware-ld6100.md 3.2). The core draws
# 16 colors into a 4 bpp frame buffer: 80 bytes/row x 128 rows = 10,240 B, a quarter of the 40,960 B an RGB565
# frame would take. The panel's pins, init commands and orientation come from the stock image and are untested on
# the radio's FPC; the geometry, offsets and controller family are the facts extracted there.
MCU_DEFS   += -DGFX_INDEXED=1 -DGFX_FB_BYTES=10240u -DGFX_MAX_ROWS=128u
