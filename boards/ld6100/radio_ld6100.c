// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Compile-only bring-up radio (docs/spec/hardware-ld6100.md 3): the RF chain is an FD6818 per the owner's teardown,
// but its variant, bus, wiring and register profile are unmeasured, so nothing is driven — the stub never tunes,
// never keys, and reports an empty channel. The core's tx = false band table (board.c) is what keeps the transmitter
// off. The packages beside the RF chain (a possible broadcast receiver, an amplifier) are unidentified too
// (docs/spec/hardware-ld6100.md 1, 3), so no audio route is set up either
#include "ld6100.h"

static void init(void)
{
}

static void set_mode(radio_mode_t mode)
{
	(void)mode;
}

static bool rx(uint32_t hz, radio_bw_t bw, const subtone_t *rx_tone)
{
	(void)hz;
	(void)bw;
	(void)rx_tone;
	return false;		// nothing is tuned: no receiver is set up yet
}

static bool tx(uint32_t hz, radio_bw_t bw, uint8_t power, const subtone_t *tx_tone)
{
	(void)hz;
	(void)bw;
	(void)power;
	(void)tx_tone;
	return false;		// no transmission is allowed (board.c: the bands carry tx = false)
}

static void tx_off(void)
{
}

static void status(radio_status_t *st)
{
	st->rssi_dbm = 0;
	st->noise = UINT8_MAX;	// the chip can't be heard: nothing reads it
	st->carrier = false;
	st->tone_ok = true;
}

static void audio(bool on)
{
	(void)on;
}

const hal_radio_t ld6100_radio = {
	.init = init,
	.set_mode = set_mode,
	.rx = rx,
	.tx = tx,
	.tx_off = tx_off,
	.status = status,
	.audio = audio,
};
