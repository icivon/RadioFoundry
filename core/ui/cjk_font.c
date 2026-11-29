// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Lookup in the generated CJK faces: a sorted array of the code points it has, and a glyph per entry, so a character
// costs a binary search and no RAM. cjk_font_data.c is built by tools/cjkfont.py from the catalogs themselves; this
// file is the search, and stays small on purpose.
#include <stddef.h>
#include "cjk_font.h"

#if CONFIG_CJK_GLYPHS || CONFIG_CJK_THIN
static const uint8_t *search(const uint16_t *cps, const uint8_t *bits, uint16_t count, uint32_t cp)
{
	if (cp > 0xFFFF)
		return NULL;			// the table holds the BMP only: every CJK block is below it
	uint16_t lo = 0, hi = count;
	while (lo < hi) {
		uint16_t mid = (uint16_t)((lo + hi) / 2u);
		uint16_t at = cps[mid];
		if (at == (uint16_t)cp)
			return bits + (size_t)mid * CJK_FONT_BYTES;
		if (at < (uint16_t)cp)
			lo = (uint16_t)(mid + 1u);
		else
			hi = mid;
	}
	return NULL;
}
#endif

const uint8_t *cjk_font_glyph(uint32_t cp)
{
#if CONFIG_CJK_GB2312
	// core/ui/cjk_font_gb_data.c: the common ideographs of GB2312 level 1 as well, so a channel name may use any of
	// them. The catalog's own table is not referenced then, and the linker drops it
	extern const uint16_t cjk_font_gb_cp[];
	extern const uint8_t cjk_font_gb_bits[];
	extern const uint16_t cjk_font_gb_count;
	return search(cjk_font_gb_cp, cjk_font_gb_bits, cjk_font_gb_count, cp);
#elif CONFIG_CJK_GLYPHS
	// core/ui/cjk_font_data.c, built by tools/cjkfont.py
	extern const uint16_t cjk_font_cp[];
	extern const uint8_t cjk_font_bits[];
	extern const uint16_t cjk_font_count;
	return search(cjk_font_cp, cjk_font_bits, cjk_font_count, cp);
#else
	(void)cp;
#endif
	return NULL;			// no table built (CONFIG_CJK_GLYPHS off): the text layer draws a box
}

#if CONFIG_CJK_THIN
const uint8_t *cjk_font_thin_glyph(uint32_t cp)
{
	// core/ui/cjk_font_thin_data.c, built by tools/cjkfont.py at a lighter weight: the catalog's characters, one-pixel
	// strokes. A character it lacks falls back to the regular face at the caller
	extern const uint16_t cjk_font_thin_cp[];
	extern const uint8_t cjk_font_thin_bits[];
	extern const uint16_t cjk_font_thin_count;
	return search(cjk_font_thin_cp, cjk_font_thin_bits, cjk_font_thin_count, cp);
}
#endif
