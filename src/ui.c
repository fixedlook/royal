#include "ui.h"
#include "theme.h"

UiInput g_input;

static DrawCtx *g_ctx;
static char g_tooltip[128];
static float g_tooltip_x, g_tooltip_y;
static int g_tooltip_frames;

// ---------------------------------------------------------------------------
// Cross-frame interaction state
//
// The previous design kept "was this pressed" in a UiCtx that callers created
// with {0} on every frame, so the flag was always false by the time the mouse
// came back up and NO widget could ever be clicked. Press memory has to outlive
// a single frame, so widgets are addressed by a stable id and their state lives
// here instead.
// ---------------------------------------------------------------------------

#define MAX_SLOTS 512

static UiSlot g_slots[MAX_SLOTS];
static int g_slot_count;

UiSlot *ui_slot(int id) {
    for (int i = 0; i < g_slot_count; i++) {
        if (g_slots[i].id == id) return &g_slots[i];
    }
    if (g_slot_count >= MAX_SLOTS) return &g_slots[0];   // degrade, never crash
    UiSlot *s = &g_slots[g_slot_count++];
    s->id = id;
    s->pressed = false;
    return s;
}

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

// The one click rule every widget uses:
//   press must START inside the widget, and the release must also be inside it.
UiSlot *ui_begin_interact(UiCtx *c, int id, Rect r, bool *hovered, bool *held) {
    UiSlot *slot = ui_slot(id);
    bool hov = hover(r) && !c->disabled;
    if (hov && g_input.mouse_down && !slot->pressed && !g_input.pressed) {
        slot->pressed = true;
        g_input.pressed = true;      // only the topmost widget takes the press
    }
    bool clicked = false;
    if (!g_input.mouse_down) {
        if (slot->pressed && hov && !c->disabled) clicked = true;
        slot->pressed = false;
    }
    if (hovered) *hovered = hov;
    if (held) *held = hov && g_input.mouse_down && slot->pressed;
    return clicked ? slot : NULL;
}

