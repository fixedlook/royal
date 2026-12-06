#include "ui.h"
#include "theme.h"

UiInput g_input;

static DrawCtx *g_ctx;
static char g_tooltip[128];
static float g_tooltip_x, g_tooltip_y;
static int g_tooltip_frames;

void ui_begin(DrawCtx *ctx, float mx, float my, bool mouse_down, float wheel) {
    g_ctx = ctx;
    g_input.mx = mx;
    g_input.my = my;
    g_input.mouse_down = mouse_down;
    g_input.clicked = false;
    g_input.pressed = false;
    g_input.wheel = wheel;
    g_tooltip[0] = 0;
    if (g_tooltip_frames > 0) g_tooltip_frames--;
}

void ui_end(void) {}

static bool hover(Rect r) { return rect_contains(r, g_input.mx, g_input.my); }

bool ui_button(UiCtx *c, DrawCtx *ctx, Rect r, const char *label, ButtonStyle style, IconId icon) {
    bool hov = hover(r) && !c->disabled;
    bool down = hov && g_input.mouse_down;
    bool clicked = false;
    if (hov && !g_input.mouse_down && c->pressed) clicked = true;
    if (hov && g_input.mouse_down) c->pressed = true;
    if (!g_input.mouse_down) c->pressed = false;

    Color fill, border, text;
    switch (style) {
    case BTN_PRIMARY:
        fill = down ? g_theme.accent_lo : (hov ? g_theme.accent_hi : g_theme.accent);
        border = rgba(255, 255, 255, 30);
        text = g_theme.accent_text;
        break;
    case BTN_SECONDARY:
        fill = down ? g_theme.surface_lo : (hov ? g_theme.surface_hi : g_theme.surface);
        border = hov ? g_theme.line_strong : g_theme.line;
        text = g_theme.text[TEXT_PRIMARY];
        break;
    case BTN_DANGER:
        fill = down ? color_a(g_theme.danger, 90) : (hov ? color_a(g_theme.danger, 60) : color_a(g_theme.danger, 34));
        border = color_a(g_theme.danger, 120);
        text = g_theme.danger;
        break;
    case BTN_GHOST:
    default:
        fill = down ? g_theme.surface_hi : (hov ? g_theme.surface : rgba(0, 0, 0, 0));
        border = rgba(0, 0, 0, 0);
        text = hov ? g_theme.text[TEXT_PRIMARY] : g_theme.text[TEXT_SECONDARY];
        break;
    }
    if (c->disabled) {
        fill = g_theme.surface_lo;
        text = g_theme.text[TEXT_FAINT];
        border = g_theme.line;
    }
    if (hov && style == BTN_PRIMARY) {
        draw_round_rect_shadow(ctx, r, g_theme.radius_md, 18.f, color_a(g_theme.accent, 24));
    }
    draw_round_rect_ex(ctx, r, g_theme.radius_md, fill, border, 1.f);

    float th = draw_font_line_height(FONT_BODY_MED);
    float tw = draw_text_width(ctx, FONT_BODY_MED, label);
    float iw = icon ? 16.f : 0.f;
    float gap = icon && label[0] ? 8.f : 0.f;
    float total = iw + gap + tw;
    float x = r.x + (r.w - total) * 0.5f;
    float cy = r.y + r.h * 0.5f;
    if (icon) {
        draw_icon(ctx, icon, rect(x, cy - 8.f, 16.f, 16.f), text, 1.6f);
        x += iw + gap;
    }
    draw_text(ctx, FONT_BODY_MED, label, x, cy - th * 0.5f, text);
    return clicked;
}

bool ui_icon_button(UiCtx *c, DrawCtx *ctx, Rect r, IconId icon, Color tone, const char *tooltip) {
    bool hov = hover(r) && !c->disabled;
    bool down = hov && g_input.mouse_down;
    bool clicked = false;
    if (hov && !g_input.mouse_down && c->pressed) clicked = true;
    if (hov && g_input.mouse_down) c->pressed = true;
    if (!g_input.mouse_down) c->pressed = false;
    if (hov || down) {
        draw_round_rect(ctx, r, g_theme.radius_sm, down ? g_theme.surface_hi : g_theme.surface);
    }
    Color t = hov ? g_theme.text[TEXT_PRIMARY] : tone;
    Rect ib = rect(r.x + r.w * 0.5f - 8.f, r.y + r.h * 0.5f - 8.f, 16.f, 16.f);
    draw_icon(ctx, icon, ib, t, 1.6f);
    if (hov && tooltip && tooltip[0]) {
        snprintf(g_tooltip, sizeof(g_tooltip), "%s", tooltip);
        g_tooltip_x = r.x + r.w * 0.5f;
        g_tooltip_y = rect_bottom(r) + 8.f;
        g_tooltip_frames = 2;
    }
    return clicked;
}

