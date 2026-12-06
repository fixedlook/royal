// Royal — high-level UI widgets built on draw.h.
#ifndef ROYAL_UI_H
#define ROYAL_UI_H

#include "draw.h"
#include "app.h"

typedef struct {
    bool active;     // e.g. slider drag in progress
    bool pressed;    // press captured from a previous frame (frame-local only)
    bool disabled;
} UiCtx;

// A widget that needs to remember state across frames. Callers get one of these
// per widget and keep it alive for the lifetime of the widget; the UI layer owns
// the interaction state inside it.
typedef struct {
    int id;
    bool pressed;
} UiSlot;

// Returns the persistent slot for `id`, creating it on first use. `id` must be
// stable and unique per widget - use the UI_ID / UI_ID_AT helpers below.
UiSlot *ui_slot(int id);

// Shared press/release tracking. Returns non-NULL on a completed click.
UiSlot *ui_begin_interact(UiCtx *c, int id, Rect r, bool *hovered, bool *held);

// Stable ids. __LINE__ is fine for widgets drawn once per frame in a fixed order;
// use UI_ID_AT(seed) inside loops.
#define UI_ID()                    (__LINE__ * 7 + 1)
#define UI_ID_AT(seed)             ((seed) * 7919 + __LINE__)

// A single frame's interaction state, rebuilt once per paint.
typedef struct {
    float mx, my;
    bool mouse_down;
    bool clicked;      // mouse released inside the element
    bool pressed;      // mouse captured by the element
    float wheel;
} UiInput;

extern UiInput g_input;

void ui_begin(DrawCtx *ctx, float mx, float my, bool mouse_down, float wheel);
void ui_end(void);

// Widgets return true on click release.
bool ui_button(UiCtx *c, int id, DrawCtx *ctx, Rect r, const char *label, ButtonStyle style, IconId icon);
bool ui_icon_button(UiCtx *c, int id, DrawCtx *ctx, Rect r, IconId icon, Color tone, const char *tooltip);
bool ui_toggle(UiCtx *c, int id, DrawCtx *ctx, Rect r, bool *value);
bool ui_nav_item(UiCtx *c, int id, DrawCtx *ctx, Rect r, IconId icon, const char *label, bool selected, bool compact);
bool ui_tab(UiCtx *c, int id, DrawCtx *ctx, Rect r, const char *label, bool selected);
bool ui_segmented(UiCtx *c, int id, DrawCtx *ctx, Rect r, const char *const *labels, int count, int *selected);
void ui_slider(UiCtx *c, int id, DrawCtx *ctx, Rect r, float *value, float minv, float maxv);

// Panels.
void ui_panel(DrawCtx *ctx, Rect r, Color fill, Color border, float radius);
void ui_glass(DrawCtx *ctx, Rect r, float radius);
void ui_glass_floater(DrawCtx *ctx, Rect r, float radius);
void ui_section_label(DrawCtx *ctx, const char *text, Rect r);
void ui_divider(DrawCtx *ctx, Rect r);
void ui_badge(DrawCtx *ctx, Rect r, const char *label, Color tone);
void ui_stat_card(UiCtx *c, DrawCtx *ctx, Rect r, const char *label, const char *value,
                  const char *hint, const float *spark, int spark_n, Color accent);
void ui_kbd(DrawCtx *ctx, const char *label, float x, float y, Color tone);

// Tooltip queue — drawn last so it floats over everything.
void ui_tooltip_flush(DrawCtx *ctx);

#endif
