// Royal — shared primitives.
#ifndef ROYAL_H
#define ROYAL_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <math.h>
#include <string.h>
#include <stdio.h>

typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int32_t  i32;
typedef int64_t  i64;

#ifndef ROYAL_PI
#define ROYAL_PI 3.14159265358979323846f
#endif

static inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline float mixf(float a, float b, float t) { return a + (b - a) * t; }
static inline float smoothf(float t) { t = clampf(t, 0.f, 1.f); return t * t * (3.f - 2.f * t); }
static inline float approach(float cur, float target, float rate) { return cur + (target - cur) * rate; }
static inline int   imin(int a, int b) { return a < b ? a : b; }
static inline int   imax(int a, int b) { return a > b ? a : b; }

typedef struct { float x, y; } Vec2;
typedef struct { float x, y, w, h; } Rect;

static inline Rect rect(float x, float y, float w, float h) { Rect r = { x, y, w, h }; return r; }
static inline Rect rect_grow(Rect r, float d) { return rect(r.x - d, r.y - d, r.w + 2 * d, r.h + 2 * d); }
static inline Rect rect_inset(Rect r, float d) { return rect(r.x + d, r.y + d, r.w - 2 * d, r.h - 2 * d); }
static inline bool rect_contains(Rect r, float x, float y) {
    return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
}
static inline float rect_right(Rect r)  { return r.x + r.w; }
static inline float rect_bottom(Rect r) { return r.y + r.h; }

typedef struct { u8 r, g, b, a; } Color;

static inline Color rgba(u8 r, u8 g, u8 b, u8 a) { Color c = { r, g, b, a }; return c; }
static inline Color hex(u32 v) { return rgba((v >> 16) & 255, (v >> 8) & 255, v & 255, (v >> 24) ? (v >> 24) : 255); }
static inline Color color_a(Color c, u8 a) { c.a = a; return c; }
static inline Color mixc(Color a, Color b, float t) {
    t = clampf(t, 0.f, 1.f);
    Color c = {
        (u8)(a.r + (b.r - a.r) * t),
        (u8)(a.g + (b.g - a.g) * t),
        (u8)(a.b + (b.b - a.b) * t),
        (u8)(a.a + (b.a - a.a) * t),
    };
    return c;
}

#endif
