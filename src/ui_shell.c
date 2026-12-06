#include "ui_shell.h"
#include "ui_panels.h"
#include "draw.h"
#include "theme.h"
#include <stdlib.h>

static const struct {
    ViewId view;
    IconId icon;
    const char *label;
    const char *hint;
} g_nav[] = {
    { VIEW_OVERVIEW,  ICON_HOME,     "Overview",  "Session snapshot" },
    { VIEW_MACROS,    ICON_GRID,     "Macros",    "Your recorded loops" },
    { VIEW_RECORDER,  ICON_RECORD,   "Recorder",  "Capture a new loop" },
    { VIEW_ASSISTANT, ICON_SPARK,    "Assistant", "Clean up a recording" },
    { VIEW_SETTINGS,  ICON_GEAR,     "Settings",  "Backend and safety" },
};

#define NAV_COUNT ((int)(sizeof(g_nav) / sizeof(g_nav[0])))

float shell_min_width(void)  { return 880.f; }
float shell_min_height(void) { return 560.f; }

// ---------------------------------------------------------------------------
// Brand mark: a gold spiral, the "coil" motif. Drawn procedurally, no art asset.
// ---------------------------------------------------------------------------

static void draw_logo_mark_impl(DrawCtx *ctx, Rect r, float t) {
    float cx = r.x + r.w * 0.5f, cy = r.y + r.h * 0.5f;
    float radius = r.w * 0.38f;
    // Soft gold halo behind the coil.
    draw_circle(ctx, cx, cy, radius * 1.15f, color_a(g_theme.accent, 22));
    int segs = 30;
    for (int i = 0; i < segs; i++) {
        float f0 = i / (float)segs;
        float f1 = (i + 2) / (float)segs;
        float a0 = f0 * ROYAL_PI * 2.35f + t * 0.22f;
        float a1 = f1 * ROYAL_PI * 2.35f + t * 0.22f;
        float rr0 = radius * (1.f - f0 * 0.60f);
        float rr1 = radius * (1.f - f1 * 0.60f);
        float alpha = 0.20f + 0.80f * f0;
        Color c = mixc(color_a(g_theme.accent, (u8)(alpha * 150)), g_theme.accent_hi, f0 * 0.5f);
        c.a = (u8)(alpha * 225);
        draw_line(ctx, cx + cosf(a0) * rr0, cy + sinf(a0) * rr0,
                  cx + cosf(a1) * rr1, cy + sinf(a1) * rr1, 1.7f, c);
    }
    draw_circle(ctx, cx, cy, 2.f, g_theme.accent_hi);
}

void draw_logo_mark_public(DrawCtx *ctx, Rect r, float t) { draw_logo_mark_impl(ctx, r, t); }

// ---------------------------------------------------------------------------
// Ambient backdrop: the whole app sits on a bloom, never on flat black.
// ---------------------------------------------------------------------------

static void draw_backdrop(DrawCtx *ctx, Rect window) {
    draw_rect(ctx, window, g_theme.bg);

    // Slow drift keeps the surface feeling lit rather than printed.
    float drift_x = sinf(g_app.time * 0.05f) * window.w * 0.035f;
    float drift_y = cosf(g_app.time * 0.04f) * window.h * 0.03f;

    // Warm key light, upper left of the content area.
    draw_bloom(ctx,
               window.x + window.w * 0.24f + drift_x,
               window.y - window.h * 0.10f + drift_y,
               window.w * 0.62f, window.h * 0.78f,
               g_theme.bloom_gold);

    // Cool counter-light, lower right, so the warmth does not go muddy.
    draw_bloom(ctx,
               window.x + window.w * 0.92f - drift_x * 0.6f,
               window.y + window.h * 0.86f - drift_y,
               window.w * 0.46f, window.h * 0.60f,
               g_theme.bloom_cool);

    // A second, smaller gold bloom near the top edge sells the "light from above".
    draw_bloom(ctx,
               window.x + window.w * 0.72f,
               window.y + window.h * 0.06f,
               window.w * 0.30f, window.h * 0.24f,
               color_a(g_theme.accent, 12));
}

// ---------------------------------------------------------------------------
// Top nav: a single glass bar with a gold active pill.
// ---------------------------------------------------------------------------

