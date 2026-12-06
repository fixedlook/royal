#include "draw.h"

#define STB_TRUETYPE_IMPLEMENTATION
#include "../vendors/stb/stb_truetype.h"

// ---------------------------------------------------------------------------
// Font registry
// ---------------------------------------------------------------------------

typedef struct {
    stbtt_fontinfo info;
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

void draw_push_clip(DrawCtx *ctx, Rect r) {
    if (ctx->clip_depth >= MAX_CLIP) return;
    Rect base = ctx->clip[ctx->clip_depth - 1];
    Rect out = r;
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

static inline Rect clip_of(DrawCtx *ctx) { return ctx->clip[ctx->clip_depth - 1]; }

static inline void put_px(DrawCtx *ctx, int x, int y, u32 color) {
    if (x < 0 || y < 0 || x >= ctx->w || y >= ctx->h) return;
    Rect cl = clip_of(ctx);
    if (x < cl.x || y < cl.y || x >= rect_right(cl) || y >= rect_bottom(cl)) return;
    ctx->pixels[(size_t)y * ctx->stride + x] = color;
}

// Blend a solid color with coverage into one pixel.
static inline void mix_px(DrawCtx *ctx, int x, int y, u32 color, u32 cov) {
    if (cov == 0) return;
    if (x < 0 || y < 0 || x >= ctx->w || y >= ctx->h) return;
    Rect cl = clip_of(ctx);
    if (x < cl.x || y < cl.y || x >= rect_right(cl) || y >= rect_bottom(cl)) return;
    size_t i = (size_t)y * ctx->stride + x;
    ctx->pixels[i] = blend(ctx->pixels[i], color, cov);
}

// ---------------------------------------------------------------------------
// Shapes
// ---------------------------------------------------------------------------

void draw_rect(DrawCtx *ctx, Rect r, Color c) {
    if (c.a == 0) return;
    if (r.w <= 0 || r.h <= 0) return;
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

void draw_round_rect_ex(DrawCtx *ctx, Rect r, float radius, Color fill, Color border, float border_w) {
    float rad = fminf(radius, fminf(r.w, r.h) * 0.5f);
    if (fill.a) {
        draw_round_rect(ctx, r, rad, fill);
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
    // Radial falloff built from concentric ellipses — no per-pixel sqrt cost
    // beyond what the software renderer already pays.
    int steps = 26;
    for (int i = steps; i >= 1; i--) {
        float t = i / (float)steps;          // 1 = outer
        float rx = radius_x * t;
        float ry = radius_y * t;
        u8 a = (u8)(c.a * (1.f - t) * (1.f - t) * 0.42f);
        if (!a) continue;
        Rect rr = rect(cx - rx, cy - ry, rx * 2.f, ry * 2.f);
        draw_round_rect(ctx, rr, fminf(rx, ry), color_a(c, a));
    }
}

void draw_sparkline(DrawCtx *ctx, Rect r, const float *pts, int n, Color stroke, Color fill) {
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
    if (fabsf(sweep_deg) < 0.5f) return;
    float a0 = start_deg * ROYAL_PI / 180.f;
    float amax = sweep_deg * ROYAL_PI / 180.f;
    int steps = imax(4, (int)(fabsf(sweep_deg) / 2.5f));
    float x0 = cx + cosf(a0) * radius, y0 = cy + sinf(a0) * radius;
    for (int i = 1; i <= steps; i++) {
        float a = a0 + amax * (i / (float)steps);
        float x1 = cx + cosf(a) * radius, y1 = cy + sinf(a) * radius;
        draw_line(ctx, x0, y0, x1, y1, thickness, c);
        x0 = x1; y0 = y1;
    }
}

void draw_line(DrawCtx *ctx, float x0, float y0, float x1, float y1, float thickness, Color c) {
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
    // Cheap radial-ish falloff using two stacked gradients.
    (void)center;
    draw_linear_gradient(ctx, rect(r.x, r.y, r.w, r.h * 0.35f), edge, rgba(0, 0, 0, 0));
    draw_linear_gradient(ctx, rect(r.x, rect_bottom(r) - r.h * 0.45f, r.w, r.h * 0.45f), rgba(0, 0, 0, 0), edge);
}

// ---------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------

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

float draw_font_line_height(int font) {
    if (font < 0 || font >= FONT_COUNT || !g_fonts[font].loaded) return 16.f;
    FontSlot *f = &g_fonts[font];
    int a, d, g;
    stbtt_GetFontVMetrics(&f->info, &a, &d, &g);
    float s = scale_for(f);
    return (a - d + g) * s / f->raster_px * f->px_size;
}

float draw_font_ascent(int font) {
    if (font < 0 || font >= FONT_COUNT || !g_fonts[font].loaded) return 12.f;
    FontSlot *f = &g_fonts[font];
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

static float glyph_advance(FontSlot *f, u32 cp) {
    int adv, lsb;
    float s = scale_for(f);
    stbtt_GetCodepointHMetrics(&f->info, (int)cp, &adv, &lsb);
    return adv * s / f->raster_px * f->px_size;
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
            float s = scale_for(f);
            x += stbtt_GetCodepointKernAdvance(&f->info, (int)prev, (int)cp) * s / f->raster_px * f->px_size;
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

float draw_textn(DrawCtx *ctx, int font, const char *text, int n, float x, float y, Color c) {
    if (font < 0 || font >= FONT_COUNT || !g_fonts[font].loaded) return 0.f;
    FontSlot *f = &g_fonts[font];
    float s = scale_for(f);
    int ascent, descent, linegap;
    stbtt_GetFontVMetrics(&f->info, &ascent, &descent, &linegap);
    float base_off = ascent * s / f->raster_px * f->px_size;
    float pen = x;
    const char *p = text, *end = text + n;
    u32 prev = 0;
    u32 color = color_to_u32(c);
    ensure_mask((int)(f->raster_px * 2.f + 8.f) * (int)(f->raster_px * 2.f + 8.f) + 4);
    while (p < end && *p) {
        u32 cp;
        int step = utf8_next(p, &cp);
        if (prev) {
            float k = stbtt_GetCodepointKernAdvance(&f->info, (int)prev, (int)cp) * s / f->raster_px * f->px_size;
            pen += k;
        }
        int gx0, gy0, gx1, gy1;
        stbtt_GetCodepointBitmapBox(&f->info, (int)cp, s, s, &gx0, &gy0, &gx1, &gy1);
        int gw = gx1 - gx0, gh = gy1 - gy0;
        if (gw > 0 && gh > 0) {
            int need = gw * gh;
            if (need > g_glyph_cap) ensure_mask(need);
            stbtt_MakeCodepointBitmap(&f->info, g_glyph_mask, gw, gh, gw, s, s, (int)cp);
            float gx = pen + gx0 / f->raster_px * f->px_size;
            float gy = y + base_off + gy0 / f->raster_px * f->px_size;
            int px0 = (int)floorf(gx), py0 = (int)floorf(gy);
            float fx = gx - px0, fy = gy - py0;
            for (int yy = 0; yy < gh; yy++) {
                for (int xx = 0; xx < gw; xx++) {
                    u8 m = g_glyph_mask[yy * gw + xx];
                    if (!m) continue;
                    u32 cov = (u32)(m * c.a / 255);
                    mix_px(ctx, px0 + xx, py0 + yy, color, cov);
                    // bilinear-ish spill into right/bottom neighbors for smoother edges
                    if (fx > 0.05f) mix_px(ctx, px0 + xx + 1, py0 + yy, color, (u32)(cov * fx * 0.5f));
                    if (fy > 0.05f) mix_px(ctx, px0 + xx, py0 + yy + 1, color, (u32)(cov * fy * 0.5f));
                }
            }
        }
        pen += glyph_advance(f, cp);
        prev = cp;
        p += step;
    }
    return pen - x;
}

float draw_text(DrawCtx *ctx, int font, const char *text, float x, float y, Color c) {
    return draw_textn(ctx, font, text, (int)strlen(text), x, y, c);
}

void draw_text_right(DrawCtx *ctx, int font, const char *t, float right_x, float y, Color c) {
    float w = draw_text_width(ctx, font, t);
    draw_text(ctx, font, t, right_x - w, y, c);
}

void draw_text_center(DrawCtx *ctx, int font, const char *t, Rect r, Color c) {
    float w = draw_text_width(ctx, font, t);
    float h = draw_font_line_height(font);
    draw_text(ctx, font, t, r.x + (r.w - w) * 0.5f, r.y + (r.h - h) * 0.5f, c);
}

float draw_text_ellipsis(DrawCtx *ctx, int font, const char *text, float x, float y, float max_w, Color c) {
    float full = draw_text_width(ctx, font, text);
    if (full <= max_w) return draw_text(ctx, font, text, x, y, c);
    const char *ell = "…";
    float ell_w = draw_text_width(ctx, font, ell);
    int n = (int)strlen(text);
    int best = 0;
    for (int i = 1; i <= n; i++) {
        if (draw_text_widthn(ctx, font, text, i) + ell_w > max_w) break;
        best = i;
    }
    float adv = draw_textn(ctx, font, text, best, x, y, c);
    draw_text(ctx, font, ell, x + adv, y, c);
    return adv + ell_w;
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
