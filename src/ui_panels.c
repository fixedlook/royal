#include "ui_panels.h"
#include "ui.h"
#include "theme.h"
#include "data.h"
#include "royal_internal.h"

#define PAD 32.f

static const char *kind_name(MacroKind k) {
    switch (k) {
    case MACRO_KIND_SIMULATOR: return "Simulator";
    case MACRO_KIND_TOWER_DEFENSE: return "Tower defense";
    case MACRO_KIND_RAID: return "Raid";
    default: return "Other";
    }
}

static Color kind_tone(MacroKind k) {
    switch (k) {
    case MACRO_KIND_SIMULATOR: return g_theme.info;
    case MACRO_KIND_TOWER_DEFENSE: return g_theme.warn;
    case MACRO_KIND_RAID: return g_theme.danger;
    default: return g_theme.text[TEXT_MUTED];
    }
}

// ---------------------------------------------------------------------------
// Overview
// ---------------------------------------------------------------------------

static void draw_hero(DrawCtx *ctx, Rect r, int *card_y) {
    ui_panel(ctx, r, g_theme.surface, g_theme.line, g_theme.radius_xl);
    draw_push_clip(ctx, rect_inset(r, 1.f));

    // Radial-ish silver glow at lower-right where the dragon sits.
    for (int i = 0; i < 10; i++) {
        float t = i / 10.f;
        Rect g = rect(r.x + r.w * (0.35f + t * 0.06f), r.y - r.h * 0.4f + t * 2.f, r.w * 0.78f, r.h * 1.9f);
        draw_round_rect(ctx, g, r.h, rgba(255, 255, 255, 1));
    }

    // Dragon art, right side, softly faded toward the copy block.
    if (g_dragon_image.pixels) {
        float art_h = r.h * 0.88f;
        float art_w = art_h * (float)g_dragon_image.w / (float)g_dragon_image.h;
        float art_x = rect_right(r) - art_w * 0.9f + sinf(g_app.time * 0.35f) * 3.f;
        float art_y = r.y + (r.h - art_h) * 0.5f + cosf(g_app.time * 0.27f) * 2.f;
        Rect art = rect(art_x, art_y, art_w, art_h);
        Bitmap bm = { g_dragon_image.w, g_dragon_image.h, g_dragon_image.pixels };
        draw_bitmap(ctx, &bm, art, 0.30f);
        // Fade the art's left third into the card so it never fights the text.
        Rect fade = rect(art.x, art.y, art.w * 0.42f, art.h);
        for (int i = 0; i < 12; i++) {
            float t = i / 12.f;
            Color c = color_a(g_theme.surface, (u8)(22.f * (1.f - t)));
            draw_rect(ctx, rect(fade.x + fade.w * t, fade.y, fade.w / 12.f + 1.f, fade.h), c);
        }
    }

    // Copy block.
    float left = r.x + 34.f;
    float y = r.y + 30.f;
    Rect chip = rect(left, y, 172.f, 24.f);
    draw_round_rect_ex(ctx, chip, 12.f, rgba(255, 255, 255, 6), g_theme.line_strong, 1.f);
    draw_circle(ctx, chip.x + 13.f, chip.y + 12.f, 3.f, g_theme.ok);
    draw_text(ctx, FONT_MONO, "FOUNDATION BUILD", chip.x + 23.f, chip.y + 6.f, g_theme.text[TEXT_SECONDARY]);

    y += 44.f;
    draw_text(ctx, FONT_DISPLAY_LG, "A quieter way to", left, y, g_theme.text[TEXT_PRIMARY]);
    y += 50.f;
    draw_text(ctx, FONT_DISPLAY_LG, "grind the same loop.", left, y, g_theme.text[TEXT_PRIMARY]);
    y += 46.f;

    Rect para = rect(left, y, fminf(r.w * 0.52f, 480.f), 64.f);
    draw_text_wrapped(ctx, FONT_BODY_LG,
                      "Record a loop once. Royal replays it with clean timing, "
                      "watches for the moments that break, and lets you fix them "
                      "without re-recording from scratch.",
                      para, g_theme.text[TEXT_SECONDARY], 5.f);

    // Action row.
    UiCtx c = {0};
    float by = y + 78.f;
    Rect primary = rect(left, by, 176.f, 44.f);
    if (ui_button(&c, ctx, primary, "Open recorder", BTN_PRIMARY, ICON_RECORD)) app_navigate(VIEW_RECORDER);
    Rect secondary = rect(left + 188.f, by, 164.f, 44.f);
    if (ui_button(&c, ctx, secondary, "Browse macros", BTN_SECONDARY, ICON_GRID)) app_navigate(VIEW_MACROS);

    // Faint keyboard hint.
    draw_text(ctx, FONT_BODY, "Quick nav", left, by + 62.f, g_theme.text[TEXT_FAINT]);
    float kx = left + 88.f;
    for (int i = 0; i < 5; i++) {
        char buf[8];
        snprintf(buf, sizeof(buf), "Ctrl+%d", i + 1);
        ui_kbd(ctx, buf, kx, by + 58.f, g_theme.text[TEXT_FAINT]);
        kx += draw_text_width(ctx, FONT_MONO, buf) + 24.f;
    }

    draw_pop_clip(ctx);
    if (card_y) *card_y = (int)by;
}

