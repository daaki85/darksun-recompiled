/* Pictures with colors of their own (own_colors.c): what the mod brings into Wake of the Ravager from Shattered Lands was drawn for
 * that game's 256 colors, and the sequel's own 256 have few of them. The Loader keeps what each frame looked like at home
 * beside the game's files, and the wide map shows those colors in place of the nearest ones. */
#ifndef OWN_COLORS_H
#define OWN_COLORS_H
#include <stdint.h>

/* A dot's mark on the wide map: the low byte its number in the pictures' own palette (0: the area's color, as drawn), and
 * OWN_FIGURE where a person or a creature stands. Shown, an own number counts from 256, after the area's. */
enum { OWN_FIGURE = 0x8000, OWN_FIRST = 256, OWN_ALL = 512 };

/* A number that changes when the file has gained frames; it is looked at four times a second at most. */
unsigned own_news(void);
/* The own numbers of the frame of W by H dots whose unpacked numbers are PIXELS, or NULL; they stay where they are. */
const uint8_t *own_frame(const uint8_t *pixels, unsigned w, unsigned h);
/* The pictures' own palette as 0xFFRRGGBB, and the area's numbers that are the same color in every area with that color (0: not
 * one of them), each into 256 places; 0 while there is none. */
int own_palette(uint32_t *home, uint32_t *steady);

/* The own colors as the screen shows them now. A fade, a flash or a dimmed screen changes the colors of the STEADY numbers to
 * what they are NOW: the same change, a straight line for each of red, green and blue fitted over them all, is made to HOME. */
static inline void own_faded(const uint32_t *home, const uint32_t *steady, const uint32_t *now, uint32_t *out)
{
    float a[3], b[3];
    for (int k = 0; k < 3; k++) {
        int at = 16 - 8*k;
        float n = 0, sx = 0, sy = 0, sxx = 0, sxy = 0;
        for (int i = 0; i < 256; i++) {
            if (!steady[i]) continue;
            float x = (float)(steady[i] >> at & 255), y = (float)(now[i] >> at & 255);
            n++; sx += x; sy += y; sxx += x*x; sxy += x*y;
        }
        float d = n*sxx - sx*sx;
        a[k] = d > 0 ? (n*sxy - sx*sy)/d : 1;
        b[k] = n > 0 ? (sy - a[k]*sx)/n : 0;
    }
    for (int i = 0; i < 256; i++) {
        uint32_t c = 0xFF;
        for (int k = 0; k < 3; k++) {
            float v = a[k]*(float)(home[i] >> (16 - 8*k) & 255) + b[k] + .5f;
            c = c << 8 | (uint32_t)(v < 0 ? 0 : v > 255 ? 255 : v);
        }
        out[i] = c;
    }
}
#endif