bool ui_toggle(UiCtx *c, DrawCtx *ctx, Rect r, bool *value) {
    (void)c;
    bool hov = hover(rect_grow(r, 4.f));
    bool clicked = false;
    if (hov && !g_input.mouse_down && c->pressed) { clicked = true; }
    if (hov && g_input.mouse_down) c->pressed = true;
    if (!g_input.mouse_down) c->pressed = false;
    if (clicked) *value = !*value;
    float h = fminf(22.f, r.h);
    float w = 38.f;
    Rect track = rect(r.x, r.y + (r.h - h) * 0.5f, w, h);
    Color track_c = *value ? g_theme.accent : g_theme.surface_hi;
    draw_round_rect_ex(ctx, track, h * 0.5f, track_c, *value ? rgba(0,0,0,0) : g_theme.line_strong, 1.f);
    float knob_r = h * 0.5f - 3.f;
    float knob_x = *value ? rect_right(track) - h * 0.5f : track.x + h * 0.5f;
    draw_circle(ctx, knob_x, track.y + h * 0.5f, knob_r, *value ? g_theme.accent_text : g_theme.text[TEXT_SECONDARY]);
    return clicked;
}

bool ui_nav_item(UiCtx *c, DrawCtx *ctx, Rect r, IconId icon, const char *label, bool selected, bool compact) {
    (void)c;
    bool hov = hover(r);
    bool clicked = false;
    if (hov && !g_input.mouse_down && c->pressed) clicked = true;
    if (hov && g_input.mouse_down) c->pressed = true;
    if (!g_input.mouse_down) c->pressed = false;

    if (selected) {
        draw_round_rect(ctx, r, g_theme.radius_md, rgba(255, 255, 255, 10));
        // left marker
        draw_round_rect(ctx, rect(r.x, r.y + r.h * 0.5f - 8.f, 2.5f, 16.f), 2.f, g_theme.accent);
    } else if (hov) {
        draw_round_rect(ctx, r, g_theme.radius_md, rgba(255, 255, 255, 5));
    }
    Color tone = selected ? g_theme.text[TEXT_PRIMARY] : (hov ? g_theme.text[TEXT_SECONDARY] : g_theme.text[TEXT_MUTED]);
    float ix = compact ? r.x + (r.w - 18.f) * 0.5f : r.x + 14.f;
    draw_icon(ctx, icon, rect(ix, r.y + r.h * 0.5f - 9.f, 18.f, 18.f), tone, 1.5f);
    if (!compact) {
        float th = draw_font_line_height(FONT_BODY_MED);
        draw_text(ctx, FONT_BODY_MED, label, r.x + 44.f, r.y + r.h * 0.5f - th * 0.5f, tone);
    }
    return clicked;
}

bool ui_tab(UiCtx *c, DrawCtx *ctx, Rect r, const char *label, bool selected) {
    (void)c;
    bool hov = hover(r);
    bool clicked = false;
    if (hov && !g_input.mouse_down && c->pressed) clicked = true;
    if (hov && g_input.mouse_down) c->pressed = true;
    if (!g_input.mouse_down) c->pressed = false;
    if (selected) {
        draw_round_rect(ctx, r, g_theme.radius_sm, g_theme.surface_hi);
    }
    Color tone = selected ? g_theme.text[TEXT_PRIMARY] : (hov ? g_theme.text[TEXT_SECONDARY] : g_theme.text[TEXT_MUTED]);
    draw_text_center(ctx, FONT_BODY, label, r, tone);
    return clicked;
}

bool ui_segmented(UiCtx *c, DrawCtx *ctx, Rect r, const char *const *labels, int count, int *selected) {
    bool changed = false;
    if (count <= 0) return false;
    draw_round_rect(ctx, r, g_theme.radius_sm, g_theme.surface_lo);
    float seg = r.w / (float)count;
    for (int i = 0; i < count; i++) {
        Rect sr = rect(r.x + seg * i, r.y, seg, r.h);
        bool hov = hover(sr);
        bool click = false;
        if (hov && !g_input.mouse_down && c->pressed && !c->disabled) click = true;
        if (hov && g_input.mouse_down) c->pressed = true;
        if (!g_input.mouse_down) c->pressed = false;
        if (*selected == i) {
            draw_round_rect(ctx, rect_inset(sr, 2.f), g_theme.radius_sm - 1.f, g_theme.surface_hi);
        } else if (hov) {
            draw_round_rect(ctx, rect_inset(sr, 2.f), g_theme.radius_sm - 1.f, rgba(255, 255, 255, 4));
        }
        Color tone = (*selected == i) ? g_theme.text[TEXT_PRIMARY] : g_theme.text[TEXT_MUTED];
        draw_text_center(ctx, FONT_BODY, labels[i], sr, tone);
        if (click) { *selected = i; changed = true; }
    }
    return changed;
}