static void draw_navbar(DrawCtx *ctx, Rect r, bool compact) {
    // The bar is its own pane, inset from the window edges so the bloom shows
    // around it — this is what makes the window read as layered.
    Rect bar = rect(r.x + 16.f, r.y + 14.f, r.w - 32.f, r.h - 20.f);
    draw_glass_pane(ctx, bar, g_theme.radius_xl, g_theme.glass, g_theme.glass_edge, g_theme.glass_hi);

    // Brand lockup.
    float lx = bar.x + 22.f;
    Rect mark = rect(lx, bar.y + (bar.h - 26.f) * 0.5f, 26.f, 26.f);
    draw_logo_mark_impl(ctx, mark, g_app.time);
    if (!compact) {
        // Baseline of the wordmark sits one full display line above the
        // subtitle's cap top. Hardcoded offsets collided once the type scale
        // grew, so the gap is derived from the real metrics instead.
        float mid_y = bar.y + bar.h * 0.5f;
        float sub_y = mid_y + draw_font_line_height(FONT_MONO_SM) * 0.5f;
        float word_y = sub_y - draw_font_line_height(FONT_MONO_SM)
                       - draw_font_ascent(FONT_DISPLAY_SM) * 0.42f;
        draw_text(ctx, FONT_DISPLAY_SM, "ROYAL", lx + 36.f, word_y, g_theme.text[TEXT_PRIMARY]);
        draw_text(ctx, FONT_MONO_SM, "MACRO SUITE", lx + 37.f, sub_y, g_theme.text[TEXT_FAINT]);
    }

    // Centre nav items.
    UiCtx c = {0};
    float item_h = bar.h - 18.f;
    float item_w = compact ? 44.f : 92.f;
    float total = item_w * NAV_COUNT + 6.f * (NAV_COUNT - 1);
    float nx = bar.x + (bar.w - total) * 0.5f;
    for (int i = 0; i < NAV_COUNT; i++) {
        Rect ir = rect(nx + i * (item_w + 6.f), bar.y + (bar.h - item_h) * 0.5f, item_w, item_h);
        if (ui_nav_item(&c, UI_ID_AT(100 + i), ctx, ir, g_nav[i].icon, g_nav[i].label,
                        g_app.view == g_nav[i].view, compact)) {
            app_navigate(g_nav[i].view);
        }
    }

    // Right cluster: help, about, then the status dot.
    float rx = rect_right(bar) - 20.f;
    Rect dot = rect(rx - 26.f, bar.y + (bar.h - 26.f) * 0.5f, 26.f, 26.f);
    Color tone = g_app.engine_running ? g_theme.ok : g_theme.text[TEXT_FAINT];
    draw_ring(ctx, dot.x + dot.w * 0.5f, dot.y + dot.h * 0.5f, 11.f, 1.2f,
              g_app.engine_running ? color_a(g_theme.ok, 140) : g_theme.glass_edge);
    if (g_app.engine_running) {
        float pulse = 0.5f + 0.5f * cosf(g_app.time * 3.f);
        draw_circle(ctx, dot.x + dot.w * 0.5f, dot.y + dot.h * 0.5f, 8.f + pulse * 3.f,
                    color_a(tone, (u8)(26 + pulse * 26)));
    }
    draw_circle(ctx, dot.x + dot.w * 0.5f, dot.y + dot.h * 0.5f, 3.5f, tone);
    rx -= 34.f;

    Rect ab = rect(rx - 32.f, bar.y + (bar.h - 32.f) * 0.5f, 32.f, 32.f);
    if (ui_icon_button(&c, UI_ID(), ctx, ab, ICON_INFO, g_theme.text[TEXT_MUTED], "About")) app_navigate(VIEW_ABOUT);
    rx -= 36.f;
    Rect hb = rect(rx - 32.f, bar.y + (bar.h - 32.f) * 0.5f, 32.f, 32.f);
    if (ui_icon_button(&c, UI_ID(), ctx, hb, ICON_BOOK, g_theme.text[TEXT_MUTED], "Manual")) app_navigate(VIEW_HELP);
}

// ---------------------------------------------------------------------------
// Page header: title on the left, primary action on the right.
// ---------------------------------------------------------------------------

