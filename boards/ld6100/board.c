// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// LD6100: board descriptor. The programming UART, the boot ROM stub route and both flash chips are measured
// (docs/spec/hardware-ld6100.md 1.2, 1.3). The display is a 160x128 ST7735-class panel driven through GPIOC from stock
// image facts; the panel shows content and the FPC pinout is still unmeasured (3.2). The FD6818 bus and RF enable come
// from the same image (2.5), while the PA/LNA wiring and calibration are still unmeasured. PTT1, PTT2 and SK1 are
// direct GPIO inputs; the digit pad is
// still unmeasured. The data flash is the platform's real SPI0 driver (flash_ld6100.c), with only its erased tail
// writable; board_early_init restores the boot ROM's SPI0 mux field so the probe can reach the chip. The transmit
// bands stay tx = false, tx() refuses, and board_rf_safe() clears PTB25: the core refuses to transmit until the front
// end is measured on an owner-authorized bench.
#include "board.h"
#include "config.h"
#include "ld6100.h"
#include <pins.h>
#include "platform.h"
#include "hrc_afsk.h"
#include "ui/fmt.h"
// The DMR/air interfaces the board descriptor references below; include them under the same switches as those
// references, so a build with the features off needs neither the symbols nor their platform sources.
#if CONFIG_DMR
#include "dmr_glue.h"
#include "audio_pcm.h"
#include "vocoder.h"
#if CONFIG_AIR
#include "modem/hrc7000/hrc7000_air.h"
#endif
#endif

// Owner-reported UHF/VHF handheld (docs/spec/hardware-ld6100.md); receive only, unverified
static const band_t bands[] = {
	{ LD6100_BAND_VHF_LO, LD6100_BAND_VHF_HI, false },
	{ LD6100_BAND_UHF_LO, LD6100_BAND_UHF_HI, false },
};

// The support info (docs/spec/support-info.md 2): the RF chip and the set-up this board drives it with
static bool hw_line(uint8_t i, uint8_t *role, char *buf, uint8_t len)
{
	if (i != 0) {
		return false;
	}
	*role = BOARD_HW_RF;
	str_copy(buf, len, "FD6818 default");
	return true;
}

// Placeholder labels: the radio's power levels are unknown
static const char *const power_names[] = { "L", "H" };

// Measured direct keys only (6100/gpio-key-watch-3.json). Both PTT pads share ACT_PTT through KEY_PTT.
// SK1 is the one side key; there is no SK2. The digit pad is not in this map.
static const keymap_entry_t keymap[] = {
	{ KEY_PTT, ACT_PTT, ACT_PTT, true, false, 0 },
	{ KEY_SK1, ACT_MONITOR, ACT_MONITOR, true, false, 0 },
};

static const uint8_t side_keys[] = { KEY_SK1 };
static const char *const side_key_names[] = { "SK1" };

const board_t board = {
	.name = "LD6100",
	.caps = CONFIG_DMR ? CAP_DMR | CAP_BEEP_NOT_ON_AIR : 0,
	.bands = bands,
	.band_count = sizeof(bands) / sizeof(bands[0]),
	.power_count = sizeof(power_names) / sizeof(power_names[0]),
	.power_names = power_names,
	.power_default = 0,
	.display = &ld6100_display,
	.input = &ld6100_input,
	.keymap = keymap,
	.keymap_len = sizeof(keymap) / sizeof(keymap[0]),
	.side_keys = side_keys,
	.side_key_names = side_key_names,
	.side_key_count = sizeof(side_keys),
	.radio = &ld6100_radio,
	.power = &ld6100_power,
	// The measured SPI0 data flash; a failed probe leaves size = 0 and the core stores nothing
	.flash = &hrc_flash_spi0,
#if CONFIG_DMR
	.dmr = &hrc_dmr,
	.audio = &hrc_audio_pcm,
	.vocoder = &hrc_vocoder,
#if CONFIG_AIR
	.air = &hrc_air,		// the physical layer and the receive copy (modem-hrc7000.md 10)
	.baseband = &hrc_baseband,
#endif
#endif
#if CONFIG_APRS_AFSK
	.afsk = &hrc_afsk,		// through the HR_C7000, as on the platform's other FD6818 radios
#endif
#if CONFIG_HOSTLINK
	.host_port = &hrc_host_uart_stream,	// the programming cable's UART0 (unverified: another radio's interface is reported to match)
#endif
	.system = &hrc_system,
	.chip_reg = ld6100_chip_reg,
	.hw_line = hw_line,
#if CONFIG_DEBUGLINK
	.view_line = ld6100_view_line,	// raw ADC A..H, for the unmeasured digit pad (view_ld6100.c)
#endif
	.battery_low_mv = 0,		// the battery sensing isn't measured: no warnings yet
	.battery_critical_mv = 0,
};

// Transmitter off from any context (board.h, docs/spec/crash-log.md 8). The stock image's RF enable is the only
// front-end control identified; no PA or TX supply pin is measured, so this clears that pin directly. PIN_RF_EN is
// global pin 57 (PTB25), not a GPIOC bit. RAM code, register writes only; the tx = false band table remains the
// second guard.
HRC_RAMFUNC void board_rf_safe(void)
{
	hrc_pin_force(PIN_RF_EN, false);
}

// Bit = 1 makes a pin a GPIO, 0 gives it to its peripheral. Only the SPI0 field is changed: clock init leaves
// bits 8:3 set (GPIO), and the boot ROM's mux that read the data flash had them clear (IO_DIPLEX1 = 0xFFEFFE07,
// hardware-ld6100.md 1.3). The rest of the mux stays as the loader left it; this is not another board's dump.
#define DIPLEX1_SPI0		(0x3Fu << 3)	// SPI0 SCLK / MOSI / MISO

void board_early_init(void)
{
	IO_DIPLEX1 &= ~DIPLEX1_SPI0;
	// RF bus idle before the radio driver attaches: CS high and clock low (rfbus_3w_attach), DATA high, RF enable off.
	hrc_pin_out(PIN_FD_CS, true);
	hrc_pin_out(PIN_FD_CLK, false);
	hrc_pin_out(PIN_FD_DATA, true);
	hrc_pin_out(PIN_RF_EN, false);
}

// Drivers that sleep. The flash config comes first: init probes a real chip on SPI0 and reads its unique ID.
// board_early_init has already given SCLK/MOSI/MISO back to SPI0; CS is GPIOA18 (pins.h).
void board_init(void)
{
	ld6100_flash_setup();
	hrc_flash_spi0.init();
	ld6100_power.init();	// starts the ADC used by the debug link's raw ADC view (power_ld6100.c)
}
