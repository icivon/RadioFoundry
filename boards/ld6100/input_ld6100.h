// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Direct GPIO scan for the three measured LD6100 keys (docs/spec/hardware-ld6100.md 3.1).
// Kept separate from the pin reads so a host test can feed pad levels without the SoC.
#ifndef LD6100_INPUT_H
#define LD6100_INPUT_H

#include <stdint.h>
#include <stdbool.h>

// Physical bits in the scan mask. KEY_PTT is the OR of KEY_PTT1 and KEY_PTT2.
enum { KEY_PTT, KEY_PTT1, KEY_PTT2, KEY_SK1, KEY_COUNT };

// Pad levels: true = high. Idle is high; a press is low (gpio-key-watch-3.json).
static inline uint32_t ld6100_scan_from_pads(bool ptt1_high, bool ptt2_high, bool sk1_high)
{
	uint32_t raw = 0;

	if (!ptt1_high) {
		raw |= 1u << KEY_PTT1;
	}
	if (!ptt2_high) {
		raw |= 1u << KEY_PTT2;
	}
	if (!sk1_high) {
		raw |= 1u << KEY_SK1;
	}
	if (raw & ((1u << KEY_PTT1) | (1u << KEY_PTT2))) {
		raw |= 1u << KEY_PTT;
	}
	return raw;
}

#endif
