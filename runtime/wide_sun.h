/* Shadows that follow the clock on the wide map (Dark Sun Recompiled alone; wide_sun.c works them out).
 *
 * The games' artists painted the shade of walls into the ground as it falls in the afternoon, and the Obsidian Edition's helpers cast every
 * figure's the same way at any hour. Here, under the open sky, that shade is taken off again and cast anew for the hour: long and
 * to the left in the morning, short at noon, to the right by dusk. In the evening and before dawn one moon casts a fainter one;
 * from midnight to 3:00 there is none. Under a roof nothing changes.
 *
 * What stands where under the sky, how tall, and which painted colors are shade of which, the Loader tells in SUNSHADE.DAT
 * (dsloader/sunshade.py; the sequel's is SUNSHAD2.DAT), and the hour in the BIOS's unused bytes after the lights' (SUN_AT). Without either all is as it was. */
#ifndef WIDE_SUN_H
#define WIDE_SUN_H
#include <stdint.h>
#include <string.h>
#include "own_colors.h"
#include "wide_cut.h"
#include "wide_things.h"

enum { SUN_W = 2048, SUN_H = 1568, SUN_SQUARE = 16, SUN_OBJECTS = 32768 };
enum { SUN_OPEN = 1, SUN_TOP = 2 };
enum { SUN_AT = 0xFFFE8, SUN_SIZE = 8 };        /* ("SUN1", 1 + the minute of the day (0: no clock, 2 bytes), 0, and the sum of them all) */

/* How shadows fall now: LEAN dots to the right (below 0: left) for each dot of height, and half a dot down; how deep, in fifths of
 * the games' own shade. */
typedef struct { int on, minute; float lean; int strength, moon; } SunNow;
SunNow sun_now(const uint8_t *record);
int wide_sun_on(void);                          /* (DS_WIDE_SUN=0: none of it) */
enum { SUN_ROWS = 64 };                         /* (nothing casts a longer one than what is this tall) */
#define SUN_MOST 2.0f                           /* (the longest: LEAN's most, reached before 7:00 and after 17:00) */

/* An area under the sky. */
typedef struct { int y, x0, x1, height; } SunFoot;      /* (a stretch of ground a wall of HEIGHT stands on) */
typedef struct { uint16_t x, n; uint8_t up, tall; } SunRun;     /* (N dots from X, UP above the feet; TALL: and all above them, so high) */
typedef struct { int first, runs, w, bottom, dx, dy; Cut *cut; } SunThing;      /* (CUT: what stands on one foot, laid down whole; else its runs) */
typedef struct {
    int region, sequel, foots, foots_most, runs, runs_most, things, walls;
    uint8_t sky[SUN_H/SUN_SQUARE][SUN_W/SUN_SQUARE];    /* (OPEN, or the TOP of a wall, which has no shade on it; 0: a roof) */
    uint8_t part[SUN_H/SUN_SQUARE][SUN_W/SUN_SQUARE];   /* (1: a wall stands on part of the square) */
    uint8_t ground[SUN_H][SUN_W], lift[SUN_H][SUN_W];   /* (the ground's numbers as painted; and as they are out of the shade, 0: the same) */
    float left[3];                                      /* (what a whole shadow leaves of red, green and blue here: soft_fall's) */
    uint8_t still[SUN_H][SUN_W];                        /* (how deep it is in the shade of a wall or a thing now, in 255ths) */
    int16_t of[SUN_OBJECTS];                            /* (an object's place in THING, from 1) */
    int16_t of_picture[65536];                          /* (the same by its picture: what can be used, a stall or a tent, is one of the game's things, which know no object) */
    SunThing thing[1024];
    SunFoot *foot;
    SunRun *run;
    uint8_t *solid;                                     /* (while it is made: the walls that are pictures) */
} SunMap;

/* Making one, on the thread that works out the area's colors: the Loader's file at PATH says whether REGION has any (else NULL). Then each kind of
 * thing as it is first met (its picture BMP, W by H DOTS, 0 none, hung at DX, DY), each one placed, and last the ground: its NUMBERS, its
 * SQUARES as the games' map of ways has them (192 and up: a wall), and the area's COLORS. */
SunMap *sun_make(const char *path, int sequel, unsigned region);
void sun_kind(SunMap *m, unsigned object, unsigned bmp, const uint8_t *dots, int w, int h, int dx, int dy);
void sun_placed(SunMap *m, unsigned object, const uint8_t *dots, int w, int h, int x, int y, int mirrored);
void sun_ground(SunMap *m, const uint8_t *numbers, const uint8_t *squares, const float colors[256][3]);
void sun_free(SunMap *m);
/* By the same file, for any area: how the picture BMP stands, on one foot or as deep as it is wide (0: it casts no shadow), and how OBJECT is a wall, seen
 * from the front or one that runs up the screen (0: it is none). After sun_read, on the same thread. */
enum { SUN_STANDS = 1, SUN_BULKY = 2, SUN_FACE = 1, SUN_SIDE = 2 };
int sun_read(const char *path);
int sun_casts(unsigned bmp);
int sun_wall(unsigned object);

/* The shade of all that stands in the area G shows, as it falls NOW. */
void sun_cast(SunMap *m, Things g, SunNow now);
/* A figure's shadow into a view's OUT (320 by 200, its corner at LEFT, TOP), from its outline, whose lowest row is Y and left edge X. */
void sun_figure(uint8_t *out, const Cut *cut, int x, int y, int mirrored, float lean, int left, int top);
/* A view's floor at LEFT, TOP: the shade in its MARKS and NUMBERS taken off where the sky is, and the hour's put there: STILL's and FIGURES'. */
int sun_floor(const SunMap *m, DotMark *marks, const uint8_t *numbers, const uint8_t *figures, SunNow now, int left, int top);

static inline int sun_sky(const SunMap *m, int x, int y)
{
    return m && (unsigned)x < SUN_W && (unsigned)y < SUN_H ? m->sky[y/SUN_SQUARE][x/SUN_SQUARE] : 0;
}
/* The number the game's page has at X, Y where the map's ground is NUMBER there: the painted one, if its shade was taken off (sun_floor). */
static inline uint8_t sun_painted(const SunMap *m, int x, int y, uint8_t number)
{
    if (x < 0 || y < 0 || x >= SUN_W || y >= SUN_H || !m->lift[y][x] || m->lift[y][x] != number) return number;
    return m->ground[y][x];
}
#endif
