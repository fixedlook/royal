#include "ui_panels.h"
#include "ui.h"
#include "ui_shell.h"
#include "theme.h"
#include "data.h"
#include "royal_internal.h"
#include "updater.h"
#include "version.h"

#define PAD 0.f   // the shell already insets the content area

// Deterministic telemetry shapes. Hand-tuned so the charts look like real
// sessions without any RNG in the render path.
static const float k_spark_a[11] = { .18f, .32f, .26f, .48f, .40f, .62f, .55f, .78f, .70f, .92f, .86f };
static const float k_spark_b[11] = { .42f, .30f, .55f, .48f, .66f, .58f, .74f, .62f, .80f, .70f, .88f };
static const float k_spark_c[11] = { .70f, .74f, .62f, .80f, .72f, .86f, .78f, .90f, .82f, .95f, .88f };
static const float k_bars[7]     = { .30f, .46f, .38f, .62f, .54f, .78f, .96f };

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

// A small label + value + track used inside the session pane.
static void draw_meter(DrawCtx *ctx, Rect r, const char *label, const char *value, float t, Color tone) {
    draw_text(ctx, FONT_BODY, label, r.x, r.y, g_theme.text[TEXT_MUTED]);
    draw_text_right(ctx, FONT_MONO_MED, value, rect_right(r), r.y, g_theme.text[TEXT_PRIMARY]);
    Rect track = rect(r.x, r.y + 22.f, r.w, 5.f);
    draw_round_rect(ctx, track, 3.f, rgba(255, 255, 255, 11));
    draw_round_rect(ctx, rect(track.x, track.y, fmaxf(6.f, track.w * clampf(t, 0.f, 1.f)), track.h), 3.f,
                    tone);
}

// ---------------------------------------------------------------------------
// Overview
// ---------------------------------------------------------------------------

static void draw_hero(DrawCtx *ctx, Rect r) {
    draw_glass_pane(ctx, r, g_theme.radius_xl, g_theme.glass, g_theme.glass_edge, g_theme.glass_hi);
    draw_push_clip(ctx, rect_inset(r, 1.f));

    // Warm light pooling in the pane, stronger toward the artwork.
    draw_bloom(ctx, rect_right(r) * 0.86f + r.x * 0.14f, r.y + r.h * 0.62f,
               r.w * 0.42f, r.h * 0.92f, color_a(g_theme.accent, 20));

    // No illustration. The right side of the hero is carried by light and a
    // large ghosted wordmark instead, which keeps the pane calm and avoids any
    // artwork the brand has not earned yet.
    {
        float rx = r.x + r.w * 0.52f;
        float rw = r.w * 0.48f;
        // A soft vertical rule separates the copy column from the light field.
        draw_rect(ctx, rect(rx - 24.f, r.y + r.h * 0.22f, 1.f, r.h * 0.56f), g_theme.line);
        // Ghosted display type, clipped to the pane.
        // Ghosted wordmark, hung off the right edge and clipped, so it reads as
        // texture rather than competing with the rings.
        const char *ghost = "ROYAL";
        float gw = draw_text_width(ctx, FONT_DISPLAY_LG, ghost);
        draw_push_clip(ctx, r);
        draw_text(ctx, FONT_DISPLAY_LG, ghost, rect_right(r) - gw - 26.f, r.y + 30.f,
                  color_a(g_theme.accent, 20));
        draw_pop_clip(ctx);
        // Concentric gold rings, the "coil" motif, drawn flat rather than as art.
        float ccx = r.x + r.w * 0.76f, ccy = r.y + r.h * 0.52f;
        for (int i = 0; i < 3; i++) {
            float rr = 34.f + i * 26.f;
            draw_arc_ring(ctx, ccx, ccy, rr, 1.2f, -90.f, 118.f + i * 34.f,
                          color_a(g_theme.accent, (u8)(52 - i * 12)));
        }
        draw_circle(ctx, ccx, ccy, 3.f, g_theme.accent);
    }

    float left = r.x + 36.f;
    float y = r.y + 32.f;

    // Gold badge instead of a grey chip.
    Rect chip = rect(left, y, 186.f, 26.f);
    draw_round_rect_ex(ctx, chip, 13.f, color_a(g_theme.accent, 20), color_a(g_theme.accent, 76), 1.f);
    float pulse = 0.5f + 0.5f * sinf(g_app.time * 2.4f);
    draw_circle(ctx, chip.x + 14.f, chip.y + 13.f, 4.f + pulse * 2.f, color_a(g_theme.accent, (u8)(40 + pulse * 50)));
    draw_circle(ctx, chip.x + 14.f, chip.y + 13.f, 2.5f, g_theme.accent);
    char chip_text[48];
    snprintf(chip_text, sizeof(chip_text), "BUILD %s", ROYAL_VERSION);
    draw_text(ctx, FONT_MONO, chip_text, chip.x + 26.f, chip.y + 7.f, g_theme.accent);

    // Budget the hero from the bottom instead of guessing offsets: work out how
    // much room the buttons need, and only draw the paragraph if it fits above
    // them. This is what stops copy from being painted under the buttons.
    bool tight = r.h < 320.f;
    bool keep_para = (r.w >= 700.f) && (r.h >= 290.f);
    y += tight ? 40.f : 48.f;

    draw_text(ctx, FONT_DISPLAY_LG, "A quieter way to", left, y, g_theme.text[TEXT_PRIMARY]);
    y += tight ? 38.f : 46.f;
    // The second line is gold — one deliberate use of the brand per screen.
    draw_text(ctx, FONT_DISPLAY_LG, "grind the same loop.", left, y, g_theme.accent);
    y += tight ? 40.f : 50.f;

    // The paragraph is optional geometry: on short panes it is dropped rather than
    // allowed to collide with the buttons. When kept, its measured height decides
    // where the buttons land.
    // Buttons anchor to the pane bottom so they can never collide with the copy
    // above; the paragraph only renders if it clears them with real breathing room.
    float by = rect_bottom(r) - 62.f;
    float min_by = y + 30.f;   // clear the display descenders
    if (by < min_by) by = min_by;
    if (keep_para && y + 46.f + 16.f < by) {
        Rect para = rect(left, y, fminf(r.w * 0.46f, 430.f), by - y - 16.f);
        draw_text_wrapped(ctx, FONT_BODY_LG,
                          "Record a loop once. Royal replays it with clean timing, watches for the "
                          "moments that break, and lets you fix them without re-recording.",
                          para, g_theme.text[TEXT_SECONDARY], 5.f);
    }

    UiCtx c = {0};
    Rect primary = rect(left, by, 178.f, 44.f);
    if (ui_button(&c, UI_ID(), ctx, primary, "Open recorder", BTN_PRIMARY, ICON_RECORD)) app_navigate(VIEW_RECORDER);
    Rect secondary = rect(left + 190.f, by, 166.f, 44.f);
    if (ui_button(&c, UI_ID(), ctx, secondary, "Browse macros", BTN_SECONDARY, ICON_GRID)) app_navigate(VIEW_MACROS);

    draw_pop_clip(ctx);
}