static void draw_stat_row(DrawCtx *ctx, Rect r) {
    UiCtx c = {0};
    float gap = 14.f;
    float w = (r.w - gap * 3.f) / 4.f;
    ui_stat_card(&c, ctx, rect(r.x, r.y, w, r.h), "ACTIVE MACROS", "03", "of 5 in library", ICON_LAYERS, g_theme.accent);
    ui_stat_card(&c, ctx, rect(r.x + (w + gap), r.y, w, r.h), "RUNS TODAY", "42", "peak 09:41", ICON_BOLT, g_theme.ok);
    ui_stat_card(&c, ctx, rect(r.x + (w + gap) * 2.f, r.y, w, r.h), "AVG LOOP", "01:24", "last 30 runs", ICON_CLOCK, g_theme.info);
    ui_stat_card(&c, ctx, rect(r.x + (w + gap) * 3.f, r.y, w, r.h), "INTERRUPTIONS", "0", "clean session", ICON_SHIELD, g_theme.warn);
}

static void draw_activity(DrawCtx *ctx, Rect r) {
    ui_panel(ctx, r, g_theme.surface, g_theme.line, g_theme.radius_lg);
    draw_text(ctx, FONT_DISPLAY_SM, "Session notes", r.x + 22.f, r.y + 20.f, g_theme.text[TEXT_PRIMARY]);
    draw_text(ctx, FONT_MONO, "WHAT ROYAL HAS DONE", rect_right(r) - 22.f - draw_text_width(ctx, FONT_MONO, "WHAT ROYAL HAS DONE"),
              r.y + 24.f, g_theme.text[TEXT_FAINT]);
    float y = r.y + 56.f;
    for (int i = 0; i < g_activity_count; i++) {
        if (y + 44.f > rect_bottom(r) - 12.f) break;
        draw_circle(ctx, r.x + 26.f, y + 9.f, 2.5f, i == 0 ? g_theme.ok : g_theme.text[TEXT_FAINT]);
        draw_text_ellipsis(ctx, FONT_BODY, g_activity_lines[i], r.x + 40.f, y, r.w - 90.f, g_theme.text[TEXT_SECONDARY]);
        draw_text(ctx, FONT_MONO, g_activity_meta[i], r.x + 40.f, y + 19.f, g_theme.text[TEXT_FAINT]);
        y += 48.f;
    }
}

static void draw_next_up(DrawCtx *ctx, Rect r) {
    ui_panel(ctx, r, g_theme.surface, g_theme.line, g_theme.radius_lg);
    draw_text(ctx, FONT_DISPLAY_SM, "Next up", r.x + 22.f, r.y + 20.f, g_theme.text[TEXT_PRIMARY]);

    const Macro *m = &g_demo_macros[0];
    Rect inner = rect(r.x + 16.f, r.y + 52.f, r.w - 32.f, 74.f);
    draw_round_rect(ctx, inner, g_theme.radius_md, g_theme.surface_lo);
    draw_round_rect(ctx, rect(inner.x + 14.f, inner.y + 16.f, 3.f, 16.f), 2.f, kind_tone(m->kind));
    draw_text(ctx, FONT_BODY_MED, m->name, inner.x + 28.f, inner.y + 14.f, g_theme.text[TEXT_PRIMARY]);
    char meta[96];
    snprintf(meta, sizeof(meta), "%s · %d steps · %s", kind_name(m->kind), m->steps, m->hotkey);
    draw_text(ctx, FONT_MONO, meta, inner.x + 28.f, inner.y + 38.f, g_theme.text[TEXT_FAINT]);

    UiCtx c = {0};
    Rect run = rect(r.x + 16.f, rect_bottom(r) - 56.f, r.w - 32.f, 40.f);
    if (ui_button(&c, ctx, run, g_app.engine_running ? "Stop loop" : "Arm and run", g_app.engine_running ? BTN_SECONDARY : BTN_PRIMARY,
                  g_app.engine_running ? ICON_STOP : ICON_PLAY)) {
        g_app.engine_running = !g_app.engine_running;
        if (g_app.engine_running) {
            g_app.runs_today++;
            app_toast("Loop armed. Press F6 to pause anywhere.", g_theme.ok);
        } else {
            app_toast("Loop stopped", g_theme.text[TEXT_SECONDARY]);
        }
    }
}

static void panel_overview(DrawCtx *ctx, Rect c) {
    float y = c.y + PAD;
    float hero_h = c.h < 700.f ? 300.f : fminf(340.f, c.h * 0.50f);
    draw_hero(ctx, rect(c.x + PAD, y, c.w - PAD * 2.f, hero_h), NULL);
    y += hero_h + 18.f;

    const float stat_h = 108.f;
    draw_stat_row(ctx, rect(c.x + PAD, y, c.w - PAD * 2.f, stat_h));
    y += stat_h + 18.f;

    float remain = rect_bottom(c) - PAD - y;
    if (remain > 120.f) {
        float gap = 16.f;
        float lw = (c.w - PAD * 2.f - gap) * 0.62f;
        float rw = (c.w - PAD * 2.f - gap) - lw;
        float h = fminf(remain, 236.f);
        draw_activity(ctx, rect(c.x + PAD, y, lw, h));
        draw_next_up(ctx, rect(c.x + PAD + lw + gap, y, rw, h));
    }
}

// ---------------------------------------------------------------------------
// Macros
// ---------------------------------------------------------------------------

