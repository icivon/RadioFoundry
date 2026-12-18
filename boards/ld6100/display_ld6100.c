// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// LD6100 display: a 160x128 color TFT whose controller matches the ST7735-class type-0 init table
// (drivers/display/st7735), read from the stock image's display path (docs/spec/hardware-ld6100.md 3.2). The stock
// image bit-bangs a 3-wire serial bus on GPIOC: SCL PTC4, SDA PTC5, D/C PTC6, CS PTC3 and reset PTC2, MSB first,
// data latched on the clock's rising edge, D/C low for a command and high for data. The panel shows content; the FPC
// pinout is still unmeasured, so identity, RGB order and the one differing E0 gamma byte stay a visual check. MADCTL
// 0xA0 from the stock image is type 0's default, and the panel is driven as 160 columns x 128 rows. The core draws 16
// colors into a 4 bpp frame buffer; st7735 expands each row to RGB565 through the palette. The stock image clears
// 160*128 pixels on init and uses
// COLMOD 0x05 (16 bpp) and ST7735-class frame, power and gamma registers; the shared type-0 table is close enough to
// initialize it, but one gamma byte differs, so color needs a visual check on the FPC.
#include "ld6100.h"
#include "config.h"
#include "display_ld6100.h"
#include "platform.h"
#include "hal_time.h"
#include "display/st7735/st7735.h"

#define LCD_W			160u
#define LCD_H			128u

static bool ready;

// One byte on the 3-wire bus. The stock image writes GPIOC's data register whole with interrupts masked: SDA is
// set while SCL is low, then SCL is raised to latch the bit, then lowered for the next. PTC6 carries D/C for the
// whole byte; PTC3 (CS) is held by begin/end. Other bits of GPIOC are left as they are.
static void put_byte(uint8_t v, bool data)
{
	uint32_t writes[LD6100_LCD_MAX_WRITES];
	uint32_t s = hrc_irq_save();
	uint32_t n = ld6100_lcd_byte_writes(v, data, REG32(GPIOC_BASE + GPIO_DR), writes);

	for (uint32_t i = 0; i < n; i++) {
		REG32(GPIOC_BASE + GPIO_DR) = writes[i];
		hrc_barrier();
	}
	hrc_irq_restore(s);
}

static void bus_begin(void)
{
	hrc_pin_write(PIN_LCD_CS, false);
}

static void bus_end(void)
{
	hrc_pin_write(PIN_LCD_CS, true);
}

static void bus_cmd(uint8_t c)
{
	put_byte(c, false);
}

static void bus_data(const uint8_t *d, uint32_t n)
{
	for (uint32_t i = 0; i < n; i++) {
		put_byte(d[i], true);
	}
}

static void bus_pixels(const uint16_t *px, uint32_t n, bool swap_rb)
{
	for (uint32_t i = 0; i < n; i++) {
		uint16_t v = px[i];
		if (swap_rb) {
			v = (uint16_t)((v & 0x07E0u) | (v >> 11) | (v << 11));
		}
		put_byte((uint8_t)(v >> 8), true);
		put_byte((uint8_t)v, true);
	}
}

static void bus_reset(bool level)
{
	hrc_pin_write(PIN_LCD_RESET, level);
}

static const st7735_bus_t bus = {
	.begin = bus_begin,
	.end = bus_end,
	.cmd = bus_cmd,
	.data = bus_data,
	.pixels = bus_pixels,
	.reset = bus_reset,
	.delay_ms = hal_delay_ms,
};

// MADCTL 0xA0 is type 0's default (Y flip, row/column exchange, RGB order) and matches the stock image. The
// offsets are zero: the stock image addresses the panel from (0,0) and clears the full 160 x 128 window.
static const st7735_t panel = {
	.bus = &bus,
	.type = 0,
	.width = LCD_W,
	.height = LCD_H,
};

static void set_backlight(uint8_t percent)
{
	// The stock image uses PWM0: configuration 0x328, period 200, output on PTA15 through IO_DIPLEX0 bit 17.
	// That is exactly the platform's default hrc_backlight() channel (platform/hrc7000/backlight.c).
	hrc_backlight(percent);
}

static void init(void)
{
	hrc_pin_out(PIN_LCD_CS, true);
	hrc_pin_out(PIN_LCD_RESET, true);
	hrc_pin_out(PIN_LCD_SCL, false);
	hrc_pin_out(PIN_LCD_SDA, true);
	hrc_pin_out(PIN_LCD_DC, false);
	st7735_init(&panel);
	ready = true;
}

static void flush_indexed(const void *fb, const uint16_t *palette, uint16_t y0, uint16_t y1)
{
	if (ready && fb != NULL && palette != NULL) {
		st7735_write_rows_indexed(&panel, (const uint8_t *)fb, palette, y0, y1);
	}
}

const hal_display_t ld6100_display = {
	.width = LCD_W,
	.height = LCD_H,
	.bpp = 4,
	.init = init,
	.flush_indexed = flush_indexed,
	.set_backlight = set_backlight,
};
