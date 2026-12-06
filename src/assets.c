#include "asset_pack.h"
#include "draw.h"
#include "theme.h"
#include "royal_internal.h"

#include <stdlib.h>

RoyalImage g_dragon_image;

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
    { "MANROPE_400", FONT_BODY,        13.5f },
    { "MANROPE_500", FONT_BODY_MED,    13.5f },
    { "MANROPE_600", FONT_BODY_SEMI,   13.5f },
    { "MANROPE_700", FONT_BODY_LG,     15.f },
    { "MONO_400",    FONT_MONO,        12.f },
    { "MONO_500",    FONT_MONO_MED,    12.f },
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
    if (g_font_data[4]) draw_register_font(FONT_BODY_LG, g_font_data[4], 1, 15.f * g_ui_font_scale);
    if (g_font_data[8]) draw_register_font(FONT_MONO_SM, g_font_data[8], 1, 10.5f * g_ui_font_scale);

    if (g_dragon_bin_len > 12) {
        u32 dims[3];
        memcpy(dims, g_dragon_bin, 12);
        u8 *raw = (u8 *)malloc(dims[2]);
        if (raw) {
            unsigned long out = dims[2];
            if (inflate_zlib(g_dragon_bin + 12, g_dragon_bin_len - 12, raw, &out) == 0 && out == dims[2]) {
                g_dragon_image.w = (int)dims[0];
                g_dragon_image.h = (int)dims[1];
                g_dragon_image.pixels = (u32 *)raw;
            } else {
                free(raw);
            }
        }
    }
    return true;
}

void assets_free(void) {
    for (int i = 0; i < FONT_SLOT_COUNT; i++) {
        free(g_font_data[i]);
        g_font_data[i] = NULL;
    }
    free(g_dragon_image.pixels);
    g_dragon_image.pixels = NULL;
}