static void panel_macros(DrawCtx *ctx, Rect c) {
    float y = c.y + PAD;
    UiCtx ui = {0};

    draw_text(ctx, FONT_DISPLAY_LG, "Macro library", c.x + PAD, y, g_theme.text[TEXT_PRIMARY]);
    draw_text(ctx, FONT_BODY, "Loops you recorded, with the cleanup steps already applied.",
              c.x + PAD, y + 46.f, g_theme.text[TEXT_FAINT]);
    Rect add = rect(rect_right(c) - PAD - 158.f, y + 4.f, 158.f, 40.f);
    if (ui_button(&ui, ctx, add, "New recording", BTN_PRIMARY, ICON_PLUS)) app_navigate(VIEW_RECORDER);
    y += 96.f;

    // Filter row.
    static const char *const filters[] = { "All", "Simulator", "Tower defense", "Raid" };
    Rect seg = rect(c.x + PAD, y, 400.f, 34.f);
    int sel = 0;
    ui_segmented(&ui, ctx, seg, filters, 4, &sel);
    Rect search = rect(rect_right(c) - PAD - 220.f, y, 220.f, 34.f);
    draw_round_rect_ex(ctx, search, g_theme.radius_sm, g_theme.surface_lo, g_theme.line, 1.f);
    draw_icon(ctx, ICON_SEARCH, rect(search.x + 10.f, search.y + 9.f, 16.f, 16.f), g_theme.text[TEXT_FAINT], 1.5f);
    draw_text(ctx, FONT_BODY, "Search macros", search.x + 34.f, search.y + 9.f, g_theme.text[TEXT_FAINT]);
    y += 56.f;

    // Table header.
    float row_w = c.w - PAD * 2.f;
    float col_name = c.x + PAD + 14.f;
    float col_kind = c.x + PAD + row_w * 0.42f;
    float col_steps = c.x + PAD + row_w * 0.58f;
    float col_len = c.x + PAD + row_w * 0.70f;
    float col_hot = c.x + PAD + row_w * 0.82f;
    ui_section_label(ctx, "Name", rect(col_name, y, 200.f, 16.f));
    ui_section_label(ctx, "Type", rect(col_kind, y, 100.f, 16.f));
    ui_section_label(ctx, "Steps", rect(col_steps, y, 60.f, 16.f));
    ui_section_label(ctx, "Length", rect(col_len, y, 60.f, 16.f));
    ui_section_label(ctx, "Hotkey", rect(col_hot, y, 60.f, 16.f));
    y += 26.f;

    float row_h = 64.f;
    for (int i = 0; i < g_demo_macro_count; i++) {
        const Macro *m = &g_demo_macros[i];
        if (y + row_h > rect_bottom(c) - PAD) break;
        Rect row = rect(c.x + PAD, y, c.w - PAD * 2.f, row_h - 8.f);
        bool hov = rect_contains(row, g_app.mouse_x, g_app.mouse_y);
        draw_round_rect_ex(ctx, row, g_theme.radius_md, hov ? g_theme.surface_hi : g_theme.surface, g_theme.line, 1.f);

        // Enabled dot.
        draw_circle(ctx, row.x + 20.f, row.y + row.h * 0.5f, 3.5f, m->enabled ? g_theme.ok : g_theme.text[TEXT_FAINT]);
        draw_text_ellipsis(ctx, FONT_BODY_MED, m->name, col_name + 18.f, row.y + 12.f, col_kind - col_name - 40.f, g_theme.text[TEXT_PRIMARY]);
        draw_text(ctx, FONT_MONO, m->updated ? m->updated : "", col_name + 18.f, row.y + 32.f, g_theme.text[TEXT_FAINT]);

        ui_badge(ctx, rect(col_kind, row.y + 15.f, 106.f, 22.f), kind_name(m->kind), kind_tone(m->kind));

        char buf[24];
        snprintf(buf, sizeof(buf), "%d", m->steps);
        draw_text(ctx, FONT_MONO_MED, buf, col_steps, row.y + 20.f, g_theme.text[TEXT_SECONDARY]);
        int s = (int)m->length_sec;
        snprintf(buf, sizeof(buf), "%02d:%02d", s / 60, s % 60);
        draw_text(ctx, FONT_MONO_MED, buf, col_len, row.y + 20.f, g_theme.text[TEXT_SECONDARY]);
        ui_kbd(ctx, m->hotkey, col_hot, row.y + 12.f, g_theme.text[TEXT_SECONDARY]);

        Rect play = rect(rect_right(row) - 88.f, row.y + 9.f, 32.f, 30.f);
        Rect edit = rect(rect_right(row) - 52.f, row.y + 9.f, 32.f, 30.f);
        UiCtx uc = {0};
        if (ui_icon_button(&uc, ctx, play, ICON_PLAY, g_theme.text[TEXT_SECONDARY], "Arm loop")) {
            app_toast("Armed from library (preview only for now)", g_theme.text[TEXT_SECONDARY]);
        }
        if (ui_icon_button(&uc, ctx, edit, ICON_EDIT, g_theme.text[TEXT_SECONDARY], "Edit steps")) {
            app_navigate(VIEW_RECORDER);
        }
        y += row_h;
    }
}

// ---------------------------------------------------------------------------
// Recorder
// ---------------------------------------------------------------------------

