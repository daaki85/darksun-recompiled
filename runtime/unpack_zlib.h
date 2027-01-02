/* Undoes zlib's packing (RFC 1950 and 1951), for the files that Python's zlib.compress packs: the tilted view's areas, 700 MB of
 * them as they are and a tenth of that packed. Checked as it goes: a damaged file gives 0, never a write or a read past the end. */
#ifndef UNPACK_ZLIB_H
#define UNPACK_ZLIB_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum { ZIP_FAST = 10 };
typedef struct { uint16_t count[16], symbol[288], fast[1 << ZIP_FAST]; } ZipCodes;      /* FAST: length << 9 | symbol, for codes of up to ten bits; 0: a longer one */
typedef struct { const uint8_t *p, *end; uint64_t bits; int have, past; } ZipIn;

static inline void zip_fill(ZipIn *z)
{
    while (z->have <= 56) { if (z->p < z->end) z->bits |= (uint64_t)*z->p++ << z->have; else z->past++; z->have += 8; }
}
static inline uint32_t zip_take(ZipIn *z, int n) { uint32_t v = (uint32_t)(z->bits & ((1ull << n) - 1)); z->bits >>= n; z->have -= n; return v; }

static int zip_codes(ZipCodes *c, const uint8_t *length, int n)     /* 0: the lengths are more than a code can hold */
{
    uint16_t at[16], next[16]; int left = 1, code = 0;
    memset(c, 0, sizeof *c);
    for (int i = 0; i < n; i++) c->count[length[i]]++;
    c->count[0] = 0; at[0] = at[1] = 0; next[0] = 0;
    for (int b = 1; b < 16; b++) { left = left*2 - c->count[b]; if (left < 0) return 0; if (b < 15) at[b+1] = (uint16_t)(at[b] + c->count[b]); code = (code + c->count[b-1]) << 1; next[b] = (uint16_t)code; }
    for (int i = 0; i < n; i++) {
        int b = length[i]; if (!b) continue;
        c->symbol[at[b]++] = (uint16_t)i;
        unsigned v = next[b]++, turned = 0;
        for (int k = 0; k < b; k++) turned |= (v >> k & 1) << (b - 1 - k);
        if (b <= ZIP_FAST) for (unsigned k = turned; k < 1u << ZIP_FAST; k += 1u << b) c->fast[k] = (uint16_t)(b << 9 | i);
    }
    return 1;
}
static inline int zip_symbol(ZipIn *z, const ZipCodes *c)           /* (at least 15 bits are there) -1: no such code */
{
    unsigned f = c->fast[z->bits & ((1u << ZIP_FAST) - 1)];
    if (f) { zip_take(z, f >> 9); return f & 511; }
    int code = 0, first = 0, at = 0;
    for (int b = 1; b < 16; b++) {
        code |= (int)(z->bits >> (b - 1) & 1); int n = c->count[b];
        if (code - n < first) { zip_take(z, b); return c->symbol[at + code - first]; }
        at += n; first = (first + n) << 1; code <<= 1;
    }
    return -1;
}

/* The N bytes at FROM into TO, which has room for exactly WANT. 1: all there, and the sum at the end is right. */
static int unpack_zlib(const uint8_t *from, size_t n, uint8_t *to, size_t want)
{
    static const uint16_t base[] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258}, far_base[] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
    static const uint8_t more[] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0}, far_more[] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
    static const uint8_t order[] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
    if (n < 6 || (from[0] & 15) != 8 || (from[0]*256 + from[1]) % 31 || from[1] & 32) return 0;
    ZipIn z = {from + 2, from + n - 4, 0, 0, 0}; ZipCodes a, b; size_t done = 0; int last;
    do {
        zip_fill(&z); last = (int)zip_take(&z, 1); int kind = (int)zip_take(&z, 2);
        if (kind == 3) return 0;
        if (!kind) {                                                /* (as it is) */
            zip_take(&z, z.have & 7); zip_fill(&z);
            uint32_t size = zip_take(&z, 16), other = zip_take(&z, 16);
            if (size != (other ^ 0xFFFF) || size > want - done) return 0;
            while (size && z.have) { to[done++] = (uint8_t)zip_take(&z, 8); size--; }
            if (z.past > 8 || size > (size_t)(z.end - z.p)) return 0;
            memcpy(to + done, z.p, size); z.p += size; done += size;
            continue;
        }
        uint8_t length[320] = {0};
        if (kind == 1) { for (int i = 0; i < 288; i++) length[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8; zip_codes(&a, length, 288); memset(length, 5, 30); zip_codes(&b, length, 30); }
        else {
            int lits = (int)zip_take(&z, 5) + 257, fars = (int)zip_take(&z, 5) + 1, sizes = (int)zip_take(&z, 4) + 4, got = 0;
            if (lits > 286 || fars > 30) return 0;
            for (int i = 0; i < sizes; i++) { zip_fill(&z); length[order[i]] = (uint8_t)zip_take(&z, 3); }
            if (!zip_codes(&a, length, 19)) return 0;
            memset(length, 0, sizeof length);
            while (got < lits + fars) {
                zip_fill(&z); int s = zip_symbol(&z, &a), again, what = 0;
                if (s < 0 || z.past > 8) return 0;
                if (s < 16) { length[got++] = (uint8_t)s; continue; }
                if (s == 16) { if (!got) return 0; what = length[got-1]; again = 3 + (int)zip_take(&z, 2); }
                else again = s == 17 ? 3 + (int)zip_take(&z, 3) : 11 + (int)zip_take(&z, 7);
                if (got + again > lits + fars) return 0;
                while (again--) length[got++] = (uint8_t)what;
            }
            if (!zip_codes(&b, length + lits, fars) || !zip_codes(&a, length, lits)) return 0;
        }
        for (;;) {
            zip_fill(&z); int s = zip_symbol(&z, &a);
            if (s < 0 || z.past > 8) return 0;
            if (s < 256) { if (done == want) return 0; to[done++] = (uint8_t)s; continue; }
            if (s == 256) break;
            if ((s -= 257) >= 29) return 0;
            size_t size = base[s] + zip_take(&z, more[s]), back;
            if ((s = zip_symbol(&z, &b)) < 0 || s >= 30) return 0;
            back = far_base[s] + zip_take(&z, far_more[s]);
            if (back > done || size > want - done) return 0;
            if (back >= size) memcpy(to + done, to + done - back, size); else for (size_t i = 0; i < size; i++) to[done+i] = to[done+i-back];
            done += size;
        }
    } while (!last);
    if (done != want) return 0;
    uint32_t x = 1, y = 0;
    for (size_t i = 0; i < done;) { size_t stop = done - i > 5552 ? i + 5552 : done; for (; i < stop; i++) { x += to[i]; y += x; } x %= 65521; y %= 65521; }
    return (y << 16 | x) == ((uint32_t)from[n-4] << 24 | (uint32_t)from[n-3] << 16 | (uint32_t)from[n-2] << 8 | from[n-1]);
}
#endif
