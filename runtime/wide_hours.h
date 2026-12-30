/* The game's own page while the hour turns (both games by dusk, night and dawn).
 *
 * The helper paints the page through its table of the hour. When the hour takes its next step the table is another at once, but the page
 * stands till the game paints there again, a piece at a time: for a quarter of a second or more some of its 16-dot squares still have the
 * colors of the step before. The wide map is all of the new one, and take_overlay, which takes what differs for marks of the game's
 * (a spell's burst, a name), laid those squares over it: rectangles of a wall darker than the rest. So the tables gone by are kept here
 * while the page still shows them, and a dot as one of them paints the map's is no mark. */
#ifndef WIDE_HOURS_H
#define WIDE_HOURS_H
#include <stdint.h>
#include <string.h>
#include "wide_soft.h"

enum { HOURS_KEPT = 4,          /* (dusk's steps can come faster than the page is painted) */
       HOURS_BANDS = 6,         /* (the hour's own table and its lights') */
       HOURS_FEW = 16 };        /* (fewer dots than this in a step's colors: the page is done with it) */
typedef struct { uint32_t can[256][8]; unsigned used; } HourGone;      /* (bit S of CAN[N]: the number N may stand on the page as S) */
typedef struct {
    int known, bands;                                   /* (BANDS 0: daylight, every number as it is) */
    uint8_t now[HOURS_BANDS][256];
    HourGone gone[HOURS_KEPT];                          /* (the last one first) */
    int count;
} Hours;

/* The tables as they are now (NULL by daylight). PAIRS: what soft shade and dust make of a number (NULL: they aren't drawn). */
static inline void hours_turn(Hours *h, const uint8_t *tables, const SoftPairs *pairs)
{
    int bands = tables ? HOURS_BANDS : 0;
    if (h->known && bands == h->bands && (!bands || !memcmp(h->now, tables, sizeof h->now))) return;
    if (h->known) {
        memmove(&h->gone[1], &h->gone[0], (HOURS_KEPT-1)*sizeof *h->gone);
        if (h->count < HOURS_KEPT) h->count++;
        HourGone *g = &h->gone[0];
        memset(g, 0, sizeof *g);
        for (int n = 0; n < 256; n++) {
            uint8_t is[SOFT_MOST] = {(uint8_t)n};
            int forms = pairs ? soft_forms(pairs, (uint8_t)n, is) : 1;
            for (int i = 0; i < forms; i++) for (int b = 0; b < (h->bands ? h->bands : 1); b++) {
                unsigned s = h->bands ? h->now[b][is[i]] : is[i];
                g->can[n][s >> 5] |= 1u << (s & 31);
            }
        }
    }
    h->known = 1;
    h->bands = bands;
    if (bands) memcpy(h->now, tables, sizeof h->now);
}

/* Whether the page's SHOWN is the map's NUMBER (with its MARK) as a step gone by painted it. */
static inline int hours_gone(Hours *h, uint32_t mark, uint8_t number, uint8_t shown)
{
    unsigned n = soft_number(mark, number);
    for (int i = 0; i < h->count; i++)
        if (h->gone[i].can[n][shown >> 5] >> (shown & 31) & 1) { h->gone[i].used++; return 1; }
    return 0;
}

/* The whole page has been looked at: the steps it no longer shows are forgotten. */
static inline void hours_looked(Hours *h)
{
    int kept = 0;
    for (int i = 0; i < h->count; i++) if (h->gone[i].used >= HOURS_FEW) {
        if (kept != i) h->gone[kept] = h->gone[i];
        h->gone[kept++].used = 0;
    }
    h->count = kept;
}
#endif