bool ui_button(UiCtx *c, int id, DrawCtx *ctx, Rect r, const char *label, ButtonStyle style, IconId icon) {
    bool hov = false, down = false;
    bool clicked = ui_begin_interact(c, id, r, &hov, &down) != NULL;

    Color fill, border, text;
    switch (style) {
    case BTN_PRIMARY:
        fill = down ? g_theme.accent_lo : (hov ? g_theme.accent_hi : g_theme.accent);
        border = rgba(255, 255, 255, 30);
        text = g_theme.accent_text;
        break;
    case BTN_SECONDARY:
        fill = down ? color_a(rgba(255, 255, 255, 10), 255)
                    : (hov ? color_a(rgba(255, 255, 255, 16), 255) : rgba(255, 255, 255, 8));
        border = hov ? g_theme.line_strong : g_theme.glass_edge;
        text = g_theme.text[TEXT_PRIMARY];
        break;
    case BTN_DANGER:
        fill = down ? color_a(g_theme.danger, 90) : (hov ? color_a(g_theme.danger, 60) : color_a(g_theme.danger, 34));
        border = color_a(g_theme.danger, 120);
        text = g_theme.danger;
        break;
    case BTN_GHOST:
    default:
        fill = down ? rgba(255, 255, 255, 12) : (hov ? rgba(255, 255, 255, 7) : rgba(0, 0, 0, 0));
        border = hov ? g_theme.glass_edge : rgba(0, 0, 0, 0);
        text = hov ? g_theme.text[TEXT_PRIMARY] : g_theme.text[TEXT_SECONDARY];
        break;
    }
    if (c->disabled) {
        fill = g_theme.surface_lo;
        text = g_theme.text[TEXT_FAINT];
        border = g_theme.line;
    }
    if (style == BTN_PRIMARY) {
        // Gold casts light: a soft bloom under the button, wider on hover.
        Color glow = g_theme.gold_glow;
        glow.a = (u8)(hov ? 90 : 56);
        draw_round_rect_shadow_off(ctx, r, g_theme.radius_md, hov ? 26.f : 20.f, 8.f, glow);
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

bool ui_icon_button(UiCtx *c, int id, DrawCtx *ctx, Rect r, IconId icon, Color tone, const char *tooltip) {
    bool hov = false, down = false;
    bool clicked = ui_begin_interact(c, id, r, &hov, &down) != NULL;
    if (hov || down) {
        draw_round_rect(ctx, r, g_theme.radius_sm,
                        down ? rgba(255, 255, 255, 14) : rgba(255, 255, 255, 7));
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

bool ui_toggle(UiCtx *c, int id, DrawCtx *ctx, Rect r, bool *value) {
    bool hov = false;
    // The toggle's hit area is slightly larger than its track.
    bool clicked = ui_begin_interact(c, id, rect_grow(r, 6.f), &hov, NULL) != NULL;
    if (clicked) *value = !*value;
    float h = fminf(22.f, r.h);
    float w = 38.f;
    Rect track = rect(r.x, r.y + (r.h - h) * 0.5f, w, h);
    Color track_c = *value ? g_theme.accent : rgba(255, 255, 255, 14);
    if (*value) draw_circle(ctx, track.x + track.w * 0.5f, track.y + h * 0.5f, h * 0.9f, color_a(g_theme.accent, 34));
    draw_round_rect_ex(ctx, track, h * 0.5f, track_c, *value ? rgba(0,0,0,0) : g_theme.glass_edge, 1.f);
    float knob_r = h * 0.5f - 3.f;
    float knob_x = *value ? rect_right(track) - h * 0.5f : track.x + h * 0.5f;
    draw_circle(ctx, knob_x, track.y + h * 0.5f, knob_r, *value ? g_theme.accent_text : g_theme.text[TEXT_SECONDARY]);
    return clicked;
}

bool ui_nav_item(UiCtx *c, int id, DrawCtx *ctx, Rect r, IconId icon, const char *label, bool selected, bool compact) {
    bool hov = false;
    bool clicked = ui_begin_interact(c, id, r, &hov, NULL) != NULL;

    if (selected) {
        // Gold pill, plus a solid underbar that bleeds past the pill's bottom edge.
        draw_round_rect(ctx, r, r.h * 0.5f, color_a(g_theme.accent, 26));
        draw_round_rect_shadow_off(ctx, r, r.h * 0.5f, 16.f, 6.f, color_a(g_theme.accent, 30));
        draw_round_rect(ctx, rect(r.x + r.w * 0.34f, rect_bottom(r) - 2.f, r.w * 0.32f, 2.f),
                       1.f, g_theme.accent);
    } else if (hov) {
        draw_round_rect(ctx, r, r.h * 0.5f, rgba(255, 255, 255, 9));
    }
    Color tone = selected ? g_theme.accent : (hov ? g_theme.text[TEXT_PRIMARY] : g_theme.text[TEXT_MUTED]);
    if (!compact) {
        float th = draw_font_line_height(FONT_BODY_MED);
        draw_text_center(ctx, FONT_BODY_MED, label, r, tone);
    } else {
        float ix = r.x + (r.w - 18.f) * 0.5f;
        draw_icon(ctx, icon, rect(ix, r.y + r.h * 0.5f - 9.f, 18.f, 18.f), tone, 1.5f);
    }
    return clicked;
}

bool ui_tab(UiCtx *c, int id, DrawCtx *ctx, Rect r, const char *label, bool selected) {
    bool hov = false;
    bool clicked = ui_begin_interact(c, id, r, &hov, NULL) != NULL;
    if (selected) {
        draw_round_rect(ctx, rect(r.x + r.w * 0.2f, rect_bottom(r) - 2.f, r.w * 0.6f, 2.f),
                       1.f, g_theme.accent);
    }
    Color tone = selected ? g_theme.text[TEXT_PRIMARY] : (hov ? g_theme.text[TEXT_SECONDARY] : g_theme.text[TEXT_MUTED]);
    draw_text_center(ctx, FONT_BODY, label, r, tone);
    return clicked;
}

bool ui_segmented(UiCtx *c, int id, DrawCtx *ctx, Rect r, const char *const *labels, int count, int *selected) {
    bool changed = false;
    if (count <= 0) return false;
    draw_round_rect(ctx, r, g_theme.radius_sm, g_theme.surface_lo);
    float seg = r.w / (float)count;
    for (int i = 0; i < count; i++) {
        Rect sr = rect(r.x + seg * i, r.y, seg, r.h);
        bool hov = false;
        bool click = ui_begin_interact(c, id + i + 1, sr, &hov, NULL) != NULL;
        if (*selected == i) {
            Rect sel = rect_inset(sr, 2.f);
            draw_round_rect_ex(ctx, sel, g_theme.radius_sm - 1.f,
                               color_a(g_theme.accent, 22), color_a(g_theme.accent, 60), 1.f);
        } else if (hov) {
            draw_round_rect(ctx, rect_inset(sr, 2.f), g_theme.radius_sm - 1.f, rgba(255, 255, 255, 4));
        }
        Color tone = (*selected == i) ? g_theme.accent : g_theme.text[TEXT_MUTED];
        draw_text_center(ctx, FONT_BODY, labels[i], sr, tone);
        if (click) { *selected = i; changed = true; }
    }
    return changed;
}

void ui_slider(UiCtx *c, int id, DrawCtx *ctx, Rect r, float *value, float minv, float maxv) {
    UiSlot *slot = ui_slot(id);
    bool hov = hover(rect_grow(r, 6.f));
    if (hov && g_input.mouse_down && !slot->pressed && !g_input.pressed) {
        slot->pressed = true;
        g_input.pressed = true;
    }
    float t = (*value - minv) / (maxv - minv);
    if (slot->pressed && g_input.mouse_down) {
        t = clampf((g_input.mx - r.x) / r.w, 0.f, 1.f);
        *value = minv + t * (maxv - minv);
        c->active = true;
    }
    if (!g_input.mouse_down) {
        slot->pressed = false;
        c->active = false;
    }
    float cy = r.y + r.h * 0.5f;
    draw_round_rect(ctx, rect(r.x, cy - 2.f, r.w, 4.f), 2.f, rgba(255, 255, 255, 14));
    draw_round_rect(ctx, rect(r.x, cy - 2.f, r.w * t, 4.f), 2.f, g_theme.accent);
    float kr = c->active ? 8.f : (hov ? 7.f : 6.f);
    draw_circle(ctx, r.x + r.w * t, cy, kr + 4.f, color_a(g_theme.accent, c->active ? 46 : 24));
    draw_circle(ctx, r.x + r.w * t, cy, kr, g_theme.text[TEXT_PRIMARY]);
}

void ui_panel(DrawCtx *ctx, Rect r, Color fill, Color border, float radius) {
    // Panes are glass by default; pass an opaque fill only for recessed wells.
    draw_glass_pane(ctx, r, radius, fill, border, g_theme.glass_hi);
}

void ui_glass(DrawCtx *ctx, Rect r, float radius) {
    draw_glass_pane(ctx, r, radius, g_theme.glass, g_theme.glass_edge, g_theme.glass_hi);
}

void ui_glass_floater(DrawCtx *ctx, Rect r, float radius) {
    draw_round_rect_shadow_off(ctx, r, radius, 34.f, 14.f, rgba(0, 0, 0, 120));
    draw_round_rect_ex(ctx, r, radius, g_theme.float_panel, g_theme.float_edge, 1.f);
    draw_round_rect(ctx, rect(r.x + radius * 0.6f, r.y + 1.f, r.w - radius * 1.2f, 1.f), 1.f, g_theme.glass_hi);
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
    draw_round_rect_ex(ctx, r, r.h * 0.5f, color_a(tone, 24), color_a(tone, 54), 1.f);
    draw_text_center(ctx, FONT_MONO, label, r, tone);
}

void ui_kbd(DrawCtx *ctx, const char *label, float x, float y, Color tone) {
    float w = draw_text_width(ctx, FONT_MONO, label) + 14.f;
    Rect r = rect(x, y, w, 20.f);
    draw_round_rect_ex(ctx, r, 6.f, rgba(255, 255, 255, 8), rgba(255, 255, 255, 26), 1.f);
    draw_round_rect(ctx, rect(r.x + 4.f, r.y + 1.f, r.w - 8.f, 1.f), 1.f, rgba(255, 255, 255, 18));
    draw_text_center(ctx, FONT_MONO, label, r, tone);
}

void ui_stat_card(UiCtx *c, DrawCtx *ctx, Rect r, const char *label, const char *value,
                  const char *hint, const float *spark, int spark_n, Color accent) {
    (void)c;
    bool hov = hover(r);
    draw_glass_pane(ctx, r, g_theme.radius_lg, g_theme.glass, g_theme.glass_edge, g_theme.glass_hi);
    if (hov) {
        // A gold wash on hover, clipped to the pane's rounding.
        draw_push_clip(ctx, rect_inset(r, 1.f));
        draw_round_rect(ctx, rect_inset(r, 1.f), g_theme.radius_lg - 1.f, color_a(g_theme.accent, 7));
        draw_pop_clip(ctx);
    }
    draw_text(ctx, FONT_MONO, label, r.x + 20.f, r.y + 18.f, g_theme.text[TEXT_FAINT]);
    draw_text(ctx, FONT_DISPLAY_MD, value, r.x + 20.f, r.y + 34.f, g_theme.text[TEXT_PRIMARY]);
    if (hint) {
        draw_text(ctx, FONT_BODY, hint, r.x + 20.f, r.y + 66.f, g_theme.text[TEXT_MUTED]);
    }
    if (spark && spark_n >= 2) {
        // The chart lives in the bottom strip and must never touch the hint line.
        float top = r.y + 86.f;
        float avail = rect_bottom(r) - 16.f - top;
        if (avail >= 14.f) {
            Rect chart = rect(r.x + 20.f, top, r.w - 40.f, fminf(avail, 34.f));
            draw_sparkline(ctx, chart, spark, spark_n, accent, color_a(accent, 44));
        }
    }
}

void ui_tooltip_flush(DrawCtx *ctx) {
    if (!g_tooltip[0] || g_tooltip_frames <= 0) return;
    float w = draw_text_width(ctx, FONT_BODY, g_tooltip) + 20.f;
    float h = 26.f;
    float x = g_tooltip_x - w * 0.5f;
    float y = g_tooltip_y;
    ui_glass_floater(ctx, rect(x, y, w, h), 8.f);
    draw_text_center(ctx, FONT_BODY, g_tooltip, rect(x, y, w, h), g_theme.text[TEXT_PRIMARY]);
}
