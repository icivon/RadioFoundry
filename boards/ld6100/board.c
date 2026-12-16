// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// LD6100: board descriptor. Compile-only bring-up skeleton (docs/spec/hardware-ld6100.md 4). The programming UART,
// the boot ROM stub route and both flash chips are measured (1.2, 1.3); the display controller, the key wiring, the
// power latch and the RF chain are not, so those interfaces stay placeholders that drive no hardware: the display is
// a headless 128x64 mono frame buffer, the key scan finds no keys, and the radio refuses to tune or transmit. The data
// flash is the platform's real SPI0 driver (flash_ld6100.c), with only its erased tail writable. The transmit bands
// carry tx = false, so the core refuses to transmit even if the stub one day could: the first image on the radio must
// have RF transmit disabled, and board_rf_safe() keeps it off.
#include "board.h"
#include "config.h"
#include "ld6100.h"
#include "platform.h"
#include "hrc_afsk.h"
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
	{ 136000000, 174000000, false },
	{ 400000000, 480000000, false },
};

// Placeholder labels: the radio's power levels are unknown
static const char *const power_names[] = { "L", "H" };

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
	.keymap = NULL,			// the key wiring isn't measured: no key is ever pressed
	.keymap_len = 0,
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
	.battery_low_mv = 0,		// the battery sensing isn't measured: no warnings yet
	.battery_critical_mv = 0,
};

// Transmitter off from any context (board.h, docs/spec/crash-log.md 8). No TX control pin of this radio is measured
// yet (docs/spec/hardware-ld6100.md 4.1), so there is nothing to drive: the core's tx = false band table is what
// keeps the transmitter off. RAM code, register writes only; each pin arrives here the way the platform's other
// boards place theirs, as its wiring is measured
HRC_RAMFUNC void board_rf_safe(void)
{
}

// The IO mux the IAP loader leaves stands (hardware-ld6100.md 4.1: the reset defaults are not measured either)
void board_early_init(void)
{
}

// Drivers that sleep. The flash config comes first: init probes a real chip on SPI0 and reads its unique ID.
// The IO mux is left at the boot ROM's state (the stub read the chip there), since the stock firmware's final
// mux has not been measured (docs/spec/hardware-ld6100.md 1.3).
void board_init(void)
{
	ld6100_flash_setup();
	hrc_flash_spi0.init();
}
