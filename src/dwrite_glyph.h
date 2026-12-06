// Royal - Windows DirectWrite glyph rasterisation.
//
// Why this exists: stb_truetype does not implement TrueType hinting (its
// instruction-stream parser literally carries "@TODO implement hinting" at the
// hintmask opcode), so at 15.5px on a near-black background every stem renders
// at partial coverage and the text never fully saturates. DirectWrite hints the
// glyphs, applies stem darkening for light-on-dark text, and can hand back a
// crisp 8-bit alpha mask.
//
// The interface is deliberately tiny so draw.c keeps owning layout, metrics and
// blending: this module only answers "give me the hinted mask for this glyph at
// this pixel size".
#ifndef ROYAL_DWRITE_GLYPH_H
#define ROYAL_DWRITE_GLYPH_H

#include <stdbool.h>

typedef struct DwGlyphFont DwGlyphFont;

// True when DirectWrite initialised successfully on this machine.
bool dw_glyph_available(void);

// Build a face from an in-memory TTF blob (the fonts are embedded, not
// installed). Returns NULL on any failure, including on non-Windows builds.
DwGlyphFont *dw_glyph_font_create(const void *ttf, unsigned int len);
void dw_glyph_font_destroy(DwGlyphFont *f);

// Horizontal metrics at `px`, in pixels.
float dw_glyph_advance(DwGlyphFont *f, unsigned int codepoint, float px);
float dw_glyph_ascent(DwGlyphFont *f, float px);
float dw_glyph_descent(DwGlyphFont *f, float px);
float dw_glyph_line_gap(DwGlyphFont *f, float px);

// Rasterise one codepoint at `px` into an 8-bit alpha mask.
//
// On success returns true and fills:
//   out_mask   w*h bytes, row-major, caller frees with free()
//   out_w/h    bitmap size in pixels
//   out_offx   x offset from the pen position to the bitmap's left edge
//   out_offy   y offset from the BASELINE to the bitmap's top edge
bool dw_glyph_mask(DwGlyphFont *f, unsigned int codepoint, float px,
                   unsigned char **out_mask, int *out_w, int *out_h,
                   float *out_offx, float *out_offy);

#endif // ROYAL_DWRITE_GLYPH_H
