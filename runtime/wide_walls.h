/* What stops the light of fires, torches and lanterns on the wide map (Dark Sun Recompiled alone; wide_walls.c works it out).
 *
 * The games' lights shine through everything. Here a wall or a shut door keeps the light on its own side, a gap or a window lets
 * it through, and people and things throw a soft shadow away from each light. The walls are the squares nobody walks or sees through
 * in the game's own map of ways as it is at this moment, so a door that opens lets the light out. The same map leaves most of the windows open to sight. */
#ifndef WIDE_WALLS_H
#define WIDE_WALLS_H
#include "wide_cut.h"
#include "wide_glow.h"
#include "wide_light.h"
#include "wide_relief.h"
#include <stdint.h>

enum { WALLS_COLUMNS = 128, WALLS_ROWS = 98, WALLS_SQUARE = 16 };
/* Where the Loader finds "WALL" while they do: in the BIOS's unused bytes after the program's name. Who stands behind a wall stands in the dark by its rules too then
 * (worldlights.py). */
enum { WALLS_AT = 0xFFFD4 };
enum { SIGHT_CELL = 4, SIGHT_REACH = 256, SIGHT_SIDE = 2*SIGHT_REACH/SIGHT_CELL + 2 };

/* What a light at X, Y of the area reaches, in 255ths, a number for every fourth dot from OX, OY on. WHOLE: all there is.
 * On the ground the shadows of people and things are drawn from their outlines, dot by dot: there OPEN is what the walls alone let through, and CAST how much of that
 * the shadows leave, from X-REACH, Y-REACH on (NULL: all). SEE and the others have such a shadow as one soft wedge, for what stands in it. */
typedef struct LightSight {
    int x, y, reach, ox, oy, n, whole;
    unsigned walls;                             /* (the walls it was worked out for) */
    const struct LightSight *open;
    const uint8_t *cast;
    uint8_t see[SIGHT_SIDE][SIGHT_SIDE];
    uint8_t over[SIGHT_SIDE][SIGHT_SIDE];       /* (what the wall over a doorway gets: what it gets on both sides of it) */
    uint8_t beside[SIGHT_SIDE][SIGHT_SIDE];     /* (what a wall that runs down the map gets: as the ground on the light's side of it) */
} LightSight;
/* Somebody or something that stands at X, Y of the area: half as wide as HALF tells twice, and its shadow so LONG and so DEEP (1: black).
 * CUT, if there is one: its outline, whose dot IN from the left stands at X (from the right if MIRRORED). */
typedef struct { int x, y, half, length; float deep; const Cut *cut; int in, mirrored; } LightPost;

/* Whether SQUARES (the game's map of ways) have a wall or a shut door at column C, row R: nobody walks through it, and nobody sees through it. */
enum { WALLS_SHUT = 0xC0 };
static inline int walls_shut(const uint8_t *squares, int c, int r)
{
    return (unsigned)c < WALLS_COLUMNS && (unsigned)r < WALLS_ROWS && (squares[r*WALLS_COLUMNS + c] & WALLS_SHUT) == WALLS_SHUT;
}

/* The area's squares now (the game's map of ways), but those of SLIM (a byte a square; NULL: none), where a tree or a pillar stands: it throws a shadow, no more. */
void walls_now(const uint8_t *squares, const uint8_t *slim);
/* The foot a dot at X, Y of the area is lit by, from what the sheet has of it (ReliefDot). A pillar in a wall that runs down the map is lit as that wall
 * (longer than one seen from the front is tall). */
unsigned wall_foot(int x, int y, unsigned foot);
/* What the light that stands on the ground at X, Y reaches, with POSTS in its way. Good till the next light_world (SIGHTS_MOST of them); NULL: everything. */
enum { SIGHTS_MOST = 64 };
/* Whether each of SQUARES (the map of ways, as walls_now last had it) is OPEN to the sky as its picture is to be lit. Shattered Lands' walls are pictures of the squares they stand on: one seen from the front is
 * as light as the ground before it, one that runs down the map as a room beside it. */
unsigned walls_turn(void);                       /* (another number each time one has come or gone) */
void walls_open(const uint8_t *squares, const uint8_t sky[WALLS_ROWS][WALLS_COLUMNS], uint8_t open[WALLS_ROWS][WALLS_COLUMNS]);
void walls_posts(const LightPost *posts, int count);
const LightSight *walls_sight(int x, int y, int reach);

static inline unsigned sight_at(const LightSight *s, const uint8_t (*see)[SIGHT_SIDE], int wx, int wy)
{
    int x = wx - s->ox, y = wy - s->oy;
    if (x < 0 || y < 0 || x/SIGHT_CELL >= s->n-1 || y/SIGHT_CELL >= s->n-1) return 0;
    unsigned fx = (unsigned)(x % SIGHT_CELL), fy = (unsigned)(y % SIGHT_CELL);
    const uint8_t *a = &see[y/SIGHT_CELL][x/SIGHT_CELL], *b = a + SIGHT_SIDE;
    return ((a[0]*(SIGHT_CELL-fx) + a[1]*fx)*(SIGHT_CELL-fy) + (b[0]*(SIGHT_CELL-fx) + b[1]*fx)*fy)/(SIGHT_CELL*SIGHT_CELL);
}
/* ... of a dot of a picture whose foot is FOOT dots below it (0: the ground itself; WALL_BESIDE: a wall that runs down the map; WALL_OVER: over a doorway): what stands in the light is lit whole, by where it stands. */
enum { WALL_OVER = 254 };
static inline unsigned sight_of(const LightSight *s, int wx, int wy, unsigned foot)
{
    if (!foot && s->cast) {
        int x = wx - s->x + s->reach, y = wy - s->y + s->reach, side = 2*s->reach + 1;
        unsigned see = sight_at(s->open, s->open->see, wx, wy);
        return (unsigned)x < (unsigned)side && (unsigned)y < (unsigned)side ? see*s->cast[y*side + x]/255 : see;
    }
    return foot == WALL_OVER ? sight_at(s, s->over, wx, wy) : foot == WALL_BESIDE ? sight_at(s, s->beside, wx, wy) : sight_at(s, s->see, wx, wy + (int)foot);
}

/* Where a layer W by H (rows STRIDE long) lies: its corner on the area, and its dots' FEET. */
typedef struct { int stride, w, h, left, top; const uint8_t *feet; } LightLayer;
/* light_shed and light_aim (AIMS NULL: not), and glow_shed (wide_light.h, wide_glow.h), as far as S lets the light through. */
void sight_shed(const LightLayer *l, uint16_t *codes, LightAim *aims, const LightFall *f, int cx, int cy, int shift, const LightSight *s);
void sight_glow(const LightLayer *l, GlowDot *dots, const GlowFall *f, int cx, int cy, const LightSight *s);
#endif
