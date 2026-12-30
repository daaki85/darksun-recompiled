/* The magic items' shine on the wide view (shines.c). The games move a few dots of a magic item's picture through five or more
 * numbers of the palette, two steps a second. The Loader's file says which dots of which frame shine, and how: a GLINT runs
 * along the item every three seconds, or the color moves in its OWN way (fire flickers, water ripples, violet pulses,
 * green sparks wake and fade). A frame the file doesn't have, and the 4:3 view, keep the games' own shine. */
#ifndef SHINES_H
#define SHINES_H
#include <stdint.h>
#include "own_colors.h"

/* A shining dot's number to show: in the windows SHINE_FIRST and its kind, after the area's and the own ones (OwnFade's 512). On the
 * map its mark (own_colors.h) has MARK_SHINE and the kind from SHINE_AT on, with the number under the shine as any other dot's. */
enum { SHINE_MOST = 1 << 14, SHINE_FIRST = 512, SHINE_COLORS = SHINE_FIRST + SHINE_MOST, MARK_SHINE = 0x4000, SHINE_AT = 16 };
#define SHINE_KIND ((DotMark)(SHINE_MOST - 1) << SHINE_AT)

/* Whether the file (the SEQUEL's or Shattered Lands') has frames; it is looked at four times a second at most, and *NEWS changes when it has gained some. */
int shines_known(int sequel, unsigned *news);
/* Into INK (W by H, 0 before) SHINE_FIRST and its kind for each shining dot of the frame whose unpacked numbers are PIXELS, whose own colors are
 * OWN (or NULL); a painted dot (its ink there already) shines over its paint. 0: not a frame of the file. */
int shines_ink(const uint8_t *pixels, unsigned w, unsigned h, const uint8_t *own, uint16_t *ink);
/* The mark of a dot of KIND without its figure's bit. */
DotMark shine_mark(unsigned kind);
/* Every kind's color now (NOW in microseconds) and how much of it there is, 0 to 256, in PAL, the area's 256. */
void shines_now(const uint32_t *pal, uint64_t now);
/* The windows' colors: PAL's from SHINE_FIRST on, each over the one under it. */
void shines_window(uint32_t *pal);
extern uint32_t shine_color[SHINE_MOST];
extern uint16_t shine_part[SHINE_MOST];
#endif
