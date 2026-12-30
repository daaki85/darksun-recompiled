/* The combat log's colors (panel.c), 2026-12-30. The mod's Loader draws the log for the game's palette of 256, and Wake of the
 * Ravager's areas have few of its colors: its grey-blue stone came out purple. For this program the Loader's picture has numbers
 * of LOGCOLOR.DAT instead, on drive D: (dsloader/combatlog.py), and each number's color is there in full: "LOGCOL1" and a zero,
 * then red, green and blue for each number from 0 on.
 *
 * Five bytes the BIOS leaves free tell of it, after the XMS entry: "LOG1" from the program once it has read the file, then a 1 from
 * the Loader while the picture has the file's numbers (0: the palette's). */
#ifndef PANEL_COLORS_H
#define PANEL_COLORS_H
#include <string.h>
#include "own_colors.h"

enum { LOG_COLORS_AT = 0xFFF08, LOG_COLORS_ON = LOG_COLORS_AT + 4 };

/* A picture's colors: COUNT of them in full (0: its numbers are the palette's), and the area's palette with no fade on it, as the
 * helper last read it, 0 for the numbers the game turns round. */
typedef struct { int count; uint32_t color[256], steady[256]; } PanelColors;

/* OUT: the color of each of the picture's numbers now that the palette is PAL. A fade or a flash changes them as it changes the
 * palette. Where PAL is not the area's (the next area's, before the helper has read it), they are as dark as it is. */
static inline void panel_colors_now(const PanelColors *c, const uint32_t *pal, uint32_t out[256])
{
    enum { FAR = 400 };
    memmove(out, pal, 256*sizeof *out);
    if (!c->count) return;
    OwnFade fade = own_fade(c->steady, pal);
    float off = 0;
    int n = 0, most = 0, now = 0;
    for (int i = 0; i < 256; i++) if (c->steady[i]) {
        uint32_t want = own_fade_color(&fade, c->steady[i]);
        n++;
        for (int at = 0; at < 24; at += 8) {
            int was = (int)(c->steady[i] >> at & 255), is = (int)(pal[i] >> at & 255);
            float d = (float)(int)(want >> at & 255) - (float)is;
            off += d*d;
            if (was > most) most = was;
            if (is > now) now = is;
        }
    }
    if (n && off > (float)(FAR*n)) {
        fade = (OwnFade){.plain = now >= most};
        for (int k = 0; k < 3; k++) fade.a[k] = (float)now/(float)most;
    }
    uint32_t dim[256];
    for (int i = 0; i < c->count; i++) dim[i] = own_fade_color(&fade, c->color[i]);
    memcpy(out, dim, (size_t)c->count*sizeof *out);
}
#endif
