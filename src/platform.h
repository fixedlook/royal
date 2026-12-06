// Royal — platform abstraction.
// The UI never calls the OS directly; it draws into a pixel buffer and queues
// events. win32.c implements this interface on Windows. Add another backend
// (e.g. Cocoa/X11) without touching a single panel.
#ifndef ROYAL_PLATFORM_H
#define ROYAL_PLATFORM_H

#include "royal.h"

typedef struct {
    int width;      // drawable size in pixels (already DPI-scaled)
    int height;
    float scale;    // dpi / 96
    u32 *pixels;    // BGRA, top-down, premultiplied alpha NOT expected
    int stride;     // in pixels
} Framebuffer;

typedef enum {
    EV_MOUSE_MOVE,
    EV_MOUSE_DOWN,
    EV_MOUSE_UP,
    EV_MOUSE_LEAVE,
    EV_WHEEL,
    EV_KEY_DOWN,
    EV_KEY_UP,
    EV_CHAR,
    EV_RESIZE,
    EV_FOCUS,
    EV_BLUR,
    EV_CLOSE,
} EventKind;

typedef enum {
    MOUSE_LEFT = 1,
    MOUSE_RIGHT = 2,
    MOUSE_MIDDLE = 4,
} MouseButton;

typedef enum {
    KEY_NONE = 0,
    KEY_ESCAPE, KEY_TAB, KEY_ENTER, KEY_BACKSPACE, KEY_DELETE,
    KEY_SPACE, KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN,
    KEY_HOME, KEY_END, KEY_PAGEUP, KEY_PAGEDOWN,
    KEY_F1, KEY_F2, KEY_F3, KEY_F4, KEY_F5, KEY_F6, KEY_F7, KEY_F8,
    KEY_F9, KEY_F10, KEY_F11, KEY_F12,
    KEY_A, KEY_B, KEY_C, KEY_D, KEY_E, KEY_F, KEY_G, KEY_H, KEY_I,
    KEY_J, KEY_K, KEY_L, KEY_M, KEY_N, KEY_O, KEY_P, KEY_Q, KEY_R,
    KEY_S, KEY_T, KEY_U, KEY_V, KEY_W, KEY_X, KEY_Y, KEY_Z,
    KEY_0, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9,
} KeyCode;

#define MOD_CTRL  1
#define MOD_SHIFT 2
#define MOD_ALT   4

typedef struct {
    EventKind kind;
    float x, y;          // client coords, in logical units (pixels / scale)
    float scroll;        // wheel delta in notches
    int button;          // MOUSE_*
    KeyCode key;
    u32 character;       // for EV_CHAR (unicode codepoint)
    u32 mods;            // MOD_*
} Event;

typedef struct Platform Platform;

typedef struct {
    const char *title;
    int width;      // logical size at 100% dpi
    int height;
    bool dark_titlebar;
} PlatformConfig;

// Implemented by the backend:
Platform *platform_create(const PlatformConfig *cfg);
void      platform_destroy(Platform *p);
bool      platform_poll_event(Platform *p, Event *ev);  // false when queue empty
void      platform_pump(Platform *p);                    // drain OS messages
Framebuffer platform_begin_frame(Platform *p);           // lock buffer
void      platform_end_frame(Platform *p, const Rect *dirty); // present + unlock
bool      platform_should_close(Platform *p);
double    platform_time(Platform *p);                    // seconds since create
void      platform_request_close(Platform *p);
void      platform_set_title(Platform *p, const char *title);
void      platform_set_cursor(Platform *p, int cursor_id); // 0 arrow, 1 hand, 2 ibeam, 3 resize-h
float     platform_scale(Platform *p);
void      platform_wake_after(Platform *p, int ms);      // schedule EV via timer
u64       platform_window_handle(Platform *p);           // HWND on Windows

#endif
