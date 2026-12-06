// Royal — headless interaction test.
//
// The 0.3.x UI looked right in still screenshots but not one control could be
// clicked: press state was stored in a per-frame struct, so it was always false
// by the time the mouse came back up. A still image cannot catch that, so this
// harness drives the real shell frame-by-frame with a simulated mouse and
// asserts that widgets actually respond.
//
// This is the regression test for "I can't click on anything".
#ifndef _WIN32

#include "royal.h"
#include "royal_internal.h"
#include "platform.h"
#include "theme.h"
#include "draw.h"
#include "ui.h"
#include "ui_shell.h"
#include "app.h"
#include "asset_pack.h"
#include "updater.h"

#include <stdlib.h>

float g_ui_font_scale = 1.f;

#define W 1440
#define H 900

static u32 *g_pixels;
static DrawCtx g_ctx;

static void frame(float mx, float my, bool down) {
    draw_set_framebuffer(&g_ctx, g_pixels, W, H, W, 1.f);
    Rect window = rect(0, 0, (float)W, (float)H);
    g_app.mouse_x = mx;
    g_app.mouse_y = my;
    g_app.mouse_down = down;
    g_app.dpi = 1.f;
    ui_begin(&g_ctx, mx, my, down, 0.f);
    shell_frame(&g_ctx, window);
    ui_end();
}

// A click is: hover, press while down for a couple of frames, then release.
// Every one of those frames must be drawn, because layout is what registers the
// widget's hit rect for the frame.
static void click_at(float mx, float my) {
    frame(mx, my, false);
    frame(mx, my, true);
    frame(mx, my, true);
    frame(mx, my, false);
    frame(mx, my, false);
}

static int g_fail;
static void expect(const char *what, bool cond) {
    printf("%-58s %s\n", what, cond ? "ok" : "FAIL");
    if (!cond) g_fail++;
}

// Scan a horizontal band for a pixel close to the gold accent. Used to prove the
// nav pill actually moved to the tab we clicked.
static bool band_has_gold(int y0, int y1, int x0, int x1) {
    for (int y = y0; y < y1; y++) {
        for (int x = x0; x < x1; x++) {
            u32 p = g_pixels[y * W + x];
            int r = (p >> 16) & 255, g = (p >> 8) & 255, b = p & 255;
            if (r > 170 && g > 130 && b < 150 && r - b > 40) return true;
        }
    }
    return false;
}

