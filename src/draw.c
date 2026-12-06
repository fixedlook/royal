#include "draw.h"
#include <stdio.h>
#include <stdlib.h>

#define STB_TRUETYPE_IMPLEMENTATION
#include "../vendors/stb/stb_truetype.h"

#include "dwrite_glyph.h"

// ---------------------------------------------------------------------------
// Font registry
// ---------------------------------------------------------------------------

typedef struct {
    stbtt_fontinfo info;
    DwGlyphFont *dw;    // non-NULL when DirectWrite is providing the glyphs
    float px_size;      // logical px
    float raster_px;    // px_size * dpi scale
    bool  loaded;
} FontSlot;

static FontSlot g_fonts[FONT_COUNT];
static u8 *g_glyph_mask = NULL;
static int g_glyph_cap = 0;

bool draw_init(void) { return true; }
void draw_shutdown(void) {}

bool draw_register_font(int font_id, const u8 *ttf, size_t len, float px_size) {
    if (font_id < 0 || font_id >= FONT_COUNT) return false;
    FontSlot *f = &g_fonts[font_id];
    int off = stbtt_GetFontOffsetForIndex(ttf, 0);
    if (off < 0) return false;
    if (!stbtt_InitFont(&f->info, (const unsigned char *)ttf, off)) return false;
    // DirectWrite is tried first on Windows: stb_truetype does not implement
    // TrueType hinting, so small stems never reach full coverage and text on a
    // dark background reads soft. If anything about it fails, `dw` stays NULL
    // and every glyph path below falls back to stb unchanged.
    if (dw_glyph_available()) f->dw = dw_glyph_font_create(ttf, (unsigned int)len);
    f->px_size = px_size;
    f->raster_px = px_size;
    f->loaded = true;
    return true;
}

void draw_set_framebuffer(DrawCtx *ctx, u32 *pixels, int w, int h, int stride, float scale) {
    memset(ctx, 0, sizeof(*ctx));
    ctx->pixels = pixels;
    ctx->w = w;
    ctx->h = h;
    ctx->stride = stride;
    ctx->scale = scale > 0.f ? scale : 1.f;
    ctx->window_clip = rect(0, 0, (float)w, (float)h);
    ctx->clip[0] = ctx->window_clip;
    ctx->clip_depth = 1;
    // Rasterize fonts at physical size so glyphs stay sharp on hi-dpi.
    for (int i = 0; i < FONT_COUNT; i++) {
        if (g_fonts[i].loaded) g_fonts[i].raster_px = g_fonts[i].px_size * ctx->scale;
    }
}

// Layout (all of ui_shell/ui_panels) is authored in LOGICAL pixels: at 100% DPI
// 1 logical == 1 physical. On a 125/150/200% display the framebuffer is larger
// than the layout, so every primitive must multiply by ctx->scale exactly once,
// at rasterisation time. Mixing the two spaces (rects physical, glyphs logical)
// is what made the whole window render at 1/1.5 scale and overlap on hi-dpi.
static inline float sc(const DrawCtx *ctx) { return ctx->scale; }

// Clip stack is stored in PHYSICAL pixels so the inner loops never have to
// convert; push converts from the logical rect the caller passes in.
void draw_push_clip(DrawCtx *ctx, Rect r) {
    if (ctx->clip_depth >= MAX_CLIP) return;
    float k = ctx->scale;
    Rect base = ctx->clip[ctx->clip_depth - 1];
    Rect out = rect(r.x * k, r.y * k, r.w * k, r.h * k);
    float l = fmaxf(out.x, base.x), t = fmaxf(out.y, base.y);
    float rr = fminf(rect_right(out), rect_right(base)), bb = fminf(rect_bottom(out), rect_bottom(base));
    if (rr < l) rr = l;
    if (bb < t) bb = t;
    out = rect(l, t, rr - l, bb - t);
    ctx->clip[ctx->clip_depth++] = out;
}

void draw_pop_clip(DrawCtx *ctx) {
    if (ctx->clip_depth > 1) ctx->clip_depth--;
}

// ---------------------------------------------------------------------------
// Pixel fill helpers
// ---------------------------------------------------------------------------

static inline u32 blend(u32 dst, u32 src, u32 alpha) {
    // dst/src are 0xAARRGGBB in memory as BGRA bytes.
    u32 sa = (src >> 24) & 0xff;
    if (sa == 0 || alpha == 0) return dst;
    if (sa == 255 && alpha == 255) return src;
    u32 a = (sa * alpha + 127) / 255;
    if (a == 0) return dst;

    u32 inv = 255 - a;
    u32 dr = (dst >> 16) & 0xff, dg = (dst >> 8) & 0xff, db = dst & 0xff;
    u32 sr = (src >> 16) & 0xff, sg = (src >> 8) & 0xff, sb = src & 0xff;
    u32 r = (sr * a + dr * inv + 127) / 255;
    u32 g = (sg * a + dg * inv + 127) / 255;
    u32 b = (sb * a + db * inv + 127) / 255;
    return 0xff000000u | (r << 16) | (g << 8) | b;
}

static inline u32 color_to_u32(Color c) {
    return ((u32)c.a << 24) | ((u32)c.r << 16) | ((u32)c.g << 8) | (u32)c.b;
}

// ---------------------------------------------------------------------------
// Ordered dithering
//
// The palette is deliberately dark, so low-alpha gradients (the ambient bloom,
// glass tints, shadows) collapse into a handful of distinct values and render as
// visible bands. A 4x4 Bayer offset applied at blend time spreads that quantisation
// into an even pattern, which reads as smooth. This is what makes a 6-value
// gradient look continuous.
// ---------------------------------------------------------------------------

static const int k_bayer4[16] = {
     0,  8,  2, 10,
    12,  4, 14,  6,
     3, 11,  1,  9,
    15,  7, 13,  5,
};

// Returns the dither offset for a pixel, in the range [-amp, +amp].
static inline int dither_offset(int x, int y, int amp) {
    int v = k_bayer4[((y & 3) << 2) | (x & 3)];   // 0..15
    // map 0..15 to -amp..+amp
    return ((v * 2 - 15) * amp) / 15;
}

static inline Rect clip_of(DrawCtx *ctx) { return ctx->clip[ctx->clip_depth - 1]; }

static inline void put_px(DrawCtx *ctx, int x, int y, u32 color) {
    if (x < 0 || y < 0 || x >= ctx->w || y >= ctx->h) return;
    Rect cl = clip_of(ctx);
    if (x < cl.x || y < cl.y || x >= rect_right(cl) || y >= rect_bottom(cl)) return;
    ctx->pixels[(size_t)y * ctx->stride + x] = color;
}

// Blend a solid color with coverage into one pixel.
//
// Faint coverage is where banding comes from: a 6-value gradient produces visible
// steps if every pixel in a row rounds the same way. Offsetting the coverage by a
// Bayer pattern makes adjacent pixels round differently, which the eye integrates
// back into a smooth ramp.
// ---------------------------------------------------------------------------
// Gamma-correct text blending
// ---------------------------------------------------------------------------
// The framebuffer is 8-bit sRGB, but blend() interpolates those values
// directly, which blends in sRGB space. That is the wrong space: sRGB is
// perceptually encoded, so a 50% blend of near-white text onto the #08070b
// background should land at luma 178 and instead lands at 125 -- measured, 53
// levels too dark. Every antialiased glyph edge is therefore darker than it
// should be, and since ~89% of the ink in a body-text string is antialiased
// edge (measured on this app's own render at both 100% and 150%), the
// light-on-dark strokes read thin and hazy. Windows ClearType and macOS both
// compensate for this; a plain sRGB blend does not.
//
// Full decode+encode per glyph pixel would be too slow for a software
// rasteriser, so both directions go through tables: 256 entries for sRGB ->
// linear, 1024 for linear -> sRGB. Per pixel that is three lookups and a lerp,
// which is affordable because glyph coverage is computed once per pixel, not
// per subpixel.
#define GLYPH_GAMMA_TABLE 1024

static float g_lin_of_srgb[256];
static u8    g_srgb_of_lin[GLYPH_GAMMA_TABLE];
static bool  g_gamma_ready = false;

static void build_gamma_tables(void) {
    for (int i = 0; i < 256; i++) {
        float c = (float)i / 255.f;
        g_lin_of_srgb[i] = (c <= 0.04045f) ? (c / 12.92f)
                                          : powf((c + 0.055f) / 1.055f, 2.4f);
    }
    for (int i = 0; i < GLYPH_GAMMA_TABLE; i++) {
        float l = (float)i / (float)(GLYPH_GAMMA_TABLE - 1);
        float c = (l <= 0.0031308f) ? (l * 12.92f)
                                    : (1.055f * powf(l, 1.f / 2.4f) - 0.055f);
        int n = (int)(c * 255.f + 0.5f);
        if (n < 0) n = 0;
        if (n > 255) n = 255;
        g_srgb_of_lin[i] = (u8)n;
    }
    g_gamma_ready = true;
}

