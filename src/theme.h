// Royal — design tokens.
// One place to change the look. Colors are graphite/silver, no hue accents.
#ifndef ROYAL_THEME_H
#define ROYAL_THEME_H

#include "royal.h"

typedef enum {
    FONT_BODY = 0,      // Manrope 400, 13.5px
    FONT_BODY_MED,      // Manrope 600, 13.5px
    FONT_BODY_SEMI,     // Manrope 700, 13.5px
    FONT_BODY_LG,       // Manrope 400, 15px
    FONT_DISPLAY_XL,    // Syne 800, 44px
    FONT_DISPLAY_LG,    // Syne 700, 34px
    FONT_DISPLAY_MD,    // Syne 700, 26px
    FONT_DISPLAY_SM,    // Syne 700, 19px
    FONT_MONO,          // Geist Mono 400, 12px
    FONT_MONO_MED,      // Geist Mono 500, 12px
    FONT_MONO_SM,       // Geist Mono 400, 10.5px
    FONT_COUNT,
} FontId;

typedef enum {
    TEXT_PRIMARY,
    TEXT_SECONDARY,
    TEXT_MUTED,
    TEXT_FAINT,
    TEXT_ON_ACCENT,
    TEXT_COUNT,
} TextTone;

typedef enum {
    BTN_PRIMARY,
    BTN_SECONDARY,
    BTN_GHOST,
    BTN_DANGER,
    BTN_STYLE_COUNT,
} ButtonStyle;

typedef struct {
    // Surfaces (dark graphite).
    Color bg;          // window backdrop
    Color bg_deep;     // bars, rails
    Color surface;     // cards
    Color surface_hi;  // hover / raised cards
    Color surface_lo;  // inset wells
    Color glass;       // translucent panel fill
    Color glass_edge;  // translucent panel border

    // Lines.
    Color line;        // hairlines
    Color line_strong; // card borders
    Color line_glow;

    // Text.
    Color text[TEXT_COUNT];

    // Accent (silver).
    Color accent;       // primary button fill
    Color accent_hi;    // hover
    Color accent_lo;    // pressed
    Color accent_text;  // dark text on accent

    // Signals — kept desaturated so they read as "status", not decoration.
    Color ok;
    Color warn;
    Color danger;
    Color info;

    // Geometry.
    float radius_sm;
    float radius_md;
    float radius_lg;
    float radius_xl;
    float hairline;
} Theme;

extern const Theme g_theme;

// Type scale (px at 100% scale).
typedef struct {
    float display_xl, display_lg, display_md;
    float title, heading, body_lg, body, small, micro;
    float mono, mono_small;
} TypeScale;

extern const TypeScale g_type;

#endif
