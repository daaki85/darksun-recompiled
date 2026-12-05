/* wide_copy.h - the wide passes' copy of the game's memory, without the marks the Loader finds the
 * game's memory by (the mod's dsloader/guestmem.py: "DARKSUN-RECOMPILED" at FFFC0h, the BIOS date
 * "01/01/92" at FFFF5h). With them the copy, lower in this program's memory than the game's own, was
 * the one the Loader took: in the wide view the dice log, the day and night colours and every other
 * write of the Loader went into a copy the next pass wrote over, and what it read stood still between
 * passes (the map never darkened at night, 2026-12-05). The marks' bytes are never copied (the copy
 * keeps the zeros it started with there), so the copy holds no mark at any moment. */
#ifndef WIDE_COPY_H
#define WIDE_COPY_H
#include <string.h>

static const unsigned wide_copy_marks[][2] = {{0xFFFC0, 19}, {0xFFFF5, 8}};   /* (address, length) */

static inline void wide_copy_unmarked(unsigned char *to, const unsigned char *from, unsigned size)
{
    unsigned at = 0;
    for (unsigned i = 0; i < sizeof wide_copy_marks / sizeof *wide_copy_marks; i++) {
        memcpy(to + at, from + at, wide_copy_marks[i][0] - at);
        at = wide_copy_marks[i][0] + wide_copy_marks[i][1];
    }
    memcpy(to + at, from + at, size - at);
}
#endif
