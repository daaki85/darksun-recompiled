/* The wide map's finished colors, kept from one shown picture to the next (Dark Sun Recompiled alone).
 *
 * A dot's color takes work: its light, the area's richer color, shade and dust, and by night the glow on top, with the richer
 * color worked out a second time for it. The window shows the map as often as the screen can (120 times a second and more), but the
 * game changes few of its dots, some ten times a second at rest. So each dot's color is kept with all it was worked out from: while
 * that is the same, so is the color. A dot keeps its place in the AREA (its low bits here, the rest in what is compared), so a map
 * that scrolls works out only the strip that comes in.
 *
 * The dots are looked at by SPANS of 64 in a row. A span that no redraw of the map has touched since it was last looked at is good
 * without a look at its dots, and one that comes out of a redraw as it went in is good as a whole. Zoomed out the map has half a
 * million dots, and looking at each took most of a picture's time.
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
       SHOWN_SPAN = 64, SHOWN_SPANS = SHOWN_SIDE/SHOWN_SPAN,
       SHOWN_FEW = 64,                  /* (more numbers than this changed at once: a fade, not water) */
       SHOWN_LIVE_MS = 3000 };          /* (how long a number that changed is left out) */

/* What a row of dots is worked out from, from its first dot on. LIGHT, GLOW and AIM may be NULL: they count for nothing now. */
typedef struct { const uint8_t *number, *visible; const DotMark *mark; const uint16_t *light; const GlowDot *glow; const LightAim *aim; } ShownFrom;
/* The dots FROM up to TO of a span are kept, for the place in the area AT_X, AT_Y (its high bits), good in ROUND; they were last found the
 * same in the map's redraw MADE. RESTLESS: some of them move by themselves (shown_keeps). */
typedef struct { uint32_t made; uint16_t round; int16_t at_x, at_y; uint8_t from, to, restless; } ShownSpan;
typedef struct {
    ShownSpan span[SHOWN_SIDE][SHOWN_SPANS];
    uint32_t color[SHOWN_SIDE][SHOWN_SIDE];
    DotMark mark[SHOWN_SIDE][SHOWN_SIDE];
    uint16_t light[SHOWN_SIDE][SHOWN_SIDE];
    GlowDot glow[SHOWN_SIDE][SHOWN_SIDE];
    LightAim aim[SHOWN_SIDE][SHOWN_SIDE];
    uint8_t number[SHOWN_SIDE][SHOWN_SIDE], visible[SHOWN_SIDE][SHOWN_SIDE];
} ShownMap;
/* Everything the dots share beside the palette; its bytes are compared, so it is cleared before it is filled. */
typedef struct { const void *sheet, *sun; float hour[6], lean, strength; int region, fires, share, full, glowing, cool, dim, night, lifted, moon; unsigned paint; } ShownBy;
typedef struct {
    ShownMap *map;                      /* (NULL: no memory, and nothing is kept) */
    uint16_t round;                     /* (a span is good if it was worked out in this one; never 0) */
    ShownBy by;
    uint32_t pal[LIGHT_COLORS];
    uint32_t changed[LIGHT_COLORS];     /* (when each number last changed, in ms) */
    uint8_t live[LIGHT_COLORS];         /* (1: it has changed lately) */
    int lives;
} Shown;

static inline void shown_void(Shown *s)
{
    if (++s->round) return;
    if (s->map) memset(s->map->span, 0, sizeof s->map->span);
    s->round = 1;
}

/* The dots within REACH of X, Y of the area are to be worked out again, from the next picture on: something they are not asked for has changed. */
static inline void shown_forget(Shown *s, int x, int y, int reach)
{
    if (!s->map) return;
    for (int row = y-reach; row <= y+reach; row++)
        for (int at = (x-reach) & ~(SHOWN_SPAN-1); at <= x+reach; at += SHOWN_SPAN)
            s->map->span[row & (SHOWN_SIDE-1)][(at & (SHOWN_SIDE-1))/SHOWN_SPAN].round = 0;
}

/* Before a picture: its palette (LIGHT_COLORS of them), what else its dots share, and the time in ms, which may wrap. */
static inline void shown_begin(Shown *s, const uint32_t *pal, const ShownBy *by, uint32_t now)
{
    if (!s->map) s->map = calloc(1, sizeof *s->map);
    int changes = 0, news = 0, stale = !s->round || memcmp(&s->by, by, sizeof *by) != 0;
    for (int i = 0; i < LIGHT_COLORS; i++) changes += s->pal[i] != pal[i] && !s->live[i];
    if (changes > SHOWN_FEW) stale = 1;
    if (stale) { memset(s->live, 0, sizeof s->live); s->lives = 0; }
    if (!stale) for (int i = 0; i < LIGHT_COLORS; i++) {
        if (s->pal[i] == pal[i]) continue;
        /* (its whole run of eight: whether a run is lava, which shines by night, goes by all eight: light_keeps) */
        for (int k = i & ~7; k < (i & ~7)+8 && k < LIGHT_COLORS; k++) {
            news += !s->live[k];
            s->lives += !s->live[k];
            s->live[k] = 1;
            s->changed[k] = now;
        }
    }
    for (int i = 0; i < LIGHT_COLORS; i++) if (s->live[i] && now - s->changed[i] > SHOWN_LIVE_MS) {
        s->live[i] = 0;               /* (still again: what was kept of it is from before it moved) */
        s->lives--;
        news = 1;
    }
    memcpy(s->pal, pal, sizeof s->pal);
    memcpy(&s->by, by, sizeof s->by);  /* (its bytes, the unused ones too: they are compared) */
    if (stale || news) shown_void(s);
}

