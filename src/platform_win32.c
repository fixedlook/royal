// Royal — Windows backend: a plain Win32 window with a DIB-backed framebuffer.
// No frameworks, no runtime installs. Handles per-monitor DPI, dark title bar,
// min-size constraints and a small event queue shared with the UI layer.
#ifdef _WIN32

#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>

// Our modifier flags collide with imm.h names on MinGW.
#undef MOD_ALT
#undef MOD_SHIFT
#undef MOD_CTRL
#include <windowsx.h>
#include <dwmapi.h>

#include "platform.h"

#pragma comment(lib, "dwmapi.lib")

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif

typedef struct {
    Event queue[256];
    int qhead, qtail;
} EventQueue;

struct Platform {
    HWND hwnd;
    HDC  mem_dc;
    HBITMAP dib;
    HGDIOBJ old_bmp;
    u32 *buffer;
    int w, h;             // physical pixels
    float scale;
    bool close;
    LARGE_INTEGER freq, t0;
    EventQueue q;
    HCURSOR cursors[4];
    bool tracking_leave;
    UINT timer_id;
    PlatformConfig cfg;
};

static Platform *g_platform = NULL;

static void push(Platform *p, Event e) {
    int next = (p->q.qtail + 1) % 256;
    if (next == p->q.qhead) return;
    p->q.queue[p->q.qtail] = e;
    p->q.qtail = next;
}

static double now_seconds(Platform *p) {
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return (double)(c.QuadPart - p->t0.QuadPart) / (double)p->freq.QuadPart;
}

static KeyCode map_vk(WPARAM vk) {
    if (vk >= 'A' && vk <= 'Z') return (KeyCode)(KEY_A + (vk - 'A'));
    if (vk >= '0' && vk <= '9') return (KeyCode)(KEY_0 + (vk - '0'));
    switch (vk) {
    case VK_ESCAPE: return KEY_ESCAPE;
    case VK_TAB: return KEY_TAB;
    case VK_RETURN: return KEY_ENTER;
    case VK_BACK: return KEY_BACKSPACE;
    case VK_DELETE: return KEY_DELETE;
    case VK_SPACE: return KEY_SPACE;
    case VK_LEFT: return KEY_LEFT;
    case VK_RIGHT: return KEY_RIGHT;
    case VK_UP: return KEY_UP;
    case VK_DOWN: return KEY_DOWN;
    case VK_HOME: return KEY_HOME;
    case VK_END: return KEY_END;
    case VK_PRIOR: return KEY_PAGEUP;
    case VK_NEXT: return KEY_PAGEDOWN;
    case VK_F1: return KEY_F1;
    case VK_F2: return KEY_F2;
    case VK_F3: return KEY_F3;
    case VK_F4: return KEY_F4;
    case VK_F5: return KEY_F5;
    case VK_F6: return KEY_F6;
    case VK_F7: return KEY_F7;
    case VK_F8: return KEY_F8;
    case VK_F9: return KEY_F9;
    case VK_F10: return KEY_F10;
    case VK_F11: return KEY_F11;
    case VK_F12: return KEY_F12;
    default: return KEY_NONE;
    }
}

static u32 current_mods(void) {
    u32 m = 0;
    if (GetKeyState(VK_CONTROL) & 0x8000) m |= MOD_CTRL;
    if (GetKeyState(VK_SHIFT) & 0x8000) m |= MOD_SHIFT;
    if (GetKeyState(VK_MENU) & 0x8000) m |= MOD_ALT;
    return m;
}

