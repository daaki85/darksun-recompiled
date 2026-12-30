/* Pictures painted in more colors than a palette holds (paints.c): some talk faces and inventory paintings. The Loader's file says what
 * color each dot of such a frame has; the wide view's windows show those. The games, the 4:3 view and DOSBox keep the frame's numbers. */
#ifndef PAINTS_H
#define PAINTS_H
#include <stdint.h>
#include "shines.h"

/* A painted dot's number to show in the windows (own_ink): PAINT_FIRST and its color's place, after the shines. INK_COLORS: all there can be. */
enum { PAINT_FIRST = SHINE_COLORS, INK_COLORS = 1 << 16, PAINT_MOST = INK_COLORS - PAINT_FIRST };

/* Whether the file (the SEQUEL's or Shattered Lands') has frames; it is looked for until it is there, and *NEWS changes when it is read. */
int paints_known(int sequel, unsigned *news);
/* Into INK (W by H) the number to show for each painted dot of the frame whose unpacked numbers are PIXELS. 0: not a frame of the file. */
int paints_ink(const uint8_t *pixels, unsigned w, unsigned h, uint16_t *ink);
/* The windows' colors from PAINT_FIRST on, faded as PAL's first 256 are. */
void paints_window(uint32_t *pal);
#endif