void ui_slider(UiCtx *c, DrawCtx *ctx, Rect r, float *value, float minv, float maxv) {
    bool hov = hover(rect_grow(r, 6.f));
    float t = (*value - minv) / (maxv - minv);
    if ((hov || c->active) && g_input.mouse_down) {
        c->active = true;
        t = clampf((g_input.mx - r.x) / r.w, 0.f, 1.f);
        *value = minv + t * (maxv - minv);
    }
    if (!g_input.mouse_down) c->active = false;
    float cy = r.y + r.h * 0.5f;
    draw_round_rect(ctx, rect(r.x, cy - 2.f, r.w, 4.f), 2.f, g_theme.surface_hi);
    draw_round_rect(ctx, rect(r.x, cy - 2.f, r.w * t, 4.f), 2.f, g_theme.accent);
    draw_circle(ctx, r.x + r.w * t, cy, c->active ? 8.f : (hov ? 7.f : 6.f), g_theme.text[TEXT_PRIMARY]);
}

void ui_panel(DrawCtx *ctx, Rect r, Color fill, Color border, float radius) {
    draw_round_rect_shadow(ctx, r, radius, 26.f, rgba(0, 0, 0, 40));
    draw_round_rect_ex(ctx, r, radius, fill, border, 1.f);
}

void ui_glass(DrawCtx *ctx, Rect r, float radius) {
    draw_round_rect_shadow(ctx, r, radius, 30.f, rgba(0, 0, 0, 60));
    draw_round_rect_ex(ctx, r, radius, g_theme.glass, g_theme.glass_edge, 1.f);
}

void ui_section_label(DrawCtx *ctx, const char *text, Rect r) {
    char upper[96];
    int n = (int)strlen(text);
    if (n > 92) n = 92;
    for (int i = 0; i < n; i++) {
        char c = text[i];
        if (c >= 'a' && c <= 'z') c = (char)(c - 32);
        upper[i] = c;
    }
    upper[n] = 0;
    float tw = draw_text_width(ctx, FONT_MONO, upper);
    float lh = draw_font_line_height(FONT_MONO);
    draw_text(ctx, FONT_MONO, upper, r.x, r.y + (r.h - lh) * 0.5f, g_theme.text[TEXT_FAINT]);
    float line_x = r.x + tw + 12.f;
    if (line_x < rect_right(r)) {
        draw_rect(ctx, rect(line_x, r.y + r.h * 0.5f, rect_right(r) - line_x, 1.f), g_theme.line);
    }
}

void ui_divider(DrawCtx *ctx, Rect r) {
    draw_rect(ctx, rect(r.x, r.y + r.h * 0.5f, r.w, 1.f), g_theme.line);
}

void ui_badge(DrawCtx *ctx, Rect r, const char *label, Color tone) {
    draw_round_rect(ctx, r, r.h * 0.5f, color_a(tone, 26));
    draw_text_center(ctx, FONT_MONO, label, r, tone);
}

void ui_kbd(DrawCtx *ctx, const char *label, float x, float y, Color tone) {
    float w = draw_text_width(ctx, FONT_MONO, label) + 14.f;
    Rect r = rect(x, y, w, 20.f);
    draw_round_rect_ex(ctx, r, 5.f, rgba(255, 255, 255, 5), color_a(tone, 60), 1.f);
    draw_text_center(ctx, FONT_MONO, label, r, tone);
}

void ui_stat_card(UiCtx *c, DrawCtx *ctx, Rect r, const char *label, const char *value, const char *hint, IconId icon, Color accent) {
    (void)c;
    bool hov = hover(r);
    ui_panel(ctx, r, hov ? g_theme.surface_hi : g_theme.surface, g_theme.line, g_theme.radius_lg);
    // accent hairline on top-left
    draw_round_rect(ctx, rect(r.x + 18.f, r.y + 18.f, 3.f, 14.f), 2.f, accent);
    draw_text(ctx, FONT_MONO, label, r.x + 30.f, r.y + 18.f, g_theme.text[TEXT_MUTED]);
    draw_text(ctx, FONT_DISPLAY_MD, value, r.x + 30.f, r.y + 42.f, g_theme.text[TEXT_PRIMARY]);
    if (hint) {
        draw_text(ctx, FONT_BODY, hint, r.x + 30.f, rect_bottom(r) - 28.f, g_theme.text[TEXT_FAINT]);
    }
    if (icon) {
        draw_icon(ctx, icon, rect(rect_right(r) - 42.f, r.y + 18.f, 18.f, 18.f), g_theme.text[TEXT_FAINT], 1.4f);
    }
}

void ui_tooltip_flush(DrawCtx *ctx) {
    if (!g_tooltip[0] || g_tooltip_frames <= 0) return;
    float w = draw_text_width(ctx, FONT_BODY, g_tooltip) + 20.f;
    float h = 26.f;
    float x = g_tooltip_x - w * 0.5f;
    float y = g_tooltip_y;
    draw_round_rect_shadow(ctx, rect(x, y, w, h), 7.f, 12.f, rgba(0, 0, 0, 120));
    draw_round_rect_ex(ctx, rect(x, y, w, h), 7.f, rgba(30, 31, 34, 250), g_theme.line_strong, 1.f);
    draw_text_center(ctx, FONT_BODY, g_tooltip, rect(x, y, w, h), g_theme.text[TEXT_PRIMARY]);
}
