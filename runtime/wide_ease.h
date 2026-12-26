/* Figures that move while they stand (the Obsidian Edition's idle.py) glide from one step to the next. The games'
 * figures move by whole dots, each two to five pixels of the screen, so a breath went up at a jump and down at a jump. Here a dot of the
 * wide map that changes in such a figure goes from the old color to the new one over the time the step lasts, at the window's own
 * rate. A picture a dot higher then rises as smoothly as if there were places between the dots, and nothing new is drawn, kept or
 * loaded by the game. Only the picture shown has it: the map kept for the passes stays as they drew it.
 * Colors are told apart by number, so what the games let run through their palette (water, fire) is no change here. */
#ifndef WIDE_EASE_H
#define WIDE_EASE_H
#include <stdint.h>

/* The time a dot takes: the step's own, but no less and no more than this (a long rest would else begin as a crawl). */
enum { EASE_LEAST_MS = 60, EASE_MOST_MS = 300 };

/* A dot of the map: the color it goes to and from, since when, for how long (0: it is there), in which picture last. */
typedef struct { uint8_t from, to; uint16_t at, ms, picture; } EaseDot;

/* PART 256ths of the way from color A to B, channel by channel. */
static inline uint32_t ease_mix(uint32_t a, uint32_t b, unsigned part)
{
    uint32_t rb = ((a & 0xFF00FF) * (256-part) + (b & 0xFF00FF) * part) >> 8;
    uint32_t g = ((a & 0x00FF00) * (256-part) + (b & 0x00FF00) * part) >> 8;
    return 0xFF000000 | (rb & 0xFF00FF) | (g & 0x00FF00);
}

/* The color to show for a dot that is TO now, at NOW (milliseconds, which may wrap), a change to take MS. PICTURE counts the
 * pictures shown: a dot not looked at in the last one starts afresh. */
static inline uint32_t ease_dot(EaseDot *d, uint8_t to, unsigned ms, uint16_t now, uint16_t picture, const uint32_t *pal)
{
    if ((uint16_t)(picture - d->picture) != 1) {
        *d = (EaseDot){to, to, now, 0, picture};
        return pal[to];
    }
    d->picture = picture;
    unsigned gone = (uint16_t)(now - d->at);
    if (d->ms && gone >= d->ms) d->ms = 0;
    if (to != d->to) {
        if (d->ms && to == d->from) {        /* (back again: from where it is) */
            unsigned left = d->ms - gone;
            d->from = d->to;
            d->at = (uint16_t)(now - (ms - left*ms/d->ms));
            if (left*ms/d->ms > ms) d->at = now;
        } else {                             /* (from the nearer of the two it is between) */
            if (!d->ms || gone*2 >= d->ms) d->from = d->to;
            d->at = now;
        }
        d->to = to;
        d->ms = (uint16_t)ms;
        gone = (uint16_t)(now - d->at);
        if (gone >= ms) { d->ms = 0; return pal[to]; }
    }
    return d->ms ? ease_mix(pal[d->from], pal[to], gone*256/d->ms) : pal[to];
}
#endif
