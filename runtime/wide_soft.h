/* Shade, dust and see-through figures in full color on the wide map (Dark Sun Recompiled alone).
 *
 * The Obsidian Edition's helpers draw all three by changing a dot's number for another of the same 256: a shadow for the nearest to
 * a darker one, a puff of dust by a pattern of dots to a lighter one, a hidden figure for the nearest to half it and half the ground.
 * The map keeps those numbers, and beside each such dot stands what was done to it (its mark, own_colors.h): the number that was
 * there first, how deep the shade is, how thick the dust, whose figure stands over it. The color shown is worked out from
 * these: so a shadow has the colors of its own ground, a puff is one soft cloud and what is behind a hidden figure is seen through it. */
#ifndef WIDE_SOFT_H
#define WIDE_SOFT_H
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "own_colors.h"
#include "shines.h"
#include "paints.h"
#include "wide_light.h"

/* In a mark, and in the same bits of a dot's KEY, its number to show (0 to 767) and what is done to that number's color:
 * SHADE in fifths of a shadow, DUST in eighths of a dot of dust, GHOST the figure's own number (1 to 511: from OWN_FIRST on its picture's own).
 * With MARK_SHINE a magic item's shine stands in the bits of DUST and GHOST, which then can't be on it. */
enum { SHADE_AT = 10, SHADE_ONE = 5, SHADE_MOST = 15, DUST_AT = 16, DUST_ONE = 8, DUST_MOST = 31, GHOST_AT = 22, KEY_NUMBER = 1023 };
#define SOFT_SHADE ((DotMark)SHADE_MOST << SHADE_AT)
#define SOFT_DUST ((DotMark)DUST_MOST << DUST_AT)
#define SOFT_GHOST ((DotMark)511 << GHOST_AT)
#define SOFT_PAINT ((DotMark)0xFFFF << MARK_PAINT)
#define SOFT_GHOST_PAINT ((DotMark)0xFFFF << MARK_GHOST)
#define SOFT_ALL (SOFT_SHADE | SOFT_DUST | SOFT_GHOST | MARK_SHINE | SHINE_KIND | SOFT_PAINT | SOFT_GHOST_PAINT)
/* After the numbers in a row of colors: what dust goes toward (white, in the row's light). */
enum { SOFT_WHITE = OWN_ALL, SOFT_COLORS = OWN_ALL + 1 };

/* What a whole shadow leaves of a color's red, green and blue: in Shattered Lands what the shade its artists painted beside their walls
 * leaves (warm: the red least darkened), in the sequel, whose own is even, the helper's DARK. And how far one dot of dust goes toward white (dust.py and ravlog.py's
 * steps).
 * In 256ths, by how much of it there is. */
static uint16_t soft_left[SHADE_MOST+1][3], soft_dust[DUST_MOST+1];
static const float soft_whole[2][3] = {{.83f, .69f, .72f}, {.74f, .74f, .74f}};
static inline void soft_fall(const float *left)
{
    for (int i = 0; i <= SHADE_MOST; i++)
        for (int k = 0; k < 3; k++) soft_left[i][k] = (uint16_t)(256*powf(left[k], (float)i/SHADE_ONE) + .5f);
}
static inline void soft_steps(int sequel)
{
    soft_fall(soft_whole[sequel != 0]);
    for (int i = 0; i <= DUST_MOST; i++) soft_dust[i] = (uint16_t)(256*(1 - powf(sequel ? .8f : .55f, (float)i/DUST_ONE)) + .5f);
}

/* The color of a painted dot, its INK's, in the light of ROW (one of LIGHT_ROW: wide_light.h), or that of its NUMBER where the ink isn't to be had. */
static inline uint32_t soft_painted(const uint32_t *row, unsigned ink, unsigned number)
{
    if (PAINT_IS(ink) & PAINT_OFF) return row[number];
    uint32_t color = number >= LIFT_FIRST ? paint_lifted(ink - PAINT_FIRST) : paint_color[ink - PAINT_FIRST];
    return light_painted(row, color, number);
}