static void draw_timeline(DrawCtx *ctx, Rect r) {
    ui_panel(ctx, r, g_theme.surface_lo, g_theme.line, g_theme.radius_lg);
    draw_text(ctx, FONT_BODY_MED, "Steps", r.x + 20.f, r.y + 16.f, g_theme.text[TEXT_PRIMARY]);
    draw_text(ctx, FONT_MONO, g_app.recording ? "CAPTURING" : "WAITING", rect_right(r) - 20.f - 56.f, r.y + 20.f,
              g_app.recording ? g_theme.ok : g_theme.text[TEXT_FAINT]);

    float y = r.y + 48.f;
    if (!g_app.recording) {
        // Empty state.
        draw_round_rect_ex(ctx, rect(r.x + 16.f, y, r.w - 32.f, rect_bottom(r) - y - 16.f), g_theme.radius_md,
                           rgba(0, 0, 0, 0), g_theme.line, 1.f);
        draw_icon(ctx, ICON_CURSOR, rect(r.x + r.w * 0.5f - 12.f, y + 60.f, 24.f, 24.f), g_theme.text[TEXT_FAINT], 1.3f);
        draw_text_center(ctx, FONT_BODY_MED, "Nothing captured yet", rect(r.x, y + 96.f, r.w, 20.f), g_theme.text[TEXT_SECONDARY]);
        draw_text_center(ctx, FONT_BODY, "Press record, then play the loop once in the game window.",
                         rect(r.x, y + 118.f, r.w, 20.f), g_theme.text[TEXT_FAINT]);
        return;
    }
    const char *sample[] = {
        "Wait  1.20 s", "Click  (912, 540)", "Key    E", "Wait  0.40 s", "Click  (1140, 610)", "Move   (960, 520)",
    };
    for (int i = 0; i < 6; i++) {
        if (y + 40.f > rect_bottom(r) - 12.f) break;
        draw_round_rect(ctx, rect(r.x + 16.f, y, r.w - 32.f, 34.f), g_theme.radius_sm, g_theme.surface);
        draw_text(ctx, FONT_MONO, "01", r.x + 28.f, y + 10.f, g_theme.text[TEXT_FAINT]);
        draw_text(ctx, FONT_MONO, sample[i], r.x + 60.f, y + 10.f, g_theme.text[TEXT_SECONDARY]);
        y += 40.f;
    }
}

static void panel_recorder(DrawCtx *ctx, Rect c) {
    float y = c.y + PAD;
    UiCtx ui = {0};

    draw_text(ctx, FONT_DISPLAY_LG, "Recorder", c.x + PAD, y, g_theme.text[TEXT_PRIMARY]);
    draw_text(ctx, FONT_BODY, "Record the loop once. Royal converts the raw capture into editable steps.",
              c.x + PAD, y + 46.f, g_theme.text[TEXT_FAINT]);
    y += 100.f;

    float gap = 16.f;
    float left_w = (c.w - PAD * 2.f - gap) * 0.58f;
    float right_w = (c.w - PAD * 2.f - gap) - left_w;

    // Capture card.
    Rect cap = rect(c.x + PAD, y, left_w, 240.f);
    ui_panel(ctx, cap, g_theme.surface, g_theme.line, g_theme.radius_lg);

    Rect rec = rect(cap.x + 24.f, cap.y + 24.f, 148.f, 44.f);
    if (ui_button(&ui, ctx, rec, g_app.recording ? "Stop capture" : "Start recording",
                  g_app.recording ? BTN_DANGER : BTN_PRIMARY, g_app.recording ? ICON_STOP : ICON_RECORD)) {
        if (g_app.recording) {
            g_app.recording = false;
            app_toast("Capture stopped — steps ready to edit", g_theme.ok);
        } else {
            g_app.recording = true;
            g_app.record_elapsed = 0.f;
            g_app.record_steps = 0;
            app_toast("Capturing input. Esc cancels.", g_theme.warn);
        }
    }
    if (g_app.recording) {
        float pulse = 0.5f + 0.5f * sinf(g_app.time * 5.f);
        draw_circle(ctx, cap.x + 196.f, cap.y + 46.f, 5.f + pulse * 2.f, color_a(g_theme.danger, (u8)(60 + pulse * 60)));
        draw_circle(ctx, cap.x + 196.f, cap.y + 46.f, 3.f, g_theme.danger);
        char t[32];
        int s = (int)g_app.record_elapsed;
        snprintf(t, sizeof(t), "%02d:%02d captured", s / 60, s % 60);
        draw_text(ctx, FONT_MONO, t, cap.x + 210.f, cap.y + 39.f, g_theme.text[TEXT_SECONDARY]);
    }

    ui_divider(ctx, rect(cap.x + 24.f, cap.y + 92.f, cap.w - 48.f, 1.f));
    draw_text(ctx, FONT_MONO, "OPTIONS", cap.x + 26.f, cap.y + 108.f, g_theme.text[TEXT_FAINT]);

    // Toggle rows.
    struct { const char *label; const char *hint; bool *value; } rows[] = {
        { "Collapse idle time", "Shortens pauses longer than 2 s", &g_app.setting_overlay },
        { "Pause when the game loses focus", "Safety stop you can trust", &g_app.setting_pause_on_focus },
    };
    float ry = cap.y + 132.f;
    for (int i = 0; i < 2; i++) {
        Rect tr = rect(cap.x + 24.f, ry, cap.w - 48.f, 40.f);
        draw_text(ctx, FONT_BODY_MED, rows[i].label, tr.x, tr.y + 2.f, g_theme.text[TEXT_PRIMARY]);
        draw_text(ctx, FONT_BODY, rows[i].hint, tr.x, tr.y + 20.f, g_theme.text[TEXT_FAINT]);
        Rect tg = rect(rect_right(tr) - 40.f, tr.y + 6.f, 40.f, 24.f);
        UiCtx tc = {0};
        ui_toggle(&tc, ctx, tg, rows[i].value);
        ry += 48.f;
    }

    // Timeline.
    draw_timeline(ctx, rect(c.x + PAD + left_w + gap, y, right_w, 240.f));
    y += 240.f + gap;

    // Bottom: hotkeys + notes.
    float remain = rect_bottom(c) - PAD - y;
    if (remain > 130.f) {
        Rect hk = rect(c.x + PAD, y, left_w, remain);
        ui_panel(ctx, hk, g_theme.surface, g_theme.line, g_theme.radius_lg);
        draw_text(ctx, FONT_DISPLAY_SM, "Controls", hk.x + 22.f, hk.y + 18.f, g_theme.text[TEXT_PRIMARY]);
        const char *keys[] = { "F6", "F7", "F8", "Esc" };
        const char *acts[] = { "Arm or pause the loop", "Stop and disarm", "Emergency return to Royal", "Cancel a capture" };
        float ky = hk.y + 54.f;
        for (int i = 0; i < 4; i++) {
            ui_kbd(ctx, keys[i], hk.x + 22.f, ky, g_theme.text[TEXT_SECONDARY]);
            draw_text(ctx, FONT_BODY, acts[i], hk.x + 76.f, ky + 2.f, g_theme.text[TEXT_SECONDARY]);
            ky += 30.f;
        }
    }
}

