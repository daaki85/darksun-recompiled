/* The lights on the wide map worked out dot by dot, as runtime/wide_shed.c has to make them a row at a time: what the tests hold it
 * against. */
#ifndef LIGHT_BY_DOTS_H
#define LIGHT_BY_DOTS_H
#include "../runtime/wide_glow.h"
#include "../runtime/wide_light.h"
#include "../runtime/wide_walls.h"

/* The source F at (CX, CY) on a layer W by H. */
static inline void glow_shed(GlowDot *dots, int stride, int w, int h, const GlowFall *f, int cx, int cy)
{
    int reach = f->reach;
    int y0 = cy - reach < 0 ? 0 : cy - reach, y1 = cy + reach >= h ? h-1 : cy + reach;
    int x0 = cx - reach < 0 ? 0 : cx - reach, x1 = cx + reach >= w ? w-1 : cx + reach;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        int d2 = (x-cx)*(x-cx) + (y-cy)*(y-cy);
        if (d2 > reach*reach + 2*reach) continue;       /* (past the whole of the reach's last dot) */
        GlowDot g = d2 < GLOW_REACH*GLOW_REACH ? f->at[d2] : glow_at(&f->of, d2), *dot = &dots[y*stride + x];
        for (int k = 0; k < 3; k++) { glow_add(&dot->light[k], g.light[k]); glow_add(&dot->halo[k], g.halo[k]); }
    }
}

/* The light F at (CX, CY) adds its own to AIMS. */
static inline void light_aim(LightAim *aims, int stride, int w, int h, const LightFall *f, int cx, int cy)
{
    int y0 = cy - f->reach < 0 ? 0 : cy - f->reach, y1 = cy + f->reach >= h ? h-1 : cy + f->reach;
    int x0 = cx - f->reach < 0 ? 0 : cx - f->reach, x1 = cx + f->reach >= w ? w-1 : cx + f->reach;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        int d2 = (x-cx)*(x-cx) + (y-cy)*(y-cy);
        if (d2 <= f->reach*f->reach && d2 < AIM_FAR) aim_add(&aims[y*stride + x], f->step[d2], d2, cx-x, cy-y);
    }
}
/* light_shed and light_aim (AIMS NULL: not), and glow_shed, as far as S lets the light through. */
static inline void sight_shed(const LightLayer *l, uint16_t *codes, LightAim *aims, const LightFall *f, int cx, int cy, int shift, const LightSight *s)
{
    int y0 = cy - f->reach < 0 ? 0 : cy - f->reach, y1 = cy + f->reach >= l->h ? l->h-1 : cy + f->reach;
    int x0 = cx - f->reach < 0 ? 0 : cx - f->reach, x1 = cx + f->reach >= l->w ? l->w-1 : cx + f->reach;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        int d2 = (x-cx)*(x-cx) + (y-cy)*(y-cy), at = y*l->stride + x;
        if (d2 > f->reach*f->reach) continue;
        unsigned see = sight_of(s, l->left+x, l->top+y, l->feet[at]);
        if (!see) continue;
        int is = codes[at]/shift % LIGHT_STEPS, v = (int)(f->step[d2]*see/255);
        if (v > is) codes[at] = (uint16_t)(codes[at] + (v - is)*shift);
        if (aims && d2 < AIM_FAR) aim_add(&aims[at], v, d2, cx-x, cy-y);
    }
}

static inline void sight_glow(const LightLayer *l, GlowDot *dots, const GlowFall *f, int cx, int cy, const LightSight *s)
{
    int reach = f->reach;
    int y0 = cy - reach < 0 ? 0 : cy - reach, y1 = cy + reach >= l->h ? l->h-1 : cy + reach;
    int x0 = cx - reach < 0 ? 0 : cx - reach, x1 = cx + reach >= l->w ? l->w-1 : cx + reach;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        int d2 = (x-cx)*(x-cx) + (y-cy)*(y-cy), at = y*l->stride + x;
        if (d2 > reach*reach + 2*reach) continue;
        GlowDot g = d2 < GLOW_REACH*GLOW_REACH ? f->at[d2] : glow_at(&f->of, d2), *dot = &dots[at];
        unsigned see = g.light[0] | g.light[1] | g.light[2] ? sight_of(s, l->left+x, l->top+y, l->feet[at]) : 0;
        /* (the halo is in the air before it all) */
        for (int k = 0; k < 3; k++) { glow_add(&dot->light[k], g.light[k]*see/255); glow_add(&dot->halo[k], g.halo[k]); }
    }
}
#endif
