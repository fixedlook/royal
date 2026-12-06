// Royal — 2D renderer (software, alpha-blended).
#ifndef ROYAL_DRAW_H
#define ROYAL_DRAW_H

#include "royal.h"
#include "theme.h"

#define MAX_CLIP 16

typedef struct DrawCtx {
    u32 *pixels;
    int w, h;
    int stride;
    float scale;
    Rect clip[MAX_CLIP];
    int clip_depth;
    Rect window_clip;
} DrawCtx;

// Fonts: call draw_font_register with an id matching FontId order.
bool draw_init(void);
void draw_shutdown(void);
bool draw_register_font(int font_id, const u8 *ttf, size_t len, float px_size);
void draw_set_framebuffer(DrawCtx *ctx, u32 *pixels, int w, int h, int stride, float scale);

// Clip stack: all drawing is clipped to the current clip rect (window by default).
void draw_push_clip(DrawCtx *ctx, Rect r);
void draw_pop_clip(DrawCtx *ctx);

// Shapes.
void draw_rect(DrawCtx *ctx, Rect r, Color c);
void draw_round_rect(DrawCtx *ctx, Rect r, float radius, Color c);
void draw_round_rect_ex(DrawCtx *ctx, Rect r, float radius, Color fill, Color border, float border_w);
void draw_round_rect_shadow(DrawCtx *ctx, Rect r, float radius, float spread, Color c);
void draw_round_rect_shadow_off(DrawCtx *ctx, Rect r, float radius, float spread, float dy, Color c);

// Glass panes: translucency alone reads as a tinted rectangle, not glass. These add
// the two cues that sell it — a bright top inner edge and a soft downward shadow.
void draw_glass_pane(DrawCtx *ctx, Rect r, float radius, Color fill, Color edge, Color top_hi);
void draw_specular_sweep(DrawCtx *ctx, Rect r, float radius, Color tint);

// Ambient bloom: a soft radial light, drawn before any surface.
void draw_bloom(DrawCtx *ctx, float cx, float cy, float radius_x, float radius_y, Color c);

// Charts (decorative telemetry).
void draw_sparkline(DrawCtx *ctx, Rect r, const float *pts, int n, Color stroke, Color fill);
void draw_bars(DrawCtx *ctx, Rect r, const float *vals, int n, int highlight, Color bar, Color hi);
void draw_arc_ring(DrawCtx *ctx, float cx, float cy, float radius, float thickness,
                   float start_deg, float sweep_deg, Color c);
void draw_line(DrawCtx *ctx, float x0, float y0, float x1, float y1, float thickness, Color c);
void draw_circle(DrawCtx *ctx, float cx, float cy, float radius, Color c);
void draw_ring(DrawCtx *ctx, float cx, float cy, float radius, float thickness, Color c);
void draw_linear_gradient(DrawCtx *ctx, Rect r, Color top, Color bottom);
void draw_vignette(DrawCtx *ctx, Rect r, Color center, Color edge);

// Text (returns advance width in px).
float draw_text(DrawCtx *ctx, int font, const char *text, float x, float y, Color c);
float draw_textn(DrawCtx *ctx, int font, const char *text, int n, float x, float y, Color c);
void  draw_text_right(DrawCtx *ctx, int font, const char *t, float right_x, float y, Color c);
void  draw_text_center(DrawCtx *ctx, int font, const char *t, Rect r, Color c);
float draw_text_width(DrawCtx *ctx, int font, const char *text);
float draw_text_widthn(DrawCtx *ctx, int font, const char *text, int n);
float draw_font_line_height(int font);
float draw_font_ascent(int font);

// Ellipsized single-line text that never exceeds max_w.
float draw_text_ellipsis(DrawCtx *ctx, int font, const char *text, float x, float y, float max_w, Color c);
// Wrapped paragraph. Returns the y after the last line.
float draw_text_wrapped(DrawCtx *ctx, int font, const char *text, Rect box, Color c, float line_gap);

// Icons are procedural 16/20/24-unit glyphs drawn with line primitives, so
// they stay crisp at any DPI and need no atlas.
typedef enum {
    ICON_NONE = 0,
    ICON_HOME, ICON_GRID, ICON_RECORD, ICON_SPARK, ICON_GEAR, ICON_INFO,
    ICON_PLAY, ICON_PAUSE, ICON_STOP, ICON_PLUS, ICON_TRASH, ICON_EDIT,
    ICON_CHECK, ICON_CHEVRON_LEFT, ICON_CHEVRON_RIGHT, ICON_CHEVRON_DOWN,
    ICON_SEARCH, ICON_CLOCK, ICON_BOLT, ICON_SHIELD, ICON_CURSOR,
    ICON_KEYBOARD, ICON_LAYERS, ICON_BOOK, ICON_DOWNLOAD, ICON_CLOSE,
} IconId;

void draw_icon(DrawCtx *ctx, IconId icon, Rect box, Color c, float stroke);

// Image blitting (BGRA straight alpha).
typedef struct { int w, h; u32 *pixels; } Bitmap;
void draw_bitmap(DrawCtx *ctx, const Bitmap *bmp, Rect dst, float opacity);

#endif
