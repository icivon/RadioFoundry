// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Compile-only bring-up power (docs/spec/hardware-ld6100.md 4.1): the power latch, the power switch, the battery
// sensing and the LEDs aren't measured, so nothing is driven. latch() does nothing, switch_on() always says the radio
// stays on (nothing may power it off before the soft-power wiring is known), and the battery reads 0 with no warning
// levels set (board.c). The ADC controller is initialized here so the debug link's raw ADC view can convert; its
// channel-to-signal mapping is still unmeasured.
#include "ld6100.h"
#include "platform.h"

static void init(void)
{
	hrc_adc_init();
}

static void latch(bool on)
{
	(void)on;	// the power latch's pin isn't measured yet
}

static uint16_t battery_mv(void)
{
	return 0;	// the battery divider isn't measured yet
}

static uint8_t battery_pct(void)
{
	return 0;
}

static int8_t volume(void)
{
	return -1;	// no volume knob is read
}

static bool switch_on(void)
{
	return true;	// nothing may power the radio off yet (above)
}

static void led(uint8_t which, bool on)
{
	(void)which;
	(void)on;	// the LED pins aren't measured yet
}

const hal_power_t ld6100_power = {
	.init = init,
	.latch = latch,
	.battery_mv = battery_mv,
	.battery_pct = battery_pct,
	.volume = volume,
	.switch_on = switch_on,
	.led = led,
};