static inline u8 lin_to_srgb8(float l) {
    if (l <= 0.f) return 0;
    if (l >= 1.f) return 255;
    int i = (int)(l * (float)(GLYPH_GAMMA_TABLE - 1) + 0.5f);
    if (i < 0) i = 0;
    if (i >= GLYPH_GAMMA_TABLE) i = GLYPH_GAMMA_TABLE - 1;
    return g_srgb_of_lin[i];
}

// Gamma-correct blend, for TEXT only.
//
// Shapes deliberately keep the cheap sRGB blend: they are already antialiased
// analytically, and large translucent panels layered over the glass are tinted
// to match the design, which an unrequested colour shift would break.
static inline void mix_px_glyph(DrawCtx *ctx, int x, int y, u32 color, u32 cov) {
    if (cov == 0) return;
    if (x < 0 || y < 0 || x >= ctx->w || y >= ctx->h) return;
    Rect cl = clip_of(ctx);
    if (x < cl.x || y < cl.y || x >= rect_right(cl) || y >= rect_bottom(cl)) return;
    size_t i = (size_t)y * ctx->stride + x;
    u32 dst = ctx->pixels[i];
    u32 sa = (color >> 24) & 0xff;
    u32 a = (sa * cov + 127) / 255;
    if (a == 0) return;
    if (a >= 255) { ctx->pixels[i] = color | 0xff000000u; return; }
    float t = (float)a / 255.f;
    u32 out = 0xff000000u;
    for (int shift = 16; shift >= 0; shift -= 8) {
        u32 d8 = (dst >> shift) & 0xff;
        u32 s8 = (color >> shift) & 0xff;
        float dl = g_lin_of_srgb[d8];
        float sl = g_lin_of_srgb[s8];
        u32 v = lin_to_srgb8(dl + (sl - dl) * t);
        out |= v << shift;
    }
    ctx->pixels[i] = out;
}

static inline void mix_px(DrawCtx *ctx, int x, int y, u32 color, u32 cov) {
    if (cov == 0) return;
    if (x < 0 || y < 0 || x >= ctx->w || y >= ctx->h) return;
    Rect cl = clip_of(ctx);
    if (x < cl.x || y < cl.y || x >= rect_right(cl) || y >= rect_bottom(cl)) return;
    // NOTE: no blanket dither here. mix_px is used for every antialiased edge,
    // including glyph masks, where an ordered 4x4 pattern is visible as crosshatch
    // texture inside the letters. Only the large-area gradients dither (draw_bloom),
    // and only where their ramp is steep.
    size_t i = (size_t)y * ctx->stride + x;
    ctx->pixels[i] = blend(ctx->pixels[i], color, cov);
}

// ---------------------------------------------------------------------------
// Shapes
// ---------------------------------------------------------------------------

void draw_rect(DrawCtx *ctx, Rect r, Color c) {
    if (c.a == 0) return;
    if (r.w <= 0 || r.h <= 0) return;
    float k = sc(ctx);
    r = rect(r.x * k, r.y * k, r.w * k, r.h * k);
    u32 color = color_to_u32(c);
    int x0 = (int)floorf(r.x), y0 = (int)floorf(r.y);
    int x1 = (int)ceilf(rect_right(r)), y1 = (int)ceilf(rect_bottom(r));
    Rect cl = clip_of(ctx);
    x0 = imax(x0, (int)cl.x); y0 = imax(y0, (int)cl.y);
    x1 = imin(x1, (int)ceilf(rect_right(cl))); y1 = imin(y1, (int)ceilf(rect_bottom(cl)));
    x0 = imax(x0, 0); y0 = imax(y0, 0); x1 = imin(x1, ctx->w); y1 = imin(y1, ctx->h);
    if (x1 <= x0 || y1 <= y0) return;
    if (c.a == 255) {
        for (int y = y0; y < y1; y++) {
            u32 *line = ctx->pixels + (size_t)y * ctx->stride;
            for (int x = x0; x < x1; x++) line[x] = color;
        }
    } else {
        for (int y = y0; y < y1; y++) {
            u32 *line = ctx->pixels + (size_t)y * ctx->stride;
            for (int x = x0; x < x1; x++) line[x] = blend(line[x], color, 255);
        }
    }
}

// Coverage of a rounded rect at pixel center, returned 0..255.
static inline u32 round_rect_cov(float px, float py, Rect r, float rad) {
    float x0 = r.x, y0 = r.y, x1 = rect_right(r), y1 = rect_bottom(r);
    if (px < x0 || px > x1 || py < y0 || py > y1) return 0;
    if (rad <= 0.01f) return 255;
    float cx = px, cy = py;
    if (px < x0 + rad) cx = x0 + rad; else if (px > x1 - rad) cx = x1 - rad;
    if (py < y0 + rad) cy = y0 + rad; else if (py > y1 - rad) cy = y1 - rad;
    float dx = px - cx, dy = py - cy;
    float d2 = dx * dx + dy * dy;
    if (d2 <= rad * rad) return 255;
    float d = sqrtf(d2);
    float cov = 1.f - (d - rad);
    if (cov <= 0.f) return 0;
    return (u32)(cov * 255.f);
}

void draw_round_rect(DrawCtx *ctx, Rect r, float radius, Color c) {
    if (c.a == 0 || r.w <= 0 || r.h <= 0) return;
    float k = sc(ctx);
    r = rect(r.x * k, r.y * k, r.w * k, r.h * k);
    radius *= k;
    u32 color = color_to_u32(c);
    float rad = fminf(radius, fminf(r.w, r.h) * 0.5f);
    int x0 = (int)floorf(r.x) - 1, y0 = (int)floorf(r.y) - 1;
    int x1 = (int)ceilf(rect_right(r)) + 1, y1 = (int)ceilf(rect_bottom(r)) + 1;
    Rect cl = clip_of(ctx);
    x0 = imax(x0, (int)cl.x); y0 = imax(y0, (int)cl.y);
    x1 = imin(x1, (int)ceilf(rect_right(cl))); y1 = imin(y1, (int)ceilf(rect_bottom(cl)));
    x0 = imax(x0, 0); y0 = imax(y0, 0); x1 = imin(x1, ctx->w); y1 = imin(y1, ctx->h);
    for (int y = y0; y < y1; y++) {
        u32 *line = ctx->pixels + (size_t)y * ctx->stride;
        for (int x = x0; x < x1; x++) {
            u32 cov = round_rect_cov(x + 0.5f, y + 0.5f, r, rad);
            if (!cov) continue;
            if (cov == 255 && c.a == 255) line[x] = color;
            else line[x] = blend(line[x], color, cov);
        }
    }
}

// Signed distance to a rounded rect (negative inside).
static inline float sd_round_rect(float px, float py, Rect r, float rad) {
    float cx = r.x + r.w * 0.5f, cy = r.y + r.h * 0.5f;
    float hx = r.w * 0.5f - rad, hy = r.h * 0.5f - rad;
    float qx = fabsf(px - cx) - hx, qy = fabsf(py - cy) - hy;
    float ox = fmaxf(qx, 0.f), oy = fmaxf(qy, 0.f);
    return sqrtf(ox * ox + oy * oy) + fminf(fmaxf(qx, qy), 0.f) - rad;
}

// Fills a rounded rect that is ALREADY in device pixels. Internal helper so
// composite primitives (glass pane, bordered rect) never scale a rect twice.
static void round_rect_fill_px(DrawCtx *ctx, Rect r, float rad, Color c) {
    if (c.a == 0 || r.w <= 0 || r.h <= 0) return;
    u32 color = color_to_u32(c);
    int x0 = (int)floorf(r.x) - 1, y0 = (int)floorf(r.y) - 1;
    int x1 = (int)ceilf(rect_right(r)) + 1, y1 = (int)ceilf(rect_bottom(r)) + 1;
    Rect cl = clip_of(ctx);
    x0 = imax(x0, (int)cl.x); y0 = imax(y0, (int)cl.y);
    x1 = imin(x1, (int)ceilf(rect_right(cl))); y1 = imin(y1, (int)ceilf(rect_bottom(cl)));
    x0 = imax(x0, 0); y0 = imax(y0, 0); x1 = imin(x1, ctx->w); y1 = imin(y1, ctx->h);
    for (int y = y0; y < y1; y++) {
        u32 *line = ctx->pixels + (size_t)y * ctx->stride;
        for (int x = x0; x < x1; x++) {
            u32 cov = round_rect_cov(x + 0.5f, y + 0.5f, r, rad);
            if (!cov) continue;
            if (cov == 255 && c.a == 255) line[x] = color;
            else mix_px(ctx, x, y, color, cov);
        }
    }
}

