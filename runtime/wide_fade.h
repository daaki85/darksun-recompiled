/* The wide map in the game's own fades (Wake's, as the party rests).
 *
 * The game fades only the colours of its own 320x200 picture and leaves the rest of the palette as it was. The wide
 * map shows more of the area, so a house or an awning at its sides stood in full light while the rest went dark, and
 * was gone at once with the last step (the playtest of 2026-12-27). Here the colours the game left out follow the
 * ones it fades. Colours 0 to 15 are the interface's in Wake: never touched. Shattered Lands fades to its colour 0, a
 * violet, before the title: dots of the figures stood there in full colour, some seconds long. */
#ifndef WIDE_FADE_H
#define WIDE_FADE_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { FADE_FIRST = 32, FADE_LEAST = 40, FADE_SLACK = 9 };   /* (1 to 31 turn by themselves; the DAC's steps are 4 of 255) */

typedef struct { uint32_t whole[256]; int known, on, dark; } WideFade;

static inline int fade_part(uint32_t c, int k) { return (int)(c >> (16 - 8*k) & 255); }
static inline int fade_near(int a, int b) { return a - b <= FADE_SLACK && b - a <= FADE_SLACK; }

/* No colour of the map brighter than TOP. */
static inline void wide_fade_cap(uint32_t pal[256], int top)
{
    for (int i = 16; i < 256; i++) {
        uint32_t out = 0xFF000000u;
        for (int k = 0; k < 3; k++) {
            int c = fade_part(pal[i], k);
            out |= (uint32_t)(c < top ? c : top) << (16 - 8*k);
        }
        pal[i] = out;
    }
}

/* How much of the way from GROUND the changed colours still stand, as NOW of WAS; 0 if they don't all stand at the same part. */
static inline int fade_to(const WideFade *f, const uint32_t pal[256], uint32_t ground, long *now, long *was)
{
    *now = *was = 0;
    for (int i = FADE_FIRST; i < 256; i++) if (pal[i] != f->whole[i])
        for (int k = 0; k < 3; k++) {
            *now += abs(fade_part(pal[i], k) - fade_part(ground, k));
            *was += abs(fade_part(f->whole[i], k) - fade_part(ground, k));
        }
    if (*now >= *was) return 0;
    for (int i = FADE_FIRST; i < 256; i++) if (pal[i] != f->whole[i])
        for (int k = 0; k < 3; k++) {
            int g = fade_part(ground, k), w = fade_part(f->whole[i], k);
            if (!fade_near(fade_part(pal[i], k), g + (int)((w - g)*(*now)/(*was)))) return 0;
        }
    return 1;
}

/* PAL as the wide map shows it. Down, the game takes every colour the same part of the way to black (Shattered Lands: to
 * its colour 0); up, each rises to one common brightness till it is itself again. Anything else (another area's colours, a
 * flash) is let through, and is what the next fade starts from. FIRST: the first colour the map's figures are drawn in. */
static inline void wide_fade(WideFade *f, uint32_t pal[256], int first)
{
    int changed = 0, top = 0, scaled = 0, capped = 0;
    long now = 0, was = 0;
    uint32_t ground = 0xFF000000u;
    for (int i = FADE_FIRST; i < 256 && f->known; i++) if (pal[i] != f->whole[i]) {
        changed++;
        for (int k = 0; k < 3; k++) if (fade_part(pal[i], k) > top) top = fade_part(pal[i], k);
    }
    if (changed >= (f->on ? 1 : FADE_LEAST)) {
        scaled = fade_to(f, pal, ground, &now, &was);
        capped = now < was;
        if (!scaled && fade_to(f, pal, pal[0], &now, &was)) { scaled = 1; ground = pal[0]; }
    }
    for (int i = FADE_FIRST; i < 256 && capped; i++) if (pal[i] != f->whole[i])
        for (int k = 0; k < 3; k++) {
            int w = fade_part(f->whole[i], k);
            if (!fade_near(fade_part(pal[i], k), w < top ? w : top)) capped = 0;
        }
    f->on = scaled || capped;
    f->dark = f->on && top <= FADE_SLACK;
    if (!f->on) {
        memcpy(f->whole, pal, sizeof f->whole);
        f->known = 1;
        return;
    }
    for (int i = first; i < 256; i++) {
        if (i >= FADE_FIRST && pal[i] != f->whole[i]) continue;
        uint32_t out = 0xFF000000u;
        for (int k = 0; k < 3; k++) {
            int c = fade_part(pal[i], k), g = fade_part(ground, k);
            c = scaled ? g + (int)((c - g)*now/was) : c < top ? c : top;
            out |= (uint32_t)c << (16 - 8*k);
        }
        pal[i] = out;
    }
}
#endif
