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

static void draw_logo_mark(DrawCtx *ctx, Rect r, float t) {
    // A small dragon-inspired spiral, drawn procedurally so it can animate.
    float cx = r.x + r.w * 0.5f, cy = r.y + r.h * 0.5f;
    float radius = r.w * 0.36f;
    Color a = g_theme.accent;
    int segs = 26;
    for (int i = 0; i < segs; i++) {
        float f0 = i / (float)segs;
        float f1 = (i + 2) / (float)segs;
        float a0 = f0 * ROYAL_PI * 2.4f + t * 0.25f;
        float a1 = f1 * ROYAL_PI * 2.4f + t * 0.25f;
        float rr0 = radius * (1.f - f0 * 0.62f);
        float rr1 = radius * (1.f - f1 * 0.62f);
        float alpha = 0.15f + 0.85f * f0;
        draw_line(ctx,
                  cx + cosf(a0) * rr0, cy + sinf(a0) * rr0,
                  cx + cosf(a1) * rr1, cy + sinf(a1) * rr1,
                  1.6f, color_a(a, (u8)(alpha * 190)));
    }
    draw_circle(ctx, cx, cy, 1.8f, g_theme.text[TEXT_PRIMARY]);
}

static void draw_sidebar(DrawCtx *ctx, Rect r, bool compact) {
    // Panel.
    draw_rect(ctx, r, g_theme.bg_deep);
    draw_rect(ctx, rect(rect_right(r) - 1.f, r.y, 1.f, r.h), g_theme.line);

    UiCtx c = {0};
    float pad = compact ? 10.f : 16.f;
    float top = r.y + 22.f;

    // Logo lockup.
    Rect mark = rect(r.x + pad, top, compact ? r.w - pad * 2.f : 34.f, 34.f);
    if (compact) mark = rect(r.x + (r.w - 34.f) * 0.5f, top, 34.f, 34.f);
    draw_logo_mark(ctx, mark, g_app.time);
    if (!compact) {
        draw_text(ctx, FONT_DISPLAY_SM, "ROYAL", r.x + pad + 46.f, top + 1.f, g_theme.text[TEXT_PRIMARY]);
        draw_text(ctx, FONT_MONO, "MACRO SUITE", r.x + pad + 47.f, top + 22.f, g_theme.text[TEXT_FAINT]);
    }

    // Nav.
    float nav_y = top + 62.f;
    float item_h = 40.f;
    for (int i = 0; i < NAV_COUNT; i++) {
        Rect ir = rect(r.x + pad * 0.6f, nav_y + i * (item_h + 4.f), r.w - pad * 1.2f, item_h);
        if (ui_nav_item(&c, ctx, ir, g_nav[i].icon, g_nav[i].label, g_app.view == g_nav[i].view, compact)) {
            app_navigate(g_nav[i].view);
        }
    }

    // Bottom: runtime status card.
    float card_h = compact ? 76.f : 128.f;
    Rect card = rect(r.x + pad * 0.7f, rect_bottom(r) - card_h - 16.f, r.w - pad * 1.4f, card_h);
    draw_round_rect_ex(ctx, card, g_theme.radius_lg, rgba(255, 255, 255, 4), g_theme.line, 1.f);
    float dot_x = compact ? card.x + card.w * 0.5f : card.x + 18.f;
    float dot_y = card.y + 24.f;
    Color tone = g_app.engine_running ? g_theme.ok : g_theme.text[TEXT_FAINT];
    if (g_app.engine_running) {
        float pulse = 0.5f + 0.5f * cosf(g_app.time * 3.f);
        draw_circle(ctx, dot_x, dot_y, 7.f + pulse * 2.f, color_a(tone, (u8)(30 + pulse * 30)));
    }
    draw_circle(ctx, dot_x, dot_y, 3.5f, tone);
    if (!compact) {
        draw_text(ctx, FONT_BODY_MED, g_app.engine_running ? "Engine running" : "Engine idle",
                  card.x + 30.f, card.y + 16.f, g_theme.text[TEXT_PRIMARY]);
        draw_text(ctx, FONT_BODY, g_app.engine_running ? "Loop armed · F6 toggles" : "No loop armed",
                  card.x + 30.f, card.y + 34.f, g_theme.text[TEXT_FAINT]);
        ui_divider(ctx, rect(card.x + 14.f, card.y + 60.f, card.w - 28.f, 1.f));
        draw_text(ctx, FONT_MONO, "RUNS TODAY", card.x + 16.f, card.y + 70.f, g_theme.text[TEXT_FAINT]);
        char buf[16];
        snprintf(buf, sizeof(buf), "%02d", g_app.runs_today);
        draw_text_right(ctx, FONT_MONO_MED, buf, rect_right(card) - 16.f, card.y + 70.f, g_theme.text[TEXT_SECONDARY]);
        draw_text(ctx, FONT_MONO, "UPTIME", card.x + 16.f, card.y + 92.f, g_theme.text[TEXT_FAINT]);
        int up = (int)g_app.uptime_sec;
        snprintf(buf, sizeof(buf), "%02d:%02d", up / 60, up % 60);
        draw_text_right(ctx, FONT_MONO_MED, buf, rect_right(card) - 16.f, card.y + 92.f, g_theme.text[TEXT_SECONDARY]);
    }
}

