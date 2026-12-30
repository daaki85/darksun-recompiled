/* Pictures painted in more colors than a palette holds (paints.c): any frame the games draw, on the map, in the windows, on the pointer or in a
 * story scene. The Loader's files say what color each dot of such a frame has, and for a dot whose number the game runs through its
 * palette (fire, water, magic) one for each step. The games, the 4:3 view and DOSBox keep the frame's numbers. */
#ifndef PAINTS_H
#define PAINTS_H
#include <stdint.h>
#include "shines.h"

/* A painted dot's number to show (own_ink): PAINT_FIRST and its color's place, after the shines. INK_COLORS: all there can be. */
enum { PAINT_FIRST = SHINE_COLORS, INK_COLORS = 1 << 16, PAINT_MOST = INK_COLORS - PAINT_FIRST };

/* What a place's color does: it belongs to a palette that isn't on the screen (the dot shows its plain number); it moves; the
 * palette is a story scene's. */
enum { PAINT_OFF = 1, PAINT_MOVES = 2, PAINT_SCENE = 4 };
#define PAINT_IS(ink) (paint_is[(ink) - PAINT_FIRST])
extern uint32_t paint_color[PAINT_MOST];        /* (the colors as they are now, 0xFFRRGGBB: paints_now) */
extern uint8_t paint_is[PAINT_MOST];
extern unsigned paint_turn;                     /* (another when they are, but for those that move) */
extern unsigned paint_news;                     /* (paints_known's) */

/* Whether the files (the SEQUEL's or Shattered Lands') have frames; they are looked at four times a second at most, and *NEWS changes when there are more. */
int paints_known(int sequel, unsigned *news);
/* Into INK (W by H) the number to show for each painted dot of the frame whose unpacked numbers are PIXELS. 0: not a frame of the files. */
int paints_ink(const uint8_t *pixels, unsigned w, unsigned h, uint16_t *ink);
/* INKS for a story scene's screen, PIXELS (320 by 200): the dots that have none and are the same in one of the last two scene pictures drawn. */
void paints_scene(const uint8_t *pixels, uint16_t *inks);
/* The colors as PAL's 256 are now: faded with them, and each that moves at its step. Before a picture, on the window's thread. */
void paints_now(const uint32_t *pal);
/* The windows' colors from PAINT_FIRST on: paints_now's. */
void paints_window(uint32_t *pal);
/* The color at PLACE as it was painted, no fade on it. */
uint32_t paint_unfaded(unsigned place);
/* The color at PLACE as Wake's lighter map has it (wide_lift.h). */
uint32_t paint_lifted(unsigned place);
#endif