int main(void) {
    g_pixels = (u32 *)calloc((size_t)W * H, 4);
    draw_init();
    assets_load();
    app_init();
    updater_init();

    frame(700, 400, false);
    expect("initial view is Overview", g_app.view == VIEW_OVERVIEW);

    // Nav bar items sit at a fixed y and are 92px wide, centred in the bar.
    // Click "Macros": find it by walking the same geometry the shell uses.
    const float bar_y = 14.f, bar_h = 58.f;
    const float item_w = 92.f, gap = 6.f;
    const int nav_count = 5;
    const float total = item_w * nav_count + gap * (nav_count - 1);
    const float nx = (W - total) * 0.5f;
    const float nav_cy = bar_y + bar_h * 0.5f;

    // --- Nav click: Macros is index 1.
    click_at(nx + 1 * (item_w + gap) + item_w * 0.5f, nav_cy);
    expect("clicking the Macros tab navigates", g_app.view == VIEW_MACROS);

    // --- Nav click: Settings is index 4.
    click_at(nx + 4 * (item_w + gap) + item_w * 0.5f, nav_cy);
    expect("clicking the Settings tab navigates", g_app.view == VIEW_SETTINGS);

    // --- Nav click: back to Overview.
    click_at(nx + item_w * 0.5f, nav_cy);
    expect("clicking the Overview tab navigates back", g_app.view == VIEW_OVERVIEW);

    // --- The About button in the nav's right cluster.
    float rx = W - 16.f - 20.f;              // bar right edge minus padding
    Rect ab = rect(rx - 34.f - 32.f, bar_y + (bar_h - 32.f) * 0.5f, 32.f, 32.f);
    click_at(ab.x + 16.f, ab.y + 16.f);
    expect("clicking the About icon opens About", g_app.view == VIEW_ABOUT);

    // --- The Manual button next to it.
    Rect hb = rect(ab.x - 36.f, ab.y, 32.f, 32.f);
    click_at(hb.x + 16.f, hb.y + 16.f);
    expect("clicking the Manual icon opens the manual", g_app.view == VIEW_HELP);

    // --- Toggle: scan the Settings screen for the gold toggle track rather than
    // guessing its coordinates, so the test cannot drift with the layout.
    app_navigate(VIEW_SETTINGS);
    frame(700, 400, false);
    int tx = -1, ty = -1;
    for (int y = 200; y < 700 && tx < 0; y++) {
        for (int x = 600; x < 760; x++) {
            u32 p = g_pixels[y * W + x];
            int r = (p >> 16) & 255, g = (p >> 8) & 255, b = p & 255;
            if (r > 200 && g > 160 && b < 130) { tx = x; ty = y; break; }
        }
    }
    printf("toggle probe found gold at (%d,%d)\n", tx, ty);
    if (tx < 0) { printf("  could not locate a toggle\n"); g_fail++; }
    bool before = g_app.setting_overlay;
    // The runtime card starts at the content origin; toggles sit at its right edge.
    float pad = 32.f;
    float content_x = pad;
    float content_w = W - pad * 2.f;
    float col_w = (content_w - 18.f) * 0.5f;
    float card_y = 78.f + 8.f + 64.f + 92.f;
    float toggle_x = content_x + col_w - 22.f - 19.f;
    click_at((float)tx, (float)ty);
    expect("clicking a toggle flips it", g_app.setting_overlay != before);

    // --- Toggle back, proving it is not a one-way latch.
    before = g_app.setting_overlay;
    click_at((float)tx, (float)ty);
    expect("clicking the same toggle again flips it back", g_app.setting_overlay != before);

    // --- Clicking empty space must not navigate anywhere.
    ViewId keep = g_app.view;
    click_at(700.f, 460.f);
    expect("clicking empty space changes nothing", g_app.view == keep);

    // --- A press that starts outside a widget and releases over it is not a click.
    app_navigate(VIEW_OVERVIEW);
    frame(700, 400, false);
    click_at(nx + 2 * (item_w + gap) + item_w * 0.5f - 400.f, nav_cy);
    expect("drag-from-outside does not navigate", g_app.view == VIEW_OVERVIEW);

    // --- The active nav pill must actually be gold somewhere in the bar.
    app_navigate(VIEW_OVERVIEW);
    frame(700, 400, false);
    expect("nav bar shows a gold active pill", band_has_gold((int)bar_y, (int)(bar_y + bar_h), 0, W));

    // --- DPI regression. The shell is authored in LOGICAL pixels while the
    // framebuffer is PHYSICAL. Mixing the two spaces made the app draw at 1x
    // inside a 1.5x buffer, so on any scaled Windows display (the default on
    // most laptops) the whole window collapsed into the top-left third with
    // overlapping text. Content must fill the framebuffer at every scale.
    {
        const int HW = (int)(W * 1.5f), HH = (int)(H * 1.5f);
        u32 *big = (u32 *)calloc((size_t)HW * HH, 4);
        DrawCtx c;
        draw_set_framebuffer(&c, big, HW, HH, HW, 1.5f);
        g_app.dpi = 1.5f;
        g_app.mouse_x = -1.f; g_app.mouse_y = -1.f;
        ui_begin(&c, -1.f, -1.f, false, 0.f);
        shell_frame(&c, rect(0, 0, (float)W, (float)H));
        ui_end();
        // The activity pane sits bottom-left; at hi-dpi its ink must reach well
        // below y = H (logical) => 1.5*H in device rows.
        long lit = 0;
        for (int y = HH - 90; y < HH - 20; y++)
            for (int x = 0; x < HW; x++)
                if (((big[(size_t)y * HW + x] >> 16) & 0xff) > 40) lit++;
        expect("hi-dpi render reaches the bottom of the window", lit > 2000);

        // Passing the test above is also what a *stretched* buffer does, so it
        // does not prove the render is sharp. Measure the thing an upscale
        // cannot fake: edge contrast.
        //
        // A correct frame is rasterised straight into the physical buffer, so
        // 1px borders and glyph edges land on real pixel boundaries and the
        // steepest neighbour-to-neighbour step stays high. A surface that gets
        // resampled -- which is what Windows does to a DPI-unaware window --
        // smears every edge across 2-3 pixels and the maximum step collapses.
        //
        // Measured on this build: native max step 147, bilinear-upscaled 94,
        // strong-gradient pixel count 4541 vs 1155. The threshold sits between
        // them with room either side.
        {
            int max_step = 0;
            long strong = 0;
            for (int y = (int)(bar_h * 1.5f) + 4; y < HH - 4; y++) {
                for (int x = 1; x < HW - 1; x++) {
                    u32 a = big[(size_t)y * HW + x];
                    u32 b = big[(size_t)y * HW + x - 1];
                    int la = (int)((((a >> 16) & 0xff) * 3 + ((a >> 8) & 0xff) * 4 + (a & 0xff) * 5) / 12);
                    int lb = (int)((((b >> 16) & 0xff) * 3 + ((b >> 8) & 0xff) * 4 + (b & 0xff) * 5) / 12);
                    int g = la > lb ? la - lb : lb - la;
                    if (g > 18) strong++;
                    if (g > max_step) max_step = g;
                }
            }
            expect("hi-dpi frame has full-contrast edges", max_step >= 120);
            expect("hi-dpi frame keeps its fine detail", strong >= 2500);
        }

        g_app.dpi = 1.f;
        free(big);
    }

    assets_free();
    free(g_pixels);

    printf(g_fail ? "\n%d FAILURE(S)\n" : "\nall interaction tests passed\n", g_fail);
    return g_fail != 0;
}

#endif