void draw_round_rect_ex(DrawCtx *ctx, Rect r, float radius, Color fill, Color border, float border_w) {
    float k = sc(ctx);
    r = rect(r.x * k, r.y * k, r.w * k, r.h * k);
    radius *= k;
    border_w *= k;
    // Snap the stroke to whole device pixels.
    //
    // A 1-logical-px border becomes 1.25px at 125% and 1.5px at 150%. Analytic
    // coverage then leaves the outer edge permanently semi-transparent -- at
    // 150% the border is one solid column plus one 50%-alpha column -- and on a
    // near-black background a half-alpha hairline reads as a grey smudge rather
    // than a crisp 1px line. Rounding to a whole number of device pixels makes
    // every hairline either fully on or fully off, which is what the eye reads
    // as sharp. This never changes the layout: the stroke is only 0.25-0.5px
    // different, and a border is not something anything else measures against.
    {
        float snap = floorf(border_w + 0.5f);
        if (snap < 1.f) snap = 1.f;
        border_w = snap;
    }
    float rad = fminf(radius, fminf(r.w, r.h) * 0.5f);
    if (fill.a) {
        round_rect_fill_px(ctx, r, rad, fill);
    }
    if (border.a && border_w > 0.f) {
        u32 bc = color_to_u32(border);
        int x0 = (int)floorf(r.x) - 2, y0 = (int)floorf(r.y) - 2;
        int x1 = (int)ceilf(rect_right(r)) + 2, y1 = (int)ceilf(rect_bottom(r)) + 2;
        Rect cl = clip_of(ctx);
        x0 = imax(x0, (int)cl.x); y0 = imax(y0, (int)cl.y);
        x1 = imin(x1, (int)ceilf(rect_right(cl))); y1 = imin(y1, (int)ceilf(rect_bottom(cl)));
        x0 = imax(x0, 0); y0 = imax(y0, 0); x1 = imin(x1, ctx->w); y1 = imin(y1, ctx->h);
        float half = border_w * 0.5f;
        for (int y = y0; y < y1; y++) {
            u32 *line = ctx->pixels + (size_t)y * ctx->stride;
            for (int x = x0; x < x1; x++) {
                float px = x + 0.5f, py = y + 0.5f;
                float d = sd_round_rect(px, py, r, rad);
                float cov = clampf(half - fabsf(d) + 0.5f, 0.f, 1.f);
                if (cov <= 0.f) continue;
                line[x] = blend(line[x], bc, (u32)(cov * 255.f));
            }
        }
    }
}

void draw_round_rect_shadow(DrawCtx *ctx, Rect r, float radius, float spread, Color c) {
    if (c.a == 0 || spread <= 0) return;
    float k = sc(ctx);
    r = rect(r.x * k, r.y * k, r.w * k, r.h * k);
    radius *= k; spread *= k;
    Rect outer = rect_grow(r, spread);
    int x0 = (int)floorf(outer.x), y0 = (int)floorf(outer.y);
    int x1 = (int)ceilf(rect_right(outer)), y1 = (int)ceilf(rect_bottom(outer));
    Rect cl = clip_of(ctx);
    x0 = imax(x0, (int)cl.x); y0 = imax(y0, (int)cl.y);
    x1 = imin(x1, (int)ceilf(rect_right(cl))); y1 = imin(y1, (int)ceilf(rect_bottom(cl)));
    x0 = imax(x0, 0); y0 = imax(y0, 0); x1 = imin(x1, ctx->w); y1 = imin(y1, ctx->h);
    u32 color = color_to_u32(c);
    for (int y = y0; y < y1; y++) {
        u32 *line = ctx->pixels + (size_t)y * ctx->stride;
        for (int x = x0; x < x1; x++) {
            float d = sd_round_rect(x + 0.5f, y + 0.5f, r, radius);
            if (d <= 0.f) continue;
            float t = clampf(d / spread, 0.f, 1.f);
            float falloff = (1.f - t);
            falloff = falloff * falloff;
            u32 a = (u32)(c.a * falloff * 255.f / 255.f);
            if (a) line[x] = blend(line[x], color, a);
        }
    }
}

void draw_round_rect_shadow_off(DrawCtx *ctx, Rect r, float radius, float spread, float dy, Color c) {
    if (c.a == 0 || spread <= 0.f) return;
    float k = sc(ctx);
    r = rect(r.x * k, r.y * k, r.w * k, r.h * k);
    radius *= k; spread *= k; dy *= k;
    // Same falloff as draw_round_rect_shadow, but evaluates the SDF against the rect
    // shifted up by `dy` so the shadow pools below the pane.
    Rect src = rect(r.x, r.y - dy, r.w, r.h);
    Rect outer = rect_grow(src, spread);
    Rect cl = clip_of(ctx);
    int x0 = imax((int)floorf(outer.x), (int)cl.x);
    int y0 = imax((int)floorf(outer.y), (int)cl.y);
    int x1 = imin((int)ceilf(rect_right(outer)), (int)ceilf(rect_right(cl)));
    int y1 = imin((int)ceilf(rect_bottom(outer)), (int)ceilf(rect_bottom(cl)));
    x0 = imax(x0, 0); y0 = imax(y0, 0); x1 = imin(x1, ctx->w); y1 = imin(y1, ctx->h);
    u32 color = color_to_u32(c);
    for (int y = y0; y < y1; y++) {
        u32 *line = ctx->pixels + (size_t)y * ctx->stride;
        for (int x = x0; x < x1; x++) {
            float d = sd_round_rect(x + 0.5f, y + 0.5f, src, radius);
            if (d <= 0.f) continue;
            float t = clampf(d / spread, 0.f, 1.f);
            float f = (1.f - t) * (1.f - t);
            u32 a = (u32)(c.a * f);
            if (a) line[x] = blend(line[x], color, a);
        }
    }
}

void draw_glass_pane(DrawCtx *ctx, Rect r, float radius, Color fill, Color edge, Color top_hi) {
    float rad = fminf(radius, fminf(r.w, r.h) * 0.5f);
    draw_round_rect_shadow_off(ctx, r, rad, 26.f, 10.f, rgba(0, 0, 0, 70));
    draw_round_rect_ex(ctx, r, rad, fill, edge, 1.f);
    if (top_hi.a) {
        // A 1px arc along the top inner edge, faded at both ends so it never
        // looks like a hard second border.
        float inset = 1.f;
        float w = r.w - inset * 2.f - rad * 1.4f;
        if (w > 2.f) {
            float x = r.x + inset + rad * 0.7f;
            float y = r.y + inset;
            Rect bar = rect(x, y, w, 1.f);
            draw_push_clip(ctx, rect(r.x + inset, r.y + inset, r.w - inset * 2.f, 2.f));
            // centre segment is brightest
            draw_rect(ctx, rect(bar.x + bar.w * 0.18f, y, bar.w * 0.64f, 1.f), top_hi);
            draw_rect(ctx, rect(bar.x, y, bar.w * 0.18f, 1.f), color_a(top_hi, (u8)(top_hi.a / 3)));
            draw_rect(ctx, rect(bar.x + bar.w * 0.82f, y, bar.w * 0.18f, 1.f), color_a(top_hi, (u8)(top_hi.a / 3)));
            draw_pop_clip(ctx);
        }
    }
}

void draw_specular_sweep(DrawCtx *ctx, Rect r, float radius, Color tint) {
    // Diagonal band of light across the upper-left. Cheap: a few stacked, very
    // low-alpha parallelograms clipped to the pane.
    if (tint.a == 0) return;
    draw_push_clip(ctx, r);
    int steps = 14;
    for (int i = 0; i < steps; i++) {
        float t = i / (float)steps;
        float x = r.x - r.w * 0.1f + r.w * 0.62f * t;
        float w = r.w * 0.05f;
        Color c = color_a(tint, (u8)(tint.a * (1.f - t) * 0.5f));
        draw_rect(ctx, rect(x, r.y, w, r.h * 0.9f), c);
    }
    draw_pop_clip(ctx);
    (void)radius;
}

void draw_bloom(DrawCtx *ctx, float cx, float cy, float radius_x, float radius_y, Color c) {
    { float k = sc(ctx); cx *= k; cy *= k; radius_x *= k; radius_y *= k; }
    // A true radial falloff, dithered per pixel. The stacked-ellipse version only
    // had ~6 usable alpha values on this palette, which rendered as hard bands
    // across the backdrop. Computing the falloff per pixel costs a little more but
    // is the difference between "ambient light" and "visible rings".
    Rect cl = clip_of(ctx);
    int x0 = imax((int)floorf(cx - radius_x), (int)cl.x);
    int y0 = imax((int)floorf(cy - radius_y), (int)cl.y);
    int x1 = imin((int)ceilf(cx + radius_x), (int)ceilf(rect_right(cl)));
    int y1 = imin((int)ceilf(cy + radius_y), (int)ceilf(rect_bottom(cl)));
    x0 = imax(x0, 0); y0 = imax(y0, 0);
    x1 = imin(x1, ctx->w); y1 = imin(y1, ctx->h);
    if (x1 <= x0 || y1 <= y0) return;

    float inv_rx = 1.f / (radius_x > 0.f ? radius_x : 1.f);
    float inv_ry = 1.f / (radius_y > 0.f ? radius_y : 1.f);
    float falloff_peak = c.a / 255.f * 0.42f;

    for (int y = y0; y < y1; y++) {
        float dy = (y + 0.5f - cy) * inv_ry;
        for (int x = x0; x < x1; x++) {
            float dx = (x + 0.5f - cx) * inv_rx;
            float d2 = dx * dx + dy * dy;
            if (d2 >= 1.f) continue;

            // Smooth quadratic falloff to the rim.
            float f = 1.f - d2;
            f = f * f * falloff_peak;

            // Dither, but never harder than the value being quantised. Two
            // constraints, both learned the hard way:
            //   1. amplitude must follow the local gradient, or the flat outer
            //      rim gets 4x4 Bayer noise that reads as film grain;
            //   2. amplitude must stay below the alpha itself, or a patch with
            //      alpha~3 gets flipped between 0 and 6 in a checkerboard and the
            //      pattern becomes the most visible thing on screen.
            float alpha = f * 255.f;
            float grad = d2 * 2.f * falloff_peak * 255.f;   // |d(alpha)/d(-d2)|
            int amp = (int)clampf(fminf(grad * 6.f, alpha * 0.5f), 0.f, 6.f);
            int a = (int)alpha;
            if (amp > 0) a += dither_offset(x, y, amp);
            a = (int)clampf((float)a, 0.f, 255.f);
            if (a <= 0) continue;
            ctx->pixels[(size_t)y * ctx->stride + x] =
                blend(ctx->pixels[(size_t)y * ctx->stride + x], color_to_u32(c), (u32)a);
        }
    }
}

