// Royal — application state shared by every screen.
#ifndef ROYAL_APP_H
#define ROYAL_APP_H

#include "royal.h"
#include "platform.h"

typedef enum {
    VIEW_OVERVIEW = 0,
    VIEW_MACROS,
    VIEW_RECORDER,
    VIEW_ASSISTANT,
    VIEW_SETTINGS,
    VIEW_HELP,
    VIEW_ABOUT,
    VIEW_COUNT,
} ViewId;

typedef enum {
    MACRO_KIND_SIMULATOR = 0,
    MACRO_KIND_TOWER_DEFENSE,
    MACRO_KIND_RAID,
    MACRO_KIND_OTHER,
} MacroKind;

typedef struct {
    const char *name;
    MacroKind kind;
    int steps;
    float length_sec;
    const char *hotkey;
    const char *updated;
    bool enabled;
} Macro;

typedef struct {
    const char *label;
    const char *value;
    const char *hint;
} StatCard;

typedef struct {
    ViewId view;
    ViewId view_from;      // for the slide transition
    float view_t;          // 0..1 transition progress
    float time;            // seconds since start
    float dt;
    float dpi;

    // Interaction.
    float mouse_x, mouse_y;
    bool mouse_down;
    float wheel;

    // Sidebar collapse (for narrow windows).
    bool sidebar_compact;

    // Recorder stub state.
    bool recording;
    float record_elapsed;
    int record_steps;

    // Runtime engine state (stub for now).
    bool engine_running;
    int runs_today;
    float uptime_sec;
    const char *active_macro;

    // Assistant panel.
    int assistant_focus; // index of selected macro
    float assistant_scan; // 0..1 fake scan progress for the placeholder

    // Settings toggles (placeholders, persisted next iteration).
    bool setting_overlay;
    bool setting_pause_on_focus;
    bool setting_ahk_backend;
    bool setting_sound;
    float setting_speed;
    int settings_tab;

    // Toast.
    const char *toast_text;
    float toast_t;
    Color toast_tone;

    const char *build_id;
} App;

extern App g_app;

void app_init(void);
void app_update(float dt);
void app_handle_event(const Event *ev);
void app_navigate(ViewId view);
void app_toast(const char *text, Color tone);

#endif