static void draw_stat_row(DrawCtx *ctx, Rect r) {
    UiCtx c = {0};
    float gap = 18.f;
    float w = (r.w - gap * 3.f) / 4.f;
    ui_stat_card(&c, ctx, rect(r.x, r.y, w, r.h), "ACTIVE MACROS", "03", "of 5 in library",
                 k_spark_a, 11, g_theme.info);
    ui_stat_card(&c, ctx, rect(r.x + (w + gap), r.y, w, r.h), "RUNS TODAY", "42", "peak 09:41",
                 k_spark_b, 11, g_theme.accent);
    ui_stat_card(&c, ctx, rect(r.x + (w + gap) * 2.f, r.y, w, r.h), "AVG LOOP", "01:24", "last 30 runs",
                 k_spark_c, 11, g_theme.info);
    ui_stat_card(&c, ctx, rect(r.x + (w + gap) * 3.f, r.y, w, r.h), "INTERRUPTIONS", "0", "clean session",
                 NULL, 0, g_theme.ok);
}

static void draw_session_pane(DrawCtx *ctx, Rect r) {
    draw_glass_pane(ctx, r, g_theme.radius_lg, g_theme.glass, g_theme.glass_edge, g_theme.glass_hi);
    draw_text(ctx, FONT_DISPLAY_SM, "This session", r.x + 24.f, r.y + 20.f, g_theme.text[TEXT_PRIMARY]);
    draw_text(ctx, FONT_MONO_SM, "LIVE", rect_right(r) - 24.f - 26.f, r.y + 25.f, g_theme.text[TEXT_FAINT]);

    float y = r.y + 60.f;
    draw_meter(ctx, rect(r.x + 24.f, y, r.w - 48.f, 28.f), "Loops armed", g_app.engine_running ? "1 of 1" : "0 of 1",
               g_app.engine_running ? 1.f : 0.f, g_theme.accent);
    y += 46.f;
    draw_meter(ctx, rect(r.x + 24.f, y, r.w - 48.f, 28.f), "Timing stability", "98.4%", 0.984f, g_theme.info);
    y += 46.f;
    draw_meter(ctx, rect(r.x + 24.f, y, r.w - 48.f, 28.f), "Steps replayed", "312 of 340", 312.f / 340.f, g_theme.ok);

    // A calm one-liner instead of a second table.
    float ny = rect_bottom(r) - 58.f;
    draw_round_rect_ex(ctx, rect(r.x + 24.f, ny, r.w - 48.f, 40.f), g_theme.radius_md,
                       rgba(255, 255, 255, 5), g_theme.line, 1.f);
    draw_circle(ctx, r.x + 40.f, ny + 20.f, 3.f, g_app.engine_running ? g_theme.ok : g_theme.text[TEXT_FAINT]);
    draw_text_ellipsis(ctx, FONT_BODY,
                       g_app.engine_running ? "Loop armed — F6 pauses, F7 disarms"
                                            : "Idle. Nothing is being sent to any window.",
                       r.x + 54.f, ny + 11.f, r.w - 100.f, g_theme.text[TEXT_SECONDARY]);
}