void draw_sparkline(DrawCtx *ctx, Rect r, const float *pts, int n, Color stroke, Color fill) {
    { float k = sc(ctx); r = rect(r.x * k, r.y * k, r.w * k, r.h * k); }
    if (n < 2) return;
    float step = r.w / (float)(n - 1);
    #define SP_X(i) (r.x + step * (float)(i))
    #define SP_Y(i) (rect_bottom(r) - clampf(pts[i], 0.f, 1.f) * r.h)
    // Area fill: a few wide columns per segment so no hairline seams show.
    for (int seg = 0; seg < n - 1; seg++) {
        for (int k = 0; k < 3; k++) {
            float t0 = k / 3.f, t1 = (k + 1) / 3.f;
            float xa = mixf(SP_X(seg), SP_X(seg + 1), t0);
            float xb = mixf(SP_X(seg), SP_X(seg + 1), t1);
            float ya = mixf(SP_Y(seg), SP_Y(seg + 1), t0);
            float yb = mixf(SP_Y(seg), SP_Y(seg + 1), t1);
            float top = fminf(ya, yb);
            float h = rect_bottom(r) - top;
            if (h <= 0.f) continue;
            draw_rect(ctx, rect(xa, top, xb - xa + 1.f, h), fill);
        }
    }
    for (int i = 0; i < n - 1; i++) {
        draw_line(ctx, SP_X(i), SP_Y(i), SP_X(i + 1), SP_Y(i + 1), 1.6f, stroke);
    }
    #undef SP_X
    #undef SP_Y
}

void draw_bars(DrawCtx *ctx, Rect r, const float *vals, int n, int highlight, Color bar, Color hi) {
    { float k = sc(ctx); r = rect(r.x * k, r.y * k, r.w * k, r.h * k); }
    if (n <= 0) return;
    float gap = 6.f;
    float bw = (r.w - gap * (n - 1)) / (float)n;
    if (bw < 3.f) { gap = 2.f; bw = (r.w - gap * (n - 1)) / (float)n; }
    for (int i = 0; i < n; i++) {
        float v = clampf(vals[i], 0.f, 1.f);
        float h = fmaxf(3.f, v * r.h);
        Rect b = rect(r.x + (bw + gap) * i, rect_bottom(r) - h, bw, h);
        draw_round_rect(ctx, b, fminf(4.f, bw * 0.5f), i == highlight ? hi : bar);
    }
}

void draw_arc_ring(DrawCtx *ctx, float cx, float cy, float radius, float thickness,
                   float start_deg, float sweep_deg, Color c) {
    if (fabsf(sweep_deg) < 0.5f || thickness <= 0.f) return;
    { float k = sc(ctx); cx *= k; cy *= k; radius *= k; thickness *= k; }
    // Per-pixel arc rather than a chain of capsules. Chaining capsules left a
    // visible dash at every 2.5-degree joint (each segment was clamped at its
    // ends) and the overlapping ends double-blended into beads. Distance to the
    // circle gives a continuous, correctly antialiased stroke.
    float a0 = start_deg * ROYAL_PI / 180.f;
    float amax = sweep_deg * ROYAL_PI / 180.f;
    float half = thickness * 0.5f;
    float outer = radius + half + 1.f;
    Rect cl = clip_of(ctx);
    int xs = (int)floorf(cx - outer), xe = (int)ceilf(cx + outer);
    int ys = (int)floorf(cy - outer), ye = (int)ceilf(cy + outer);
    xs = imax(imax(xs, 0), (int)cl.x); ys = imax(imax(ys, 0), (int)cl.y);
    xe = imin(imin(xe, ctx->w), (int)ceilf(rect_right(cl)));
    ye = imin(imin(ye, ctx->h), (int)ceilf(rect_bottom(cl)));
    if (xe <= xs || ye <= ys) return;
    u32 color = color_to_u32(c);
    float lo = amax >= 0.f ? a0 : a0 + amax;
    float hi = amax >= 0.f ? a0 + amax : a0;
    for (int y = ys; y < ye; y++) {
        u32 *line = ctx->pixels + (size_t)y * ctx->stride;
        for (int x = xs; x < xe; x++) {
            float px = x + 0.5f - cx, py = y + 0.5f - cy;
            float d = sqrtf(px * px + py * py) - radius;
            float cov = clampf(half - fabsf(d) + 0.5f, 0.f, 1.f);
            if (cov <= 0.f) continue;
            float ang = atan2f(py, px);
            if (ang < lo || ang > hi) continue;
            line[x] = blend(line[x], color, (u32)(cov * 255.f));
        }
    }
}

void draw_line(DrawCtx *ctx, float x0, float y0, float x1, float y1, float thickness, Color c) {
    { float k = sc(ctx); x0 *= k; y0 *= k; x1 *= k; y1 *= k; thickness *= k; }
    // AA capsule: distance from segment.
    float minx = fminf(x0, x1) - thickness, maxx = fmaxf(x0, x1) + thickness;
    float miny = fminf(y0, y1) - thickness, maxy = fmaxf(y0, y1) + thickness;
    Rect cl = clip_of(ctx);
    int xs = imax((int)floorf(minx), (int)cl.x), ys = imax((int)floorf(miny), (int)cl.y);
    int xe = imin((int)ceilf(maxx), (int)ceilf(rect_right(cl)));
    int ye = imin((int)ceilf(maxy), (int)ceilf(rect_bottom(cl)));
    xs = imax(xs, 0); ys = imax(ys, 0); xe = imin(xe, ctx->w); ye = imin(ye, ctx->h);
    u32 color = color_to_u32(c);
    float dx = x1 - x0, dy = y1 - y0;
    float len2 = dx * dx + dy * dy;
    float half = thickness * 0.5f;
    for (int y = ys; y < ye; y++) {
        u32 *line = ctx->pixels + (size_t)y * ctx->stride;
        for (int x = xs; x < xe; x++) {
            float px = x + 0.5f - x0, py = y + 0.5f - y0;
            float t = len2 > 0.f ? clampf((px * dx + py * dy) / len2, 0.f, 1.f) : 0.f;
            float qx = px - dx * t, qy = py - dy * t;
            float d = sqrtf(qx * qx + qy * qy);
            float cov = clampf(half - d + 0.5f, 0.f, 1.f);
            if (cov > 0.f) line[x] = blend(line[x], color, (u32)(cov * 255.f));
        }
    }
}

void draw_circle(DrawCtx *ctx, float cx, float cy, float radius, Color c) {
    { float k = sc(ctx); cx *= k; cy *= k; radius *= k; }
    Rect cl = clip_of(ctx);
    int xs = imax((int)floorf(cx - radius) - 1, (int)cl.x);
    int ys = imax((int)floorf(cy - radius) - 1, (int)cl.y);
    int xe = imin((int)ceilf(cx + radius) + 1, (int)ceilf(rect_right(cl)));
    int ye = imin((int)ceilf(cy + radius) + 1, (int)ceilf(rect_bottom(cl)));
    xs = imax(xs, 0); ys = imax(ys, 0); xe = imin(xe, ctx->w); ye = imin(ye, ctx->h);
    u32 color = color_to_u32(c);
    for (int y = ys; y < ye; y++) {
        u32 *line = ctx->pixels + (size_t)y * ctx->stride;
        float dy = y + 0.5f - cy;
        for (int x = xs; x < xe; x++) {
            float dx = x + 0.5f - cx;
            float d = sqrtf(dx * dx + dy * dy);
            float cov = clampf(radius - d + 0.5f, 0.f, 1.f);
            if (cov > 0.f) line[x] = blend(line[x], color, (u32)(cov * 255.f));
        }
    }
}

