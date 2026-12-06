#include "theme.h"

// Graphite + silver. Every surface is a neutral step; accent is warm-white metal.
const Theme g_theme = {
    .bg          = { 11, 11, 12, 255 },
    .bg_deep     = { 7, 7, 8, 255 },
    .surface     = { 19, 20, 21, 255 },
    .surface_hi  = { 27, 28, 30, 255 },
    .surface_lo  = { 14, 15, 16, 255 },
    .glass       = { 28, 29, 31, 178 },
    .glass_edge  = { 255, 255, 255, 26 },

    .line        = { 255, 255, 255, 18 },
    .line_strong = { 255, 255, 255, 36 },
    .line_glow   = { 255, 255, 255, 60 },

    .text = {
        { 242, 243, 245, 255 },  // primary
        { 172, 175, 180, 255 },  // secondary
        { 124, 128, 134, 255 },  // muted
        { 92, 96, 102, 255 },    // faint
        { 16, 16, 18, 255 },     // on accent
    },

    .accent      = { 224, 226, 230, 255 },
    .accent_hi   = { 244, 245, 247, 255 },
    .accent_lo   = { 186, 189, 194, 255 },
    .accent_text = { 16, 17, 19, 255 },

    .ok     = { 128, 168, 140, 255 },
    .warn   = { 190, 166, 118, 255 },
    .danger = { 186, 122, 122, 255 },
    .info   = { 138, 158, 176, 255 },

    .radius_sm = 6.f,
    .radius_md = 10.f,
    .radius_lg = 14.f,
    .radius_xl = 20.f,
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
