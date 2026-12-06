// Royal — entry point.
#include "royal.h"
#include "royal_internal.h"
#include "platform.h"
#include "theme.h"
#include "draw.h"
#include "ui.h"
#include "ui_shell.h"
#include "app.h"
#include "bmp.h"
#include "updater.h"
#include "version.h"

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

typedef struct {
    const char *screenshot;   // --screenshot <file.bmp>
    int frames;               // --frames N (default 6 when screenshotting)
    int width, height;        // --size WxH
} Options;

static Options parse_options(int argc, char **argv) {
    Options o = { NULL, 0, 1440, 900 };
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) {
            o.screenshot = argv[++i];
        } else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            o.frames = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--size") == 0 && i + 1 < argc) {
            int w = 0, h = 0;
            if (sscanf(argv[++i], "%dx%d", &w, &h) == 2 && w > 320 && h > 240) {
                o.width = w;
                o.height = h;
            }
        }
    }
    if (o.screenshot && o.frames <= 0) o.frames = 6;
    return o;
}

int main(int argc, char **argv) {
    Options opt = parse_options(argc, argv);
    draw_init();
    updater_init();
    if (!assets_load()) {
        fprintf(stderr, "royal: asset pack missing or invalid\n");
    }
    app_init();

    // The window opens at the same size the first mockups were drawn at.
    PlatformConfig cfg = {
        .title = "Royal",
        .width = opt.width,
        .height = opt.height,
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
            if (opt.screenshot && frames >= opt.frames) {
                // Self-test hook: prove the real renderer produced pixels.
                if (!bmp_write_bgra32(opt.screenshot, fb.pixels, fb.width, fb.height, fb.stride)) {
                    fprintf(stderr, "royal: could not write %s\n", opt.screenshot);
                    platform_destroy(p);
                    assets_free();
                    return 2;
                }
                printf("royal: wrote %s (%dx%d)\n", opt.screenshot, fb.width, fb.height);
                fflush(stdout);
                platform_request_close(p);
            }
        }

        frames++;
        if (now - fps_timer >= 1.0) {
            fps = frames / (float)(now - fps_timer);
            frames = 0;
            fps_timer = now;
            (void)fps;
        }
        updater_tick();
        sleep_ms(12);
    }
    platform_destroy(p);
    updater_apply_on_exit();
    assets_free();
    draw_shutdown();
    return 0;
}
