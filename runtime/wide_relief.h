/* Light on uneven ground (Dark Sun Recompiled alone; wide_relief.c works an area's out, wide.c puts it on the map).
 *
 * The games' artists painted sand ripples, mud and paving stones with a light and a dark side, as the afternoon sun would fall on
 * them. Here each dot gets a slope, read from the drawing itself: what is light stands high and what is dark lies low. The painted
 * light is taken off again and the slope lit from where the light is: the sun or the moon of the hour, or a fire or lantern close by. In
 * the afternoon the ground looks as it was drawn. Wet ground and water throw a light back as glints, and lava's glow lies in the air
 * round it. DS_WIDE_RELIEF=0: none of it. */
#ifndef WIDE_RELIEF_H
#define WIDE_RELIEF_H
#include <stdint.h>

enum { RELIEF_W = 2048, RELIEF_H = 1568 };
/* A dot of an area: its slope to the right and down, in 127ths, on the ground and on the thing over it; how wet each is; and how much of
 * lava's glow is in the air there, all in 255ths; and how far below it the foot of the thing over it is (0: no thing; with
 * FOOT_FACE, a wall seen from the front; WALL_BESIDE: a wall that runs down the map, lit bit by bit as the ground beside it). */
enum { FOOT_MOST = 126, FOOT_FACE = 128, WALL_BESIDE = 255 };
typedef struct { int8_t slope[2][2]; uint8_t wet[2], halo, foot; } ReliefDot;

int wide_relief_on(void);
/* DOTS (RELIEF_W by RELIEF_H) from the two layers of NUMBERS, their COLORS, and what each dot IS (LAVA, WATER: bits). MUD: the area's brown ground is wet.
 * GOES_ON is asked now and then; 0: stop. */
int relief_make(ReliefDot *dots, const uint8_t *ground, const uint8_t *things, const uint8_t *is, int lava, int water, const float colors[256][3], int mud,
                int (*goes_on)(void));

/* Where a dot's light comes from: a sum of directions, each as long as its light is strong (1: whole). */
typedef struct { float x, y; } ReliefAim;
/* What the sun's or moon's part is now: how STRONG and where it stands (relief_sky); by the sun's LEAN (wide_sun.h), STRENGTH in fifths. */
typedef struct { float strong, x, y, up; int moon; } ReliefSky;
ReliefSky relief_sky(int on, float lean, int strength, int moon);

/* COLOR as the light falls on a dot of slope SLOPE that is WET, under OPEN of the sky (0 to 1), with FIRE from the lights near it (COOL: blue-white ones),
 * SHARE of the whole change (0 to 1). LEFT: how much of its light a fade has left COLOR (0 to 1): a glint is light laid on, and fades with it. */
uint32_t relief_color(uint32_t color, const int8_t slope[2], unsigned wet, const ReliefSky *sky, float open, ReliefAim fire, int cool, float share, float left);

/* COLOR with HALO (of 255) of lava's glow in the air before it. */
static inline uint32_t relief_halo(uint32_t color, unsigned halo)
{
    static const uint16_t glow[3] = {300, 118, 26};
    uint32_t out = 0xFF;
    if (!halo) return color;
    for (int k = 0; k < 3; k++) {
        /* (mostly light on the thing itself, so what is black stays black) */
        unsigned c = color >> (16-8*k) & 255;
        c += halo*glow[k]*(c + 12) >> 15;
        out = out << 8 | (c > 255 ? 255 : c);
    }
    return out;
}
#endif