/* Whether the color of KEY (a number and what is done to it, wide_soft.h) may be kept: not one that moves by itself. */
static inline int shown_keeps(const Shown *s, DotMark key)
{
    if (key & MARK_SHINE) return 0;       /* (a magic item's shine has a color of the moment) */
    unsigned ink = key >> MARK_PAINT & 0xFFFF, ghost_ink = (unsigned)(key >> MARK_GHOST);
    if ((ink && PAINT_IS(ink) & (PAINT_MOVES | PAINT_OFF)) || (ghost_ink && PAINT_IS(ghost_ink) & (PAINT_MOVES | PAINT_OFF))) return 0;
    if (!s->lives) return 1;
    unsigned ghost = key >> GHOST_AT & 511;
    return !(s->live[key & KEY_NUMBER] || (ghost && s->live[ghost]) || ((key & SOFT_DUST) && s->live[SOFT_WHITE]));
}

/* Where the row Y of the area keeps its dots. */
static inline int shown_row(int y) { return y & (SHOWN_SIDE-1); }

/* The span of the dot X, Y of the area, whose dots FROM up to TO (in the span) are looked at: 1 when all of them are good as they are
 * kept. MADE counts the map's redraws; F is the row's from the span's dot FROM on. */
static inline int shown_good(Shown *s, int x, int y, int from, int to, uint32_t made, const ShownFrom *f)
{
    ShownMap *m = s->map;
    int row = shown_row(y), first = x & (SHOWN_SIDE-1) & ~(SHOWN_SPAN-1), n = to-from, at = first+from;
    ShownSpan *span = &m->span[row][first/SHOWN_SPAN];
    if (span->round != s->round || span->at_x != x >> 10 || span->at_y != y >> 10 || from < span->from || to > span->to) return 0;
    if (span->made == made) return 1;
    if (memcmp(m->number[row]+at, f->number, (size_t)n) || memcmp(m->visible[row]+at, f->visible, (size_t)n) ||
        memcmp(m->mark[row]+at, f->mark, (size_t)n*sizeof *f->mark) ||
        (f->light && memcmp(m->light[row]+at, f->light, (size_t)n*sizeof *f->light)) ||
        (f->glow && memcmp(m->glow[row]+at, f->glow, (size_t)n*sizeof *f->glow)) ||
        (f->aim && memcmp(m->aim[row]+at, f->aim, (size_t)n*sizeof *f->aim))) return 0;
    /* (only what was looked at is known to be of this redraw) */
    span->from = (uint8_t)from; span->to = (uint8_t)to;
    span->made = made;
    return 1;
}

/* The same span's dots are about to be worked out: which of them were good before, FROM_WAS up to TO_WAS in the span. Those that
 * shown_dot_same finds the same need no work. After the last one RESTLESS is to be set. */
static inline ShownSpan *shown_renew(Shown *s, int x, int y, int from, int to, uint32_t made, int *from_was, int *to_was)
{
    ShownSpan *span = &s->map->span[shown_row(y)][(x & (SHOWN_SIDE-1))/SHOWN_SPAN];
    int known = span->round == s->round && span->at_x == x >> 10 && span->at_y == y >> 10;
    *from_was = known ? span->from : 0;
    *to_was = known ? span->to : 0;
    *span = (ShownSpan){made, s->round, (int16_t)(x >> 10), (int16_t)(y >> 10), (uint8_t)from, (uint8_t)to, 0};
    return span;
}
static inline int shown_dot_same(const ShownMap *m, int row, int at, const ShownFrom *f, int i)
{
    return m->number[row][at] == f->number[i] && m->visible[row][at] == f->visible[i] && m->mark[row][at] == f->mark[i] &&
           (!f->light || m->light[row][at] == f->light[i]) && (!f->glow || !memcmp(&m->glow[row][at], &f->glow[i], sizeof *f->glow)) &&
           (!f->aim || !memcmp(&m->aim[row][at], &f->aim[i], sizeof *f->aim));
}
static inline void shown_dot_keep(ShownMap *m, int row, int at, const ShownFrom *f, int i, uint32_t color)
{
    m->number[row][at] = f->number[i];
    m->visible[row][at] = f->visible[i];
    m->mark[row][at] = f->mark[i];
    if (f->light) m->light[row][at] = f->light[i];
    if (f->glow) m->glow[row][at] = f->glow[i];
    if (f->aim) m->aim[row][at] = f->aim[i];
    m->color[row][at] = color;
}
#endif
