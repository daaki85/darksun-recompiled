/* Richer colors on the wide map (Dark Sun Recompiled alone; wide_rich.c works them out).
 *
 * The games' maps are drawn in 256 colors. In full color each dot can have a shade of its own, so each area gets a sheet of
 * small changes, a red, green and blue one for each dot of its map: slow shifts of color in sand and dirt, bricks and paving stones
 * each a little different, cliffs lit at the rim and darker at the foot, things rounded by the light, water deeper away from
 * its shore, lava hotter in the middle, and the glow of fire and lava on what is near. Every dot stays where it was drawn and keeps its number; only
 * the color shown is changed. The sheet belongs to the map as the area's file has it: where something else stands (a person, an opened door) the
 * number differs, and the dot is shown as it always was. The shade beside a thing goes when the thing does. */
#ifndef WIDE_RICH_H
#define WIDE_RICH_H
#include <stdint.h>
#include <stddef.h>
#include "wide_sun.h"
#include "wide_relief.h"

enum { RICH_W = 2048, RICH_H = 1568 };

/* A dot of an area, in its two layers: the ground with its walls, and the things on it (number 0: none there). One dot's parts lie
 * together, for the picture asks for them half a million times. */
typedef struct {
    uint8_t number[2];
    uint8_t fire;                               /* (how much light of fire falls there: rich_glow) */
    uint8_t is;                                 /* (lava, water or fire: their pictures move) */
    uint16_t gain[2][3];                        /* (what its red, green and blue are multiplied by, in 1024ths) */
    uint8_t shade;                              /* (that of a thing which stands beside it, in 255ths: rich_shade) */
    int8_t dx, dy;                              /* (where the nearest dot of that thing is, from here) */
    uint8_t gone;                               /* (a thing's dot: the ground under it was last seen there, not the thing) */
} RichDot;
enum { RICH_REACH = 24 };                       /* (a thing's shade is on dots no further from it than this) */
/* A thing that throws a shadow from a light beside it: the middle of its foot from the corner of its picture (W wide), half of its width there, how tall. */
typedef struct { int16_t dx, dy, x, y, w, half, tall; Cut *cut; } RichPost;
enum { RICH_POSTS = 1024, RICH_OBJECTS = 32768 };
typedef struct {
    unsigned turns;                             /* (how many dots' GONE has changed so far: the shade round each is another now) */
    int region, sequel;
    uint8_t like[256];                          /* (which numbers are lava, water or fire) */
    RichDot dot[RICH_H][RICH_W];
    int posts;                                  /* (rich_free lets go of their outlines) */
    uint16_t post_of[RICH_OBJECTS], post_of_picture[65536];     /* (an object's place in POST, from 1; and the same by its picture) */
    RichPost post[RICH_POSTS];
    uint8_t slim[RICH_H/16*(RICH_W/16)];        /* (1: a square where such a thing stands on one foot) */
    int has_relief;
    ReliefDot relief[RICH_H][RICH_W];           /* (each dot's slope, wide_relief.h: HAS_RELIEF, else as it came) */
} RichMap;

/* What a glow adds to a gain (red, green, blue). */
extern uint16_t rich_glow[256][3];
/* What a shade multiplies a gain by, in 1024ths. */
extern uint16_t rich_shade[256][3];
/* 255/V in 65536ths, for V up to the brightest there is (255 with a gain of twice, and lava and fire both at their most). */
enum { RICH_MOST = 1536 };
extern uint32_t rich_dims[RICH_MOST];

/* Work out the sheet of an area from its own file, FILES[0], and those of the pictures (the first that has a chunk is used).
 * 0: they can't be read, or no MAP is asked for. It takes about a second, and touches nothing but MAP; and SUN, if not NULL: what casts
 * shade there by the Loader's file SUN_FILE (sun_free it; NULL if the area isn't in it). */
int rich_make(RichMap *map, SunMap **sun, const char *sun_file, int sequel, const char *const *files, int count);

void rich_free(RichMap *map);

/* The game has opened a file (dos.c): NAME as it asked, PATH on the disk. An area's own starts the work on its sheet, on a thread of
 * its own; by the time the map is drawn it is mostly there. Nothing is done till rich_start. */
void rich_opened(const char *name, const char *path);
void rich_start(int sequel, int colors);        /* (COLORS 0: only for the shadows) */
/* The sheet of area REGION, or NULL while there is none. The caller keeps it till it asks again. */
RichMap *rich_sheet(int region);
SunMap *rich_sun(int region);                   /* (and what casts shade there) */

/* COLOR, that of NUMBER at X, Y of the area, with its change; and what stands there now is kept in M. FIRES, of 256: how much of the light of fires (by night the map's own lights do it).
 * SHADED: with the fixed soft shade beside what stands there (not where shadows follow the clock). */
static inline uint32_t rich_color(RichMap *m, int x, int y, uint8_t number, uint32_t color, unsigned fires, int shaded)
{
    if ((unsigned)x >= RICH_W || (unsigned)y >= RICH_H) return color;
    RichDot *dot = &m->dot[y][x];
    if (!number) return color;
    int layer = dot->number[1] == number;
    if (!layer && dot->number[0] != number) {
        if (!(dot->is & m->like[number])) return color;
        layer = dot->number[1] != 0;
    }
    if (dot->number[1] && dot->number[0] != dot->number[1] && (number == dot->number[0] || number == dot->number[1]) &&
        dot->gone != (number == dot->number[0])) { dot->gone = number == dot->number[0]; m->turns++; }
    const RichDot *thing = dot->shade && shaded ? dot + dot->dy*RICH_W + dot->dx : NULL;
    const uint16_t *shade = rich_shade[thing && !thing->gone ? dot->shade : 0];
    const uint16_t *gain = dot->gain[layer], *fire = rich_glow[dot->fire*fires >> 8];
    unsigned c[3], most = 0;
    for (int k = 0; k < 3; k++) {
        c[k] = (color >> (16 - 8*k) & 255) * (((unsigned)gain[k]*shade[k] >> 10) + fire[k]) >> 10;
        if (c[k] > most) most = c[k];
    }
    uint32_t dims = most > 255 ? rich_dims[most < RICH_MOST ? most : RICH_MOST-1] : 0;
    if (dims) for (int k = 0; k < 3; k++) {       /* (too bright: mostly dimmed as one, so its color stays) */
        unsigned cut = c[k] > 255 ? 255 : c[k];
        c[k] = (3*(c[k]*dims >> 16) + cut) >> 2;
    }
    return 0xFF000000 | c[0] << 16 | c[1] << 8 | c[2];
}
#endif
