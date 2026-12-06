// Royal — tiny BMP writer used by the self-test screenshot flag.
#ifndef ROYAL_BMP_H
#define ROYAL_BMP_H

#include "royal.h"

// Writes a 32-bit top-down BMP. Returns true on success.
bool bmp_write_bgra32(const char *path, const u32 *pixels, int w, int h, int stride);

#endif
