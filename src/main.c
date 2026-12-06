// Royal — entry point.
#include "royal.h"
#include "royal_internal.h"
#include "platform.h"
#include "theme.h"
#include "draw.h"
#include "ui.h"
#include "ui_shell.h"
#include "app.h"

#include <stdlib.h>
#include <time.h>
#if defined(_WIN32)
#include <windows.h>
#endif

float g_ui_font_scale = 1.f;

static void sleep_ms(int ms) {
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    struct timespec ts = { ms / 1000, (long)(ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
#endif
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    draw_init();
    if (!assets_load()) {
        fprintf(stderr, "royal: asset pack missing or invalid\n");
    }
    app_init();

    // The window opens at the same size the first mockups were drawn at.
    PlatformConfig cfg = {
        .title = "Royal",
        .width = 1440,
        .height = 900,
        .dark_titlebar = true,
    };
    Platform *p = platform_create(&cfg);
    if (!p) return 1;

    DrawCtx ctx;
    double last = platform_time(p);
    double fps_timer = last;
    int frames = 0;
    float fps = 0.f;

    while (!platform_should_close(p)) {
        platform_pump(p);
        Event ev;
        while (platform_poll_event(p, &ev)) {
            app_handle_event(&ev);
        }
        double now = platform_time(p);
        float dt = (float)(now - last);
        if (dt > 0.1f) dt = 0.1f;
        last = now;
        app_update(dt);

        Framebuffer fb = platform_begin_frame(p);
        if (fb.pixels) {
            draw_set_framebuffer(&ctx, fb.pixels, fb.width, fb.height, fb.stride, fb.scale);
            Rect window = rect(0, 0, fb.width / fb.scale, fb.height / fb.scale);
            g_app.dpi = fb.scale;
            float wheel = g_app.wheel;
            g_app.wheel = 0.f;
            ui_begin(&ctx, g_app.mouse_x, g_app.mouse_y, g_app.mouse_down, wheel);
            shell_frame(&ctx, window);
            ui_end();
            platform_end_frame(p, NULL);
        }

        frames++;
        if (now - fps_timer >= 1.0) {
            fps = frames / (float)(now - fps_timer);
            frames = 0;
            fps_timer = now;
            (void)fps;
        }
        sleep_ms(12);
    }
    platform_destroy(p);
    assets_free();
    draw_shutdown();
    return 0;
}