// ---------------------------------------------------------------------------
// Assistant
// ---------------------------------------------------------------------------

static void panel_assistant(DrawCtx *ctx, Rect c) {
    float y = c.y + PAD;
    UiCtx ui = {0};

    draw_text(ctx, FONT_DISPLAY_LG, "Assistant", c.x + PAD, y, g_theme.text[TEXT_PRIMARY]);
    draw_text(ctx, FONT_BODY, "The cleanup layer. It reads a recording and proposes safer, simpler steps.",
              c.x + PAD, y + 46.f, g_theme.text[TEXT_FAINT]);
    y += 100.f;

    float gap = 16.f;
    float left_w = (c.w - PAD * 2.f - gap) * 0.4f;
    float right_w = (c.w - PAD * 2.f - gap) - left_w;

    // Macro picker.
    Rect pick = rect(c.x + PAD, y, left_w, c.h - PAD - y);
    ui_panel(ctx, pick, g_theme.surface, g_theme.line, g_theme.radius_lg);
    draw_text(ctx, FONT_DISPLAY_SM, "Pick a recording", pick.x + 22.f, pick.y + 18.f, g_theme.text[TEXT_PRIMARY]);
    float ry = pick.y + 54.f;
    for (int i = 0; i < g_demo_macro_count; i++) {
        const Macro *m = &g_demo_macros[i];
        if (ry + 56.f > rect_bottom(pick) - 14.f) break;
        Rect row = rect(pick.x + 12.f, ry, pick.w - 24.f, 50.f);
        bool sel = g_app.assistant_focus == i;
        bool hov = rect_contains(row, g_app.mouse_x, g_app.mouse_y);
        if (sel) draw_round_rect(ctx, row, g_theme.radius_md, rgba(255, 255, 255, 7));
        else if (hov) draw_round_rect(ctx, row, g_theme.radius_md, rgba(255, 255, 255, 3));
        draw_round_rect(ctx, rect(row.x + 10.f, row.y + 16.f, 3.f, 18.f), 2.f, kind_tone(m->kind));
        draw_text_ellipsis(ctx, FONT_BODY_MED, m->name, row.x + 24.f, row.y + 10.f, row.w - 60.f, g_theme.text[TEXT_PRIMARY]);
        char meta[64];
        snprintf(meta, sizeof(meta), "%s · %d steps", kind_name(m->kind), m->steps);
        draw_text(ctx, FONT_MONO, meta, row.x + 24.f, row.y + 28.f, g_theme.text[TEXT_FAINT]);
        if (sel) draw_icon(ctx, ICON_CHEVRON_RIGHT, rect(rect_right(row) - 26.f, row.y + 17.f, 14.f, 14.f), g_theme.text[TEXT_SECONDARY], 1.5f);
        if (hov && !g_input.mouse_down && g_app.assistant_focus != i) {
            g_app.assistant_focus = i;
            g_app.assistant_scan = 0.f;
        }
        ry += 56.f;
    }

    // Analysis report.
    Rect report = rect(c.x + PAD + left_w + gap, y, right_w, c.h - PAD - y);
    ui_panel(ctx, report, g_theme.surface, g_theme.line, g_theme.radius_lg);
    const Macro *m = &g_demo_macros[g_app.assistant_focus];

    draw_text(ctx, FONT_DISPLAY_SM, m->name, report.x + 24.f, report.y + 20.f, g_theme.text[TEXT_PRIMARY]);
    char meta[128];
    snprintf(meta, sizeof(meta), "%d steps · %d:%02d · recorded %s", m->steps, (int)m->length_sec / 60,
             (int)m->length_sec % 60, m->updated);
    draw_text(ctx, FONT_MONO, meta, report.x + 24.f, report.y + 46.f, g_theme.text[TEXT_FAINT]);

    // Placeholder scan bar that fills while "recording / scanning" is on.
    Rect bar = rect(report.x + 24.f, report.y + 76.f, report.w - 48.f, 6.f);
    draw_round_rect(ctx, bar, 3.f, g_theme.surface_hi);
    draw_round_rect(ctx, rect(bar.x, bar.y, bar.w * g_app.assistant_scan, bar.h), 3.f, g_theme.accent);
    draw_text(ctx, FONT_MONO, g_app.assistant_scan >= 1.f ? "ANALYSIS COMPLETE" : "ANALYSIS PREVIEW",
              report.x + 24.f, report.y + 90.f, g_theme.text[TEXT_FAINT]);

    // Suggestion cards.
    const char *sugg_titles[] = {
        (const char*)"Merge repeated clicks",
        (const char*)"Guard the retry branch",
        (const char*)"Pin the shop delay",
    };
    const char *sugg_bodies[] = {
        (const char*)"14 clicks within 40 ms can collapse into one step with a 0.6 s hold.",
        (const char*)"If the death screen appears, retry after 4 s instead of running the full loop.",
        (const char*)"The shop roll waits 1.2 s; wait on the button pixel instead of fixed time.",
    };
    float sy = report.y + 120.f;
    for (int i = 0; i < 3; i++) {
        if (sy + 96.f > rect_bottom(report) - 70.f) break;
        Rect card = rect(report.x + 20.f, sy, report.w - 40.f, 84.f);
        draw_round_rect_ex(ctx, card, g_theme.radius_md, g_theme.surface_lo, g_theme.line, 1.f);
        draw_icon(ctx, ICON_SPARK, rect(card.x + 16.f, card.y + 16.f, 16.f, 16.f), g_theme.accent, 1.5f);
        draw_text(ctx, FONT_BODY_MED, sugg_titles[i], card.x + 42.f, card.y + 14.f, g_theme.text[TEXT_PRIMARY]);
        draw_text_wrapped(ctx, FONT_BODY, sugg_bodies[i], rect(card.x + 42.f, card.y + 34.f, card.w - 160.f, 44.f),
                          g_theme.text[TEXT_SECONDARY], 2.f);
        Rect apply = rect(rect_right(card) - 108.f, card.y + 26.f, 92.f, 32.f);
        UiCtx ac = {0};
        if (ui_button(&ac, ctx, apply, "Apply", BTN_SECONDARY, ICON_CHECK)) {
            app_toast("Suggestion staged (engine lands next)", g_theme.ok);
        }
        sy += 96.f;
    }

    Rect note = rect(report.x + 24.f, rect_bottom(report) - 52.f, report.w - 48.f, 34.f);
    draw_round_rect(ctx, note, g_theme.radius_sm, rgba(255, 255, 255, 3));
    draw_icon(ctx, ICON_SHIELD, rect(note.x + 10.f, note.y + 9.f, 16.f, 16.f), g_theme.text[TEXT_FAINT], 1.4f);
    draw_text(ctx, FONT_BODY, "Suggestions only touch your recording. Nothing runs until you arm it.",
              note.x + 34.f, note.y + 8.f, g_theme.text[TEXT_SECONDARY]);
}

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------

