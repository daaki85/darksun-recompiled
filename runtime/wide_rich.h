/* Richer colors on the wide map (Dark Sun Recompiled alone; wide_rich.c works them out).
 *
 * The games' maps are drawn in 256 colors. In full color each dot can have a shade of its own, so each area gets a sheet of
 * small changes, a red, green and blue one for each dot of its map: slow shifts of color in sand and dirt, bricks and paving stones
 * each a little different, cliffs lit at the rim and darker at the foot, things rounded by the light, water deeper away from
 * its shore, lava hotter in the middle, and the glow of fire and lava on what is near. Every dot stays where it was drawn and keeps its number; only
 * the color shown is changed. The sheet belongs to the map as the area's file has it: where something else stands (a person, an opened door) the
 * number differs, and the dot is shown as it always was. */
#ifndef WIDE_RICH_H
#define WIDE_RICH_H
#include <stdint.h>
#include <stddef.h>

enum { RICH_W = 2048, RICH_H = 1568, RICH_ONE = 128 };

/* The two layers of an area: its ground with its walls, and the things on it (number 0: none there). */
typedef struct {
    int region, sequel;
    uint8_t number[2][RICH_H][RICH_W];
    uint8_t change[2][RICH_H][RICH_W][3];       /* (red, green, blue: rich_times) */
    uint8_t glow[2][RICH_H][RICH_W];            /* (how much light of lava, and of fire, falls there) */
    uint8_t is[RICH_H][RICH_W], like[256];      /* (lava, water or fire there, and which numbers are such: their pictures move) */
} RichMap;

/* What a byte of a change multiplies by, in 1024ths, and what a glow adds to that (red, green, blue). */
extern uint16_t rich_times[256], rich_glow[256][3];

/* Work out the sheet of an area from its own file, FILES[0], and those of the pictures (the first that has a chunk is used).
 * 0: they can't be read. It takes about a second, and touches nothing but MAP. */
int rich_make(RichMap *map, int sequel, const char *const *files, int count);

/* The game has opened a file (dos.c): NAME as it asked, PATH on the disk. An area's own starts the work on its sheet, on a thread of
 * its own; by the time the map is drawn it is mostly there. Nothing is done till rich_start. */
void rich_opened(const char *name, const char *path);
void rich_start(int sequel);
/* The sheet of area REGION, or NULL while there is none. The caller keeps it till it asks again. */
const RichMap *rich_sheet(int region);

/* COLOR, that of NUMBER at X, Y of the area, with its change. FIRES, of 256: how much of the light of fires (by night the map's own lights do it). */
static inline uint32_t rich_color(const RichMap *m, int x, int y, uint8_t number, uint32_t color, unsigned fires)
{
    if ((unsigned)x >= RICH_W || (unsigned)y >= RICH_H) return color;
    int layer = m->number[1][y][x] == number;
    if (!number) return color;
    if (!layer && m->number[0][y][x] != number) {
        if (!(m->is[y][x] & m->like[number])) return color;
        layer = m->number[1][y][x] != 0;
    }
    const uint8_t *change = m->change[layer][y][x];
    const uint16_t *lava = rich_glow[m->glow[0][y][x]], *fire = rich_glow[m->glow[1][y][x]*fires >> 8];
    unsigned c[3], most = 0;
    for (int k = 0; k < 3; k++) {
        c[k] = (color >> (16 - 8*k) & 255) * (unsigned)(rich_times[change[k]] + lava[k] + fire[k]) >> 10;
        if (c[k] > most) most = c[k];
    }
    if (most > 255) for (int k = 0; k < 3; k++) {       /* (too bright: mostly dimmed as one, so its color stays) */
        unsigned cut = c[k] > 255 ? 255 : c[k];
        c[k] = (3*(c[k]*255/most) + cut) >> 2;
    }
    return 0xFF000000 | c[0] << 16 | c[1] << 8 | c[2];
}
#endif
