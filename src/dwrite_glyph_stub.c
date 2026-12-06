// Non-Windows stubs for the DirectWrite glyph backend.
//
// draw.c always calls the dw_* interface and falls back to stb_truetype when a
// font has no DirectWrite face. On Linux that fallback is the only path, so
// these stubs keep the interface linkable and make "not available" explicit
// rather than depending on an #ifdef inside draw.c.
#ifndef _WIN32

#include <stddef.h>
#include "dwrite_glyph.h"

bool dw_glyph_available(void) { return false; }

DwGlyphFont *dw_glyph_font_create(const void *ttf, unsigned int len) {
    (void)ttf; (void)len;
    return NULL;
}
void dw_glyph_font_destroy(DwGlyphFont *f) { (void)f; }

float dw_glyph_advance(DwGlyphFont *f, unsigned int cp, float px) {
    (void)f; (void)cp; (void)px;
    return 0.f;
}
float dw_glyph_ascent(DwGlyphFont *f, float px) { (void)f; (void)px; return 0.f; }
float dw_glyph_descent(DwGlyphFont *f, float px) { (void)f; (void)px; return 0.f; }
float dw_glyph_line_gap(DwGlyphFont *f, float px) { (void)f; (void)px; return 0.f; }

bool dw_glyph_mask(DwGlyphFont *f, unsigned int cp, float px,
                   unsigned char **out_mask, int *out_w, int *out_h,
                   float *out_offx, float *out_offy) {
    (void)f; (void)cp; (void)px;
    if (out_mask) *out_mask = NULL;
    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    if (out_offx) *out_offx = 0.f;
    if (out_offy) *out_offy = 0.f;
    return false;
}

#endif
