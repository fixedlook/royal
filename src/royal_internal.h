// Royal — types shared inside the app that are not part of a public API.
#ifndef ROYAL_INTERNAL_H
#define ROYAL_INTERNAL_H

#include "royal.h"

typedef struct {
    int w, h;
    u32 *pixels;   // BGRA, straight alpha
} RoyalImage;

extern RoyalImage g_dragon_image;

// Asset loading (implemented in assets.c).
bool assets_load(void);
void assets_free(void);

// Global type scale multiplier (settings → "larger text").
extern float g_ui_font_scale;

#endif
