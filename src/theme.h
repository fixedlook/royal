// Royal — design tokens.
// One place to change the look: gold on violet-black glass.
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
    // Backdrop (violet-black).
    Color bg;          // window backdrop
    Color bg_deep;     // recessed wells
    Color bloom_gold;  // warm ambient light behind everything
    Color bloom_cool;  // counter-blob so the gold doesn't go muddy

    // Glass.
    Color glass;       // tier-1 pane fill (translucent)
    Color glass_hi;    // 1px top-edge highlight — the pane cue
    Color glass_edge;  // pane border
    Color float_panel; // tier-2 floaters
    Color float_edge;  // floater border
    Color surface_lo;  // inset wells / tracks

    // Lines.
    Color line;        // hairlines
    Color line_strong; // card borders
    Color line_glow;

    // Text.
    Color text[TEXT_COUNT];

    // Accent (royal gold).
    Color accent;       // primary action fill
    Color accent_hi;    // hover
    Color accent_lo;    // pressed
    Color accent_text;  // near-black text on gold
    Color gold_glow;    // shadow bloom under primary actions

    // Signals — kept away from gold so status never reads as brand.
    Color ok;
    Color warn;
    Color danger;
    Color info;   // charts, timelines
    Color chart_fill;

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
