#include "theme.h"

// Royal gold on a violet-black glass shell.
// See docs/design/Color.md — this file and that note must stay in sync.
const Theme g_theme = {
    .bg          = { 8, 7, 11, 255 },       // #08070b
    .bg_deep     = { 6, 5, 10, 255 },       // #06050a
    .bloom_gold  = { 242, 193, 78, 62 },    // #f2c14e — strong enough to survive quantisation
    .bloom_cool  = { 58, 54, 128, 72 },     // cool counter-light, also lifted

    .glass       = { 27, 26, 32, 158 },     // #1b1a20 @ 62%
    .glass_hi    = { 255, 255, 255, 36 },   // top edge highlight
    .glass_edge  = { 255, 255, 255, 28 },   // pane border
    .float_panel = { 33, 31, 38, 224 },     // floater fill
    .float_edge  = { 255, 255, 255, 41 },   // floater border
    .surface_lo  = { 18, 17, 23, 217 },     // inset wells

    .line        = { 255, 255, 255, 16 },
    .line_strong = { 255, 255, 255, 34 },
    .line_glow   = { 242, 193, 78, 70 },

    // Text ramp, contrast-checked against the panel interior (#151419).
    // These were previously far too dim: `faint` sat at 2.7:1 and `muted` at
    // 5.0:1, so any 13.5px label using them rendered as unreadable mush no
    // matter how good the glyph rasterisation was. Body-size text needs 4.5:1;
    // small mono labels need more, not less. tools/check_contrast.py enforces it.
    .text = {
        { 246, 243, 234, 255 },  // primary    16.5:1  #f6f3ea
        { 198, 192, 176, 255 },  // secondary  10.2:1  #c6c0b0
        { 168, 162, 146, 255 },  // muted       7.2:1  #a8a292
        { 138, 133, 118, 255 },  // faint       5.0:1  #8a8576
        { 26, 20, 5, 255 },      // on accent            #1a1405
    },

    .accent      = { 242, 193, 78, 255 },   // #f2c14e
    .accent_hi   = { 255, 217, 119, 255 },  // #ffd977
    .accent_lo   = { 217, 165, 46, 255 },   // #d9a52e
    .accent_text = { 26, 20, 5, 255 },      // #1a1405
    .gold_glow   = { 242, 193, 78, 56 },    // 22%

    .ok     = { 127, 191, 154, 255 },       // #7fbf9a
    .warn   = { 224, 143, 90, 255 },        // #e08f5a
    .danger = { 217, 100, 94, 255 },        // #d9645e
    .info   = { 143, 168, 216, 255 },       // #8fa8d8
    .chart_fill = { 143, 168, 216, 46 },    // info @ 18%

    .radius_sm = 8.f,
    .radius_md = 12.f,
    .radius_lg = 18.f,
    .radius_xl = 24.f,
    .hairline  = 1.f,
};

const TypeScale g_type = {
    .display_xl = 44.f,
    .display_lg = 34.f,
    .display_md = 26.f,
    .title      = 19.f,
    .heading    = 15.5f,
    .body_lg    = 14.5f,
    .body       = 13.5f,
    .small      = 12.5f,
    .micro      = 11.f,
    .mono       = 12.f,
    .mono_small = 10.5f,
};
