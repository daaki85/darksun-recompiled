/* What the player sees of the map, for the game itself: the Obsidian Edition's figures that move while they stand
 * (its playtest/idle/stepper.asm) do so only where they are seen, and the game knows its own 320x200 view alone.
 * Four words at 0040:00F4h, in the BIOS's area for programs' own notes: how far left of the game's view a figure's
 * corner can be and be seen, how wide that is altogether, how far above, and how high. The routine takes them each
 * time it runs, so the view may change at any flip. */
#ifndef WIDE_VIEW_H
#define WIDE_VIEW_H
#include "runtime.h"

enum { SEEN_VIEW = 0xF4, FIGURE_W = 72, FIGURE_H = 80, SEEN_MORE = 8 };   /* (the largest figure, whose corner is up left) */

/* The view shown is WIDTH by HEIGHT, the game's own LEFT dots from its left edge and TOP from its top. */
static inline void view_seen(CPU *cpu, int left, int top, int width, int height)
{
    mem_write16(cpu, 0x40, SEEN_VIEW, (uint16_t)(left + FIGURE_W));
    mem_write16(cpu, 0x40, SEEN_VIEW + 2, (uint16_t)(width + FIGURE_W + SEEN_MORE));
    mem_write16(cpu, 0x40, SEEN_VIEW + 4, (uint16_t)(top + FIGURE_H));
    mem_write16(cpu, 0x40, SEEN_VIEW + 6, (uint16_t)(height + FIGURE_H + SEEN_MORE));
}

/* What a point given to the game from the wide picture is (wide_place): the map's own, though the combat log's
 * panel lies there in the game's own screen; and one that only stands in for the ground under the hand, which the
 * game cannot be given (outside its view, or under its icons). The word after the view's holds it for the mod's
 * Loader (dsloader/combatlog.py, POINTER_PLACE): else it took the first for the log's, with no chance to hit over
 * a foe there and the wheel turning the log, and showed the second's own foe's chance to hit. */
/* With POINT_HAND the two bytes after it say where the hand itself is on the map, in fours of its dots right of and
 * below the corner of the view shown (the words at SEEN_VIEW): the Loader names the things nearest it while Alt is
 * held (dsloader/usable.py), all over the picture. PLACE has the three together: the word, and the bytes above it. */
enum { POINTER_PLACE = 0xFC, POINT_OFF_LOG = 1, POINT_STANDS_IN = 2, POINT_HAND = 4 };
static inline int point_hand(int x, int y) { return POINT_HAND | (x/4 & 0xFF) << 16 | (y/4 & 0xFF) << 24; }
static inline void pointer_place(uint8_t *mem, int place)
{
    if (!mem) return;
    for (int k = 0; k < 4; k++) mem[0x400 + POINTER_PLACE + k] = (uint8_t)((unsigned)place >> 8*k);
}
#endif
