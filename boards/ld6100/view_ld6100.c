// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// LD6100 debug link view keys (the `board` section, docs/spec/debuglink.md 3.7). ADC channel A..H raw counts, so a
// bench script can watch a key change the reading before the keypad's electrical map is known. The channel-to-key
// mapping is unmeasured; these are raw counts, not named signals.
#include "config.h"
#if CONFIG_DEBUGLINK	// the whole file
#include "ld6100.h"
#include "platform.h"
#include "debuglink/dl_fmt.h"

#define LD6100_ADC_CHANNELS 8u

bool ld6100_view_line(uint8_t i, char *buf, uint8_t len)
{
	if (i >= LD6100_ADC_CHANNELS) {
		return false;
	}
	// A live conversion, not the cached value: no other LD6100 code reads the ADC, so the cache would stay at zero.
	dl_fmt(buf, len, "adc.%u=%u", (unsigned)i, (unsigned)hrc_adc_read(i));
	return true;
}

#endif
