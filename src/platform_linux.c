// Royal — Linux backend, used only for headless design review in CI.
// It opens a window through X11 and blits the software framebuffer with XPutImage.
// The shipping target is Windows; this exists so the UI can be screenshotted and
// reviewed without a Windows machine.
#ifndef _WIN32

#include "platform.h"
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/cursorfont.h>
#include <X11/keysym.h>

struct Platform {
    Display *dpy;
    Window win;
    GC gc;
    XImage *img;
    u32 *buffer;
    int w, h;
    float scale;
    double t0;
    bool close;
    Event queue[256];
    int qhead, qtail;
    Cursor cursors[4];
};

static double now_seconds(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static void push(Platform *p, Event e) {
    int next = (p->qtail + 1) % 256;
    if (next == p->qhead) return;
    p->queue[p->qtail] = e;
    p->qtail = next;
}

static KeyCode map_key(KeySym ks) {
    switch (ks) {
    case XK_Escape: return KEY_ESCAPE;
    case XK_Tab: return KEY_TAB;
    case XK_Return: case XK_KP_Enter: return KEY_ENTER;
    case XK_BackSpace: return KEY_BACKSPACE;
    case XK_Delete: return KEY_DELETE;
    case XK_space: return KEY_SPACE;
    case XK_Left: return KEY_LEFT;
    case XK_Right: return KEY_RIGHT;
    case XK_Up: return KEY_UP;
    case XK_Down: return KEY_DOWN;
    case XK_Home: return KEY_HOME;
    case XK_End: return KEY_END;
    case XK_Prior: return KEY_PAGEUP;
    case XK_Next: return KEY_PAGEDOWN;
    default: break;
    }
    if (ks >= XK_a && ks <= XK_z) return (KeyCode)(KEY_A + (ks - XK_a));
    if (ks >= XK_0 && ks <= XK_9) return (KeyCode)(KEY_0 + (ks - XK_0));
    return KEY_NONE;
}

Platform *platform_create(const PlatformConfig *cfg) {
    Platform *p = (Platform *)calloc(1, sizeof(Platform));
    p->dpy = XOpenDisplay(NULL);
    if (!p->dpy) { free(p); return NULL; }
    int screen = DefaultScreen(p->dpy);
    p->scale = 1.f;
    p->w = cfg->width;
    p->h = cfg->height;
    p->win = XCreateSimpleWindow(p->dpy, RootWindow(p->dpy, screen), 0, 0,
                                 (unsigned)p->w, (unsigned)p->h, 0,
                                 BlackPixel(p->dpy, screen), BlackPixel(p->dpy, screen));
    XStoreName(p->dpy, p->win, cfg->title);
    XSelectInput(p->dpy, p->win, ExposureMask | KeyPressMask | KeyReleaseMask |
                 ButtonPressMask | ButtonReleaseMask | PointerMotionMask |
                 StructureNotifyMask | FocusChangeMask);
    XMapWindow(p->dpy, p->win);
    p->gc = XCreateGC(p->dpy, p->win, 0, NULL);
    p->buffer = (u32 *)calloc((size_t)p->w * p->h, 4);
    Visual *vis = DefaultVisual(p->dpy, screen);
    int depth = DefaultDepth(p->dpy, screen);
    p->img = XCreateImage(p->dpy, vis, (unsigned)depth, ZPixmap, 0, (char *)p->buffer,
                          (unsigned)p->w, (unsigned)p->h, 32, p->w * 4);
    p->cursors[0] = XCreateFontCursor(p->dpy, XC_left_ptr);
    p->cursors[1] = XCreateFontCursor(p->dpy, XC_hand2);
    p->cursors[2] = XCreateFontCursor(p->dpy, XC_xterm);
    p->cursors[3] = XCreateFontCursor(p->dpy, XC_sb_h_double_arrow);
    XDefineCursor(p->dpy, p->win, p->cursors[0]);
    p->t0 = now_seconds();
    return p;
}

void platform_destroy(Platform *p) {
    if (!p) return;
    if (p->img) { p->img->data = (char *)p->buffer; XDestroyImage(p->img); }
    else free(p->buffer);
    if (p->gc) XFreeGC(p->dpy, p->gc);
    if (p->win) XDestroyWindow(p->dpy, p->win);
    if (p->dpy) XCloseDisplay(p->dpy);
    free(p);
}

void platform_pump(Platform *p) {
    while (XPending(p->dpy)) {
        XEvent x;
        XNextEvent(p->dpy, &x);
        Event e;
        memset(&e, 0, sizeof(e));
        switch (x.type) {
        case Expose:
            XPutImage(p->dpy, p->win, p->gc, p->img, 0, 0, 0, 0, (unsigned)p->w, (unsigned)p->h);
            break;
        case ConfigureNotify:
            if (x.xconfigure.width != p->w || x.xconfigure.height != p->h) {
                p->w = x.xconfigure.width;
                p->h = x.xconfigure.height;
                p->img->data = NULL;
                XDestroyImage(p->img);
                p->buffer = (u32 *)realloc(p->buffer, (size_t)p->w * p->h * 4);
                p->img = XCreateImage(p->dpy, DefaultVisual(p->dpy, DefaultScreen(p->dpy)),
                                      (unsigned)DefaultDepth(p->dpy, DefaultScreen(p->dpy)),
                                      ZPixmap, 0, (char *)p->buffer, (unsigned)p->w, (unsigned)p->h, 32, p->w * 4);
                e.kind = EV_RESIZE;
                push(p, e);
            }
            break;
        case MotionNotify:
            e.kind = EV_MOUSE_MOVE;
            e.x = (float)x.xmotion.x; e.y = (float)x.xmotion.y;
            push(p, e);
            break;
        case ButtonPress:
            e.kind = EV_MOUSE_DOWN;
            e.x = (float)x.xbutton.x; e.y = (float)x.xbutton.y;
            e.button = x.xbutton.button == Button1 ? MOUSE_LEFT : x.xbutton.button == Button3 ? MOUSE_RIGHT : MOUSE_MIDDLE;
            if (x.xbutton.button == 4 || x.xbutton.button == 5) {
                e.kind = EV_WHEEL;
                e.scroll = x.xbutton.button == 4 ? 1.f : -1.f;
            }
            push(p, e);
            break;
        case ButtonRelease:
            e.kind = EV_MOUSE_UP;
            e.x = (float)x.xbutton.x; e.y = (float)x.xbutton.y;
            e.button = x.xbutton.button == Button1 ? MOUSE_LEFT : x.xbutton.button == Button3 ? MOUSE_RIGHT : MOUSE_MIDDLE;
            push(p, e);
            break;
        case KeyPress: {
            KeySym ks = XLookupKeysym(&x.xkey, 0);
            char buf[8] = {0};
            XLookupString(&x.xkey, buf, sizeof(buf), NULL, NULL);
            e.kind = EV_KEY_DOWN;
            e.key = map_key(ks);
            e.mods = 0;
            if (x.xkey.state & ControlMask) e.mods |= MOD_CTRL;
            if (x.xkey.state & ShiftMask) e.mods |= MOD_SHIFT;
            if (x.xkey.state & Mod1Mask) e.mods |= MOD_ALT;
            push(p, e);
            if (buf[0]) {
                Event ce = {0};
                ce.kind = EV_CHAR;
                unsigned char c0 = (unsigned char)buf[0];
                if (c0 >= 32 && c0 < 127) { ce.character = c0; push(p, ce); }
            }
            break;
        }
        case KeyRelease: {
            if (XEventsQueued(p->dpy, QueuedAfterReading)) {
                XEvent peek;
                XPeekEvent(p->dpy, &peek);
                if (peek.type == KeyPress && peek.xkey.time == x.xkey.time && peek.xkey.keycode == x.xkey.keycode) {
                    XNextEvent(p->dpy, &peek);
                    break;
                }
            }
            KeySym ks = XLookupKeysym(&x.xkey, 0);
            e.kind = EV_KEY_UP;
            e.key = map_key(ks);
            push(p, e);
            break;
        }
        case FocusIn: e.kind = EV_FOCUS; push(p, e); break;
        case FocusOut: e.kind = EV_BLUR; push(p, e); break;
        case ClientMessage: e.kind = EV_CLOSE; push(p, e); break;
        case DestroyNotify: p->close = true; break;
        default: break;
        }
    }
}

bool platform_poll_event(Platform *p, Event *ev) {
    if (p->qhead == p->qtail) return false;
    *ev = p->queue[p->qhead];
    p->qhead = (p->qhead + 1) % 256;
    return true;
}

Framebuffer platform_begin_frame(Platform *p) {
    Framebuffer fb;
    fb.width = p->w;
    fb.height = p->h;
    fb.scale = p->scale;
    fb.pixels = p->buffer;
    fb.stride = p->w;
    return fb;
}

void platform_end_frame(Platform *p, const Rect *dirty) {
    (void)dirty;
    XPutImage(p->dpy, p->win, p->gc, p->img, 0, 0, 0, 0, (unsigned)p->w, (unsigned)p->h);
    XFlush(p->dpy);
}

bool platform_should_close(Platform *p) { return p->close; }
double platform_time(Platform *p) { return now_seconds() - p->t0; }
void platform_request_close(Platform *p) { p->close = true; }
void platform_set_title(Platform *p, const char *title) { XStoreName(p->dpy, p->win, title); }
void platform_set_cursor(Platform *p, int cursor_id) {
    if (cursor_id >= 0 && cursor_id < 4) XDefineCursor(p->dpy, p->win, p->cursors[cursor_id]);
}
float platform_scale(Platform *p) { return p->scale; }
void platform_wake_after(Platform *p, int ms) { (void)p; (void)ms; }
u64 platform_window_handle(Platform *p) { return (u64)p->win; }

#endif
