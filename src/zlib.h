// Minimal zlib-compatible surface used by Royal (inflate only).
#ifndef ROYAL_ZLIB_H
#define ROYAL_ZLIB_H

#define Z_OK 0

int uncompress(unsigned char *dst, unsigned long *dstlen,
               const unsigned char *src, unsigned long srclen);

#endif
