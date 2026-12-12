/*
 * guest_data.h - where the runtime may read the game's data structures.
 *
 * Since the 1 MB limit was lifted (#172, code_names.c), Borland's farmalloc hands every block of
 * 2 KB or more out of upper memory (from the helper's end to F000h). The game's windows, its party
 * sheets and its shop lists can live there. A check that a structure lies below the video memory
 * (A0000h) refused all of those: on 0.2.3 the wide inventory found no window in the game's list
 * (its window at EEEA:0004) and the inventory showed as the 4:3 screen, in both games.
 */
#ifndef DS_GUEST_DATA_H
#define DS_GUEST_DATA_H
#include <stdint.h>

/* len bytes at linear address lin: below the video memory, or in upper memory */
static inline int guest_data(uint32_t lin, uint32_t len)
{
    return lin + len <= 0xA0000u || (lin >= 0xC0000u && lin + len <= 0x100000u);
}

#endif
