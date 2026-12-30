/* The wide map's finished colors, kept from one shown picture to the next (Dark Sun Recompiled alone).
 *
 * A dot's color takes work: its light, the area's richer color, shade and dust, and by night the glow on top, with the richer
 * color worked out a second time for it. The window shows the map as often as the screen can (120 times a second and more), but the
 * game changes few of its dots, some ten times a second at rest. So each dot's color is kept with all it was worked out from: while
 * that is the same, so is the color. A dot keeps its place in the AREA (its low bits here, the rest in what is compared), so a map
 * that scrolls works out only the strip that comes in.
 *
 * What all dots share (the palette, the hour, the sheet of richer colors) is not compared dot by dot: when it changes, every kept
 * color is void. But the games run a few numbers through the palette all the time (water, embers), and those must not void the rest:
 * a number that has just changed is left out for a while, and its dots are worked out each time. */
#ifndef WIDE_SHOWN_H
#define WIDE_SHOWN_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "wide_glow.h"
#include "wide_light.h"
#include "wide_soft.h"

enum { SHOWN_SIDE = 1024,               /* (a power of two, more than the wide map is wide or high) */
       SHOWN_FEW = 64,                  /* (more numbers than this changed at once: a fade, not water) */
       SHOWN_LIVE_MS = 3000 };          /* (how long a number that changed is left out) */

/* LIGHT: the dot's light code, the high bits of its place and whether a figure stands there (shown_light). */
typedef struct { uint32_t color, index; uint16_t light, round; GlowDot glow; } ShownDot;
/* Everything the dots share beside the palette; its bytes are compared, so it is cleared before it is filled. */
typedef struct { const void *sheet; float hour[3]; int region, fires, share, full, glowing, cool, dim, night; } ShownBy;
typedef struct {
    ShownDot *dots;                     /* (SHOWN_SIDE by SHOWN_SIDE; NULL: no memory, and nothing is kept) */
    uint16_t round;                     /* (a dot is good if it was worked out in this one; never 0) */
    ShownBy by;
    uint32_t pal[LIGHT_COLORS];
    uint32_t changed[LIGHT_COLORS];     /* (when each number last changed, in ms) */
    uint8_t live[LIGHT_COLORS];         /* (1: it has changed lately) */
    int lives;
} Shown;

static inline void shown_void(Shown *s)
{
    if (++s->round) return;
    if (s->dots) memset(s->dots, 0, (size_t)SHOWN_SIDE*SHOWN_SIDE*sizeof *s->dots);
    s->round = 1;
}

/* Before a picture: its palette (LIGHT_COLORS of them), what else its dots share, and the time in ms, which may wrap. */
static inline void shown_begin(Shown *s, const uint32_t *pal, const ShownBy *by, uint32_t now)
{
    if (!s->dots) s->dots = calloc((size_t)SHOWN_SIDE*SHOWN_SIDE, sizeof *s->dots);
    int changes = 0, stale = !s->round || memcmp(&s->by, by, sizeof *by) != 0;
    for (int i = 0; i < LIGHT_COLORS; i++) changes += s->pal[i] != pal[i] && !s->live[i];
    if (changes > SHOWN_FEW) stale = 1;
    if (stale) { memset(s->live, 0, sizeof s->live); s->lives = 0; }
    if (!stale) for (int i = 0; i < LIGHT_COLORS; i++) {
        if (s->pal[i] == pal[i]) continue;
        /* (its whole run of eight: whether a run is lava, which shines by night, goes by all eight: light_keeps) */
        for (int k = i & ~7; k < (i & ~7)+8 && k < LIGHT_COLORS; k++) {
            s->lives += !s->live[k];
            s->live[k] = 1;
            s->changed[k] = now;
        }
    }
    int still = 0;
    for (int i = 0; i < LIGHT_COLORS; i++) if (s->live[i] && now - s->changed[i] > SHOWN_LIVE_MS) {
        s->live[i] = 0;               /* (still again: what was kept of it is from before it moved) */
        s->lives--;
        still = 1;
    }
    memcpy(s->pal, pal, sizeof s->pal);
    memcpy(&s->by, by, sizeof s->by);  /* (its bytes, the unused ones too: they are compared) */
    if (stale || still) shown_void(s);
}

/* Whether the color of KEY (a number and what is done to it, wide_soft.h) may be kept: not one that moves by itself. */
static inline int shown_keeps(const Shown *s, uint32_t key)
{
    if (!s->dots || (key & MARK_SHINE)) return 0;       /* (a magic item's shine has a color of the moment) */
    if (!s->lives) return 1;
    unsigned ghost = key >> GHOST_AT & 511;
    return !(s->live[key & KEY_NUMBER] || (ghost && s->live[ghost]) || ((key & SOFT_DUST) && s->live[SOFT_WHITE]));
}

static inline ShownDot *shown_at(const Shown *s, int x, int y)
{
    return &s->dots[(size_t)(y & (SHOWN_SIDE-1))*SHOWN_SIDE + (x & (SHOWN_SIDE-1))];
}
/* (a light code takes 13 bits; an area is at most two of SHOWN_SIDE wide and high) */
static inline uint16_t shown_light(int x, int y, int code, int figure)
{
    return (uint16_t)(code | (x & SHOWN_SIDE ? 0x2000 : 0) | (y & SHOWN_SIDE ? 0x4000 : 0) | (figure ? 0x8000 : 0));
}
static inline int shown_same(const Shown *s, const ShownDot *d, uint32_t index, uint16_t light, const GlowDot *glow)
{
    return d->index == index && d->light == light && d->round == s->round && !memcmp(&d->glow, glow, sizeof *glow);
}
#endif