void draw_ring(DrawCtx *ctx, float cx, float cy, float radius, float thickness, Color c) {
    { float k = sc(ctx); cx *= k; cy *= k; radius *= k; thickness *= k; }
    Rect cl = clip_of(ctx);
    float outer = radius + thickness * 0.5f + 1.f;
    int xs = imax((int)floorf(cx - outer), (int)cl.x);
    int ys = imax((int)floorf(cy - outer), (int)cl.y);
    int xe = imin((int)ceilf(cx + outer), (int)ceilf(rect_right(cl)));
    int ye = imin((int)ceilf(cy + outer), (int)ceilf(rect_bottom(cl)));
    xs = imax(xs, 0); ys = imax(ys, 0); xe = imin(xe, ctx->w); ye = imin(ye, ctx->h);
    u32 color = color_to_u32(c);
    float half = thickness * 0.5f;
    for (int y = ys; y < ye; y++) {
        u32 *line = ctx->pixels + (size_t)y * ctx->stride;
        float dy = y + 0.5f - cy;
        for (int x = xs; x < xe; x++) {
            float dx = x + 0.5f - cx;
            float d = sqrtf(dx * dx + dy * dy);
            float cov = clampf(half - fabsf(d - radius) + 0.5f, 0.f, 1.f);
            if (cov > 0.f) line[x] = blend(line[x], color, (u32)(cov * 255.f));
        }
    }
}

void draw_linear_gradient(DrawCtx *ctx, Rect r, Color top, Color bottom) {
    { float k = sc(ctx); r = rect(r.x * k, r.y * k, r.w * k, r.h * k); }
    Rect cl = clip_of(ctx);
    int ys = imax((int)floorf(r.y), (int)cl.y), ye = imin((int)ceilf(rect_bottom(r)), (int)ceilf(rect_bottom(cl)));
    ys = imax(ys, 0); ye = imin(ye, ctx->h);
    float h = r.h > 0.f ? r.h : 1.f;
    for (int y = ys; y < ye; y++) {
        float t = ((y + 0.5f) - r.y) / h;
        Color c = mixc(top, bottom, t);
        draw_rect(ctx, rect(r.x, (float)y, r.w, 1.f), c);
    }
}

void draw_vignette(DrawCtx *ctx, Rect r, Color center, Color edge) {
    { float k = sc(ctx); r = rect(r.x * k, r.y * k, r.w * k, r.h * k); }
    // Cheap radial-ish falloff using two stacked gradients.
    (void)center;
    draw_linear_gradient(ctx, rect(r.x, r.y, r.w, r.h * 0.35f), edge, rgba(0, 0, 0, 0));
    draw_linear_gradient(ctx, rect(r.x, rect_bottom(r) - r.h * 0.45f, r.w, r.h * 0.45f), rgba(0, 0, 0, 0), edge);
}

// ---------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// Coverage -> alpha: stem darkening
// ---------------------------------------------------------------------------
//
// `g_glyph_mask` holds the fraction of each pixel the glyph outline covers.
// Blending that straight onto the surface is only correct on a light background.
// Measured on our own body text at 13.5px, a full string rasterised to
//   21 pixels at >=78% coverage, and 319 pixels at partial coverage.
// That is 94% partial: no stem ever reaches full intensity, so small text reads
// as dim, broken mush instead of crisp strokes.
//
// Oversampling cannot fix this — I tested 4x supersampling with a box filter and
// it produced 13 solid pixels (worse, if anything). The outline really is thin at
// this size; the fix is to thicken the ink, which is exactly what FreeType's
// light stem darkening and Windows/Skia gamma tables do.
//
//   cov' = cov + K * cov * (1 - cov)      peak boost at 50% coverage
//   clip, then gamma                      slight pull toward full intensity
//
// K = 0.55 measured 21 -> 58 solid pixels (+26% ink) without visibly bolding the
// face at 13.5px. The whole thing is a 256-entry lookup, built once.
#define STEM_DARKEN  0.55f
#define TEXT_GAMMA   1.15f

// Glyph supersampling. Layout is in logical pixels and glyphs are rasterised at
// `raster_px`; a stem in Manrope is ~100/2000 em, which at 13.5px is 0.68px —
// narrower than one device pixel, so the mask is inherently partial and the
// stroke breaks into fragments. Rendering each glyph at SS x and box-filtering
// down restores a smooth, correct stroke envelope: this is exactly what a
// display scaled to 125%/150% does to the whole buffer, which is why the app
// looked smoother to the user than the 1:1 capture does here.
//
// Only glyphs are supersampled. Shapes stay at 1:1 because they are already
// analytically antialiased by their distance fields.
#define GLYPH_SS 3

static u8 g_cov_lut[256];
static float g_cov_lut_for_px = 0.f;

// The optical correction depends on the SIZE the glyphs are rasterised at,
// because that is what decides whether a stem is thinner than a pixel.
//
// At 13.5px a Manrope stem is ~0.68 device pixels: it can never reach full
// coverage, so the mask is 94% partial and the text reads as broken mush.
// Darkening the ink (K = 0.55) is the right correction AT THAT SIZE.
//
// At 150% the same stem is a full 1.02 device pixels. It already reaches full
// coverage on its own, so applying the same boost there does the opposite of
// help: it thickens strokes that were already solid and pushes the antialiased
// edge outward, which reads as soft, heavy text. The table used to be a single
// global built once from a fixed 13.5px assumption and applied at every scale,
// so the hi-dpi render got a low-dpi correction.
//
// Taper the boost with the rasterised size and drop it once stems are
// comfortably wider than a pixel. TEXT_GAMMA stays: it is part of the
// linear-vs-sRGB blending correction, which is size-independent.
#define STEM_FULL_PX  10.5f   // at or below: full darkening (small text)
#define STEM_NONE_PX  20.f    // at or above: no extra ink (stems are solid)

static void build_coverage_lut(float raster_px) {
    float k_scale = 1.f;
    if (raster_px >= STEM_NONE_PX) k_scale = 0.f;
    else if (raster_px > STEM_FULL_PX)
        k_scale = (STEM_NONE_PX - raster_px) / (STEM_NONE_PX - STEM_FULL_PX);
    float k = STEM_DARKEN * k_scale;
    for (int i = 0; i < 256; i++) {
        float c = (float)i / 255.f;
        float v = c + k * c * (1.f - c);
        if (v > 1.f) v = 1.f;
        v = powf(v, TEXT_GAMMA);
        int n = (int)(v * 255.f + 0.5f);
        if (n < 0) n = 0;
        if (n > 255) n = 255;
        g_cov_lut[i] = (u8)n;
    }
    g_cov_lut_for_px = raster_px;
}

// The table is shared by every font, so rebuild it when the font being drawn
// rasterises at a materially different size. 256 powf calls, and only on a size
// change -- never per glyph.
static void ensure_coverage_lut(float raster_px) {
    float d = raster_px - g_cov_lut_for_px;
    if (d < 0.f) d = -d;
    if (g_cov_lut_for_px == 0.f || d > 0.75f) build_coverage_lut(raster_px);
}

static u8 *ensure_mask(int needed) {
    if (needed > g_glyph_cap) {
        free(g_glyph_mask);
        g_glyph_mask = (u8 *)malloc(needed);
        g_glyph_cap = needed;
    }
    return g_glyph_mask;
}

static float scale_for(FontSlot *f) {
    return stbtt_ScaleForPixelHeight(&f->info, f->raster_px);
}

// Same mapping at `mult` times the size, for supersampled glyph rasterisation.
static float scale_for_ss(FontSlot *f, float mult) {
    return stbtt_ScaleForPixelHeight(&f->info, f->raster_px * mult);
}

float draw_font_line_height(int font) {
    if (font < 0 || font >= FONT_COUNT || !g_fonts[font].loaded) return 16.f;
    FontSlot *f = &g_fonts[font];
    if (f->dw) {
        // DirectWrite metrics are in device pixels at raster_px; the layout
        // works in logical units, so divide out the DPI scale.
        float k = f->raster_px > 0.f ? f->px_size / f->raster_px : 1.f;
        return (dw_glyph_ascent(f->dw, f->raster_px) +
                dw_glyph_descent(f->dw, f->raster_px) +
                dw_glyph_line_gap(f->dw, f->raster_px)) * k;
    }
    int a, d, g;
    stbtt_GetFontVMetrics(&f->info, &a, &d, &g);
    float s = scale_for(f);
    return (a - d + g) * s / f->raster_px * f->px_size;
}

float draw_font_ascent(int font) {
    if (font < 0 || font >= FONT_COUNT || !g_fonts[font].loaded) return 12.f;
    FontSlot *f = &g_fonts[font];
    if (f->dw) {
        float k = f->raster_px > 0.f ? f->px_size / f->raster_px : 1.f;
        return dw_glyph_ascent(f->dw, f->raster_px) * k;
    }
    int a, d, g;
    stbtt_GetFontVMetrics(&f->info, &a, &d, &g);
    float s = scale_for(f);
    return a * s / f->raster_px * f->px_size;
}

static int utf8_next(const char *s, u32 *cp) {
    const unsigned char *u = (const unsigned char *)s;
    if (u[0] < 0x80) { *cp = u[0]; return 1; }
    if ((u[0] & 0xE0) == 0xC0) { *cp = ((u[0] & 0x1F) << 6) | (u[1] & 0x3F); return 2; }
    if ((u[0] & 0xF0) == 0xE0) { *cp = ((u[0] & 0x0F) << 12) | ((u[1] & 0x3F) << 6) | (u[2] & 0x3F); return 3; }
    if ((u[0] & 0xF8) == 0xF0) { *cp = ((u[0] & 0x07) << 18) | ((u[1] & 0x3F) << 12) | ((u[2] & 0x3F) << 6) | (u[3] & 0x3F); return 4; }
    *cp = '?'; return 1;
}