static void draw_page_header(DrawCtx *ctx, Rect r) {
    const char *title = "Overview";
    const char *sub = "Session snapshot";
    for (int i = 0; i < NAV_COUNT; i++) {
        if (g_nav[i].view == g_app.view) { title = g_nav[i].label; sub = g_nav[i].hint; }
    }
    if (g_app.view == VIEW_HELP)  { title = "Manual"; sub = "How the tool behaves"; }
    if (g_app.view == VIEW_ABOUT) { title = "About";  sub = "Version and legal"; }

    draw_text(ctx, FONT_DISPLAY_LG, title, r.x, r.y + 2.f, g_theme.text[TEXT_PRIMARY]);
    draw_text(ctx, FONT_BODY, sub, r.x, r.y + 42.f, g_theme.text[TEXT_MUTED]);

    // Uptime chip, right aligned, mono so it does not jitter.
    char clock[24];
    int up = (int)g_app.uptime_sec;
    snprintf(clock, sizeof(clock), "%02d:%02d", up / 60, up % 60);
    float cw = draw_text_width(ctx, FONT_MONO, clock) + 34.f;
    Rect chip = rect(rect_right(r) - cw, r.y + 6.f, cw, 26.f);
    draw_round_rect_ex(ctx, chip, 13.f, rgba(255, 255, 255, 7), g_theme.glass_edge, 1.f);
    draw_circle(ctx, chip.x + 12.f, chip.y + 13.f, 2.5f,
                g_app.engine_running ? g_theme.ok : g_theme.text[TEXT_FAINT]);
    draw_text(ctx, FONT_MONO, clock, chip.x + 21.f, chip.y + 7.f, g_theme.text[TEXT_SECONDARY]);
}

// ---------------------------------------------------------------------------
// Toast: a tier-2 floater.
// ---------------------------------------------------------------------------

static void draw_toast(DrawCtx *ctx, Rect window) {
    if (g_app.toast_t <= 0.f || !g_app.toast_text) return;
    float t = g_app.toast_t;
    float appear = clampf((3.2f - t) * 5.f, 0.f, 1.f);
    float fade = clampf(t * 2.f, 0.f, 1.f);
    float a = smoothf(appear) * fade;
    float w = draw_text_width(ctx, FONT_BODY_MED, g_app.toast_text) + 54.f;
    float h = 48.f;
    Rect r = rect(window.x + (window.w - w) * 0.5f,
                  rect_bottom(window) - 92.f - (1.f - smoothf(appear)) * 14.f, w, h);

    draw_push_clip(ctx, window);
    draw_round_rect_shadow_off(ctx, r, 16.f, 32.f, 12.f, color_a(rgba(0, 0, 0, 255), (u8)(110 * a)));
    draw_round_rect_ex(ctx, r, 16.f, color_a(g_theme.float_panel, (u8)(240 * a)),
                       color_a(g_theme.float_edge, (u8)(255 * a)), 1.f);
    draw_round_rect(ctx, rect(r.x + 14.f, r.y + 1.f, r.w - 28.f, 1.f), 1.f,
                    color_a(g_theme.glass_hi, (u8)(255 * a)));
    draw_circle(ctx, r.x + 24.f, r.y + h * 0.5f, 4.f, color_a(g_app.toast_tone, (u8)(255 * a)));
    draw_text(ctx, FONT_BODY_MED, g_app.toast_text, r.x + 38.f,
              r.y + h * 0.5f - draw_font_line_height(FONT_BODY_MED) * 0.5f,
              color_a(g_theme.text[TEXT_PRIMARY], (u8)(255 * a)));
    draw_pop_clip(ctx);
}

static void draw_content(DrawCtx *ctx, Rect r) {
    float t = smoothf(g_app.view_t);
    float offset = (1.f - t) * 16.f;
    u8 alpha = (u8)(255 * (0.35f + 0.65f * t));

    draw_push_clip(ctx, r);
    Rect shifted = rect(r.x + offset, r.y, r.w, r.h);
    panels_draw(ctx, shifted, g_app.view, alpha);
    draw_pop_clip(ctx);
}

void shell_frame(DrawCtx *ctx, Rect window) {
    draw_backdrop(ctx, window);

    bool compact = window.w < 1040.f;
    g_app.sidebar_compact = compact;

    float navbar_h = 78.f;
    Rect navbar = rect(window.x, window.y, window.w, navbar_h);
    draw_navbar(ctx, navbar, compact);

    float pad = compact ? 20.f : 32.f;
    Rect content = rect(window.x + pad, window.y + navbar_h + 8.f,
                        window.w - pad * 2.f, window.h - navbar_h - 8.f - pad);

    draw_page_header(ctx, rect(content.x, content.y, content.w, 64.f));
    Rect body = rect(content.x, content.y + 92.f, content.w, content.h - 92.f);
    draw_content(ctx, body);

    draw_toast(ctx, window);
    ui_tooltip_flush(ctx);
}
