/* wide_things.h: the game's things and its draw list, read from a guest's memory (wide_things.c).
 * Pure reads: nothing here writes, and nothing is kept between calls. */
#ifndef DS_WIDE_THINGS_H
#define DS_WIDE_THINGS_H
#include "runtime.h"

/* The things (the map's figures and objects): Shattered Lands' from DS:6694h, 20h bytes each;
 * Ravager's from DS:67BBh, 25h bytes each. */
enum { SL_THINGS = 0x6694, SL_THING_SIZE = 0x20, SL_THINGS_MAX = 520,
       RAV_THINGS = 0x67BB, RAV_THING_SIZE = 0x25, RAV_THINGS_MAX = 0x140 };

/* Whose things: the memory read (the game's, or a pass's copy), its data segment, which game. */
typedef struct { CPU *cpu; unsigned ds; int ravager; } Things;

/* The draw list's head (SL DS:6690h with DS:1F72h entries, Ravager DS:67B7h with DS:264Eh): COUNT
 * entries of 8 bytes at SEG:OFF (x, y of the feet, 2 bytes of the look, the thing's number). */
typedef struct { unsigned off, seg, count; } DrawList;
DrawList draw_list(Things g);

/* Where thing N is in the data segment. */
unsigned thing_at(Things g, unsigned n);

/* What thing N looks like now: its cache slot, frame (with its width and
 * height) and picture, folded into one word. */
unsigned thing_pose(Things g, unsigned n);
#endif
