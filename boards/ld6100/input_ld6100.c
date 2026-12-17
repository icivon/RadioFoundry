// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Direct GPIO keys measured on the radio (6100/gpio-key-watch-3.json, docs/spec/hardware-ld6100.md 3.1).
// PTT1 is PTB7, PTT2 is PTC19, SK1 is PTC20: idle high, pressed low. The two PTT pads OR into KEY_PTT so
// releasing one while the other is held does not send a PTT up. The 12-key digit pad still produces no
// GPIO_EXT high-to-low without driven scan lines, so it is not in this scan.
#include "ld6100.h"
#include "pins.h"
#include "platform.h"

static uint32_t last_raw, stable;

static void init(void)
{
	hrc_pin_in(PIN_PTT1);
	hrc_pin_in(PIN_PTT2);
	hrc_pin_in(PIN_SK1);
}

// Called every 10 ms: a change is reported once two scans in a row agree
static uint32_t scan(void)
{
	uint32_t raw = ld6100_scan_from_pads(hrc_pin_read(PIN_PTT1), hrc_pin_read(PIN_PTT2),
					     hrc_pin_read(PIN_SK1));

	if (raw == last_raw) {
		stable = raw;
	}
	last_raw = raw;
	return stable;
}

const hal_input_t ld6100_input = {
	.init = init,
	.scan = scan,
};
