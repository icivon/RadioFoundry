# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The RadioFoundry Authors
# This board's host tests, included by tests/host/Makefile and run from there. HERE is this directory, read while the
# file is included; recipes use $< (the test, first) and $^ instead, which keep the paths they were given
HERE := $(dir $(lastword $(MAKEFILE_LIST)))

# Display bit-bang, direct-key scan, RF helpers, and the debug link's raw ADC view
# (hardware-ld6100.md 2.5, 3.1, 3.1.1, 3.2)
TESTS   += ld6100DisplayTest ld6100InputTest ld6100RfTest ld6100ViewTest
ld6100DisplayTest: $(HERE)ld6100DisplayTest.c $(HERE)../display_ld6100.h $(HERE)../pins.h
	$(CC) $(CFLAGS) -I$(dir $<).. -Wshadow -o $@ $<
ld6100InputTest: $(HERE)ld6100InputTest.c $(HERE)../input_ld6100.h
	$(CC) $(CFLAGS) -I$(dir $<).. -Wshadow -o $@ $<
ld6100RfTest: $(HERE)ld6100RfTest.c $(HERE)../rf_ld6100.h $(HERE)../pins.h
	$(CC) $(CFLAGS) -I$(dir $<).. -Wshadow -o $@ $<
ld6100ViewTest: $(HERE)ld6100ViewTest.c $(HERE)../view_ld6100.c $(CORE)/debuglink/dl_fmt.c
	$(CC) $(CFLAGS) -DCONFIG_DEBUGLINK=1 -I$(dir $<).. -I$(ROOT)/hal -I$(ROOT)/platform/hrc7000 -Wshadow -o $@ $^

run-boards:: ld6100DisplayTest ld6100InputTest ld6100RfTest ld6100ViewTest
	./ld6100DisplayTest
	./ld6100InputTest
	./ld6100RfTest
	./ld6100ViewTest