static void setting_row(DrawCtx *ctx, Rect r, const char *label, const char *hint, bool *value) {
    draw_text(ctx, FONT_BODY_MED, label, r.x, r.y + 4.f, g_theme.text[TEXT_PRIMARY]);
    draw_text(ctx, FONT_BODY, hint, r.x, r.y + 23.f, g_theme.text[TEXT_FAINT]);
    Rect tg = rect(rect_right(r) - 40.f, r.y + 8.f, 40.f, 24.f);
    UiCtx c = {0};
    ui_toggle(&c, ctx, tg, value);
}

static void panel_settings(DrawCtx *ctx, Rect c) {
    float y = c.y + PAD;
    UiCtx ui = {0};

    draw_text(ctx, FONT_DISPLAY_LG, "Settings", c.x + PAD, y, g_theme.text[TEXT_PRIMARY]);
    draw_text(ctx, FONT_BODY, "Input backend, safety rails and how the runtime behaves.",
              c.x + PAD, y + 46.f, g_theme.text[TEXT_FAINT]);
    y += 96.f;

    float gap = 16.f;
    float col_w = (c.w - PAD * 2.f - gap) * 0.5f;

    // Runtime card.
    Rect rt = rect(c.x + PAD, y, col_w, 300.f);
    ui_panel(ctx, rt, g_theme.surface, g_theme.line, g_theme.radius_lg);
    draw_text(ctx, FONT_DISPLAY_SM, "Runtime", rt.x + 22.f, rt.y + 18.f, g_theme.text[TEXT_PRIMARY]);
    draw_text(ctx, FONT_MONO, "HOW LOOPS PLAY BACK", rect_right(rt) - 22.f - draw_text_width(ctx, FONT_MONO, "HOW LOOPS PLAY BACK"),
              rt.y + 24.f, g_theme.text[TEXT_FAINT]);
    float ry = rt.y + 56.f;
    setting_row(ctx, rect(rt.x + 22.f, ry, rt.w - 44.f, 48.f), "Overlay while armed",
                "Small status strip over the game window", &g_app.setting_overlay);
    ry += 62.f;
    setting_row(ctx, rect(rt.x + 22.f, ry, rt.w - 44.f, 48.f), "Pause when window loses focus",
                "Stops input the moment you alt-tab", &g_app.setting_pause_on_focus);
    ry += 62.f;
    setting_row(ctx, rect(rt.x + 22.f, ry, rt.w - 44.f, 48.f), "Notification sound",
                "Chime on arm, pause and completion", &g_app.setting_sound);
    ry += 68.f;
    draw_text(ctx, FONT_BODY, "Playback speed", rt.x + 22.f, ry, g_theme.text[TEXT_SECONDARY]);
    char buf[16];
    snprintf(buf, sizeof(buf), "%.2fx", g_app.setting_speed);
    draw_text_right(ctx, FONT_MONO_MED, buf, rect_right(rt) - 22.f, ry, g_theme.text[TEXT_PRIMARY]);
    Rect slider = rect(rt.x + 22.f, ry + 24.f, rt.w - 44.f, 20.f);
    ui_slider(&ui, ctx, slider, &g_app.setting_speed, 0.5f, 2.f);

    // Backend card.
    Rect be = rect(c.x + PAD + col_w + gap, y, col_w, 300.f);
    ui_panel(ctx, be, g_theme.surface, g_theme.line, g_theme.radius_lg);
    draw_text(ctx, FONT_DISPLAY_SM, "Input backend", be.x + 22.f, be.y + 18.f, g_theme.text[TEXT_PRIMARY]);
    static const char *const backends[] = { "Native SendInput", "AutoHotkey" };
    Rect seg = rect(be.x + 22.f, be.y + 54.f, be.w - 44.f, 36.f);
    int sel = g_app.setting_ahk_backend ? 1 : 0;
    if (ui_segmented(&ui, ctx, seg, backends, 2, &sel)) {
        g_app.setting_ahk_backend = sel == 1;
    }
    draw_text_wrapped(ctx, FONT_BODY,
                      g_app.setting_ahk_backend
                          ? "Royal writes a plain .ahk script for the selected macro. You can read, edit and run it yourself — good for sharing or tweaking timing."
                          : "Royal sends input directly through the documented Windows SendInput path. Nothing else needs to be installed.",
                      rect(be.x + 22.f, be.y + 108.f, be.w - 44.f, 92.f), g_theme.text[TEXT_SECONDARY], 4.f);
    ui_divider(ctx, rect(be.x + 22.f, be.y + 200.f, be.w - 44.f, 1.f));
    draw_text(ctx, FONT_MONO, "AHK SCRIPT PREVIEW", be.x + 24.f, be.y + 214.f, g_theme.text[TEXT_FAINT]);
    Rect code = rect(be.x + 22.f, be.y + 232.f, be.w - 44.f, 52.f);
    draw_round_rect(ctx, code, g_theme.radius_sm, g_theme.surface_lo);
    draw_text(ctx, FONT_MONO_SM, "F6::\nSend \"{LButton}\"", code.x + 10.f, code.y + 8.f, g_theme.text[TEXT_SECONDARY]);

    y += 300.f + gap;

    // Bottom: diagnostics card spanning.
    float remain = rect_bottom(c) - PAD - y;
    if (remain > 120.f) {
        Rect diag = rect(c.x + PAD, y, c.w - PAD * 2.f, remain);
        ui_panel(ctx, diag, g_theme.surface, g_theme.line, g_theme.radius_lg);
        draw_text(ctx, FONT_DISPLAY_SM, "Diagnostics", diag.x + 22.f, diag.y + 18.f, g_theme.text[TEXT_PRIMARY]);
        const char *labels[] = { "Build", "Renderer", "Input", "DPI" };
        char dpi[16];
        snprintf(dpi, sizeof(dpi), "%.0f%%", g_app.dpi * 100.f);
        const char *values[] = { g_app.build_id, "Software DIB", g_app.setting_ahk_backend ? "AutoHotkey" : "SendInput", dpi };
        float colw = (diag.w - 44.f) / 4.f;
        for (int i = 0; i < 4; i++) {
            float cx2 = diag.x + 22.f + colw * i;
            draw_text(ctx, FONT_MONO, labels[i], cx2, diag.y + 58.f, g_theme.text[TEXT_FAINT]);
            draw_text_ellipsis(ctx, FONT_BODY_MED, values[i], cx2, diag.y + 78.f, colw - 16.f, g_theme.text[TEXT_PRIMARY]);
        }
    }
}

