// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// LD6100 FD6818 radio. The bus pins and the default register set come from the local stock image
// (docs/spec/hardware-ld6100.md 2.5): its band table matches fd6818_band_words(), and its register writes match
// fd6818_variant_default. The front-end enable's component is not identified, so transmit stays blocked by
// ld6100_tx_allowed() and the board's tx = false band table until the PA and LNA wiring is measured on an
// owner-authorized bench.
#include "ld6100.h"
#include "config.h"
#include <pins.h>
#include "platform.h"
#include "hal_time.h"
#include "rf/rfbus/rfbus.h"
#include "rf/fd6818/fd6818.h"

#define RF_PROBE_HZ		145000000u
#define RF_LOCK_MS		20u

static fd6818_t fd;
static rfbus_3w_t fd_bus;
static radio_mode_t mode = RADIO_MODE_FM;
static uint32_t rx_hz;
static radio_bw_t rx_bw = RADIO_BW_12K5;
static subtone_t rx_tone;
static bool have_rx;

static void fd_cs(bool level) { hrc_pin_write(PIN_FD_CS, level); }
static void fd_clk(bool level) { hrc_pin_write(PIN_FD_CLK, level); }
static void fd_data_out(bool level) { hrc_pin_out(PIN_FD_DATA, level); }
static void fd_data_release(void) { hrc_pin_in(PIN_FD_DATA); }
static bool fd_data_in(void) { return hrc_pin_read(PIN_FD_DATA); }

static const rfbus_3w_pins_t fd_bus_pins = {
	.cs = fd_cs,
	.clk = fd_clk,
	.data_out = fd_data_out,
	.data_release = fd_data_release,
	.data_in = fd_data_in,
	.delay_us = hal_delay_us,
	.crit_enter = hrc_irq_save,
	.crit_exit = hrc_irq_restore,
	.delay_ms = hal_delay_ms,
	.fast = false,
};

static fd6818_tone_t fd_tone(uint8_t type)
{
	switch (type) {
	case TONE_CTCSS: return FD6818_TONE_CTCSS;
	case TONE_DCS: return FD6818_TONE_DCS;
	case TONE_DCS_INV: return FD6818_TONE_DCS_INV;
	default: return FD6818_TONE_NONE;
	}
}

static void rf_enable(bool on)
{
	hrc_pin_write(PIN_RF_EN, on);
}

static uint16_t fm_bw_reg(radio_bw_t bw)
{
	return bw == RADIO_BW_25K ? fd.variant->bw_fm_25k : fd.variant->bw_fm_12k5;
}

// Last rx() settings onto the chip. tx_off() uses this so a refused or ended TX still leaves the receiver on.
static void apply_rx(uint32_t hz, radio_bw_t bw, const subtone_t *tone)
{
	uint16_t width = mode == RADIO_MODE_FM ? fm_bw_reg(bw) : fd.variant->bw_dmr;

	rf_enable(true);
	fd6818_set_mode(&fd, mode == RADIO_MODE_FM ? FD6818_MODE_FM : FD6818_MODE_DMR);
	fd6818_set_freq(&fd, hz);
	fd6818_set_bandwidth(&fd, width);
	fd6818_set_rx_tone(&fd, mode == RADIO_MODE_FM && tone != NULL ? fd_tone(tone->type) : FD6818_TONE_NONE,
			   tone != NULL ? tone->value : 0u);
	fd6818_set_state(&fd, FD6818_STATE_RX);
	(void)fd6818_pll_locked(&fd, RF_LOCK_MS);
}

static void init(void)
{
	hrc_pin_out(PIN_FD_CS, true);
	hrc_pin_out(PIN_FD_CLK, false);
	hrc_pin_out(PIN_FD_DATA, true);
	hrc_pin_out(PIN_RF_EN, false);
	rfbus_3w_attach(&fd_bus, &fd_bus_pins);
	fd6818_attach(&fd, &fd_bus.bus);
	fd6818_init(&fd);
	fd6818_set_mode(&fd, FD6818_MODE_FM);
	fd6818_set_state(&fd, FD6818_STATE_IDLE);
	// A stock-image probe checks the lock bit at 145 MHz before the receiver is used. A failure is kept in
	// status() rather than blocking receive: the front-end pin has no measured polarity yet.
	rf_enable(true);
	fd6818_set_freq(&fd, RF_PROBE_HZ);
	fd6818_set_state(&fd, FD6818_STATE_RX);
	(void)fd6818_pll_locked(&fd, RF_LOCK_MS);
	fd6818_set_state(&fd, FD6818_STATE_IDLE);
	rf_enable(false);
	have_rx = false;
}

static void set_mode(radio_mode_t m)
{
	mode = m;
	fd6818_set_mode(&fd, m == RADIO_MODE_FM ? FD6818_MODE_FM : FD6818_MODE_DMR);
}

static bool rx(uint32_t hz, radio_bw_t bw, const subtone_t *tone)
{
	if (!ld6100_in_rx_band(hz)) {
		return false;
	}

	apply_rx(hz, bw, tone);
	rx_hz = hz;
	rx_bw = bw;
	rx_tone = tone != NULL ? *tone : (subtone_t){ 0 };
	have_rx = true;
	return true;
}

static bool tx(uint32_t hz, radio_bw_t bw, uint8_t power, const subtone_t *tone)
{
	(void)bw;
	(void)power;
	(void)tone;
	// No PA, LNA, TX supply or drive pin has been identified. Do not key the FD6818 or the RF enable.
	return ld6100_tx_allowed(hz);
}

static void tx_off(void)
{
	fd6818_tx_audio(&fd, false);
	if (have_rx) {
		apply_rx(rx_hz, rx_bw, &rx_tone);
		return;
	}
	fd6818_set_state(&fd, FD6818_STATE_IDLE);
	rf_enable(false);
}

static void status(radio_status_t *st)
{
	if (!have_rx) {
		st->rssi_dbm = 0;
		st->noise = UINT8_MAX;
		st->carrier = false;
		st->tone_ok = true;
		st->unlocked = false;
		return;
	}
	uint16_t r0c = fd6818_read(&fd, FD6818_REG_CSS_STATUS);
	uint16_t r65 = fd6818_read(&fd, FD6818_REG_NOISE);
	uint16_t r67 = fd6818_read(&fd, FD6818_REG_RSSI);
	uint16_t r6a = fd6818_read(&fd, FD6818_REG_GLITCH);
	st->rssi_dbm = fd6818_rssi_dbm(r67);
	st->noise = fd6818_noise_dev(&fd, r65, r0c);
	st->carrier = fd6818_sql_carrier(r65, r6a, r67, false);
	st->tone_ok = (mode != RADIO_MODE_FM) || fd6818_tone_found(r0c, fd_tone(rx_tone.type));
	st->unlocked = fd.state == FD6818_STATE_RX && (r0c & FD6818_CSS_PLL_LOCK) == 0u;
}

static void audio(bool on)
{
	fd6818_af_mute(&fd, !on);
}

bool ld6100_chip_reg(uint8_t chip, uint8_t page, uint8_t reg, uint32_t *val, bool write)
{
	return fd6818_chip_reg(&fd, chip, page, reg, val, write);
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