// Physical advance: `s` maps font units straight onto raster_px, so this is the
// number of DEVICE pixels the pen moves. Drawing code must use this one.
static float glyph_advance_px(FontSlot *f, u32 cp) {
    if (f->dw) return dw_glyph_advance(f->dw, (unsigned int)cp, f->raster_px);
    int adv, lsb;
    float s = scale_for(f);
    stbtt_GetCodepointHMetrics(&f->info, (int)cp, &adv, &lsb);
    return (float)adv * s;
}

// Logical advance: what layout code should use for measuring, so that metrics
// are identical at every DPI (a 480px column stays 480 logical px wide).
static float glyph_advance(FontSlot *f, u32 cp) {
    return glyph_advance_px(f, cp) * ((float)f->px_size / f->raster_px);
}

float draw_text_widthn(DrawCtx *ctx, int font, const char *text, int n) {
    (void)ctx;
    if (font < 0 || font >= FONT_COUNT || !g_fonts[font].loaded) return 0.f;
    FontSlot *f = &g_fonts[font];
    float x = 0.f;
    const char *p = text, *end = text + n;
    u32 prev = 0;
    while (p < end && *p) {
        u32 cp;
        int step = utf8_next(p, &cp);
        if (prev) {
            // Kern must be converted to LOGICAL units like the advance is,
            // otherwise the measured width and the drawn width disagree and the
            // layout drifts (this is what squashed word spacing).
            x += stbtt_GetCodepointKernAdvance(&f->info, (int)prev, (int)cp)
                 * scale_for(f) * ((float)f->px_size / f->raster_px);
        }
        x += glyph_advance(f, cp);
        prev = cp;
        p += step;
    }
    return x;
}

float draw_text_width(DrawCtx *ctx, int font, const char *text) {
    return draw_text_widthn(ctx, font, text, (int)strlen(text));
}

// DirectWrite text path.
//
// The mask DirectWrite returns is already hinted and gamma-corrected for GDI
// Classic rendering, so none of the stb path's compensations apply: no 3x
// supersampling (it would blur a mask that is already pixel-snapped), and no
// stem-darkening LUT (DirectWrite has already applied its own, and doubling it
// would embolden the text). Coverage is blended straight onto the surface with
// the gamma-correct mix, because the destination is dark.
static float draw_textn_dw(DrawCtx *ctx, FontSlot *f, const char *text, int n,
                           float x, float y, Color c) {
    float k = sc(ctx);
    float px = f->raster_px;
    float pen = x * k;
    float baseline = y * k + dw_glyph_ascent(f->dw, px);
    const char *p = text, *end = text + n;
    u32 color = color_to_u32(c);
    if (!g_gamma_ready) build_gamma_tables();

    while (p < end && *p) {
        u32 cp;
        int step = utf8_next(p, &cp);
        unsigned char *mask = NULL;
        int mw = 0, mh = 0;
        float offx = 0.f, offy = 0.f;
        if (dw_glyph_mask(f->dw, (unsigned int)cp, px, &mask, &mw, &mh, &offx, &offy) &&
            mask && mw > 0 && mh > 0) {
            // Round the destination to whole pixels: a hinted mask sampled at a
            // fractional origin is exactly the blur this change removes.
            int ox = (int)floorf(pen + offx + 0.5f);
            int oy = (int)floorf(baseline + offy + 0.5f);
            for (int gy = 0; gy < mh; gy++) {
                const unsigned char *row = mask + (size_t)gy * mw;
                for (int gx = 0; gx < mw; gx++) {
                    u32 a = row[gx];
                    if (!a) continue;
                    u32 cov = (a * c.a + 127) / 255;
                    if (cov) mix_px_glyph(ctx, ox + gx, oy + gy, color, cov);
                }
            }
            free(mask);
        }
        pen += glyph_advance_px(f, cp);
        p += step;
    }
    return (pen - x * k) / k;
}

float draw_textn(DrawCtx *ctx, int font, const char *text, int n, float x, float y, Color c) {
    if (font < 0 || font >= FONT_COUNT || !g_fonts[font].loaded) return 0.f;
    FontSlot *f = &g_fonts[font];
    if (f->dw) return draw_textn_dw(ctx, f, text, n, x, y, c);
    float k = sc(ctx);
    x *= k; y *= k;
    float s = scale_for(f);
    int ascent, descent, linegap;
    stbtt_GetFontVMetrics(&f->info, &ascent, &descent, &linegap);
    // `s` already maps font units to f->raster_px pixels. Multiplying by
    // px_size/raster_px again (as the old code did) rescaled the glyphs a second
    // time and put every baseline on a fractional row, which is what smeared the
    // text. At 100% DPI raster_px == px_size, so the correct offset is just ascent.
    float base_off = ascent * s;
    float pen = x;
    const char *p = text, *end = text + n;
    u32 prev = 0;
    u32 color = color_to_u32(c);
    // Supersampled glyph rasterisation state.
    float ss = (float)GLYPH_SS;
    float s_ss = scale_for_ss(f, ss);
    // Accumulated sub-pixel correction from snapping each glyph to the
    // supersample grid. Folding it back in keeps the pen's true position, so
    // snapping the rasterisation does not change the layout.
    float last_phase = 0.f;
    float inv_ss = 1.f / ss;
    ensure_mask((int)(f->raster_px * ss * 2.f + 8.f) * (int)(f->raster_px * ss * 2.f + 8.f) + 4);
    while (p < end && *p) {
        u32 cp;
        int step = utf8_next(p, &cp);
        if (prev) {
            float k = stbtt_GetCodepointKernAdvance(&f->info, (int)prev, (int)cp) * s;
            pen += k;
        }
        int gx0, gy0, gx1, gy1;
        stbtt_GetCodepointBitmapBox(&f->info, (int)cp, s_ss, s_ss, &gx0, &gy0, &gx1, &gy1);
        int gw = gx1 - gx0, gh = gy1 - gy0;
        if (gw > 0 && gh > 0) {
            int need = gw * gh;
            if (need > g_glyph_cap) ensure_mask(need);
            stbtt_MakeCodepointBitmap(&f->info, g_glyph_mask, gw, gh, gw, s_ss, s_ss, (int)cp);
            // Snap the glyph origin to the SUPERSAMPLE grid, not to a whole pixel.
            //
            // The mask is ss x larger than the final image, and the box filter
            // below averages subsamples into cells starting at dx=0 -- it assumes
            // subsample 0 is the top-left of a device pixel. That only holds when
            // the glyph origin is an exact multiple of ss. It was being snapped to
            // a whole *device* pixel instead (`(int)(pen + 0.5f)`), which leaves an
            // arbitrary supersample phase: for a 1/3-phase origin the filter
            // averages samples (1,2,3) of a pixel instead of (0,1,2), so the
            // accumulated coverage shifts by a third of a pixel. The visible
            // result is a stem that is slightly too wide and smeared across two
            // columns, worst on small type where a stem is barely one pixel.
            //
            // Rounding the origin to a multiple of ss makes the filter phase
            // correct by construction. The same rounding is applied to the
            // advance below, so inter-glyph spacing is unchanged.
            float ox = pen + (float)gx0 * inv_ss;
            float oy = y + base_off + (float)gy0 * inv_ss;
            float snapped_x = floorf(ox * (float)GLYPH_SS + 0.5f) * inv_ss;
            float snapped_y = floorf(oy * (float)GLYPH_SS + 0.5f) * inv_ss;
            last_phase = snapped_x - ox;
            int px0 = (int)(snapped_x + 0.5f);
            int py0 = (int)(snapped_y + 0.5f);
            ensure_coverage_lut(f->raster_px);
            int dw = (gw + GLYPH_SS - 1) / GLYPH_SS;
            int dh = (gh + GLYPH_SS - 1) / GLYPH_SS;
            for (int dy = 0; dy < dh; dy++) {
                for (int dx = 0; dx < dw; dx++) {
                    // Box filter the ss x ss subsamples covering this device pixel.
                    u32 acc = 0, n = 0;
                    for (int sy = 0; sy < GLYPH_SS; sy++) {
                        int yy = dy * GLYPH_SS + sy;
                        if (yy >= gh) break;
                        const u8 *row = g_glyph_mask + yy * gw;
                        for (int sx = 0; sx < GLYPH_SS; sx++) {
                            int xx = dx * GLYPH_SS + sx;
                            if (xx >= gw) break;
                            acc += row[xx];
                            n++;
                        }
                    }
                    if (!n || !acc) continue;
                    u32 m = acc / n;
                    if (!m) continue;
                    u32 cov = (u32)(g_cov_lut[m] * c.a / 255);
                    if (cov) {
                        if (!g_gamma_ready) build_gamma_tables();
                        mix_px_glyph(ctx, px0 + dx, py0 + dy, color, cov);
                    }
                }
            }
        }
        pen += glyph_advance_px(f, cp) + last_phase;
        prev = cp;
        p += step;
    }
    return (pen - x) / k;   // width back in logical units
}