// ---------------------------------------------------------------------------
// Help + About
// ---------------------------------------------------------------------------

static const char *help_manual =
    "Record a loop, then edit it as a list of steps. Royal ships three pieces:\n"
    "\n"
    "Recorder — captures mouse and keyboard in the game window and converts the raw stream into readable steps: waits, clicks, keys, scrolls.\n"
    "\n"
    "Assistant — reads a recording and proposes cleanup: collapsing duplicate clicks, waiting on screen state instead of fixed delays, guarding retry branches. Every suggestion is opt-in.\n"
    "\n"
    "Runtime — plays the loop back with a visible status, a pause hotkey and a hard stop. It is always interruptible.\n"
    "\n"
    "Hotkeys: F6 arms or pauses, F7 stops and disarms, F8 returns focus to Royal, Esc cancels a capture.";

static void panel_help(DrawCtx *ctx, Rect c) {
    float y = c.y + PAD;
    draw_text(ctx, FONT_DISPLAY_LG, "Manual", c.x + PAD, y, g_theme.text[TEXT_PRIMARY]);
    draw_text(ctx, FONT_BODY, "Everything Royal does, in one page.", c.x + PAD, y + 46.f, g_theme.text[TEXT_FAINT]);
    y += 96.f;

    float gap = 16.f;
    float left_w = (c.w - PAD * 2.f - gap) * 0.58f;
    float right_w = (c.w - PAD * 2.f - gap) - left_w;

    Rect man = rect(c.x + PAD, y, left_w, rect_bottom(c) - PAD - y);
    ui_panel(ctx, man, g_theme.surface, g_theme.line, g_theme.radius_lg);
    draw_text_wrapped(ctx, FONT_BODY_LG, help_manual, rect(man.x + 26.f, man.y + 26.f, man.w - 52.f, man.h - 52.f),
                      g_theme.text[TEXT_SECONDARY], 7.f);

    Rect cl = rect(c.x + PAD + left_w + gap, y, right_w, rect_bottom(c) - PAD - y);
    ui_panel(ctx, cl, g_theme.surface, g_theme.line, g_theme.radius_lg);
    draw_text(ctx, FONT_DISPLAY_SM, "Changelog", cl.x + 22.f, cl.y + 18.f, g_theme.text[TEXT_PRIMARY]);
    const char *entries[] = {
        "0.1.0 — Foundation: native window, design system, navigation, recorder shell.",
        "Next — Real capture backend, step editor, AHK export.",
    };
    draw_text_wrapped(ctx, FONT_BODY, entries[0], rect(cl.x + 24.f, cl.y + 54.f, cl.w - 48.f, 80.f), g_theme.text[TEXT_SECONDARY], 4.f);
    draw_text_wrapped(ctx, FONT_BODY, entries[1], rect(cl.x + 24.f, cl.y + 132.f, cl.w - 48.f, 80.f), g_theme.text[TEXT_FAINT], 4.f);
}

