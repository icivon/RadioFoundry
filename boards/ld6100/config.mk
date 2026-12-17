# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The RadioFoundry Authors
# LD6100 feature defaults (config/features.mk lists them all). The display path comes from the stock image's GPIOC
# bus and is written but untested on the radio's FPC (docs/spec/hardware-ld6100.md 3.2); the keypad wiring, RF profile,
# flash roles and calibration are still unmeasured, so the first image is receive-only with transmit disabled and is
# written through the boot ROM stub (board.toml [flash.stub]) after a factory backup. The display is a 160x128
# ST7735-class panel with a 16-color frame buffer, the key scan reads PTT1/PTT2/SK1 only, and the radio stub refuses to tune or
# transmit. What the hardware has but no board code covers yet is in BOARD_NOT_WRITTEN; what the radio measurably
# lacks is in BOARD_UNSUPPORTED. USB, PPP and TCP_CONNS follow the platform (platform/hrc7000/config.mk)
# No codec source is known for this radio yet (docs/spec/hardware-ld6100.md 2): no codec can be merged, so DMR voice
# has nowhere to come from. The maximal build (tools/ci.sh) still builds DMR with the platform's modem glue for the
# compile check
CONFIG_DMR ?= n
# DMR needs the codec merged for voice, so FM stays the one mode every configuration needs
BOARD_REQUIRED := FM
# USRP voice over UDP needs 8 kHz 16-bit PCM both ways: more than the host link's 115200 baud carries
CONFIG_NET_USRP ?= n
# VOX reads the microphone level through hal_power_t.mic_level, which this board doesn't have yet
CONFIG_VOX ?= n
# The stock image's 160x128 color panel is now driven through the shared ST7735 driver and a 4 bpp frame buffer,
# but the wiring has not been checked on the FPC (docs/spec/hardware-ld6100.md 3.2). Antialiased text works on a
# color panel and stays off by default; FONT_XL is for panels 240 px and wider, so this panel cannot show it.
CONFIG_FONT_XL ?= n
CONFIG_FONT_AA ?= n
CONFIG_LANG_ES ?= y
# Direct PTT and SK1 are mapped; the 12-key digit pad is not (docs/spec/hardware-ld6100.md 3.1), so nothing types a
# frequency or a digit, and the screens a user reaches through menus can't be reached
CONFIG_UI_SETTINGS ?= n
CONFIG_CHANNEL_LIST ?= n
CONFIG_DMR_SMS ?= n
CONFIG_ZONE_SHARE ?= n
CONFIG_CRASH_SCREEN ?= n
CONFIG_DIAG ?= n
# No GPS module is populated (docs/spec/hardware-ld6100.md, "GPS")
CONFIG_GPS ?= n
CONFIG_GPS_SKY ?= n
# The 5802N package may be an RDA5802N broadcast receiver; its identity, bus and audio route are unconfirmed
# (board.toml [hardware] unconfirmed)
CONFIG_BCAST_FM ?= n
# Whether the radio has a speaker besides the one in its body, switched by the board, is unmeasured
# (board.toml [hardware] unconfirmed); no hal_radio_t.speaker_select hook is written
CONFIG_SPEAKER_SELECT ?= n
# The air band: the FD6818's AM receive path is untested on this radio
CONFIG_AM_RX ?= n
CONFIG_VFO ?= n
CONFIG_DUAL_WATCH ?= n
CONFIG_DTMF ?= n
# Listed in BOARD_NOT_WRITTEN below, each with its reason: a switch in either list must be off by default
# (tools/boards.py, listed_off_problems)
CONFIG_RX_EXT ?= n
CONFIG_REF_TRIM ?= n
CONFIG_APRS_RX ?= n
CONFIG_BENCH_DIAG ?= n
# What the radio's hardware can't do, one switch per line with the reason (tools/boards.py checks there is one;
# docs/build-config.md, "Unsupported, not written, unconfirmed"): ci's maximal configuration leaves these off. USB and
# USB_NETWORK are in the platform's list
BOARD_UNSUPPORTED += FONT_XL	# the 160x128 panel is too small for the 16x32 font (it is for 240 px and wider)
BOARD_UNSUPPORTED += GPS	# no GPS module is populated (docs/spec/hardware-ld6100.md, "GPS")
BOARD_UNSUPPORTED += GPS_SKY	# no GPS module (above)
BOARD_UNSUPPORTED += NAND_STORAGE	# the data flash is SPI NOR, the 25Q128/25Q16 packages (docs/spec/hardware-ld6100.md)
# What the hardware can do but this radio's driver or glue doesn't yet, the same way: off by default, and off in ci's
# maximal configuration too
BOARD_NOT_WRITTEN += BENCH_DIAG	# bench diagnostics aren't written: no board.audio_tap yet (docs/spec/hardware-ld6100.md 2.3)
BOARD_NOT_WRITTEN += UI_SETTINGS	# no digit pad yet: the keypad matrix isn't measured (docs/spec/hardware-ld6100.md 3.1)
BOARD_NOT_WRITTEN += CHANNEL_LIST	# no digit pad yet (above)
BOARD_NOT_WRITTEN += CHANNEL_EDIT	# no digit pad yet (above)
BOARD_NOT_WRITTEN += ZONE_EDIT	# no digit pad yet (above)
BOARD_NOT_WRITTEN += CONTACT_EDIT	# no digit pad yet (above)
BOARD_NOT_WRITTEN += DMR_SMS	# no digit pad yet (above): text messages can't be read or written
BOARD_NOT_WRITTEN += DMR_TMS	# the TMS format of text messages (above)
BOARD_NOT_WRITTEN += ZONE_SHARE	# no digit pad yet (above): an offered zone can't be shown or accepted
BOARD_NOT_WRITTEN += DIAG	# no digit pad yet (above): the diagnostics page is a screen
BOARD_NOT_WRITTEN += CRASH_SCREEN	# no digit pad yet (above); the debug link reads the crash log
BOARD_NOT_WRITTEN += VFO	# no digit pad yet (above): no digits to type a frequency; the stock build has a 12-key digit pad (docs/spec/hardware-ld6100.md 2.3)
BOARD_NOT_WRITTEN += DUAL_WATCH	# no digit pad yet (above): channel B can't be picked
BOARD_NOT_WRITTEN += DTMF	# no digit pad yet (above): the 12-key digit pad is unmeasured (docs/spec/hardware-ld6100.md 2.3)
BOARD_NOT_WRITTEN += AM_RX	# the FD6818's AM receive path is untested on this radio
BOARD_NOT_WRITTEN += RX_EXT	# the FD6818 band table isn't verified on this radio
BOARD_NOT_WRITTEN += REF_TRIM	# the reference trim isn't measured (no hal_radio_t.ref_trim hook yet)
BOARD_NOT_WRITTEN += APRS_RX	# the FM receive audio isn't sampled yet (the AFSK input path)
BOARD_NOT_WRITTEN += VOX	# no hal_power_t.mic_level hook yet
BOARD_NOT_WRITTEN += NET_USRP	# USRP's 8 kHz PCM both ways needs more than the host link's 115200 baud
BOARD_NOT_WRITTEN += HOTSPOT_SPLIT	# the per-burst TX path has no continuous base-station outbound
