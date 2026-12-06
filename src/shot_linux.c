// Royal — headless design harness for Linux CI.
// Renders the real UI into an in-memory framebuffer and writes PNGs so the
// same panels can be reviewed without a Windows machine.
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

#include <stdlib.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../vendors/stb/stb_image_write.h"

float g_ui_font_scale = 1.f;

static void render(int w, int h, float mouse_x, float mouse_y, const char *out_path) {
    u32 *pixels = (u32 *)calloc((size_t)w * h, 4);
    DrawCtx ctx;
    draw_set_framebuffer(&ctx, pixels, w, h, w, 1.f);
    Rect window = rect(0, 0, (float)w, (float)h);
    g_app.mouse_x = mouse_x;
    g_app.mouse_y = mouse_y;
    g_app.dpi = 1.f;
    ui_begin(&ctx, mouse_x, mouse_y, false, 0.f);
    shell_frame(&ctx, window);
    ui_end();
    u8 *rgb = (u8 *)malloc((size_t)w * h * 3);
    for (int i = 0; i < w * h; i++) {
        u32 p = pixels[i];
        rgb[i * 3 + 0] = (u8)((p >> 16) & 255);
        rgb[i * 3 + 1] = (u8)((p >> 8) & 255);
        rgb[i * 3 + 2] = (u8)(p & 255);
    }
    stbi_write_png(out_path, w, h, 3, rgb, w * 3);
    free(rgb);
    free(pixels);
}

int main(int argc, char **argv) {
    const char *outdir = argc > 1 ? argv[1] : "shots";
    char path[512];
    draw_init();
    assets_load();
    app_init();

    struct { ViewId view; const char *name; int w, h; } screens[] = {
        { VIEW_OVERVIEW,  "overview",         1440, 900 },
        { VIEW_MACROS,    "macros",           1440, 900 },
        { VIEW_RECORDER,  "recorder",         1440, 900 },
        { VIEW_ASSISTANT, "assistant",        1440, 900 },
        { VIEW_SETTINGS,  "settings",         1440, 900 },
        { VIEW_HELP,      "help",             1440, 900 },
        { VIEW_ABOUT,     "about",            1440, 900 },
        { VIEW_OVERVIEW,  "overview-compact", 1024, 700 },
        { VIEW_MACROS,    "macros-compact",   1024, 700 },
    };
    int n = (int)(sizeof(screens) / sizeof(screens[0]));
    for (int i = 0; i < n; i++) {
        app_navigate(screens[i].view);
        g_app.view_t = 1.f;
        snprintf(path, sizeof(path), "%s/%s.png", outdir, screens[i].name);
        render(screens[i].w, screens[i].h, 700.f, 400.f, path);
        printf("wrote %s\n", path);
    }
    assets_free();
    return 0;
}

#endif
