#include "asset_pack.h"
#include "draw.h"
#include "theme.h"
#include "royal_internal.h"

#include <stdlib.h>

typedef struct {
    const char *name;
    int font_id;
    float px;
} FontSlot;

// Index order must match FONT_FILES in tools/embed_assets.py.
static const FontSlot k_font_slots[] = {
    { "SYNE_500",    FONT_DISPLAY_MD,  26.f },
    { "SYNE_600",    FONT_DISPLAY_SM,  19.f },
    { "SYNE_700",    FONT_DISPLAY_LG,  34.f },
    { "SYNE_800",    FONT_DISPLAY_XL,  44.f },
    // Body text was 13.5px. Manrope's em is 2000 units, so at 13.5px one pixel
    // covers 148 units and a 100-unit stem is 0.68px wide -- narrower than a
    // pixel, which is why nav labels and captions broke into fragments. Even 15px
    // only reaches 0.75px. Raising the body size is the only honest fix: a stem
    // has to be about a pixel wide before any rasteriser can draw it as a stroke.
    // 15.5px puts a stem at ~0.78px, and with the glyph supersampling in draw.c
    // the stroke envelope is smooth rather than torn.
    { "MANROPE_400", FONT_BODY,        15.5f },
    { "MANROPE_500", FONT_BODY_MED,    15.5f },
    { "MANROPE_600", FONT_BODY_SEMI,   15.5f },
    { "MANROPE_700", FONT_BODY_LG,     16.5f },
    { "MONO_400",    FONT_MONO,        13.f },
    { "MONO_500",    FONT_MONO_MED,    13.f },
};
#define FONT_SLOT_COUNT ((int)(sizeof(k_font_slots) / sizeof(k_font_slots[0])))

typedef struct { u32 magic; u32 count; } FontPackHeader;
typedef struct { char name[12]; u32 offset; u32 length; } FontPackEntry;

static u8 *g_font_data[FONT_SLOT_COUNT];

bool assets_load(void) {
    const u8 *pack = g_font_pack;
    if (!pack || g_font_pack_len < sizeof(FontPackHeader)) return false;
    FontPackHeader hdr;
    memcpy(&hdr, pack, sizeof(hdr));
    if (hdr.magic != FONT_PACK_MAGIC) return false;
    if (hdr.count > (u32)FONT_SLOT_COUNT) return false;

    for (u32 i = 0; i < hdr.count; i++) {
        FontPackEntry entry;
        memcpy(&entry, pack + sizeof(FontPackHeader) + i * sizeof(FontPackEntry), sizeof(entry));
        if ((u64)entry.offset + entry.length > g_font_pack_len) continue;
        u8 *copy = (u8 *)malloc(entry.length);
        if (!copy) continue;
        memcpy(copy, pack + entry.offset, entry.length);
        g_font_data[i] = copy;
        // Extra size variants reuse the same blob.
        draw_register_font(k_font_slots[i].font_id, copy, entry.length,
                           k_font_slots[i].px * g_ui_font_scale);
    }
    // Body large = Manrope 400 at 15px (same blob as FONT_BODY).
    if (g_font_data[4]) draw_register_font(FONT_BODY_LG, g_font_data[4], 1, 16.5f * g_ui_font_scale);
    if (g_font_data[8]) draw_register_font(FONT_MONO_SM, g_font_data[8], 1, 11.5f * g_ui_font_scale);

    return true;
}

void assets_free(void) {
    for (int i = 0; i < FONT_SLOT_COUNT; i++) {
        free(g_font_data[i]);
        g_font_data[i] = NULL;
    }
}
