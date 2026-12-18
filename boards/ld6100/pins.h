// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// LD6100 pin assignments. The data flash select and the three direct keys are measured on the radio; the display
// and FD6818 pins come from the stock image (docs/spec/hardware-ld6100.md 1.3, 2.5, 3.2). Digit-pad, PA/LNA, power
// latch and LED pins arrive here when their wiring is measured. The bring-up image is receive-only with transmit
// disabled (docs/spec/hardware-ld6100.md 4).
#ifndef PINS_H
#define PINS_H

// Data flash select, low = selected. The boot ROM's stub selected GPIOA18 to read this chip (JEDEC C8 40 18),
// and the idle GPIOA data register read back 0x00040000, bit 18 set. Both observations are on the radio
// (docs/spec/hardware-ld6100.md 1.3). The SPI bus is the platform's SPI0: the stub used it without a board
// profile and the chip answered. board_early_init clears IO_DIPLEX1 bits 8:3 so those pads are SPI0 again
// after clock init; CS stays this GPIO.
#define PIN_FLASH_CS		0x12

// Display: ST7735-class panel on a software 3-wire bus on GPIOC (read from the stock image, not measured with a
// probe). Global pin numbers: bits 2..6 of bank C. CS is active low; reset is active low. The stock image drives
// reset low for 2 ms at start, SCL idle low and SDA idle high, and keeps CS low across a window or command table.
#define PIN_LCD_RESET		0x42	// PTC2 / global pin 66: panel reset, low = in reset
#define PIN_LCD_CS		0x43	// PTC3 / global pin 67: chip select, low = selected
#define PIN_LCD_SCL		0x44	// PTC4 / global pin 68: serial clock
#define PIN_LCD_SDA		0x45	// PTC5 / global pin 69: serial data
#define PIN_LCD_DC		0x46	// PTC6 / global pin 70: command (low) / data (high)

// FD6818 register bus and RF front-end enable, from the local stock image (hardware-ld6100.md 2.5). HR_C7000 global
// pins are 0-31 PTA, 32-63 PTB, 64-95 PTC. The stock image leaves CS, CLK and DATA high; RadioFoundry uses the shared
// rfbus_3w idle (CS high, clock low). Pin 57 is held low until the receiver is tuned above 20 MHz. That pin's
// component is not identified, so treat it as an RF enable and verify the polarity before TX.
#define PIN_FD_CS		0x3A	// PTB26 / global pin 58: FD6818 chip select, low = selected
#define PIN_FD_CLK		0x07	// PTA7 / global pin 7: FD6818 serial clock
#define PIN_FD_DATA		0x08	// PTA8 / global pin 8: FD6818 bidirectional data
#define PIN_RF_EN		0x39	// PTB25 / global pin 57: stock-image RF enable, high when tuned

// Direct keys, idle high, pressed low. One labelled high-to-low each in 6100/gpio-key-watch-3.json
// (docs/spec/hardware-ld6100.md 3.1). Do not treat PTA15, PTA18 or PTC2-6 as key lines.
#define PIN_PTT1		0x27	// PTB7 / global pin 39
#define PIN_PTT2		0x53	// PTC19 / global pin 83
#define PIN_SK1			0x54	// PTC20 / global pin 84

#endif