float draw_text(DrawCtx *ctx, int font, const char *text, float x, float y, Color c) {
    return draw_textn(ctx, font, text, (int)strlen(text), x, y, c);
}

void draw_text_right(DrawCtx *ctx, int font, const char *t, float right_x, float y, Color c) {
    draw_text(ctx, font, t, right_x - draw_text_width(ctx, font, t), y, c);
}

void draw_text_center(DrawCtx *ctx, int font, const char *t, Rect r, Color c) {
    float w = draw_text_width(ctx, font, t);
    float lh = draw_font_line_height(font);
    draw_text(ctx, font, t, r.x + (r.w - w) * 0.5f, r.y + (r.h - lh) * 0.5f, c);
}

float draw_text_ellipsis(DrawCtx *ctx, int font, const char *text, float x, float y, float max_w, Color c) {
    float full = draw_text_width(ctx, font, text);
    if (full <= max_w) return draw_text(ctx, font, text, x, y, c);
    const char *dots = "\xe2\x80\xa6";
    float dw = draw_text_width(ctx, font, dots);
    int n = (int)strlen(text);
    while (n > 0) {
        n--;
        // do not split a UTF-8 sequence
        while (n > 0 && ((unsigned char)text[n] & 0xC0) == 0x80) n--;
        if (draw_text_widthn(ctx, font, text, n) + dw <= max_w) break;
    }
    float w = draw_textn(ctx, font, text, n, x, y, c);
    draw_text(ctx, font, dots, x + w, y, c);
    return w + dw;
}

float draw_text_wrapped(DrawCtx *ctx, int font, const char *text, Rect box, Color c, float line_gap) {
    float lh = draw_font_line_height(font) + line_gap;
    float y = box.y;
    const char *p = text;
    while (*p) {
        // find the longest prefix that fits, breaking at spaces
        const char *line_start = p;
        const char *last_space = NULL;
        const char *q = p;
        while (*q) {
            if (*q == ' ') last_space = q;
            if (*q == '\n') break;
            float w = draw_text_widthn(ctx, font, line_start, (int)(q - line_start + 1));
            if (w > box.w) {
                if (last_space && last_space > line_start) {
                    q = last_space;
                }
                break;
            }
            q++;
        }
        if (*q == '\n') {
            draw_textn(ctx, font, line_start, (int)(q - line_start), box.x, y, c);
            p = q + 1;
        } else {
            draw_textn(ctx, font, line_start, (int)(q - line_start), box.x, y, c);
            p = q;
            while (*p == ' ') p++;
        }
        y += lh;
        if (y > rect_bottom(box) + lh) break;
    }
    return y;
}

// ---------------------------------------------------------------------------
// Icons (procedural, 24-unit design grid)
// ---------------------------------------------------------------------------

static void ic(DrawCtx *ctx, Rect b, float ux, float uy, Color c, float sw) {
    draw_line(ctx, b.x + ux * b.w / 24.f, b.y + uy * b.h / 24.f,
              b.x + ux * b.w / 24.f, b.y + uy * b.h / 24.f, 0.f, c);
    (void)sw;
}

// helper: map 0..24 grid to box
#define ICX(u) (b.x + (u) * b.w / 24.f)
#define ICY(v) (b.y + (v) * b.h / 24.f)

static void icon_line(DrawCtx *ctx, Rect b, float x0, float y0, float x1, float y1, Color c, float sw) {
    draw_line(ctx, ICX(x0), ICY(y0), ICX(x1), ICY(y1), sw, c);
}

