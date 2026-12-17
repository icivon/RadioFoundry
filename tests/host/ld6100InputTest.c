// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// LD6100 direct-key scan: pad levels to bits, without the SoC.
#include <stdio.h>
#include "../../boards/ld6100/input_ld6100.h"

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

int main(void)
{
	uint32_t idle = ld6100_scan_from_pads(true, true, true);
	uint32_t ptt1 = ld6100_scan_from_pads(false, true, true);
	uint32_t ptt2 = ld6100_scan_from_pads(true, false, true);
	uint32_t both = ld6100_scan_from_pads(false, false, true);
	uint32_t sk1 = ld6100_scan_from_pads(true, true, false);
	uint32_t chord = ld6100_scan_from_pads(false, true, false);

	CHECK(idle == 0);
	CHECK(ptt1 == ((1u << KEY_PTT) | (1u << KEY_PTT1)));
	CHECK(ptt2 == ((1u << KEY_PTT) | (1u << KEY_PTT2)));
	CHECK(both == ((1u << KEY_PTT) | (1u << KEY_PTT1) | (1u << KEY_PTT2)));
	CHECK((both & (1u << KEY_PTT)) != 0);
	CHECK(sk1 == (1u << KEY_SK1));
	CHECK((sk1 & (1u << KEY_PTT)) == 0);
	CHECK(chord == ((1u << KEY_PTT) | (1u << KEY_PTT1) | (1u << KEY_SK1)));
	CHECK(KEY_COUNT == 4);
	if (failures == 0) {
		printf("ld6100InputTest PASSED\n");
	}
	return failures != 0;
}