/* The color of KEY in a row of SOFT_COLORS (with a painted dot in it, one of LIGHT_ROW). */
static inline uint32_t soft_color(const uint32_t *row, DotMark key)
{
    uint32_t color = row[key & KEY_NUMBER];
    if (!(key & SOFT_ALL)) return color;
    unsigned ink = key >> MARK_PAINT & 0xFFFF, ghost_ink = (unsigned)(key >> MARK_GHOST);
    if (ink) color = soft_painted(row, ink, key & KEY_NUMBER);
    unsigned shade = key >> SHADE_AT & SHADE_MOST, dust = key >> DUST_AT & DUST_MOST, ghost = key >> GHOST_AT & 511;
    int kind = key & MARK_SHINE ? (int)(key >> SHINE_AT & (SHINE_MOST-1)) : -1;
    if (kind >= 0) dust = ghost = 0;
    if (shade) color = 0xFF000000 | (((color >> 16 & 255)*soft_left[shade][0] << 8) & 0xFF0000) |
                       (((color >> 8 & 255)*soft_left[shade][1]) & 0xFF00) | ((color & 255)*soft_left[shade][2] >> 8);
    if (dust) color = color_mix(color, row[SOFT_WHITE], soft_dust[dust]);
    if (ghost) color = color_mix(color, ghost_ink ? soft_painted(row, ghost_ink, ghost) : row[ghost], 128);
    if (kind >= 0) color = color_mix(color, shine_color[kind], shine_part[kind]);       /* (a magic light of its own: by night too) */
    return color;
}

/* MARK of a dot that showed NUMBER, which shade or dust has just changed (AT, ONE, MOST: one of them, as above; TIMES over). */
static inline DotMark soft_more(DotMark mark, uint8_t number, int at, unsigned one, unsigned most, unsigned times)
{
    if (mark & MARK_SHINE) mark &= ~((DotMark)MARK_SHINE | SHINE_KIND);
    unsigned now = (mark >> at & most) + one*times;
    if (!(mark & (OWN_NUMBER | OWN_AREA))) mark = (mark & ~(DotMark)255) | OWN_AREA | number;
    return (mark & ~((DotMark)most << at)) | (DotMark)(now > most ? most : now) << at;
}
static inline DotMark soft_shaded(DotMark mark, uint8_t number) { return soft_more(mark, number, SHADE_AT, SHADE_ONE, SHADE_MOST, 1); }
static inline DotMark soft_dusted(DotMark mark, uint8_t number, unsigned times) { return soft_more(mark, number, DUST_AT, DUST_ONE, DUST_MOST, times); }
/* ... and over which the see-through figure's dot GHOST (1 to 511, from bit 16 on its ink if it is painted) lies. */
static inline DotMark soft_ghosted(DotMark mark, uint8_t number, uint32_t ghost)
{
    return (soft_more(mark, number, DUST_AT, 0, DUST_MOST, 0) & ~(SOFT_GHOST | SOFT_GHOST_PAINT)) | (DotMark)(ghost & 511) << GHOST_AT | (DotMark)(ghost >> 16) << MARK_GHOST;
}

/* What shade and dust have made of each number so far, the last SOFT_PAIRS for each (0: none). */
enum { SOFT_PAIRS = 4 };
typedef struct { uint8_t to[256][SOFT_PAIRS]; } SoftPairs;
static inline void soft_learn(SoftPairs *p, uint8_t from, uint8_t to)
{
    uint8_t *is = p->to[from];
    for (int i = 0; i < SOFT_PAIRS; i++) if (is[i] == to) return;
    memmove(is + 1, is, SOFT_PAIRS - 1);
    is[0] = to;
}

/* The number the map's dot had before shade and dust changed it: beside it in its mark, if they did. */
static inline uint8_t soft_number(DotMark mark, uint8_t number)
{
    return (mark & (OWN_AREA | MARK_SHINE)) == OWN_AREA ? (uint8_t)mark : number;
}

/* NUMBER, what shade or dust makes of it, and what the next makes of that (dust in a shadow, puff over puff), into IS; how many. */
enum { SOFT_MOST = 24 };
static inline int soft_forms(const SoftPairs *p, uint8_t number, uint8_t is[SOFT_MOST])
{
    int n = 1;
    is[0] = number;
    for (int i = 0; i < n; i++) for (int k = 0; k < SOFT_PAIRS && n < SOFT_MOST; k++) {
        uint8_t next = p->to[is[i]][k];
        if (next && !memchr(is, next, (size_t)n)) is[n++] = next;
    }
    return n;
}

