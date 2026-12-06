#include "app.h"
#include "version.h"
#include "theme.h"

App g_app;

void app_init(void) {
    memset(&g_app, 0, sizeof(g_app));
    g_app.view = VIEW_OVERVIEW;
    g_app.view_from = VIEW_OVERVIEW;
    g_app.view_t = 1.f;
    g_app.setting_overlay = true;
    g_app.setting_pause_on_focus = true;
    g_app.setting_ahk_backend = false;
    g_app.setting_sound = true;
    g_app.setting_speed = 1.f;
    g_app.build_id = ROYAL_VERSION;
    g_app.assistant_scan = 0.f;
    g_app.assistant_focus = 0;
}

void app_navigate(ViewId view) {
    if (g_app.view == view) return;
    g_app.view_from = g_app.view;
    g_app.view = view;
    g_app.view_t = 0.f;
}

void app_toast(const char *text, Color tone) {
    g_app.toast_text = text;
    g_app.toast_tone = tone;
    g_app.toast_t = 3.2f;
}

void app_update(float dt) {
    g_app.time += dt;
    g_app.dt = dt;
    if (g_app.view_t < 1.f) {
        g_app.view_t = clampf(g_app.view_t + dt * 5.2f, 0.f, 1.f);
    }
    if (g_app.toast_t > 0.f) g_app.toast_t -= dt;
    if (g_app.recording) {
        g_app.record_elapsed += dt;
        g_app.assistant_scan = clampf(g_app.assistant_scan + dt * 0.35f, 0.f, 1.f);
    }
    if (g_app.engine_running) {
        g_app.uptime_sec += dt;
    }
}

void app_handle_event(const Event *ev) {
    switch (ev->kind) {
    case EV_MOUSE_MOVE:
        g_app.mouse_x = ev->x;
        g_app.mouse_y = ev->y;
        break;
    case EV_MOUSE_DOWN:
        g_app.mouse_down = true;
        break;
    case EV_MOUSE_UP:
        g_app.mouse_down = false;
        break;
    case EV_WHEEL:
        g_app.wheel += ev->scroll;
        break;
    case EV_KEY_DOWN:
        if (ev->key == KEY_ESCAPE) {
            if (g_app.recording) { g_app.recording = false; app_toast("Recording discarded", g_theme.text[TEXT_SECONDARY]); }
        }
        if ((ev->mods & MOD_CTRL) && ev->key >= KEY_1 && ev->key <= KEY_5) {
            ViewId v = (ViewId)(VIEW_OVERVIEW + (ev->key - KEY_1));
            if (v < VIEW_COUNT) app_navigate(v);
        }
        break;
    default:
        break;
    }
}
