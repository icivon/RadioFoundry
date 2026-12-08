// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Compile-only bring-up display (docs/spec/hardware-ld6100.md 3.2): the panel is a color TFT driven RGB565,
// 128x160 portrait-native (hardware-ld6100.md 2.3), but its controller is unidentified, so nothing is driven. The core
// draws its screens into a 128x64 1 bpp frame buffer (board.mk), which the debug link's screen capture reads; nothing
// is shown. The panel's own frame buffer at that geometry is 40,960 B, so this placeholder is not a panel class: the
// width, height and bpp here become the measured geometry (and the frame buffer its size) once the controller is
// identified
#include "ld6100.h"

static void init(void)
{
}

static void flush(const void *fb, uint16_t y0, uint16_t y1)
{
	(void)fb;
	(void)y0;
	(void)y1;
}

static void set_backlight(uint8_t percent)
{
	(void)percent;
}

const hal_display_t ld6100_display = {
	.width = 128,
	.height = 64,
	.bpp = 1,
	.init = init,
	.flush = flush,
	.set_backlight = set_backlight,
};