static void resize_buffers(Platform *p, int w, int h) {
    if (w == p->w && h == p->h && p->buffer) return;
    if (p->dib) {
        SelectObject(p->mem_dc, p->old_bmp);
        DeleteObject(p->dib);
        p->dib = NULL;
    }
    if (!p->mem_dc) p->mem_dc = CreateCompatibleDC(NULL);
    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h; // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void *bits = NULL;
    p->dib = CreateDIBSection(p->mem_dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    p->old_bmp = SelectObject(p->mem_dc, p->dib);
    p->buffer = (u32 *)bits;
    p->w = w;
    p->h = h;
}

static LRESULT CALLBACK wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    Platform *p = g_platform;
    if (!p) return DefWindowProcW(hwnd, msg, wp, lp);
    Event e;
    memset(&e, 0, sizeof(e));
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        if (p->mem_dc) BitBlt(dc, 0, 0, p->w, p->h, p->mem_dc, 0, 0, SRCCOPY);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED) {
            resize_buffers(p, LOWORD(lp), HIWORD(lp));
            e.kind = EV_RESIZE;
            push(p, e);
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    case WM_DPICHANGED: {
        p->scale = (float)HIWORD(wp) / 96.f;
        RECT *r = (RECT *)lp;
        // The suggested rect is in the NEW monitor's physical pixels. Take it,
        // then size the buffer explicitly: relying on the resulting WM_SIZE to
        // arrive before the next paint leaves one frame drawn at the old scale,
        // which reads as a flash of blur right after dragging to another display.
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        RECT cr;
        GetClientRect(hwnd, &cr);
        resize_buffers(p, cr.right - cr.left, cr.bottom - cr.top);
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    case WM_MOUSEMOVE: {
        e.kind = EV_MOUSE_MOVE;
        e.x = (float)GET_X_LPARAM(lp) / p->scale;
        e.y = (float)GET_Y_LPARAM(lp) / p->scale;
        push(p, e);
        if (!p->tracking_leave) {
            TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
            p->tracking_leave = true;
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        p->tracking_leave = false;
        e.kind = EV_MOUSE_LEAVE;
        push(p, e);
        return 0;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
        e.kind = EV_MOUSE_DOWN;
        e.x = (float)GET_X_LPARAM(lp) / p->scale;
        e.y = (float)GET_Y_LPARAM(lp) / p->scale;
        e.button = msg == WM_LBUTTONDOWN ? MOUSE_LEFT : msg == WM_RBUTTONDOWN ? MOUSE_RIGHT : MOUSE_MIDDLE;
        e.mods = current_mods();
        SetCapture(hwnd);
        push(p, e);
        return 0;
    case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP:
        e.kind = EV_MOUSE_UP;
        e.x = (float)GET_X_LPARAM(lp) / p->scale;
        e.y = (float)GET_Y_LPARAM(lp) / p->scale;
        e.button = msg == WM_LBUTTONUP ? MOUSE_LEFT : msg == WM_RBUTTONUP ? MOUSE_RIGHT : MOUSE_MIDDLE;
        ReleaseCapture();
        push(p, e);
        return 0;
    case WM_MOUSEWHEEL:
        e.kind = EV_WHEEL;
        e.scroll = (float)GET_WHEEL_DELTA_WPARAM(wp) / (float)WHEEL_DELTA;
        e.x = (float)GET_X_LPARAM(lp) / p->scale;
        e.y = (float)GET_Y_LPARAM(lp) / p->scale;
        push(p, e);
        return 0;
    case WM_KEYDOWN: case WM_SYSKEYDOWN:
        e.kind = EV_KEY_DOWN;
        e.key = map_vk(wp);
        e.mods = current_mods();
        push(p, e);
        break;
    case WM_KEYUP: case WM_SYSKEYUP:
        e.kind = EV_KEY_UP;
        e.key = map_vk(wp);
        push(p, e);
        break;
    case WM_CHAR:
        e.kind = EV_CHAR;
        e.character = (u32)wp;
        push(p, e);
        return 0;
    case WM_SETFOCUS: e.kind = EV_FOCUS; push(p, e); return 0;
    case WM_KILLFOCUS: e.kind = EV_BLUR; push(p, e); return 0;
    case WM_TIMER:
        e.kind = EV_RESIZE; // generic "wake up and repaint" tick
        push(p, e);
        return 0;
    case WM_CLOSE:
        e.kind = EV_CLOSE;
        push(p, e);
        p->close = true;
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void enable_dark_titlebar(HWND hwnd) {
    // DwmSetWindowAttribute is Windows 10 1809+ for the dark title bar and the
    // corner preference is Windows 11 only. Calling it directly made it a static
    // import, so on older Windows the loader aborts before main() with a missing
    // entry point. Resolve it and keep the default title bar where unsupported.
    typedef HRESULT (WINAPI *DwmSetAttrFn)(HWND, DWORD, LPCVOID, DWORD);
    HMODULE dwm = GetModuleHandleW(L"dwmapi.dll");
    if (!dwm) dwm = LoadLibraryW(L"dwmapi.dll");
    if (!dwm) return;
    DwmSetAttrFn set_attr = (DwmSetAttrFn)GetProcAddress(dwm, "DwmSetWindowAttribute");
    if (!set_attr) return;

    BOOL dark = TRUE;
    set_attr(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    // Rounded corners on Windows 11.
    enum { DWMWA_WINDOW_CORNER_PREFERENCE = 33, DWMWCP_ROUND = 2 };
    int corner = DWMWCP_ROUND;
    set_attr(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
}

// DPI awareness must be set BEFORE any window exists.
//
// Windows latches a process's awareness at the first USER32 call that touches a
// window (RegisterClass/CreateWindow/GetDC). Declaring it afterwards returns
// FALSE and is silently ignored -- and because the return value was not checked,
// the app ran the whole time as DPI-UNAWARE: Windows rendered it into a
// 96-DPI virtual surface and stretched the result to the real display. Every
// glyph, 1px hairline and icon was resampled by DWM, which is precisely the
// "blurry, especially small text, thin borders and icons" report.
static void declare_dpi_awareness(void) {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (!user32) return;

    // Windows 10 1703+. Resolved at runtime so the exe still starts on older
    // Windows instead of failing the loader with "entry point not found".
    typedef BOOL (WINAPI *SetCtxFn)(void *);
    SetCtxFn set_ctx = (SetCtxFn)GetProcAddress(user32, "SetProcessDpiAwarenessContext");
    if (set_ctx && set_ctx((void *)DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) return;

    // Windows 8.1 fallback: per-monitor v1.
    typedef HRESULT (WINAPI *SetAwarenessFn)(int);
    SetAwarenessFn set_aware = (SetAwarenessFn)GetProcAddress(GetModuleHandleW(L"shcore.dll"),
                                                             "SetProcessDpiAwareness");
    if (set_aware) {
        enum { PROCESS_PER_MONITOR_DPI_AWARE = 2 };
        if (set_aware(PROCESS_PER_MONITOR_DPI_AWARE) == 0) return;
    }

    // Vista+ fallback: system DPI aware. Better than unaware: no bitmaps get
    // stretched, only the window size is chosen against the system DPI.
    // Resolved dynamically like the rest so the import table stays free of
    // version-specific entry points.
    typedef BOOL (WINAPI *SetAwareFn)(void);
    SetAwareFn set_legacy = (SetAwareFn)GetProcAddress(user32, "SetProcessDPIAware");
    if (set_legacy) set_legacy();
}

static UINT query_system_dpi(void) {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32) {
        typedef UINT (WINAPI *GetDpiFn)(void);
        GetDpiFn get_dpi = (GetDpiFn)GetProcAddress(user32, "GetDpiForSystem");
        if (get_dpi) return get_dpi();
    }
    HDC sdc = GetDC(NULL);
    UINT dpi = 96;
    if (sdc) { dpi = (UINT)GetDeviceCaps(sdc, LOGPIXELSY); ReleaseDC(NULL, sdc); }
    return dpi ? dpi : 96;
}

Platform *platform_create(const PlatformConfig *cfg) {
    // Nothing may create a window before this line.
    declare_dpi_awareness();

    Platform *p = (Platform *)calloc(1, sizeof(Platform));
    p->cfg = *cfg;
    g_platform = p;
    QueryPerformanceFrequency(&p->freq);
    QueryPerformanceCounter(&p->t0);

    HINSTANCE inst = GetModuleHandleW(NULL);
    HMODULE user32 = GetModuleHandleW(L"user32.dll");

    // AdjustWindowRectExForDpi is Windows 10 1703+. Resolved at runtime for the
    // same reason as the awareness call above; it is not in the static import
    // table so the exe still loads on older Windows.
    typedef BOOL (WINAPI *AdjRectDpiFn)(LPRECT, DWORD, BOOL, DWORD, UINT);
    AdjRectDpiFn p_adj_dpi = NULL;
    if (user32) p_adj_dpi = (AdjRectDpiFn)GetProcAddress(user32, "AdjustWindowRectExForDpi");

    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = wndproc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIconW(inst, L"IDI_APP");
    wc.hbrBackground = CreateSolidBrush(RGB(11, 11, 12));
    wc.lpszClassName = L"RoyalWindow";
    RegisterClassExW(&wc);

    // cfg->width/height are LOGICAL (the layout's own coordinate space) and the
    // window is created in physical pixels, so the request is scaled by the
    // system DPI and clamped to the screen.
    //
    // This only makes sense now that the process is actually DPI-aware: when it
    // was not, Windows already reported a 96-DPI virtual size, so scaling on top
    // of that compounded the error. The two have to be right together -- declared
    // awareness first, then sized against the real DPI.
    UINT dpi = query_system_dpi();
    if (dpi < 96) dpi = 96;
    float dpi_scale = (float)dpi / 96.f;
    if (dpi_scale < 1.f) dpi_scale = 1.f;

    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    int want_w = (int)(cfg->width * dpi_scale + 0.5f);
    int want_h = (int)(cfg->height * dpi_scale + 0.5f);

    RECT wr = { 0, 0, want_w, want_h };
    if (p_adj_dpi) p_adj_dpi(&wr, WS_OVERLAPPEDWINDOW, FALSE, 0, dpi);
    else AdjustWindowRectEx(&wr, WS_OVERLAPPEDWINDOW, FALSE, 0);
    int ww = wr.right - wr.left, wh = wr.bottom - wr.top;

    // Never open larger than the screen: on a 1366x768 laptop a 1440-logical
    // window would hang off the edges. Shrink the *window*, not the layout.
    if (ww > sw) ww = sw;
    if (wh > sh) wh = sh;

    HWND hwnd = CreateWindowExW(0, L"RoyalWindow", L"Royal",
                                WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                (sw - ww) / 2, (sh - wh) / 2, ww, wh,
                                NULL, NULL, inst, NULL);
    p->hwnd = hwnd;
    if (cfg->dark_titlebar) enable_dark_titlebar(hwnd);

    RECT cr;
    GetClientRect(hwnd, &cr);
    // GetDpiForWindow is Windows 10 1607+. Calling it directly put it in the
    // import table, and a missing import makes the loader refuse to start the
    // exe at all -- on older Windows the app would not launch, so no DPI code
    // could ever run. Resolve it at runtime; fall back to the system DPI while
    // the window is still on the primary monitor.
    {
        typedef UINT (WINAPI *GetDpiForWindowFn)(HWND);
        GetDpiForWindowFn get_dpi_for_window =
            (GetDpiForWindowFn)GetProcAddress(user32, "GetDpiForWindow");
        UINT wdpi = get_dpi_for_window ? get_dpi_for_window(hwnd) : dpi;
        if (wdpi == 0) wdpi = dpi;
        p->scale = (float)wdpi / 96.f;
    }
    resize_buffers(p, cr.right - cr.left, cr.bottom - cr.top);

    p->cursors[0] = LoadCursor(NULL, IDC_ARROW);
    p->cursors[1] = LoadCursor(NULL, IDC_HAND);
    p->cursors[2] = LoadCursor(NULL, IDC_IBEAM);
    p->cursors[3] = LoadCursor(NULL, IDC_SIZEWE);

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    return p;
}

void platform_destroy(Platform *p) {
    if (p->timer_id) KillTimer(p->hwnd, p->timer_id);
    if (p->dib) { SelectObject(p->mem_dc, p->old_bmp); DeleteObject(p->dib); }
    if (p->mem_dc) DeleteDC(p->mem_dc);
    g_platform = NULL;
    free(p);
}

void platform_pump(Platform *p) {
    MSG msg;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) p->close = true;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

bool platform_poll_event(Platform *p, Event *ev) {
    if (p->q.qhead == p->q.qtail) return false;
    *ev = p->q.queue[p->q.qhead];
    p->q.qhead = (p->q.qhead + 1) % 256;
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
    RECT cr;
    GetClientRect(p->hwnd, &cr);
    HDC dc = GetDC(p->hwnd);
    BitBlt(dc, 0, 0, p->w, p->h, p->mem_dc, 0, 0, SRCCOPY);
    ReleaseDC(p->hwnd, dc);
}

bool platform_should_close(Platform *p) { return p->close; }
double platform_time(Platform *p) { return now_seconds(p); }
void platform_request_close(Platform *p) { p->close = true; }
void platform_set_title(Platform *p, const char *title) {
    wchar_t wbuf[256];
    MultiByteToWideChar(CP_UTF8, 0, title, -1, wbuf, 256);
    SetWindowTextW(p->hwnd, wbuf);
}
void platform_set_cursor(Platform *p, int id) {
    if (id >= 0 && id < 4) SetCursor(p->cursors[id]);
}
float platform_scale(Platform *p) { return p->scale; }
void platform_wake_after(Platform *p, int ms) {
    if (p->timer_id) KillTimer(p->hwnd, p->timer_id);
    p->timer_id = SetTimer(p->hwnd, 1, (UINT)ms, NULL);
}
u64 platform_window_handle(Platform *p) { return (u64)(uintptr_t)p->hwnd; }

#endif