static void draw_topbar(DrawCtx *ctx, Rect r) {
    draw_rect(ctx, r, rgba(0, 0, 0, 0));
    draw_rect(ctx, rect(r.x, rect_bottom(r) - 1.f, r.w, 1.f), g_theme.line);

    const char *title = "Overview";
    const char *sub = "Everything at a glance";
    for (int i = 0; i < NAV_COUNT; i++) {
        if (g_nav[i].view == g_app.view) { title = g_nav[i].label; sub = g_nav[i].hint; }
    }
    if (g_app.view == VIEW_HELP) { title = "Help"; sub = "Manual and changelog"; }
    if (g_app.view == VIEW_ABOUT) { title = "About"; sub = "Version and legal"; }

    draw_text(ctx, FONT_DISPLAY_SM, title, r.x + 32.f, r.y + 21.f, g_theme.text[TEXT_PRIMARY]);
    draw_text(ctx, FONT_BODY, sub, r.x + 32.f, r.y + 50.f, g_theme.text[TEXT_FAINT]);

    UiCtx c = {0};
    // Right side cluster.
    float bx = rect_right(r) - 32.f;
    char clock[16];
    int up = (int)g_app.uptime_sec;
    snprintf(clock, sizeof(clock), "%02d:%02d", up / 60, up % 60);
    draw_text_right(ctx, FONT_MONO, clock, bx, r.y + 38.f, g_theme.text[TEXT_FAINT]);

    // Status pill.
    const char *status_text = g_app.engine_running ? "ARMED" : "IDLE";
    Color tone = g_app.engine_running ? g_theme.ok : g_theme.text[TEXT_FAINT];
    float pw = draw_text_width(ctx, FONT_MONO, status_text) + 36.f;
    Rect pill = rect(bx - pw - 70.f, r.y + 28.f, pw, 24.f);
    draw_round_rect_ex(ctx, pill, 12.f, color_a(tone, 18), color_a(tone, 60), 1.f);
    draw_circle(ctx, pill.x + 12.f, pill.y + 12.f, 3.f, tone);
    draw_text(ctx, FONT_MONO, status_text, pill.x + 20.f, pill.y + 6.f, tone);

    // Window-ish controls: Help and About live here.
    Rect help_btn = rect(rect_right(r) - 116.f, r.y + 22.f, 84.f, 36.f);
    (void)help_btn;
    Rect hb = rect(rect_right(r) - 236.f, r.y + 22.f, 78.f, 34.f);
    if (ui_button(&c, ctx, hb, "Help", BTN_GHOST, ICON_BOOK)) app_navigate(VIEW_HELP);
    Rect ab = rect(rect_right(r) - 152.f, r.y + 22.f, 78.f, 34.f);
    if (ui_button(&c, ctx, ab, "About", BTN_GHOST, ICON_INFO)) app_navigate(VIEW_ABOUT);
}

static void draw_toast(DrawCtx *ctx, Rect window) {
    if (g_app.toast_t <= 0.f || !g_app.toast_text) return;
    float t = g_app.toast_t;
    float appear = clampf((3.2f - t) * 5.f, 0.f, 1.f);
    float fade = clampf(t * 2.f, 0.f, 1.f);
    float a = smoothf(appear) * fade;
    float w = draw_text_width(ctx, FONT_BODY_MED, g_app.toast_text) + 44.f;
    float h = 44.f;
    Rect r = rect(window.x + (window.w - w) * 0.5f, rect_bottom(window) - 84.f - (1.f - smoothf(appear)) * 12.f, w, h);
    draw_round_rect_shadow(ctx, r, 12.f, 22.f, color_a(rgba(0, 0, 0, 255), (u8)(120 * a)));
    draw_round_rect_ex(ctx, r, 12.f, color_a(rgba(28, 29, 32, 255), (u8)(250 * a)), color_a(g_theme.line_strong, (u8)(255 * a)), 1.f);
    draw_circle(ctx, r.x + 20.f, r.y + h * 0.5f, 3.f, color_a(g_app.toast_tone, (u8)(255 * a)));
    draw_text(ctx, FONT_BODY_MED, g_app.toast_text, r.x + 32.f, r.y + h * 0.5f - draw_font_line_height(FONT_BODY_MED) * 0.5f,
              color_a(g_theme.text[TEXT_PRIMARY], (u8)(255 * a)));
}

static void draw_content(DrawCtx *ctx, Rect r) {
    // Slide-and-fade between screens.
    float t = smoothf(g_app.view_t);
    float offset = (1.f - t) * 18.f;
    u8 alpha = (u8)(255 * (0.35f + 0.65f * t));

    draw_push_clip(ctx, r);
    Rect shifted = rect(r.x + offset, r.y, r.w, r.h);
    panels_draw(ctx, shifted, g_app.view, alpha);
    draw_pop_clip(ctx);
}

void shell_frame(DrawCtx *ctx, Rect window) {
    // Background wash: a soft silver glow behind the hero only.
    draw_rect(ctx, window, g_theme.bg);

    bool compact = window.w < 1080.f;
    g_app.sidebar_compact = compact;
    float sidebar_w = compact ? 76.f : 236.f;
    float topbar_h = 84.f;

    Rect sidebar = rect(window.x, window.y, sidebar_w, window.h);
    Rect topbar = rect(sidebar_w, window.y, window.w - sidebar_w, topbar_h);
    Rect content = rect(sidebar_w, topbar_h, window.w - sidebar_w, window.h - topbar_h);

    draw_sidebar(ctx, sidebar, compact);
    draw_topbar(ctx, topbar);
    draw_content(ctx, content);
    draw_toast(ctx, window);
    ui_tooltip_flush(ctx);
}