static void draw_next_up(DrawCtx *ctx, Rect r) {
    // Tier-2 floater: this pane deliberately overhangs its neighbour, matching the
    // reference's "Pending Tasks" panel.
    Rect f = rect(r.x + 16.f, r.y + 10.f, r.w - 16.f, r.h - 10.f);
    ui_glass_floater(ctx, f, g_theme.radius_lg);

    draw_text(ctx, FONT_DISPLAY_SM, "Next up", f.x + 22.f, f.y + 18.f, g_theme.text[TEXT_PRIMARY]);
    draw_icon(ctx, ICON_CHEVRON_RIGHT, rect(rect_right(f) - 38.f, f.y + 22.f, 14.f, 14.f),
              g_theme.text[TEXT_FAINT], 1.5f);

    const Macro *m = &g_demo_macros[0];
    // The action button owns a fixed band at the bottom; the macro card takes what
    // is left and shrinks its own layout rather than being clipped by the button.
    float btn_top = rect_bottom(f) - 58.f;
    float inner_h = btn_top - 16.f - (f.y + 54.f);
    bool show_card = inner_h >= 52.f;
    Rect inner = rect(f.x + 16.f, f.y + 54.f, f.w - 32.f, fmaxf(40.f, inner_h));
    bool roomy = inner_h >= 74.f;
    if (show_card) {
    draw_round_rect_ex(ctx, inner, g_theme.radius_md, rgba(255, 255, 255, 6), g_theme.line, 1.f);
    draw_circle(ctx, inner.x + 18.f, inner.y + 18.f, 4.f, kind_tone(m->kind));
    draw_text_ellipsis(ctx, FONT_BODY_MED, m->name, inner.x + 32.f, inner.y + 10.f, inner.w - 48.f,
                       g_theme.text[TEXT_PRIMARY]);
    char meta[96];
    if (roomy) {
        snprintf(meta, sizeof(meta), "%s · %d steps", kind_name(m->kind), m->steps);
        draw_text(ctx, FONT_MONO, meta, inner.x + 32.f, inner.y + 32.f, g_theme.text[TEXT_FAINT]);
        ui_kbd(ctx, m->hotkey, inner.x + 18.f, inner.y + 50.f, g_theme.text[TEXT_SECONDARY]);
    } else {
        draw_text(ctx, FONT_MONO_SM, kind_name(m->kind), inner.x + 32.f, inner.y + 30.f,
                  g_theme.text[TEXT_FAINT]);
    }
    }

    UiCtx c = {0};
    Rect run = rect(f.x + 16.f, rect_bottom(f) - 58.f, f.w - 32.f, 42.f);
    if (ui_button(&c, UI_ID(), ctx, run, g_app.engine_running ? "Stop loop" : "Arm and run",
                  g_app.engine_running ? BTN_SECONDARY : BTN_PRIMARY,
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

static void draw_activity(DrawCtx *ctx, Rect r) {
    draw_glass_pane(ctx, r, g_theme.radius_lg, g_theme.glass, g_theme.glass_edge, g_theme.glass_hi);
    draw_text(ctx, FONT_DISPLAY_SM, "Session notes", r.x + 24.f, r.y + 20.f, g_theme.text[TEXT_PRIMARY]);
    const char *tag = "WHAT ROYAL HAS DONE";
    draw_text(ctx, FONT_MONO_SM, tag, rect_right(r) - 24.f - draw_text_width(ctx, FONT_MONO_SM, tag),
              r.y + 25.f, g_theme.text[TEXT_FAINT]);

    float y = r.y + 58.f;
    for (int i = 0; i < g_activity_count; i++) {
        if (y + 52.f > rect_bottom(r) - 10.f) break;
        // Timeline spine.
        if (i + 1 < g_activity_count && y + 52.f + 44.f < rect_bottom(r)) {
            draw_rect(ctx, rect(r.x + 29.5f, y + 16.f, 1.f, 36.f), g_theme.line);
        }
        draw_circle(ctx, r.x + 30.f, y + 9.f, 4.f, i == 0 ? g_theme.accent : g_theme.text[TEXT_FAINT]);
        if (i == 0) draw_circle(ctx, r.x + 30.f, y + 9.f, 8.f, color_a(g_theme.accent, 30));
        draw_text_ellipsis(ctx, FONT_BODY, g_activity_lines[i], r.x + 48.f, y, r.w - 96.f,
                           g_theme.text[TEXT_SECONDARY]);
        draw_text(ctx, FONT_MONO_SM, g_activity_meta[i], r.x + 48.f, y + 20.f, g_theme.text[TEXT_FAINT]);
        y += 52.f;
    }
}

static void panel_overview(DrawCtx *ctx, Rect c) {
    float y = c.y;
    float gap = 18.f;

    // The hero gets first claim on vertical space, but never so much that the
    // bottom row is starved — otherwise the screen ends in an empty band.
    // Hard budget. Compact windows have ~500px of body, so the bottom row is
    // allowed to shrink; the sum must never exceed the pane or it overflows the
    // window (which is exactly what happened at 1024x700).
    // Fixed costs first: the hero needs ~270px to hold chip + two headline lines +
    // buttons without collision, and the stat row needs ~104px for a chart.
    float stat_h = c.h < 560.f ? 100.f : clampf(c.h * 0.16f, 114.f, 124.f);
    float hero_min = (c.w >= 700.f && c.h >= 620.f) ? 290.f : 252.f;
    float hero_h = clampf(c.h * 0.42f, hero_min, 320.f);
    // Whatever is left is the bottom row; if it cannot fit, it is simply omitted.
    float bottom_h = c.h - stat_h - hero_h - gap * 2.f;

    draw_hero(ctx, rect(c.x, y, c.w, hero_h));
    y += hero_h + gap;

    draw_stat_row(ctx, rect(c.x, y, c.w, stat_h));
    y += stat_h + gap;

    float remain = rect_bottom(c) - y;
    if (remain >= 112.f) {
        float h = remain;
        if (c.w >= 900.f) {
            // Side by side: the floater overhangs its neighbour.
            float lw = (c.w - gap) * 0.58f;
            float rw = (c.w - gap) - lw;
            draw_activity(ctx, rect(c.x, y, lw, h));
            draw_next_up(ctx, rect(c.x + lw + gap, y, rw, h));
        } else {
            // Stacked: notes on top, action pane pinned to the bottom.
            float nh = fmaxf(96.f, h * 0.45f);
            float ph = h - nh - gap;
            draw_activity(ctx, rect(c.x, y, c.w, nh));
            if (ph >= 120.f) draw_next_up(ctx, rect(c.x, y + nh + gap, c.w, ph));
        }
    }
}

// ---------------------------------------------------------------------------
// Macros
// ---------------------------------------------------------------------------

static void panel_macros(DrawCtx *ctx, Rect c) {
    float y = c.y;
    UiCtx ui = {0};

    // Filter row on top: segmented + search, no page title (the shell owns it).
    static const char *const filters[] = { "All", "Simulator", "Tower defense", "Raid" };
    Rect seg = rect(c.x, y, fminf(420.f, c.w * 0.45f), 36.f);
    int sel = 0;
    ui_segmented(&ui, UI_ID(), ctx, seg, filters, 4, &sel);

    float sw = fminf(240.f, c.w * 0.26f);
    Rect search = rect(rect_right(c) - sw, y, sw, 36.f);
    draw_round_rect_ex(ctx, search, g_theme.radius_md, rgba(255, 255, 255, 6), g_theme.glass_edge, 1.f);
    draw_icon(ctx, ICON_SEARCH, rect(search.x + 13.f, search.y + 11.f, 15.f, 15.f), g_theme.text[TEXT_FAINT], 1.5f);
    draw_text(ctx, FONT_BODY, "Search macros", search.x + 37.f,
              search.y + search.h * 0.5f - draw_font_line_height(FONT_BODY) * 0.5f, g_theme.text[TEXT_FAINT]);
    y += 54.f;

    // Card list rather than a dense table: each macro is its own glass row.
    // Rows grow to fill the pane so the screen never ends in dead space.
    float avail = rect_bottom(c) - y;
    float row_h = clampf(avail / (float)g_demo_macro_count, 62.f, 96.f);
    for (int i = 0; i < g_demo_macro_count; i++) {
        const Macro *m = &g_demo_macros[i];
        if (y + row_h > rect_bottom(c) + 1.f) break;
        Rect row = rect(c.x, y, c.w, row_h - 10.f);
        bool hov = rect_contains(row, g_app.mouse_x, g_app.mouse_y);
        draw_round_rect_shadow_off(ctx, row, g_theme.radius_md, 18.f, 8.f, rgba(0, 0, 0, hov ? 60 : 34));
        draw_round_rect_ex(ctx, row, g_theme.radius_md,
                           hov ? rgba(255, 255, 255, 13) : g_theme.glass,
                           hov ? color_a(g_theme.accent, 90) : g_theme.glass_edge, 1.f);
        draw_round_rect(ctx, rect(row.x + 14.f, row.y + 1.f, row.w - 28.f, 1.f), 1.f, g_theme.glass_hi);

        // Kind stripe + enabled dot.
        draw_round_rect(ctx, rect(row.x + 16.f, row.y + (row.h - 26.f) * 0.5f, 3.f, 26.f), 2.f, kind_tone(m->kind));
        draw_circle(ctx, row.x + 32.f, row.y + row.h * 0.5f, 3.5f, m->enabled ? g_theme.ok : g_theme.text[TEXT_FAINT]);

        draw_text_ellipsis(ctx, FONT_BODY_MED, m->name, row.x + 48.f, row.y + row.h * 0.5f - 16.f,
                           row.w * 0.36f, g_theme.text[TEXT_PRIMARY]);
        draw_text(ctx, FONT_MONO_SM, m->updated ? m->updated : "", row.x + 48.f, row.y + row.h * 0.5f + 4.f,
                  g_theme.text[TEXT_FAINT]);

        ui_badge(ctx, rect(row.x + row.w * 0.46f, row.y + row.h * 0.5f - 11.f, 108.f, 22.f),
                 kind_name(m->kind), kind_tone(m->kind));

        char buf[24];
        snprintf(buf, sizeof(buf), "%d steps", m->steps);
        draw_text(ctx, FONT_MONO, buf, row.x + row.w * 0.62f, row.y + row.h * 0.5f - 6.f, g_theme.text[TEXT_SECONDARY]);
        int s = (int)m->length_sec;
        snprintf(buf, sizeof(buf), "%02d:%02d", s / 60, s % 60);
        draw_text(ctx, FONT_MONO, buf, row.x + row.w * 0.72f, row.y + row.h * 0.5f - 6.f, g_theme.text[TEXT_SECONDARY]);
        ui_kbd(ctx, m->hotkey, row.x + row.w * 0.80f, row.y + row.h * 0.5f - 10.f, g_theme.text[TEXT_SECONDARY]);

        Rect play = rect(rect_right(row) - 84.f, row.y + (row.h - 32.f) * 0.5f, 34.f, 32.f);
        Rect edit = rect(rect_right(row) - 46.f, row.y + (row.h - 32.f) * 0.5f, 34.f, 32.f);
        UiCtx uc = {0};
        if (ui_icon_button(&uc, UI_ID_AT(400 + i), ctx, play, ICON_PLAY, g_theme.accent, "Arm loop")) {
            app_toast("Armed from library (preview only for now)", g_theme.text[TEXT_SECONDARY]);
        }
        if (ui_icon_button(&uc, UI_ID_AT(420 + i), ctx, edit, ICON_EDIT, g_theme.text[TEXT_SECONDARY], "Edit steps")) {
            app_navigate(VIEW_RECORDER);
        }
        y += row_h;
    }
}

// ---------------------------------------------------------------------------
// Recorder
// ---------------------------------------------------------------------------

static void draw_timeline(DrawCtx *ctx, Rect r) {
    draw_glass_pane(ctx, r, g_theme.radius_lg, g_theme.glass, g_theme.glass_edge, g_theme.glass_hi);
    draw_text(ctx, FONT_BODY_MED, "Captured steps", r.x + 22.f, r.y + 18.f, g_theme.text[TEXT_PRIMARY]);
    const char *state = g_app.recording ? "CAPTURING" : "WAITING";
    Color st = g_app.recording ? g_theme.danger : g_theme.text[TEXT_FAINT];
    draw_text(ctx, FONT_MONO_SM, state, rect_right(r) - 22.f - draw_text_width(ctx, FONT_MONO_SM, state),
              r.y + 22.f, st);

    float y = r.y + 48.f;
    if (!g_app.recording) {
        draw_round_rect_ex(ctx, rect(r.x + 16.f, y, r.w - 32.f, rect_bottom(r) - y - 16.f), g_theme.radius_md,
                           rgba(255, 255, 255, 2), g_theme.line, 1.f);
        float cy = y + (rect_bottom(r) - y - 16.f) * 0.5f;
        draw_ring(ctx, r.x + r.w * 0.5f, cy - 22.f, 18.f, 1.4f, g_theme.glass_edge);
        draw_circle(ctx, r.x + r.w * 0.5f, cy - 22.f, 5.f, color_a(g_theme.accent, 120));
        draw_text_center(ctx, FONT_BODY_MED, "Nothing captured yet", rect(r.x, cy + 6.f, r.w, 20.f),
                         g_theme.text[TEXT_SECONDARY]);
        draw_text_center(ctx, FONT_BODY, "Press record, then play the loop once.",
                         rect(r.x, cy + 28.f, r.w, 20.f), g_theme.text[TEXT_FAINT]);
        return;
    }
    const char *sample[] = {
        "Wait  1.20 s", "Click  (912, 540)", "Key    E", "Wait  0.40 s", "Click  (1140, 610)", "Move   (960, 520)",
    };
    for (int i = 0; i < 6; i++) {
        if (y + 40.f > rect_bottom(r) - 12.f) break;
        draw_round_rect(ctx, rect(r.x + 16.f, y, r.w - 32.f, 34.f), g_theme.radius_sm, rgba(255, 255, 255, 5));
        draw_text(ctx, FONT_MONO_SM, "01", r.x + 30.f, y + 11.f, g_theme.text[TEXT_FAINT]);
        draw_text(ctx, FONT_MONO, sample[i], r.x + 62.f, y + 10.f, g_theme.text[TEXT_SECONDARY]);
        y += 40.f;
    }
}

static void panel_recorder(DrawCtx *ctx, Rect c) {
    float y = c.y;
    UiCtx ui = {0};

    float gap = 18.f;
    float left_w = (c.w - gap) * 0.56f;
    float right_w = (c.w - gap) - left_w;
    // Split the pane: capture row takes the lion's share, the controls card gets
    // a fixed comfortable band, and nothing is left dangling at the bottom.
    float ctrl_h = 118.f;
    float cap_h = c.h - ctrl_h - 18.f;
    cap_h = clampf(cap_h, 226.f, 420.f);

    Rect cap = rect(c.x, y, left_w, cap_h);
    draw_glass_pane(ctx, cap, g_theme.radius_lg, g_theme.glass, g_theme.glass_edge, g_theme.glass_hi);

    Rect rec = rect(cap.x + 24.f, cap.y + 24.f, 168.f, 44.f);
    if (ui_button(&ui, UI_ID(), ctx, rec, g_app.recording ? "Stop capture" : "Start recording",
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
        float dx = cap.x + 216.f;
        draw_circle(ctx, dx, cap.y + 46.f, 5.f + pulse * 2.f, color_a(g_theme.danger, (u8)(60 + pulse * 60)));
        draw_circle(ctx, dx, cap.y + 46.f, 3.f, g_theme.danger);
        char t[32];
        int s = (int)g_app.record_elapsed;
        snprintf(t, sizeof(t), "%02d:%02d captured", s / 60, s % 60);
        draw_text(ctx, FONT_MONO, t, dx + 14.f, cap.y + 39.f, g_theme.text[TEXT_SECONDARY]);
    }

    draw_rect(ctx, rect(cap.x + 24.f, cap.y + 92.f, cap.w - 48.f, 1.f), g_theme.line);
    draw_text(ctx, FONT_MONO_SM, "CAPTURE OPTIONS", cap.x + 26.f, cap.y + 106.f, g_theme.text[TEXT_FAINT]);

    struct { const char *label; const char *hint; bool *value; } rows[] = {
        { "Collapse idle time", "Shortens pauses longer than 2 s", &g_app.setting_overlay },
        { "Pause when the game loses focus", "Safety stop you can trust", &g_app.setting_pause_on_focus },
    };
    float ry = cap.y + 132.f;
    for (int i = 0; i < 2; i++) {
        Rect tr = rect(cap.x + 24.f, ry, cap.w - 48.f, 40.f);
        draw_text(ctx, FONT_BODY_MED, rows[i].label, tr.x, tr.y, g_theme.text[TEXT_PRIMARY]);
        draw_text(ctx, FONT_BODY, rows[i].hint, tr.x, tr.y + 19.f, g_theme.text[TEXT_FAINT]);
        Rect tg = rect(rect_right(tr) - 38.f, tr.y + 6.f, 38.f, 22.f);
        UiCtx tc = {0};
        ui_toggle(&tc, UI_ID_AT(200 + i), ctx, tg, rows[i].value);
        ry += 46.f;
    }

    draw_timeline(ctx, rect(c.x + left_w + gap, y, right_w, cap_h));
    y += cap_h + gap;

    // Controls card, full width, laid out as four columns.
    float remain = rect_bottom(c) - y;
    if (remain >= 104.f) {
        Rect hk = rect(c.x, y, c.w, fminf(remain, 130.f));
        draw_glass_pane(ctx, hk, g_theme.radius_lg, g_theme.glass, g_theme.glass_edge, g_theme.glass_hi);
        draw_text(ctx, FONT_DISPLAY_SM, "Controls", hk.x + 24.f, hk.y + 16.f, g_theme.text[TEXT_PRIMARY]);
        const char *keys[] = { "F6", "F7", "F8", "Esc" };
        const char *acts[] = { "Arm or pause the loop", "Stop and disarm", "Return focus to Royal", "Cancel a capture" };
        float colw = (hk.w - 48.f) / 4.f;
        for (int i = 0; i < 4; i++) {
            float kx = hk.x + 24.f + colw * i;
            ui_kbd(ctx, keys[i], kx, hk.y + 54.f, g_theme.accent);
            draw_text_ellipsis(ctx, FONT_BODY, acts[i], kx, hk.y + 82.f, colw - 20.f, g_theme.text[TEXT_SECONDARY]);
        }
    }
}

// ---------------------------------------------------------------------------
// Assistant
// ---------------------------------------------------------------------------

static void panel_assistant(DrawCtx *ctx, Rect c) {
    float y = c.y;
    float gap = 18.f;
    float left_w = (c.w - gap) * 0.38f;
    float right_w = (c.w - gap) - left_w;

    Rect pick = rect(c.x, y, left_w, rect_bottom(c) - y);
    draw_glass_pane(ctx, pick, g_theme.radius_lg, g_theme.glass, g_theme.glass_edge, g_theme.glass_hi);
    draw_text(ctx, FONT_DISPLAY_SM, "Pick a recording", pick.x + 22.f, pick.y + 18.f, g_theme.text[TEXT_PRIMARY]);
    float ry = pick.y + 54.f;
    for (int i = 0; i < g_demo_macro_count; i++) {
        const Macro *m = &g_demo_macros[i];
        if (ry + 58.f > rect_bottom(pick) - 14.f) break;
        Rect row = rect(pick.x + 12.f, ry, pick.w - 24.f, 52.f);
        bool sel = g_app.assistant_focus == i;
        bool hov = rect_contains(row, g_app.mouse_x, g_app.mouse_y);
        if (sel) {
            draw_round_rect_ex(ctx, row, g_theme.radius_md, color_a(g_theme.accent, 14), color_a(g_theme.accent, 54), 1.f);
        } else if (hov) {
            draw_round_rect(ctx, row, g_theme.radius_md, rgba(255, 255, 255, 5));
        }
        draw_round_rect(ctx, rect(row.x + 10.f, row.y + 17.f, 3.f, 18.f), 2.f, kind_tone(m->kind));
        draw_text_ellipsis(ctx, FONT_BODY_MED, m->name, row.x + 24.f, row.y + 10.f, row.w - 60.f,
                           sel ? g_theme.accent : g_theme.text[TEXT_PRIMARY]);
        char meta[64];
        snprintf(meta, sizeof(meta), "%s · %d steps", kind_name(m->kind), m->steps);
        draw_text(ctx, FONT_MONO_SM, meta, row.x + 24.f, row.y + 29.f, g_theme.text[TEXT_FAINT]);
        if (sel) draw_icon(ctx, ICON_CHEVRON_RIGHT, rect(rect_right(row) - 26.f, row.y + 19.f, 14.f, 14.f),
                           g_theme.accent, 1.5f);
        if (hov && !g_input.mouse_down && g_app.assistant_focus != i) {
            g_app.assistant_focus = i;
            g_app.assistant_scan = 0.f;
        }
        ry += 58.f;
    }

    Rect report = rect(c.x + left_w + gap, y, right_w, rect_bottom(c) - y);
    draw_glass_pane(ctx, report, g_theme.radius_lg, g_theme.glass, g_theme.glass_edge, g_theme.glass_hi);
    const Macro *m = &g_demo_macros[g_app.assistant_focus];

    draw_text(ctx, FONT_DISPLAY_SM, m->name, report.x + 24.f, report.y + 18.f, g_theme.text[TEXT_PRIMARY]);
    char meta[128];
    snprintf(meta, sizeof(meta), "%d steps · %d:%02d · recorded %s", m->steps, (int)m->length_sec / 60,
             (int)m->length_sec % 60, m->updated);
    draw_text(ctx, FONT_MONO_SM, meta, report.x + 24.f, report.y + 44.f, g_theme.text[TEXT_FAINT]);

    // Segmented analysis bar, echoing the reference's milestone progress.
    Rect bar = rect(report.x + 24.f, report.y + 74.f, report.w - 48.f, 6.f);
    int segs = 4;
    float seg_w = (bar.w - 6.f * (segs - 1)) / segs;
    for (int i = 0; i < segs; i++) {
        Rect s = rect(bar.x + (seg_w + 6.f) * i, bar.y, seg_w, bar.h);
        float fill = clampf(g_app.assistant_scan * segs - i, 0.f, 1.f);
        draw_round_rect(ctx, s, 3.f, rgba(255, 255, 255, 10));
        if (fill > 0.f) draw_round_rect(ctx, rect(s.x, s.y, fmaxf(3.f, s.w * fill), s.h), 3.f, g_theme.accent);
    }
    draw_text(ctx, FONT_MONO_SM, g_app.assistant_scan >= 1.f ? "ANALYSIS COMPLETE" : "ANALYSIS PREVIEW",
              report.x + 24.f, report.y + 90.f, g_theme.text[TEXT_FAINT]);

    const char *sugg_titles[] = {
        "Merge repeated clicks",
        "Guard the retry branch",
        "Pin the shop delay",
    };
    const char *sugg_bodies[] = {
        "14 clicks within 40 ms can collapse into one step with a 0.6 s hold.",
        "If the death screen appears, retry after 4 s instead of running the full loop.",
        "The shop roll waits 1.2 s; wait on the button pixel instead of fixed time.",
    };
    // Space left between the progress bar and the footer note is shared by the
    // three suggestion cards, so the pane never ends in a dead band.
    float list_top = report.y + 120.f;
    float list_bottom = rect_bottom(report) - 68.f;
    float card_h = clampf((list_bottom - list_top) / 3.f - 10.f, 64.f, 92.f);
    float sy = list_top;
    for (int i = 0; i < 3; i++) {
        if (sy + card_h > list_bottom) break;
        Rect card = rect(report.x + 20.f, sy, report.w - 40.f, card_h);
        bool tall = card_h >= 76.f;
        // Content is centred inside the card so tall cards do not push their text
        // into the top-left corner.
        float mid = card.y + card.h * 0.5f;
        draw_round_rect_ex(ctx, card, g_theme.radius_md, rgba(255, 255, 255, 4), g_theme.line, 1.f);
        draw_circle(ctx, card.x + 24.f, mid, 12.f, color_a(g_theme.accent, 20));
        draw_icon(ctx, ICON_SPARK, rect(card.x + 16.f, mid - 8.f, 16.f, 16.f), g_theme.accent, 1.5f);
        draw_text(ctx, FONT_BODY_MED, sugg_titles[i], card.x + 46.f, mid - 20.f, g_theme.text[TEXT_PRIMARY]);
        if (tall) {
            draw_text_wrapped(ctx, FONT_BODY, sugg_bodies[i], rect(card.x + 46.f, mid - 2.f, card.w - 170.f, 44.f),
                              g_theme.text[TEXT_SECONDARY], 2.f);
        } else {
            draw_text_ellipsis(ctx, FONT_BODY, sugg_bodies[i], card.x + 46.f, mid - 2.f, card.w - 170.f,
                               g_theme.text[TEXT_SECONDARY]);
        }
        Rect apply = rect(rect_right(card) - 106.f, mid - 16.f, 88.f, 32.f);
        UiCtx ac = {0};
        if (ui_button(&ac, UI_ID_AT(300 + i), ctx, apply, "Apply", BTN_SECONDARY, ICON_CHECK)) {
            app_toast("Suggestion staged (engine lands next)", g_theme.ok);
        }
        sy += card_h + 10.f;
    }

    // Anything left between the last suggestion and the footer becomes a quiet
    // summary strip rather than an empty band.
    float gap_top = sy + 6.f;
    float gap_h = (rect_bottom(report) - 68.f) - gap_top;
    if (gap_h >= 46.f) {
        Rect sum = rect(report.x + 24.f, gap_top, report.w - 48.f, gap_h);
        draw_round_rect_ex(ctx, sum, g_theme.radius_md, rgba(255, 255, 255, 3), g_theme.line, 1.f);
        float cx3 = sum.x + 24.f;
        struct { const char *k; const char *v; Color tone; } cells[] = {
            { "STEPS SAVED", "18", g_theme.accent },
            { "LONGEST WAIT", "2.4 s", g_theme.info },
            { "RETRY GUARDS", "1", g_theme.ok },
            { "EST. RUNTIME", "-0:12", g_theme.text[TEXT_SECONDARY] },
        };
        float cellw = (sum.w - 48.f) / 4.f;
        for (int i = 0; i < 4; i++) {
            draw_text(ctx, FONT_MONO_SM, cells[i].k, cx3 + cellw * i, sum.y + gap_h * 0.5f - 16.f,
                      g_theme.text[TEXT_FAINT]);
            draw_text(ctx, FONT_BODY_MED, cells[i].v, cx3 + cellw * i, sum.y + gap_h * 0.5f + 2.f,
                      cells[i].tone);
        }
    }

    Rect note = rect(report.x + 24.f, rect_bottom(report) - 48.f, report.w - 48.f, 32.f);
    draw_round_rect(ctx, note, g_theme.radius_sm, rgba(255, 255, 255, 3));
    draw_icon(ctx, ICON_SHIELD, rect(note.x + 10.f, note.y + 8.f, 15.f, 15.f), g_theme.text[TEXT_FAINT], 1.4f);
    draw_text(ctx, FONT_BODY, "Suggestions only touch your recording. Nothing runs until you arm it.",
              note.x + 32.f, note.y + 7.f, g_theme.text[TEXT_SECONDARY]);
}

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------

static void setting_row(DrawCtx *ctx, Rect r, const char *label, const char *hint, bool *value) {
    draw_text(ctx, FONT_BODY_MED, label, r.x, r.y + 2.f, g_theme.text[TEXT_PRIMARY]);
    draw_text(ctx, FONT_BODY, hint, r.x, r.y + 21.f, g_theme.text[TEXT_FAINT]);
    Rect tg = rect(rect_right(r) - 38.f, r.y + 6.f, 38.f, 22.f);
    UiCtx c = {0};
    ui_toggle(&c, UI_ID(), ctx, tg, value);
}

static void panel_settings(DrawCtx *ctx, Rect c) {
    float y = c.y;
    UiCtx ui = {0};

    float gap = 18.f;
    float col_w = (c.w - gap) * 0.5f;
    float card_h = clampf(c.h - 150.f, 300.f, 470.f);

    Rect rt = rect(c.x, y, col_w, card_h);
    draw_glass_pane(ctx, rt, g_theme.radius_lg, g_theme.glass, g_theme.glass_edge, g_theme.glass_hi);
    draw_text(ctx, FONT_DISPLAY_SM, "Runtime", rt.x + 22.f, rt.y + 18.f, g_theme.text[TEXT_PRIMARY]);
    // Rows are spread through the card instead of stacking at the top and
    // leaving a hole underneath.
    float rows_top = rt.y + 60.f;
    float rows_bottom = rect_bottom(rt) - 84.f;
    float step = clampf((rows_bottom - rows_top) / 3.f, 58.f, 82.f);
    float ry = rows_top;
    setting_row(ctx, rect(rt.x + 22.f, ry, rt.w - 44.f, 44.f), "Overlay while armed",
                "Small status strip over the game window", &g_app.setting_overlay);
    ry += step;
    setting_row(ctx, rect(rt.x + 22.f, ry, rt.w - 44.f, 44.f), "Pause when window loses focus",
                "Stops input the moment you alt-tab", &g_app.setting_pause_on_focus);
    ry += step;
    setting_row(ctx, rect(rt.x + 22.f, ry, rt.w - 44.f, 44.f), "Notification sound",
                "Chime on arm, pause and completion", &g_app.setting_sound);
    ry = rect_bottom(rt) - 62.f;
    draw_text(ctx, FONT_BODY, "Playback speed", rt.x + 22.f, ry, g_theme.text[TEXT_SECONDARY]);
    char buf[16];
    snprintf(buf, sizeof(buf), "%.2fx", g_app.setting_speed);
    draw_text_right(ctx, FONT_MONO_MED, buf, rect_right(rt) - 22.f, ry, g_theme.accent);
    Rect slider = rect(rt.x + 22.f, ry + 26.f, rt.w - 44.f, 18.f);
    ui_slider(&ui, UI_ID(), ctx, slider, &g_app.setting_speed, 0.5f, 2.f);

    Rect be = rect(c.x + col_w + gap, y, col_w, card_h);
    draw_glass_pane(ctx, be, g_theme.radius_lg, g_theme.glass, g_theme.glass_edge, g_theme.glass_hi);
    draw_text(ctx, FONT_DISPLAY_SM, "Input backend", be.x + 22.f, be.y + 18.f, g_theme.text[TEXT_PRIMARY]);
    static const char *const backends[] = { "Native SendInput", "AutoHotkey" };
    Rect seg = rect(be.x + 22.f, be.y + 52.f, be.w - 44.f, 36.f);
    int sel = g_app.setting_ahk_backend ? 1 : 0;
    if (ui_segmented(&ui, UI_ID(), ctx, seg, backends, 2, &sel)) {
        g_app.setting_ahk_backend = sel == 1;
    }
    draw_text_wrapped(ctx, FONT_BODY,
                      g_app.setting_ahk_backend
                          ? "Royal writes a plain .ahk script for the selected macro. You can read, edit and run it yourself."
                          : "Royal sends input directly through the documented Windows SendInput path. Nothing else to install.",
                      rect(be.x + 22.f, be.y + 104.f, be.w - 44.f, 70.f), g_theme.text[TEXT_SECONDARY], 4.f);
    Rect code = rect(be.x + 22.f, rect_bottom(be) - 82.f, be.w - 44.f, 64.f);
    draw_round_rect_ex(ctx, code, g_theme.radius_sm, rgba(0, 0, 0, 90), g_theme.line, 1.f);
    draw_text(ctx, FONT_MONO_SM, "SCRIPT PREVIEW", code.x + 12.f, code.y + 10.f, g_theme.text[TEXT_FAINT]);
    draw_text(ctx, FONT_MONO, "F6::Send \"{LButton}\"", code.x + 12.f, code.y + 30.f, g_theme.text[TEXT_SECONDARY]);

    y += card_h + gap;

    float remain = rect_bottom(c) - y;
    if (remain >= 96.f) {
        Rect diag = rect(c.x, y, c.w, fminf(remain, 126.f));
        draw_glass_pane(ctx, diag, g_theme.radius_lg, g_theme.glass, g_theme.glass_edge, g_theme.glass_hi);
        const char *labels[] = { "Build", "Renderer", "Input", "DPI" };
        char dpi[16];
        snprintf(dpi, sizeof(dpi), "%.0f%%", g_app.dpi * 100.f);
        const char *values[] = { g_app.build_id, "Software DIB", g_app.setting_ahk_backend ? "AutoHotkey" : "SendInput", dpi };
        float colw = (diag.w - 200.f) / 4.f;
        for (int i = 0; i < 4; i++) {
            float cx2 = diag.x + 24.f + colw * i;
            draw_text(ctx, FONT_MONO_SM, labels[i], cx2, diag.y + 34.f, g_theme.text[TEXT_FAINT]);
            draw_text_ellipsis(ctx, FONT_BODY_MED, values[i], cx2, diag.y + 56.f, colw - 16.f,
                               g_theme.text[TEXT_PRIMARY]);
        }

        // Update state, right-hand side of the same card.
        float ux = rect_right(diag) - 176.f;
        bool unmanaged = g_updater.installed && !g_updater.running_managed;
        Color utone = unmanaged ? g_theme.text[TEXT_SECONDARY]
                    : (g_updater.state == UPDATE_READY ? g_theme.accent
                    : (g_updater.state == UPDATE_FAILED ? g_theme.danger : g_theme.text[TEXT_MUTED]));
        draw_text(ctx, FONT_MONO_SM, "UPDATES", ux, diag.y + 34.f, g_theme.text[TEXT_FAINT]);
        draw_text_ellipsis(ctx, FONT_BODY_MED, updater_state_label(), ux, diag.y + 56.f, 120.f, utone);
        UiCtx uc = {0};
        Rect ub = rect(rect_right(diag) - 76.f, diag.y + 42.f, 52.f, 30.f);
        if (ui_button(&uc, UI_ID(), ctx, ub, g_updater.state == UPDATE_READY ? "Go" : "Sync",
                      BTN_SECONDARY, g_updater.state == UPDATE_READY ? ICON_PLAY : ICON_DOWNLOAD)) {
            if (g_updater.state == UPDATE_READY) updater_apply_and_relaunch();
            else updater_install_or_check();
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
    float y = c.y;
    float gap = 18.f;
    float left_w = (c.w - gap) * 0.6f;
    float right_w = (c.w - gap) - left_w;

    Rect man = rect(c.x, y, left_w, rect_bottom(c) - y);
    draw_glass_pane(ctx, man, g_theme.radius_lg, g_theme.glass, g_theme.glass_edge, g_theme.glass_hi);
    draw_text_wrapped(ctx, FONT_BODY_LG, help_manual,
                      rect(man.x + 26.f, man.y + 26.f, man.w - 52.f, man.h - 52.f),
                      g_theme.text[TEXT_SECONDARY], 7.f);

    Rect cl = rect(c.x + left_w + gap, y, right_w, rect_bottom(c) - y);
    draw_glass_pane(ctx, cl, g_theme.radius_lg, g_theme.glass, g_theme.glass_edge, g_theme.glass_hi);
    draw_text(ctx, FONT_DISPLAY_SM, "Changelog", cl.x + 22.f, cl.y + 18.f, g_theme.text[TEXT_PRIMARY]);

    // Version entries with a gold marker on the current one.
    struct { const char *ver; const char *note; bool current; } rels[] = {
        { "0.2.0", "Gold and glass reskin: new palette, ambient light, top navigation, charts.", true },
        { "0.1.0", "Foundation: native window, design system, navigation, recorder shell.", false },
        { "Next",  "Real capture backend, step editor and AHK export.", false },
    };
    float ry = cl.y + 58.f;
    for (int i = 0; i < 3; i++) {
        draw_circle(ctx, cl.x + 28.f, ry + 6.f, 3.5f, rels[i].current ? g_theme.accent : g_theme.text[TEXT_FAINT]);
        draw_text(ctx, FONT_MONO_MED, rels[i].ver, cl.x + 42.f, ry, rels[i].current ? g_theme.accent : g_theme.text[TEXT_MUTED]);
        float h = draw_text_wrapped(ctx, FONT_BODY, rels[i].note,
                                    rect(cl.x + 42.f, ry + 22.f, cl.w - 66.f, 96.f),
                                    g_theme.text[TEXT_SECONDARY], 3.f);
        ry = h + 26.f;
        if (ry > rect_bottom(cl) - 40.f) break;
    }
}

static void panel_about(DrawCtx *ctx, Rect c) {
    Rect card = rect(c.x, c.y, c.w, rect_bottom(c) - c.y);
    draw_glass_pane(ctx, card, g_theme.radius_xl, g_theme.glass, g_theme.glass_edge, g_theme.glass_hi);
    draw_push_clip(ctx, rect_inset(card, 1.f));

    // Decorative light field on the right of the card — rings, not artwork.
    {
        float ccx = rect_right(card) - card.w * 0.20f;
        float ccy = card.y + card.h * 0.52f;
        draw_bloom(ctx, ccx, ccy, card.w * 0.22f, card.h * 0.42f, color_a(g_theme.accent, 16));
        for (int i = 0; i < 4; i++) {
            float rr = 46.f + i * 38.f;
            draw_arc_ring(ctx, ccx, ccy, rr, 1.3f, -100.f, 96.f + i * 28.f,
                          color_a(g_theme.accent, (u8)(60 - i * 13)));
        }
        draw_push_clip(ctx, card);
        draw_text(ctx, FONT_DISPLAY_XL, "ROYAL", ccx - 88.f, card.y + card.h - 92.f,
                  color_a(g_theme.accent, 15));
        draw_pop_clip(ctx);
    }

    Rect mark = rect(card.x + 40.f, card.y + 34.f, 34.f, 34.f);
    draw_logo_mark_public(ctx, mark, g_app.time);

    draw_text(ctx, FONT_DISPLAY_XL, "Royal", card.x + 88.f, card.y + 28.f, g_theme.text[TEXT_PRIMARY]);
    draw_text(ctx, FONT_MONO_SM, "MACRO SUITE FOR RECORDED LOOPS", card.x + 90.f, card.y + 84.f, g_theme.accent);

    float col1 = card.x + 42.f;
    float col2 = card.x + fminf(card.w * 0.5f, 430.f);
    struct { const char *k; const char *v; } specs[] = {
        { "Version", g_app.build_id },
        { "License", "MIT (code) · SIL OFL (fonts)" },
        { "Renderer", "Royal software renderer" },
        { "Fonts", "Syne · Manrope · Geist Mono" },
    };
    for (int i = 0; i < 4; i++) {
        float sx = (i % 2 == 0) ? col1 : col2;
        float sy = card.y + 130.f + (i / 2) * 28.f;
        draw_text(ctx, FONT_BODY, specs[i].k, sx, sy, g_theme.text[TEXT_FAINT]);
        draw_text(ctx, FONT_BODY_MED, specs[i].v, sx + 92.f, sy, g_theme.text[TEXT_SECONDARY]);
    }

    Rect disc = rect(card.x + 40.f, card.y + 210.f, fminf(card.w * 0.56f, 620.f), 132.f);
    draw_round_rect_ex(ctx, disc, g_theme.radius_md, rgba(255, 255, 255, 3), g_theme.line, 1.f);
    draw_icon(ctx, ICON_SHIELD, rect(disc.x + 20.f, disc.y + 20.f, 18.f, 18.f), g_theme.text[TEXT_FAINT], 1.4f);
    draw_text_wrapped(ctx, FONT_BODY,
                      "Royal replays input you recorded yourself. It is not a bot, it does not read or modify game memory, "
                      "and it does not try to avoid detection by any game. Automating gameplay in Roblox or any other game "
                      "may violate that game's terms and can get your account banned. Use it only where you are allowed to.",
                      rect(disc.x + 20.f, disc.y + 48.f, disc.w - 40.f, disc.h - 64.f),
                      g_theme.text[TEXT_SECONDARY], 4.f);

    // Update state lives here rather than in Settings: it is a fact about this
    // build, and the first thing to check when something looks wrong.
    float uy = card.y + 372.f;
    float uw = fminf(card.w * 0.62f, 700.f);
    if (uy + 150.f < rect_bottom(card)) {
        Rect up = rect(card.x + 40.f, uy, uw, 138.f);
        draw_round_rect_ex(ctx, up, g_theme.radius_md, rgba(255, 255, 255, 3), g_theme.line, 1.f);

        draw_text(ctx, FONT_MONO_SM, "UPDATES", up.x + 20.f, up.y + 16.f, g_theme.text[TEXT_FAINT]);

        bool unm = g_updater.installed && !g_updater.running_managed;
        Color st = unm ? g_theme.text[TEXT_SECONDARY]
                 : (g_updater.state == UPDATE_FAILED ? g_theme.danger
                 : (g_updater.state == UPDATE_READY ? g_theme.accent
                 : (g_updater.state == UPDATE_UP_TO_DATE ? g_theme.ok : g_theme.text[TEXT_SECONDARY])));
        draw_text(ctx, FONT_BODY_MED, updater_state_label(), up.x + 20.f, up.y + 34.f, st);

        char detail[200];
        if (unm) {
            // Interval is meaningless here: this copy does not check at all.
            snprintf(detail, sizeof(detail), "%s", g_updater.status);
        } else if (g_updater.last_result[0] && g_updater.state != UPDATE_READY &&
                   g_updater.state != UPDATE_CHECKING) {
            // A quirk worth stating plainly: an update that fails after the
            // window closes leaves no trace the user can see, so report the
            // previous attempt's outcome instead of only the current status.
            snprintf(detail, sizeof(detail), "%s", g_updater.last_result);
        } else if (g_updater.installed) {
            snprintf(detail, sizeof(detail), "%s  ·  checks every %dh",
                     g_updater.status, g_updater.interval_hours);
        } else {
            snprintf(detail, sizeof(detail), "%s",
                     g_updater.status[0] ? g_updater.status
                                         : "Off. Turn on to install updates automatically.");
        }
        draw_text_ellipsis(ctx, FONT_BODY, detail, up.x + 20.f, up.y + 56.f, up.w - 210.f,
                           g_theme.text[TEXT_MUTED]);

        UiCtx uc = {0};

        // Master switch: this is the "enable autoupdater" control.
        bool on = g_updater.installed && g_updater.auto_apply;
        Rect tg = rect(rect_right(up) - 66.f, up.y + 30.f, 40.f, 22.f);
        bool tw = on;
        if (ui_toggle(&uc, UI_ID(), ctx, tg, &tw) && tw != on) {
            if (tw) {
                // Turning it on registers the managed copy and starts checking.
                if (!g_updater.installed) updater_install_or_check();
                updater_set_auto_apply(true);
                app_toast("Auto-update on. Royal will keep itself current.", g_theme.ok);
            } else {
                updater_set_auto_apply(false);
                app_toast("Auto-update off. Royal will only update when you ask.", g_theme.text[TEXT_SECONDARY]);
            }
        }
        draw_text(ctx, FONT_BODY, "Auto-update", rect_right(up) - 80.f - 92.f, up.y + 33.f,
                  g_theme.text[TEXT_SECONDARY]);

        // Secondary action: manual check / install / restart now.
        Rect btn = rect(up.x + 20.f, rect_bottom(up) - 46.f, 150.f, 32.f);
        bool unmanaged = g_updater.installed && !g_updater.running_managed;
        const char *label = "Install for updates";
        ButtonStyle style = BTN_SECONDARY;
        IconId icon = ICON_DOWNLOAD;
        if (unmanaged)                            { label = "Move to update folder"; icon = ICON_PLAY; style = BTN_PRIMARY; }
        else if (g_updater.state == UPDATE_READY) { label = "Restart now"; icon = ICON_PLAY; style = BTN_PRIMARY; }
        else if (g_updater.state == UPDATE_CHECKING || g_updater.state == UPDATE_DOWNLOADING)
                                                 { label = "Checking…"; style = BTN_GHOST; }
        else if (g_updater.installed)             { label = "Check for updates"; }
        bool busy = g_updater.state == UPDATE_CHECKING || g_updater.state == UPDATE_DOWNLOADING;
        if (ui_button(&uc, UI_ID(), ctx, btn, label, style, icon) && !busy) {
            if (g_updater.state == UPDATE_READY && !unmanaged) updater_apply_and_relaunch();
            else updater_install_or_check();
        }

        // In the unmanaged case the button already says what to do and the line
        // above explains why, so a further sentence next to it is just noise.
        if (g_updater.installed && !unmanaged) {
            const char *hint = g_updater.auto_apply
                ? "Updates install themselves when you close Royal."
                : "Royal will notify you, but will not restart on its own.";
            draw_text_ellipsis(ctx, FONT_BODY, hint,
                               up.x + 186.f, rect_bottom(up) - 36.f, up.w - 386.f,
                               g_theme.text[TEXT_FAINT]);
        }
    }

    draw_pop_clip(ctx);
}

void panels_draw(DrawCtx *ctx, Rect content, ViewId view, u8 alpha) {
    (void)alpha;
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
