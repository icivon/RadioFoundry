// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Compile-only bring-up input (docs/spec/hardware-ld6100.md 3.1): the radio has a 12-key digit pad and function
// keys (hardware-ld6100.md 2.3), but their matrix or GPIO wiring isn't measured, so the scan finds no key and the
// board's key map is empty (board.c). The stock build reports keys as plain integers on its debug output, so the
// number-to-key table is readable once the debug UART is up. The scanner itself arrives with the measured wiring,
// on the keymatrix driver or direct GPIO as the radio turns out
#include "ld6100.h"

static void init(void)
{
}

// Called every 10 ms: no key bit is known, so nothing is ever held
static uint32_t scan(void)
{
	return 0;
}

const hal_input_t ld6100_input = {
	.init = init,
	.scan = scan,
};
