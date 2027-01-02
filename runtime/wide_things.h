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

/* How thing N is drawn: not at all, still, on its way through a walk or a blow, or at rest on a step that goes on to the
 * next (the Obsidian Edition's idle.py: flag 8, a bit the games don't use). Such steps stand in a row for each way a figure looks:
 * STANCE names the row (its first step and the script), MS says how long the step lasts. */
enum { THING_NOWHERE, THING_STILL, THING_IDLE, THING_BUSY };
typedef struct { int how; unsigned stance, ms; } ThingRest;
ThingRest thing_rest(Things g, unsigned n);

/* The upper left corner of the frame thing N shows, on the map, and its size. */
typedef struct { int x, y, w, h; } ThingPlace;
ThingPlace thing_place(Things g, unsigned n);

/* The same for an entry of the draw list: thing N with its foot at X,Y, LIFT dots above it (a crown over its trunk, the cloth of a banner over its pole), and the
 * entry's FLAGS. The place above is that high already; an entry that draws the thing somewhere else (flag 20h) has only its foot. */
ThingPlace thing_listed(Things g, unsigned n, int x, int y, int lift, unsigned flags);

/* The number of the picture thing N shows, and which of its frames. */
unsigned thing_frame(Things g, unsigned n);
unsigned thing_picture(Things g, unsigned n);

/* The picture on the screen. The thing keeps the number of its walking picture through its attacks, which are in another:
 * Shattered Lands' in the next number, Ravager's under the same number as a CBMP, told here by COMBAT_PICTURE. */
enum { COMBAT_PICTURE = 0x10000 };
unsigned thing_shown(Things g, unsigned n);
#endif
