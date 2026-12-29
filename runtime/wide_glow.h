/* Colored light and glows on the wide map at night, at dusk and indoors (Dark Sun Recompiled alone; a trial, 2026-12-29).
 *
 * wide_light.h gives a dot the light of the flames near it, as the helper's rings do. This adds what is left of that light
 * further off, in the light's own color, and a faint halo round the flame itself. A layer beside the light's codes, red, green and
 * blue in 255ths a dot: LIGHT, a part of the dot's daylight color that comes on top of the color it shows, so lights of
 * two colors mix where they meet, and HALO, light in the air, the same over anything. */
#ifndef WIDE_GLOW_H
#define WIDE_GLOW_H
#include <math.h>
#include <stdint.h>
#include <string.h>

typedef struct { uint8_t light[3], halo[3]; } GlowDot;

/* One source: how far its light and its halo reach in map dots, how strong each is at the flame (0 to 1), and its color. */
typedef struct { float reach, halo_reach, light, halo, rgb[3]; } GlowSource;

static inline void glow_add(uint8_t *to, float v)
{
    int sum = *to + (int)(v*255 + .5f);
    *to = (uint8_t)(sum > 255 ? 255 : sum);
}

/* The source S at (CX, CY) on a layer W by H. */
static inline void glow_shed(GlowDot *dots, int stride, int w, int h, const GlowSource *s, int cx, int cy)
{
    int reach = (int)(s->reach > s->halo_reach ? s->reach : s->halo_reach);
    int y0 = cy - reach < 0 ? 0 : cy - reach, y1 = cy + reach >= h ? h-1 : cy + reach;
    int x0 = cx - reach < 0 ? 0 : cx - reach, x1 = cx + reach >= w ? w-1 : cx + reach;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        float d2 = (float)((x-cx)*(x-cx) + (y-cy)*(y-cy));
        float a = 1 - d2/(s->reach*s->reach), b = 1 - d2/(s->halo_reach*s->halo_reach);
        if (a <= 0 && b <= 0) continue;
        a = a > 0 ? a*a*a*s->light : 0;
        b = b > 0 ? b*b*b*s->halo : 0;
        GlowDot *dot = &dots[y*stride + x];
        for (int k = 0; k < 3; k++) { glow_add(&dot->light[k], a*s->rgb[k]); glow_add(&dot->halo[k], b*s->rgb[k]); }
    }
}

/* SHOWN, a dot's color in its light, with the glow on it; DAY is its color by daylight. No channel goes past the daylight's
 * by the light, only by the halo. */
static inline uint32_t glow_color(uint32_t shown, uint32_t day, const GlowDot *g)
{
    uint32_t out = shown & 0xFF000000;
    for (int k = 0; k < 3; k++) {
        int at = 16 - 8*k, is = shown >> at & 255, full = day >> at & 255;
        int v = is + full*g->light[k]/255;
        if (v > full) v = is > full ? is : full;
        v += (255 - v)*g->halo[k]/255;
        out |= (uint32_t)v << at;
    }
    return out;
}
#endif
