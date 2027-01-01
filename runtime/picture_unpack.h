/* The two packings of the games' pictures, unpacked into palette numbers (0: no dot). */
#ifndef PICTURE_UNPACK_H
#define PICTURE_UNPACK_H
#include <stdint.h>
#include <string.h>

static inline unsigned word(const uint8_t *p) { return p[0] | (unsigned)p[1]<<8; }

typedef struct {
    const uint8_t *p, *end;
    unsigned buffer, remaining, bits;
} Codes;

static inline int symbol(Codes *s)
{
    if (s->remaining < s->bits) {
        if (s->p == s->end) return -1;
        s->buffer = (s->buffer << 8) | *s->p++;
        s->remaining += 8;
    }
    s->remaining -= s->bits;
    return (s->buffer >> s->remaining) & ((1u<<s->bits)-1);
}

static inline uint32_t dword(const uint8_t *p) { return word(p) | (uint32_t)word(p+2)<<16; }

/* The frame at FRAME, whose bytes end by END, in Shattered Lands' own packing, which the sequel draws too (the Loader's pictures of the
 * party): for each row with dots its number, then its runs (where, flags: 80h the last, 1 past column 255; the dots, the bytes; pieces of a
 * dot repeated or dots as they are), then FFh. The bytes taken, or 0: broken. *ZEROS: with a dot of color 0, which OUTPUT can't hold. */
static inline unsigned unpack_runs(const uint8_t *frame, const uint8_t *end, unsigned w, unsigned h, uint8_t *output, int *zeros)
{
    const uint8_t *p = frame + 4;
    memset(output, 0, w*h);
    while (p < end && *p != 0xFF) {
        unsigned y = *p++, flags = 0;
        if (y >= h) return 0;
        while (!(flags & 0x80)) {
            if (end - p < 4) return 0;
            flags = p[1];
            unsigned x = p[0] | (flags & 1) << 8;
            const uint8_t *last = p + 4 + p[3];
            if (last > end) return 0;
            for (p += 4; p < last; ) {
                unsigned n = (*p >> 1) + 1u, repeat = *p & 1;
                p++;
                if (x + n > w || last - p < (repeat ? 1 : (long)n)) return 0;
                for (unsigned i = 0; i < n; i++, x++) {
                    unsigned color = p[repeat ? 0 : i];
                    *zeros |= !color;
                    output[y*w + x] = (uint8_t)color;
                }
                p += repeat ? 1 : n;
            }
        }
    }
    return p < end ? (unsigned)(p + 1 - frame) : 0;
}

/* The same for the sequel's own packing, PLNR and PLAN. */
static inline unsigned unpack_codes(const uint8_t *frame, const uint8_t *end, unsigned w, unsigned h, uint8_t *output, int *zeros)
{
    (void)zeros;                                /* (the game's own routine leaves them out too) */
    unsigned bits = frame[9];
    if (!bits || bits > 8) return 0;
    unsigned header = 10 + (1u<<bits);
    if (header > (size_t)(end-frame)) return 0;
    Codes s = {frame+header, end, 0, 0, bits};
    int packed = !memcmp(frame+5, "PLAN", 4);
    unsigned filled = 0, last = 0;
    while (filled < w*h) {
        int code = symbol(&s);
        if (code < 0) return 0;
        unsigned run = 1;
        if (packed || code) last = code;
        else {
            int repeat = symbol(&s);
            if (repeat < 0) return 0;
            if (repeat) run = (unsigned)repeat + 2;
            else last = 0;
        }
        if (run > w*h-filled) run = w*h-filled;     /* (the last run of some of the game's icons goes past the picture's end) */
        memset(output+filled, frame[10+last], run);
        filled += run;
    }
    return (unsigned)(s.p-frame);
}

/* Whether FRAME is packed in runs. */
static inline int in_runs(const uint8_t *frame) { return frame[4] != 0xFF; }
#endif
