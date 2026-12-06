// Minimal zlib-compatible inflate, vendored so the exe keeps zero runtime
// dependencies when decompressing the embedded artwork. Public-domain style
// implementation after Mark Adler's puff.c.
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#include "asset_pack.h"

#define MAXBITS 15
#define MAXLCODES 286
#define MAXDCODES 30
#define MAXCODES (MAXLCODES + MAXDCODES)
#define FIXLCODES 288

typedef struct {
    const uint8_t *src;
    size_t len;
    size_t pos;
    uint32_t bitbuf;
    int bitcnt;
} State;

typedef struct {
    short *count;   // number of symbols of each length
    short *symbol;  // canonically ordered symbols
} Huffman;

static int bits(State *s, int need) {
    uint32_t val = s->bitbuf;
    while (s->bitcnt < need) {
        if (s->pos >= s->len) return -1;
        val |= (uint32_t)s->src[s->pos++] << s->bitcnt;
        s->bitcnt += 8;
    }
    s->bitbuf = val >> need;
    s->bitcnt -= need;
    return (int)(val & ((1u << need) - 1u));
}

static int stored_block(State *s, uint8_t *dst, size_t *pos, size_t cap) {
    s->bitbuf = 0;
    s->bitcnt = 0;
    if (s->pos + 4 > s->len) return -2;
    uint16_t len = (uint16_t)s->src[s->pos] | ((uint16_t)s->src[s->pos + 1] << 8);
    uint16_t nlen = (uint16_t)s->src[s->pos + 2] | ((uint16_t)s->src[s->pos + 3] << 8);
    s->pos += 4;
    if ((uint16_t)~len != nlen) return -3;
    if (s->pos + len > s->len) return -4;
    if (*pos + len > cap) return -5;
    memcpy(dst + *pos, s->src + s->pos, len);
    s->pos += len;
    *pos += len;
    return 0;
}

static int decode(State *s, const Huffman *h) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len <= MAXBITS; len++) {
        int b = bits(s, 1);
        if (b < 0) return -1;
        code |= b;
        int count = h->count[len];
        if (code - count < first) return h->symbol[index + (code - first)];
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
    }
    return -10;
}

static int construct(Huffman *h, const short *length, int n) {
    short offs[MAXBITS + 1];
    for (int len = 0; len <= MAXBITS; len++) h->count[len] = 0;
    for (int sym = 0; sym < n; sym++) h->count[length[sym]]++;
    if (h->count[0] == n) return 0;
    int left = 1;
    for (int len = 1; len <= MAXBITS; len++) {
        left <<= 1;
        left -= h->count[len];
        if (left < 0) return left;
    }
    offs[1] = 0;
    for (int len = 1; len < MAXBITS; len++) offs[len + 1] = (short)(offs[len] + h->count[len]);
    for (int sym = 0; sym < n; sym++) {
        if (length[sym] != 0) h->symbol[offs[length[sym]]++] = (short)sym;
    }
    return left;
}

