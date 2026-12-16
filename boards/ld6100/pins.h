// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// LD6100 pin assignments. Only the data flash's chip select is measured so far; every other pin arrives here,
// named as the other HR_C7000 boards name theirs, when its wiring is measured and written into the hardware page.
// The bring-up image is receive-only with transmit disabled (docs/spec/hardware-ld6100.md 4).
#ifndef PINS_H
#define PINS_H

// Data flash select, low = selected. The boot ROM's stub selected GPIOA18 to read this chip (JEDEC C8 40 18),
// and the idle GPIOA data register read back 0x00040000, bit 18 set. Both observations are on the radio
// (docs/spec/hardware-ld6100.md 1.3). The SPI bus and its IO mux are the platform's SPI0 defaults: the stub
// used them without a board profile and the chip answered.
#define PIN_FLASH_CS		0x12

#endif