void draw_icon(DrawCtx *ctx, IconId icon, Rect b, Color c, float stroke) {
    { float k = sc(ctx); b = rect(b.x * k, b.y * k, b.w * k, b.h * k); stroke *= k; }
    float sw = stroke * b.w / 24.f;
    switch (icon) {
    case ICON_HOME:
        icon_line(ctx, b, 4, 11.5f, 12, 4.5f, c, sw);
        icon_line(ctx, b, 12, 4.5f, 20, 11.5f, c, sw);
        icon_line(ctx, b, 6.5f, 10.5f, 6.5f, 19.5f, c, sw);
        icon_line(ctx, b, 17.5f, 10.5f, 17.5f, 19.5f, c, sw);
        icon_line(ctx, b, 6.5f, 19.5f, 17.5f, 19.5f, c, sw);
        break;
    case ICON_GRID:
        draw_round_rect_ex(ctx, rect(ICX(4), ICY(4), b.w * 6.5f / 24.f, b.h * 6.5f / 24.f), sw * 0.8f, rgba(0,0,0,0), c, sw * 0.7f);
        draw_round_rect_ex(ctx, rect(ICX(13.5f), ICY(4), b.w * 6.5f / 24.f, b.h * 6.5f / 24.f), sw * 0.8f, rgba(0,0,0,0), c, sw * 0.7f);
        draw_round_rect_ex(ctx, rect(ICX(4), ICY(13.5f), b.w * 6.5f / 24.f, b.h * 6.5f / 24.f), sw * 0.8f, rgba(0,0,0,0), c, sw * 0.7f);
        draw_round_rect_ex(ctx, rect(ICX(13.5f), ICY(13.5f), b.w * 6.5f / 24.f, b.h * 6.5f / 24.f), sw * 0.8f, rgba(0,0,0,0), c, sw * 0.7f);
        break;
    case ICON_RECORD:
        draw_circle(ctx, ICX(12), ICY(12), b.w * 6.5f / 24.f, c);
        break;
    case ICON_SPARK:
        icon_line(ctx, b, 12, 3.5f, 14.2f, 9.8f, c, sw * 0.8f);
        icon_line(ctx, b, 14.2f, 9.8f, 20.5f, 12, c, sw * 0.8f);
        icon_line(ctx, b, 20.5f, 12, 14.2f, 14.2f, c, sw * 0.8f);
        icon_line(ctx, b, 14.2f, 14.2f, 12, 20.5f, c, sw * 0.8f);
        icon_line(ctx, b, 12, 20.5f, 9.8f, 14.2f, c, sw * 0.8f);
        icon_line(ctx, b, 9.8f, 14.2f, 3.5f, 12, c, sw * 0.8f);
        icon_line(ctx, b, 3.5f, 12, 9.8f, 9.8f, c, sw * 0.8f);
        icon_line(ctx, b, 9.8f, 9.8f, 12, 3.5f, c, sw * 0.8f);
        break;
    case ICON_GEAR:
        draw_ring(ctx, ICX(12), ICY(12), b.w * 4.2f / 24.f, sw * 0.9f, c);
        for (int i = 0; i < 8; i++) {
            float a = (float)i * ROYAL_PI / 4.f;
            float r0 = b.w * 6.6f / 24.f, r1 = b.w * 8.6f / 24.f;
            draw_line(ctx, ICX(12) + cosf(a) * r0, ICY(12) + sinf(a) * r0,
                      ICX(12) + cosf(a) * r1, ICY(12) + sinf(a) * r1, sw * 1.1f, c);
        }
        break;
    case ICON_INFO:
        draw_ring(ctx, ICX(12), ICY(12), b.w * 8.f / 24.f, sw * 0.8f, c);
        draw_circle(ctx, ICX(12), ICY(7.5f), sw * 0.75f, c);
        icon_line(ctx, b, 12, 10.5f, 12, 17.f, c, sw * 0.9f);
        break;
    case ICON_PLAY:
        draw_line(ctx, ICX(8), ICY(5.5f), ICX(18.5f), ICY(12), sw * 1.1f, c);
        draw_line(ctx, ICX(18.5f), ICY(12), ICX(8), ICY(18.5f), sw * 1.1f, c);
        draw_line(ctx, ICX(8), ICY(18.5f), ICX(8), ICY(5.5f), sw * 1.1f, c);
        break;
    case ICON_PAUSE:
        draw_round_rect(ctx, rect(ICX(8), ICY(6), b.w * 2.6f / 24.f, b.h * 12.f / 24.f), sw * 0.5f, c);
        draw_round_rect(ctx, rect(ICX(13.4f), ICY(6), b.w * 2.6f / 24.f, b.h * 12.f / 24.f), sw * 0.5f, c);
        break;
    case ICON_STOP:
        draw_round_rect(ctx, rect(ICX(7), ICY(7), b.w * 10.f / 24.f, b.h * 10.f / 24.f), sw * 0.6f, c);
        break;
    case ICON_PLUS:
        icon_line(ctx, b, 12, 5.5f, 12, 18.5f, c, sw);
        icon_line(ctx, b, 5.5f, 12, 18.5f, 12, c, sw);
        break;
    case ICON_TRASH:
        icon_line(ctx, b, 5.5f, 7.f, 18.5f, 7.f, c, sw);
        icon_line(ctx, b, 9.5f, 4.5f, 14.5f, 4.5f, c, sw);
        draw_round_rect_ex(ctx, rect(ICX(7), ICY(7), b.w * 10.f / 24.f, b.h * 12.f / 24.f), 2.f, rgba(0,0,0,0), c, sw * 0.7f);
        icon_line(ctx, b, 10.5f, 10.f, 10.5f, 16.f, c, sw * 0.7f);
        icon_line(ctx, b, 13.5f, 10.f, 13.5f, 16.f, c, sw * 0.7f);
        break;
    case ICON_EDIT:
        icon_line(ctx, b, 5.5f, 18.5f, 9.f, 17.7f, c, sw * 0.8f);
        icon_line(ctx, b, 5.5f, 18.5f, 6.3f, 15.f, c, sw * 0.8f);
        icon_line(ctx, b, 6.3f, 15.f, 15.5f, 5.8f, c, sw * 0.8f);
        icon_line(ctx, b, 15.5f, 5.8f, 18.2f, 8.5f, c, sw * 0.8f);
        icon_line(ctx, b, 18.2f, 8.5f, 9.f, 17.7f, c, sw * 0.8f);
        break;
    case ICON_CHECK:
        icon_line(ctx, b, 5.5f, 12.5f, 10.f, 17.f, c, sw);
        icon_line(ctx, b, 10.f, 17.f, 18.5f, 7.f, c, sw);
        break;
    case ICON_CHEVRON_LEFT:
        icon_line(ctx, b, 14.f, 6.f, 8.f, 12, c, sw);
        icon_line(ctx, b, 8.f, 12, 14.f, 18.f, c, sw);
        break;
    case ICON_CHEVRON_RIGHT:
        icon_line(ctx, b, 10.f, 6.f, 16.f, 12, c, sw);
        icon_line(ctx, b, 16.f, 12, 10.f, 18.f, c, sw);
        break;
    case ICON_CHEVRON_DOWN:
        icon_line(ctx, b, 6.f, 10.f, 12, 16.f, c, sw);
        icon_line(ctx, b, 12, 16.f, 18.f, 10.f, c, sw);
        break;
    case ICON_SEARCH:
        draw_ring(ctx, ICX(10.5f), ICY(10.5f), b.w * 5.4f / 24.f, sw * 0.8f, c);
        icon_line(ctx, b, 14.5f, 14.5f, 19.f, 19.f, c, sw);
        break;
    case ICON_CLOCK:
        draw_ring(ctx, ICX(12), ICY(12), b.w * 8.f / 24.f, sw * 0.8f, c);
        icon_line(ctx, b, 12, 7.5f, 12, 12, c, sw * 0.8f);
        icon_line(ctx, b, 12, 12, 15.5f, 14.f, c, sw * 0.8f);
        break;
    case ICON_BOLT:
        icon_line(ctx, b, 13.5f, 4.f, 7.f, 13.f, c, sw * 0.9f);
        icon_line(ctx, b, 7.f, 13.f, 11.5f, 13.f, c, sw * 0.9f);
        icon_line(ctx, b, 11.5f, 13.f, 10.f, 20.f, c, sw * 0.9f);
        icon_line(ctx, b, 10.f, 20.f, 17.f, 10.5f, c, sw * 0.9f);
        icon_line(ctx, b, 17.f, 10.5f, 12.5f, 10.5f, c, sw * 0.9f);
        icon_line(ctx, b, 12.5f, 10.5f, 13.5f, 4.f, c, sw * 0.9f);
        break;
    case ICON_SHIELD:
        draw_round_rect_ex(ctx, rect(ICX(5.5f), ICY(4.5f), b.w * 13.f / 24.f, b.h * 15.f / 24.f), b.w * 6.f / 24.f, rgba(0,0,0,0), c, sw * 0.8f);
        icon_line(ctx, b, 9.f, 12.f, 11.5f, 14.5f, c, sw * 0.9f);
        icon_line(ctx, b, 11.5f, 14.5f, 15.5f, 9.f, c, sw * 0.9f);
        break;
    case ICON_CURSOR:
        icon_line(ctx, b, 6.f, 4.5f, 6.f, 18.5f, c, sw * 0.8f);
        icon_line(ctx, b, 6.f, 4.5f, 16.5f, 12.f, c, sw * 0.8f);
        icon_line(ctx, b, 16.5f, 12.f, 11.f, 12.8f, c, sw * 0.8f);
        icon_line(ctx, b, 11.f, 12.8f, 13.f, 18.f, c, sw * 0.8f);
        icon_line(ctx, b, 13.f, 18.f, 6.f, 18.5f, c, sw * 0.8f);
        break;
    case ICON_KEYBOARD:
        draw_round_rect_ex(ctx, rect(ICX(3), ICY(7), b.w * 18.f / 24.f, b.h * 10.f / 24.f), 2.4f, rgba(0,0,0,0), c, sw * 0.7f);
        icon_line(ctx, b, 7.f, 11.f, 7.f, 11.f, c, sw * 1.2f);
        icon_line(ctx, b, 10.f, 11.f, 10.f, 11.f, c, sw * 1.2f);
        icon_line(ctx, b, 13.f, 11.f, 13.f, 11.f, c, sw * 1.2f);
        icon_line(ctx, b, 16.f, 11.f, 16.f, 11.f, c, sw * 1.2f);
        icon_line(ctx, b, 8.f, 14.f, 16.f, 14.f, c, sw * 0.9f);
        break;
    case ICON_LAYERS:
        icon_line(ctx, b, 12, 4.5f, 20, 8.5f, c, sw * 0.8f);
        icon_line(ctx, b, 20, 8.5f, 12, 12.5f, c, sw * 0.8f);
        icon_line(ctx, b, 12, 12.5f, 4, 8.5f, c, sw * 0.8f);
        icon_line(ctx, b, 4, 8.5f, 12, 4.5f, c, sw * 0.8f);
        icon_line(ctx, b, 4.6f, 12.5f, 12, 16.3f, c, sw * 0.8f);
        icon_line(ctx, b, 12, 16.3f, 19.4f, 12.5f, c, sw * 0.8f);
        break;
    case ICON_BOOK:
        icon_line(ctx, b, 5.5f, 5.5f, 5.5f, 18.5f, c, sw * 0.8f);
        icon_line(ctx, b, 5.5f, 18.5f, 18.f, 18.5f, c, sw * 0.8f);
        icon_line(ctx, b, 18.f, 18.5f, 18.f, 5.5f, c, sw * 0.8f);
        icon_line(ctx, b, 18.f, 5.5f, 8.5f, 5.5f, c, sw * 0.8f);
        icon_line(ctx, b, 8.5f, 5.5f, 5.5f, 8.5f, c, sw * 0.8f);
        icon_line(ctx, b, 8.5f, 5.5f, 8.5f, 18.5f, c, sw * 0.7f);
        break;
    case ICON_DOWNLOAD:
        icon_line(ctx, b, 12, 4.f, 12, 15.f, c, sw * 0.9f);
        icon_line(ctx, b, 7.f, 10.5f, 12, 15.5f, c, sw * 0.9f);
        icon_line(ctx, b, 12, 15.5f, 17.f, 10.5f, c, sw * 0.9f);
        icon_line(ctx, b, 5.f, 19.f, 19.f, 19.f, c, sw * 0.9f);
        break;
    case ICON_CLOSE:
        icon_line(ctx, b, 6.5f, 6.5f, 17.5f, 17.5f, c, sw);
        icon_line(ctx, b, 17.5f, 6.5f, 6.5f, 17.5f, c, sw);
        break;
    default:
        break;
    }
}

// ---------------------------------------------------------------------------
// Bitmap
// ---------------------------------------------------------------------------
void draw_bitmap(DrawCtx *ctx, const Bitmap *bmp, Rect dst, float opacity) {
    { float k = sc(ctx); dst = rect(dst.x * k, dst.y * k, dst.w * k, dst.h * k); }
    if (!bmp || !bmp->pixels || bmp->w <= 0 || bmp->h <= 0) return;
    if (opacity <= 0.f) return;
    Rect cl = clip_of(ctx);
    int x0 = imax((int)floorf(dst.x), (int)cl.x), y0 = imax((int)floorf(dst.y), (int)cl.y);
    int x1 = imin((int)ceilf(rect_right(dst)), (int)ceilf(rect_right(cl)));
    int y1 = imin((int)ceilf(rect_bottom(dst)), (int)ceilf(rect_bottom(cl)));
    x0 = imax(x0, 0); y0 = imax(y0, 0); x1 = imin(x1, ctx->w); y1 = imin(y1, ctx->h);
    float sx = bmp->w / dst.w, sy = bmp->h / dst.h;
    u32 global = (u32)(clampf(opacity, 0.f, 1.f) * 255.f);
    for (int y = y0; y < y1; y++) {
        u32 *line = ctx->pixels + (size_t)y * ctx->stride;
        int syy = imin((int)((y + 0.5f - dst.y) * sy), bmp->h - 1);
        for (int x = x0; x < x1; x++) {
            int sxx = imin((int)((x + 0.5f - dst.x) * sx), bmp->w - 1);
            u32 s = bmp->pixels[(size_t)syy * bmp->w + sxx];
            u32 sa = (s >> 24) & 255;
            if (!sa) continue;
            u32 a = (sa * global) / 255;
            line[x] = blend(line[x], s, a);
        }
    }
}