static int codes(State *s, const Huffman *lencode, const Huffman *distcode,
                 uint8_t *dst, size_t *pos, size_t cap) {
    static const short lbase[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 };
    static const short lext[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
    static const short dbase[30] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
    static const short dext[30] = { 0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13 };
    for (;;) {
        int symbol = decode(s, lencode);
        if (symbol < 0) return -11;
        if (symbol < 256) {
            if (*pos >= cap) return -12;
            dst[(*pos)++] = (uint8_t)symbol;
        } else if (symbol > 256) {
            symbol -= 257;
            if (symbol >= 29) return -13;
            int extra = lext[symbol];
            int len = lbase[symbol];
            if (extra) {
                int e = bits(s, extra);
                if (e < 0) return -14;
                len += e;
            }
            symbol = decode(s, distcode);
            if (symbol < 0 || symbol >= 30) return -15;
            extra = dext[symbol];
            size_t dist = (size_t)dbase[symbol];
            if (extra) {
                int e = bits(s, extra);
                if (e < 0) return -16;
                dist += (size_t)e;
            }
            if (dist > *pos) return -17;
            if (*pos + (size_t)len > cap) return -18;
            size_t from = *pos - dist;
            for (int i = 0; i < len; i++) dst[(*pos)++] = dst[from + (size_t)i];
        } else {
            return 0;
        }
    }
}

static int fixed_block(State *s, uint8_t *dst, size_t *pos, size_t cap) {
    short lencnt[MAXBITS + 1], lensym[FIXLCODES];
    short distcnt[MAXBITS + 1], distsym[MAXDCODES];
    Huffman lencode = { lencnt, lensym };
    Huffman distcode = { distcnt, distsym };
    short lengths[FIXLCODES];
    int sym = 0;
    for (; sym < 144; sym++) lengths[sym] = 8;
    for (; sym < 256; sym++) lengths[sym] = 9;
    for (; sym < 280; sym++) lengths[sym] = 7;
    for (; sym < FIXLCODES; sym++) lengths[sym] = 8;
    construct(&lencode, lengths, FIXLCODES);
    for (sym = 0; sym < MAXDCODES; sym++) lengths[sym] = 5;
    construct(&distcode, lengths, MAXDCODES);
    return codes(s, &lencode, &distcode, dst, pos, cap);
}

static int dynamic_block(State *s, uint8_t *dst, size_t *pos, size_t cap) {
    static const short order[19] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 };
    short lengths[MAXCODES];
    short lencnt[MAXBITS + 1], lensym[MAXLCODES];
    short distcnt[MAXBITS + 1], distsym[MAXDCODES];
    Huffman lencode = { lencnt, lensym };
    Huffman distcode = { distcnt, distsym };

    int nlen = bits(s, 5);
    int ndist = bits(s, 5);
    int ncode = bits(s, 4);
    if (nlen < 0 || ndist < 0 || ncode < 0) return -20;
    nlen += 257;
    ndist += 1;
    ncode += 4;
    if (nlen > MAXLCODES || ndist > MAXDCODES) return -21;
    for (int i = 0; i < 19; i++) lengths[i] = 0;
    for (int i = 0; i < ncode; i++) {
        int b = bits(s, 3);
        if (b < 0) return -22;
        lengths[order[i]] = (short)b;
    }
    if (construct(&lencode, lengths, 19) != 0) return -23;

    int index = 0;
    while (index < nlen + ndist) {
        int symbol = decode(s, &lencode);
        if (symbol < 0) return -24;
        if (symbol < 16) {
            lengths[index++] = (short)symbol;
        } else {
            int len = 0;
            if (symbol == 16) {
                if (index == 0) return -25;
                len = lengths[index - 1];
                int b = bits(s, 2);
                if (b < 0) return -26;
                symbol = 3 + b;
            } else if (symbol == 17) {
                int b = bits(s, 3);
                if (b < 0) return -27;
                symbol = 3 + b;
            } else {
                int b = bits(s, 7);
                if (b < 0) return -28;
                symbol = 11 + b;
            }
            if (index + symbol > nlen + ndist) return -29;
            while (symbol--) lengths[index++] = (short)len;
        }
    }
    if (lengths[256] == 0) return -30;
    if (construct(&lencode, lengths, nlen) != 0) return -31;
    if (construct(&distcode, lengths + nlen, ndist) != 0) return -32;
    return codes(s, &lencode, &distcode, dst, pos, cap);
}

static uint32_t adler32_calc(const uint8_t *data, size_t len) {
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < len; i++) {
        a = (a + data[i]) % 65521;
        b = (b + a) % 65521;
    }
    return (b << 16) | a;
}

int inflate_zlib(const unsigned char *src, unsigned long srclen,
                 unsigned char *dst, unsigned long *dstlen) {
    if (!src || srclen < 6) return -40;
    if ((src[0] & 0x0f) != 8) return -41;
    if (((src[0] << 8) | src[1]) % 31 != 0) return -42;
    size_t cap = *dstlen;  // capacity in, size out
    size_t pos = 0;
    State s = { src + 2, srclen - 2, 0, 0, 0 };
    int last = 0;
    while (!last) {
        last = bits(&s, 1);
        if (last < 0) return -43;
        int type = bits(&s, 2);
        if (type < 0) return -44;
        int err;
        if (type == 0) err = stored_block(&s, dst, &pos, cap);
        else if (type == 1) err = fixed_block(&s, dst, &pos, cap);
        else if (type == 2) err = dynamic_block(&s, dst, &pos, cap);
        else return -45;
        if (err < 0) return err;
    }
    *dstlen = pos;
    uint32_t want = 0;
    if (s.pos + 4 <= s.len) {
        want = ((uint32_t)s.src[s.pos] << 24) | ((uint32_t)s.src[s.pos + 1] << 16) |
               ((uint32_t)s.src[s.pos + 2] << 8) | s.src[s.pos + 3];
    }
    uint32_t got = adler32_calc(dst, pos);
    if (want != 0 && want != got) return -46;
    return 0;
}