static void panel_about(DrawCtx *ctx, Rect c) {
    Rect card = rect(c.x + PAD, c.y + PAD, c.w - PAD * 2.f, rect_bottom(c) - c.y - PAD * 2.f);
    ui_panel(ctx, card, g_theme.surface, g_theme.line, g_theme.radius_xl);
    draw_push_clip(ctx, rect_inset(card, 1.f));
    if (g_dragon_image.pixels) {
        float art_h = card.h * 0.82f;
        float art_w = art_h * (float)g_dragon_image.w / (float)g_dragon_image.h;
        Bitmap bm = { g_dragon_image.w, g_dragon_image.h, g_dragon_image.pixels };
        draw_bitmap(ctx, &bm, rect(rect_right(card) - art_w * 0.82f, card.y + card.h * 0.18f, art_w, art_h), 0.16f);
    }
    draw_text(ctx, FONT_DISPLAY_XL, "Royal", card.x + 40.f, card.y + 34.f, g_theme.text[TEXT_PRIMARY]);
    draw_text(ctx, FONT_MONO, "MACRO SUITE FOR RECORDED LOOPS", card.x + 42.f, card.y + 96.f, g_theme.text[TEXT_FAINT]);

    // Two quiet spec lists.
    float col1 = card.x + 42.f;
    float col2 = card.x + fminf(card.w * 0.5f, 420.f);
    struct { const char *k; const char *v; } specs[] = {
        { "Version", g_app.build_id },
        { "License", "MIT (code) · SIL OFL (fonts)" },
        { "Renderer", "Royal software renderer" },
        { "Fonts", "Syne · Manrope · Geist Mono" },
    };
    for (int i = 0; i < 4; i++) {
        float sx = (i % 2 == 0) ? col1 : col2;
        float sy = card.y + 140.f + (i / 2) * 30.f;
        draw_text(ctx, FONT_BODY, specs[i].k, sx, sy, g_theme.text[TEXT_FAINT]);
        draw_text(ctx, FONT_BODY_MED, specs[i].v, sx + 92.f, sy, g_theme.text[TEXT_SECONDARY]);
    }

    Rect disc = rect(card.x + 40.f, card.y + 226.f, fminf(card.w * 0.58f, 620.f), 136.f);
    draw_round_rect_ex(ctx, disc, g_theme.radius_md, rgba(255, 255, 255, 3), g_theme.line, 1.f);
    draw_icon(ctx, ICON_SHIELD, rect(disc.x + 20.f, disc.y + 20.f, 18.f, 18.f), g_theme.text[TEXT_FAINT], 1.4f);
    draw_text_wrapped(ctx, FONT_BODY,
                      "Royal replays input you recorded yourself. It is not a bot, it does not read or modify game memory, "
                      "and it does not try to avoid detection by any game. Automating gameplay in Roblox or any other game "
                      "may violate that game's terms and can get your account banned. Use it only where you are allowed to.",
                      rect(disc.x + 20.f, disc.y + 48.f, disc.w - 40.f, disc.h - 64.f), g_theme.text[TEXT_SECONDARY], 4.f);

    draw_pop_clip(ctx);
}

void panels_draw(DrawCtx *ctx, Rect content, ViewId view, u8 alpha) {
    (void)alpha;
    // Faint top gradient so the content feels attached to the bar.
    draw_linear_gradient(ctx, rect(content.x, content.y, content.w, 120.f), rgba(255, 255, 255, 3), rgba(0, 0, 0, 0));

    Rect c = content;
    switch (view) {
    case VIEW_OVERVIEW:  panel_overview(ctx, c); break;
    case VIEW_MACROS:    panel_macros(ctx, c); break;
    case VIEW_RECORDER:  panel_recorder(ctx, c); break;
    case VIEW_ASSISTANT: panel_assistant(ctx, c); break;
    case VIEW_SETTINGS:  panel_settings(ctx, c); break;
    case VIEW_HELP:      panel_help(ctx, c); break;
    case VIEW_ABOUT:     panel_about(ctx, c); break;
    default: break;
    }
}
