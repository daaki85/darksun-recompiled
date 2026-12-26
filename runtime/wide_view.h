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
#endif
