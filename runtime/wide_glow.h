/* Colored light and glows on the wide map at night, at dusk and indoors (Dark Sun Recompiled alone, 2026-12-29).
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

/* How far each light goes by the Player's Handbook (Table 63, page 118), in map dots: a square is 16 dots and 5 feet (Combat &
 * Tactics page 11; the games' own 20-foot Fireball is four squares). By light_world's kinds, less one: torch 15 feet, hooded lantern
 * 30, continual light 60, candle 5, banked coals and magical darkness (0: the helper's own; the book names no coals), the
 * blue-white torch and lantern, campfire 35, bonfire 50. The Loader's worldlights.py has the same (BOOK, BOOK_FIRES). */
static const uint8_t glow_book[10] = {48, 96, 192, 16, 0, 0, 48, 96, 112, 160};
/* ... and where the Loader finds "BOOK" while they are used: in the BIOS's unused bytes, after the hour's light (wide_light.h). */
enum { BOOK_AT = 0xFFFE4 };

/* The kind (light_world's, a map thing's) of a fire by its PICTURE, 9 a campfire and 10 a bonfire: the signal pyre and Shattered
 * Lands' gate of flames; else KIND as it is. The Loader gives them a torch's or a lantern's, which the helper can draw. */
static inline unsigned fire_kind(unsigned kind, unsigned picture, int sequel)
{
    if (kind != 1 && kind != 2) return kind;
    if (picture == 8181 || (!sequel && (picture == 1636 || picture == 1637))) return 10;
    if (picture == 7010 || (picture > 8103 && picture < 8103 + 70) || (picture >= 23280 && picture < 23280 + 70)) return 9;
    return (sequel ? picture == 648 : picture == 43 || picture == 158 || picture == 260) ? 9 : kind;
}

/* One source: how far its light and its halo reach in map dots, how strong each is at the flame (0 to 1), and its color. */
typedef struct { float reach, halo_reach, light, halo, rgb[3]; } GlowSource;

static inline void glow_add(uint8_t *to, unsigned v)
{
    unsigned sum = *to + v;
    *to = (uint8_t)(sum > 255 ? 255 : sum);
}

/* What the source S gives at the square D2 of a distance. */
static inline GlowDot glow_at(const GlowSource *s, int d2)
{
    float a = 1 - (float)d2/(s->reach*s->reach), b = 1 - (float)d2/(s->halo_reach*s->halo_reach);
    GlowDot g;
    a = a > 0 ? a*a*a*s->light : 0;
    b = b > 0 ? b*b*b*s->halo : 0;
    for (int k = 0; k < 3; k++) {
        g.light[k] = (uint8_t)(a*s->rgb[k]*255 + .5f);
        g.halo[k] = (uint8_t)(b*s->rgb[k]*255 + .5f);
    }
    return g;
}

/* The same kept for the next light like it: the map is lit again at every redraw. A light made to reach further (DS_WIDE_GLOW) has its
 * dots past the table worked out one by one. */
enum { GLOW_REACH = 256 };
typedef struct { GlowSource of; int reach; GlowDot at[GLOW_REACH*GLOW_REACH]; } GlowFall;
static inline void glow_fall(GlowFall *f, const GlowSource *s)
{
    if (f->reach && !memcmp(&f->of, s, sizeof *s)) return;
    f->of = *s;
    f->reach = (int)(s->reach > s->halo_reach ? s->reach : s->halo_reach);
    for (int d2 = 0; d2 < GLOW_REACH*GLOW_REACH; d2++) f->at[d2] = glow_at(s, d2);
}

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
