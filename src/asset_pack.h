// Royal — embedded asset pack interface.
// Generated data lives in asset_data.c (see tools/embed_assets.py).
#ifndef ROYAL_ASSET_PACK_H
#define ROYAL_ASSET_PACK_H

#include "royal.h"

// Font pack layout:
//   u32 magic 'RFV1', u32 count,
//   count * { char name[12]; u32 offset; u32 length; }   (relative to blob start)
//   raw TrueType bytes (converted from WOFF2 at pack time)
#define FONT_PACK_MAGIC 0x52465631u

extern const unsigned char g_font_pack[];
extern const unsigned int  g_font_pack_len;

// Dragon artwork: u32 width, u32 height, u32 raw_size, zlib(BGRA pixels).
extern const unsigned char g_dragon_bin[];
extern const unsigned int  g_dragon_bin_len;

// Zlib inflate. Returns 0 on success.
int inflate_zlib(const unsigned char *src, unsigned long srclen,
                 unsigned char *dst, unsigned long *dstlen);

#endif