/* Whether a dot whose mark is MARK and whose number NUMBER differs from what the game shows there, SHOWN, by shade or dust alone, of a
 * moment before or after: then the map's soft one stands. NIGHT: the night's BANDS tables of 256, through which the game's was changed (NULL: day). */
static inline int soft_only(const SoftPairs *p, DotMark mark, uint8_t number, uint8_t shown, const uint8_t *night, int bands)
{
    uint8_t is[SOFT_MOST];
    int n = soft_forms(p, soft_number(mark, number), is);
    for (int i = 0; i < n; i++) {
        if (!night && is[i] == shown) return 1;
        for (int b = 0; night && b < bands; b++) if (night[256*b + is[i]] == shown) return 1;
    }
    return 0;
}

/* A view's floor, its walls and things not drawn yet: MARKS and the NUMBERS shown, 320 by 200. A shadow's edge becomes soft over a dot each
 * way, and the pattern of a puff's dots one cloud: each dot of ground takes the dust near it. TAKES (256; NULL: no dust) says which
 * numbers dust shows on: not stone, nor water. A dot changed by neither keeps its mark. 0: nothing here to do. */
enum { SOFT_REACH = 4 };
static inline int soft_floor(DotMark *marks, const uint8_t *numbers, const uint8_t *takes)
{
    static uint8_t shade[200][320], dust[200][320], next[200][320];
    static const uint8_t near_by[SOFT_REACH+1] = {16, 14, 9, 5, 2};
    int x0 = 320, y0 = 200, x1 = -1, y1 = -1, dusty = 0;
    for (int y = 0; y < 200; y++) for (int x = 0; x < 320; x++) {
        DotMark m = marks[y*320 + x];
        shade[y][x] = m >> SHADE_AT & SHADE_MOST;
        dust[y][x] = m >> DUST_AT & DUST_MOST;
        if (!shade[y][x] && !dust[y][x]) continue;
        dusty |= dust[y][x];
        if (x < x0) x0 = x;
        if (x > x1) x1 = x;
        if (y < y0) y0 = y;
        y1 = y;
    }
    if (x1 < 0) return 0;
    int reach = dusty && takes ? SOFT_REACH : 1;
    x0 = x0 > reach ? x0-reach : 0; x1 = x1+reach < 319 ? x1+reach : 319;
    y0 = y0 > reach ? y0-reach : 0; y1 = y1+reach < 199 ? y1+reach : 199;
    /* (dust: across first, then down; what is past the view's side counts as what is there already) */
    if (reach > 1) for (int down = 0; down < 2; down++) {
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
            unsigned sum = 0, whole = 0;
            for (int d = -SOFT_REACH; d <= SOFT_REACH; d++) {
                int nx = down ? x : x+d, ny = down ? y+d : y;
                if (nx < 0 || nx > 319 || ny < 0 || ny > 199) continue;
                unsigned part = near_by[d < 0 ? -d : d];
                sum += part*dust[ny][nx] * (down ? 1u : 8u);        /* (in eighths of an eighth on the way) */
                whole += part;
            }
            sum = (sum*2 + whole) / (whole*2);
            next[y][x] = (uint8_t)(down ? (sum + 4)/8 : sum);
        }
        for (int y = y0; y <= y1; y++) memcpy(dust[y]+x0, next[y]+x0, (size_t)(x1-x0+1));
    }
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        unsigned sum = 0, whole = 0;
        for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
            if (x+dx < 0 || x+dx > 319 || y+dy < 0 || y+dy > 199) continue;
            unsigned part = (dx ? 1u : 2u) * (dy ? 1u : 2u);
            sum += part*shade[y+dy][x+dx];
            whole += part;
        }
        DotMark *m = &marks[y*320 + x];
        unsigned s = (sum + whole/2)/whole, was = *m >> DUST_AT & DUST_MOST, d = dust[y][x];
        if (d && !was && !(takes && takes[numbers[y*320 + x]])) d = 0;
        if (!s && !d && !(*m & (SOFT_SHADE | SOFT_DUST))) continue;
        *m = soft_more(*m, numbers[y*320 + x], SHADE_AT, 0, SHADE_MOST, 0) & ~(SOFT_SHADE | SOFT_DUST);
        *m |= (DotMark)s << SHADE_AT | (DotMark)d << DUST_AT;
    }
    return 1;
}
#endif
