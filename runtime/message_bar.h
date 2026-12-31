/* The words in the wide inventory's message bar.
 *
 * The bar is drawn BAR_CUT of the game's dots shorter than the game's, so that it ends before the character's sheet. The game sets a
 * message in the middle of its longer bar, so the last letter of "CANNOT USE TWO HEAVY WEAPONS" stood on the dots left out. A message
 * that reaches them gives up dots of the gaps between its words instead, the widest gap first. */
#ifndef MESSAGE_BAR_H
#define MESSAGE_BAR_H
#include <stdint.h>
#include <string.h>

enum { BAR_LEFT = 54, BAR_RIGHT = 222, BAR_CUT = 8,         /* (the bar's flat inside, columns of the game's screen; its right cap from there) */
       BAR_TOP = 165, BAR_BOTTOM = 175,                     /* (the rows that are flat all along it: the words' and one or two on either side) */
       BAR_PLAIN = 174 };                                   /* (a row the words never reach) */

/* FROM[x]: the column of the game's screen PIXELS that column BAR_LEFT + x of the shorter bar shows. POINTER: the dots the pointer covers (not 0). */
static inline void message_columns(const uint8_t *pixels, const uint8_t *pointer, uint8_t from[BAR_RIGHT-BAR_CUT-BAR_LEFT])
{
    uint8_t blank[BAR_RIGHT], out[BAR_RIGHT] = {0};
    int plain = -1, reaches = 0, left = BAR_CUT;
    for (int x = BAR_LEFT+8; x < BAR_RIGHT && plain < 0; x++)
        if (!pointer[BAR_PLAIN*320+x]) plain = pixels[BAR_PLAIN*320+x];
    for (int x = BAR_LEFT; x < BAR_RIGHT; x++) {
        blank[x] = 1;
        for (int y = BAR_TOP+1; y < BAR_BOTTOM-1; y++) if (!pointer[y*320+x] && pixels[y*320+x] != plain) blank[x] = 0;
        if (x >= BAR_RIGHT-BAR_CUT && !blank[x]) reaches = 1;
    }
    while (reaches && left) {
        int widest = 0, end = 0;
        for (int x = BAR_LEFT, run = 0; x < BAR_RIGHT; x++) {
            if (!blank[x]) { run = 0; continue; }
            run += !out[x];
            if (run > widest) { widest = run; end = x; }
        }
        if (widest < 3) break;                              /* (what still doesn't fit is cut, as in the game) */
        while (out[end]) end--;
        out[end] = 1;
        left--;
    }
    for (int x = BAR_RIGHT-1; left; x--) if (!out[x]) { out[x] = 1; left--; }
    for (int x = BAR_LEFT, n = 0; x < BAR_RIGHT; x++) if (!out[x]) from[n++] = (uint8_t)x;
}
#endif
