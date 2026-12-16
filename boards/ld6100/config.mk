# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The RadioFoundry Authors
# LD6100 feature defaults (config/features.mk lists them all). Bring-up skeleton
# (docs/spec/hardware-ld6100.md 4): the display controller, the keypad wiring, the RF profile, the flash roles and the
# calibration are not measured yet, so the first image is receive-only with transmit disabled and is written through
# the boot ROM stub (board.toml [flash.stub]) after a factory backup. The bring-up display is a 128x64 mono
# placeholder (display_ld6100.c), the key scan finds no keys, and the radio stub refuses to tune or transmit. What the
# hardware has but no board code covers yet is in BOARD_NOT_WRITTEN; what the radio measurably lacks is in
# BOARD_UNSUPPORTED. USB, PPP and TCP_CONNS follow the platform (platform/hrc7000/config.mk)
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
# The bring-up image draws on the 128x64 mono placeholder, not the radio's panel: a color TFT driven RGB565,
# 128x160 portrait-native per the owner's stock-image analysis (hardware-ld6100.md 2.3), whose controller is
# unidentified, so no color driver exists yet
CONFIG_FONT_XL ?= n
CONFIG_UI_COLOR ?= n
CONFIG_FONT_AA ?= n
CONFIG_LANG_ES ?= n
# No key map yet: the keypad wiring is not measured (docs/spec/hardware-ld6100.md 3.1), so nothing types a frequency
# or a digit, and the screens a user reaches through menus can't be reached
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
BOARD_UNSUPPORTED += GPS	# no GPS module is populated (docs/spec/hardware-ld6100.md, "GPS")
BOARD_UNSUPPORTED += GPS_SKY	# no GPS module (above)
BOARD_UNSUPPORTED += NAND_STORAGE	# the data flash is SPI NOR, the 25Q128/25Q16 packages (docs/spec/hardware-ld6100.md)
# What the hardware can do but this radio's driver or glue doesn't yet, the same way: off by default, and off in ci's
# maximal configuration too
BOARD_NOT_WRITTEN += FONT_XL	# no display driver yet: the bring-up image draws on the 128x64 mono placeholder (docs/spec/hardware-ld6100.md 3.2)
BOARD_NOT_WRITTEN += FONT_AA	# the placeholder panel is mono (above)
BOARD_NOT_WRITTEN += UI_COLOR	# the display controller isn't identified, so no color display driver yet (docs/spec/hardware-ld6100.md 3.2)
BOARD_NOT_WRITTEN += LANG_ES	# the display isn't brought up; the translated screens are reviewed on the real panel
BOARD_NOT_WRITTEN += LANG_IT	# the display isn't brought up (above)
BOARD_NOT_WRITTEN += LANG_ZH	# the placeholder is a 128x64 layout, too short for the 16 px line a CJK glyph needs (docs/spec/ui.md 2)
BOARD_NOT_WRITTEN += LANG_DEFAULT_ES	# needs LANG_ES
BOARD_NOT_WRITTEN += LANG_DEFAULT_IT	# needs LANG_IT
BOARD_NOT_WRITTEN += LANG_DEFAULT_ZH	# needs LANG_ZH
BOARD_NOT_WRITTEN += BENCH_DIAG	# bench diagnostics aren't written: no board.audio_tap yet, and the backlight wiring isn't measured (docs/spec/hardware-ld6100.md 2.3)
BOARD_NOT_WRITTEN += UI_SETTINGS	# no key map yet: the key wiring isn't measured (docs/spec/hardware-ld6100.md 3.1)
BOARD_NOT_WRITTEN += CHANNEL_LIST	# no key map yet (above)
BOARD_NOT_WRITTEN += CHANNEL_EDIT	# no key map yet (above)
BOARD_NOT_WRITTEN += ZONE_EDIT	# no key map yet (above)
BOARD_NOT_WRITTEN += CONTACT_EDIT	# no key map yet (above)
BOARD_NOT_WRITTEN += DMR_SMS	# no key map yet (above): text messages can't be read or written
BOARD_NOT_WRITTEN += DMR_TMS	# the TMS format of text messages (above)
BOARD_NOT_WRITTEN += ZONE_SHARE	# no key map yet (above): an offered zone can't be shown or accepted
BOARD_NOT_WRITTEN += DIAG	# no key map yet (above): the diagnostics page is a screen
BOARD_NOT_WRITTEN += CRASH_SCREEN	# no key map yet (above); the debug link reads the crash log
BOARD_NOT_WRITTEN += VFO	# no key map yet (above): no digits to type a frequency; the stock build has a 12-key digit pad (docs/spec/hardware-ld6100.md 2.3)
BOARD_NOT_WRITTEN += DUAL_WATCH	# no key map yet (above): channel B can't be picked
BOARD_NOT_WRITTEN += DTMF	# no key map yet (above): the 12-key digit pad is unmeasured (docs/spec/hardware-ld6100.md 2.3)
BOARD_NOT_WRITTEN += AM_RX	# the FD6818's AM receive path is untested on this radio
BOARD_NOT_WRITTEN += RX_EXT	# the FD6818 band table isn't verified on this radio
BOARD_NOT_WRITTEN += REF_TRIM	# the reference trim isn't measured (no hal_radio_t.ref_trim hook yet)
BOARD_NOT_WRITTEN += APRS_RX	# the FM receive audio isn't sampled yet (the AFSK input path)
BOARD_NOT_WRITTEN += VOX	# no hal_power_t.mic_level hook yet
BOARD_NOT_WRITTEN += NET_USRP	# USRP's 8 kHz PCM both ways needs more than the host link's 115200 baud
BOARD_NOT_WRITTEN += HOTSPOT_SPLIT	# the per-burst TX path has no continuous base-station outbound
