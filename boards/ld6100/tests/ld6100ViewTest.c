// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// LD6100 debug link board.* view lines: raw ADC keys, with the ADC conversion faked.
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <stdint.h>

#include "platform.h"
#include "../ld6100.h"

static uint16_t adc_values[8];
static unsigned adc_calls;

static bool adc_complete = true;

bool hrc_adc_try_read(uint8_t ch, uint16_t *raw)
{
	assert(ch < 8);
	adc_calls++;
	if (!adc_complete) {
		return false;
	}
	*raw = adc_values[ch];
	return true;
}

int main(void)
{
	char buf[80];
	static const char *const keys[] = {
		"adc.0=100", "adc.1=201", "adc.2=302", "adc.3=403",
		"adc.4=504", "adc.5=605", "adc.6=706", "adc.7=807",
	};
	for (uint8_t ch = 0; ch < 8; ch++) {
		adc_values[ch] = (uint16_t)(100u + ch * 101u);
	}
	for (uint8_t i = 0; i < 8; i++) {
		memset(buf, 0, sizeof(buf));
		assert(ld6100_view_line(i, buf, sizeof(buf)));
		if (strcmp(buf, keys[i]) != 0) {
			printf("FAIL line %u: got '%s', want '%s'\n", (unsigned)i, buf, keys[i]);
			return 1;
		}
	}
	assert(adc_calls == 8);
	assert(!ld6100_view_line(8, buf, sizeof(buf)));
	assert(!ld6100_view_line(255, buf, sizeof(buf)));
	assert(adc_calls == 8);	// no conversion past the last channel

	adc_values[0] = 0;
	assert(ld6100_view_line(0, buf, sizeof(buf)));
	assert(strcmp(buf, "adc.0=0") == 0);
	adc_complete = false;
	assert(ld6100_view_line(0, buf, sizeof(buf)));
	assert(strcmp(buf, "adc.0=timeout") == 0);
	assert(adc_calls == 10);

	printf("ld6100ViewTest PASSED\n");
	return 0;
}
