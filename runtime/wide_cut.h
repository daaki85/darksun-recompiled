/* The outline a figure's or a thing's picture cuts out of the light (Dark Sun Recompiled alone): what its shadow on the ground is drawn from, the hour's
 * (wide_sun.c) and a lamp's (wide_walls.c). It is kept sharp and ever softer, for a shadow is sharp at the feet and soft at its end. */
#ifndef WIDE_CUT_H
#define WIDE_CUT_H
#include <stdint.h>

enum { CUT_LEVELS = 4, CUT_PAD = 8, CUT_MOST = 256, CUT_FEET = 12 };
typedef struct {
    int w, h, stride;                           /* (its picture's; and a row's length here, with CUT_PAD dots round it) */
    unsigned id;                                /* (no two have the same) */
    int feet;                                   /* (how many places it touches the ground at: one, a figure's two legs too; a fence's or an open gate's posts each) */
    struct { float at, half; } foot[CUT_FEET];  /* (each one's middle, from the picture's left edge, and half of it) */
    uint8_t at[];                               /* (CUT_LEVELS times: how much of each dot it covers, in 255ths, the lowest row first) */
} Cut;

/* Of a thing's DOTS (W by H, 0: nothing there), whose lowest row that counts is BOTTOM; NULL: too large, or no memory. free() it. */
Cut *cut_make(const uint8_t *dots, int w, int h, int bottom);
/* Of an outline a helper keeps (wide_shadows.h's SLOT: every other row of it). */
Cut *cut_of_outline(const uint8_t *slot);
/* How much of the place U dots from the picture's left edge and V up from its lowest row is covered, 0 to 1, with its edges SOFT dots wide. */
float cut_at(const Cut *cut, float u, float v, float soft);
/* How dark the ground is right under it, 0 to 1, at that same place on the screen: the spots under its feet, from which every shadow of it starts. Nothing
 * further than CUT_SPOT_UP over its lowest row, CUT_SPOT_DOWN under it and CUT_SPOT_ASIDE from its sides. */
enum { CUT_SPOT_UP = 9, CUT_SPOT_DOWN = 5, CUT_SPOT_ASIDE = 4 };
float cut_spot(const Cut *cut, float u, float v);
#endif
