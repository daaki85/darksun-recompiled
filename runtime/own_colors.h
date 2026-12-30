/* Pictures with colors of their own (own_colors.c): what the mod brings into Wake of the Ravager from Shattered Lands was drawn for
 * that game's 256 colors, and the sequel's own 256 have few of them. The Loader keeps what each frame looked like at home
 * beside the game's files, and the wide map shows those colors in place of the nearest ones. The mod's figures in Shattered Lands can
 * have colors that neither game has, told the same way. */
#ifndef OWN_COLORS_H
#define OWN_COLORS_H
#include <stdint.h>
#include <stddef.h>

/* A dot's mark on the wide map (64 bits): with OWN_NUMBER the low byte is its number in the pictures' own palette, with OWN_AREA the
 * area's number it had before shade, dust or a see-through figure changed it (wide_soft.h, which has the other bits); neither: the
 * area's color, as drawn. OWN_FIGURE: a person or a creature stands there. Shown, an own number counts from 256, after the area's, and the
 * area's own from 512 on where the map is lighter (wide_lift.h). The upper half is for painted pictures (paints.h): from bit MARK_PAINT on the ink of a
 * dot that has more colors than the palette, from MARK_GHOST on that of a see-through figure's over it (0: none). Beside it stands
 * the number the dot was painted over, as OWN_AREA's: what goes by numbers goes on by that one. */
typedef uint64_t DotMark;
enum { MARK_PAINT = 32, MARK_GHOST = 48 };
enum { OWN_NUMBER = 0x100, OWN_AREA = 0x200, /* 0x4000: MARK_SHINE (shines.h) */ OWN_FIGURE = 0x8000, OWN_FIRST = 256, LIFT_FIRST = 512, OWN_ALL = 768 };

/* A number that changes when the running game's file (SEQUEL: Wake of the Ravager's two) has gained frames; it is looked at four times a
 * second at most. */
unsigned own_news(int sequel);
/* The CRC-32 of a frame's size and its unpacked numbers, by which the Loader's files name it. */
uint32_t own_crc(const uint8_t *pixels, unsigned w, unsigned h);
/* The own numbers of the frame of W by H dots whose unpacked numbers are PIXELS, or NULL; they stay where they are. */
const uint8_t *own_frame(const uint8_t *pixels, unsigned w, unsigned h);
/* The pictures' own palette as 0xFFRRGGBB, and the area's numbers that are the same color in every area with that color (0: not
 * one of them), each into 256 places; 0 while there is none. */
int own_palette(uint32_t *home, uint32_t *steady);

/* The windows: the live screen's dot AT (0 to 63999) shown in NUMBER is NUMBER, or its picture's
 * own from OWN_FIRST on, or its shine (shines.h). A picture kept from before asks the same: each dot's last few numbers with an own are remembered. */
int own_ink(unsigned at, uint8_t number);
/* The same of PICTURE's dot AT: a picture kept with own_keep or given to own_shown knows what each dot was then, any other is asked for as
 * the live screen. The shines are of these alone: remembered by number, one would come back on whatever has that number there later. */
int own_ink_in(const uint8_t *picture, unsigned at);
/* PICTURE's 64000 numbers into KEPT, and what its dots are shown as with them. KEPT is known by its place, so it must stay there. */
void own_keep(uint8_t *kept, const uint8_t *picture);
/* The same for the picture on the screen now only, whatever was there before it. */
int own_ink_now(unsigned at, uint8_t number);
/* Of a picture the program reads from the game's files itself, W by H dots, its dot AT. PIXELS must stay as they are. */
int own_art_ink(const uint8_t *pixels, unsigned w, unsigned h, unsigned at);
/* PIXELS, a screen's 64000 numbers, are to be shown as INKS (0: as they are). LIVE: they are what the game shows now;
 * else PIXELS is a kept picture (own_keep). */
void own_shown(const uint8_t *pixels, const uint16_t *inks, int live);
/* PAL's 256 and the own colors after them, changed as PAL has been, into LIFT_FIRST places. Where PAL is not an area's (a film's, the
 * title's), nothing has its own color till the next call. */
void own_window_colors(const uint32_t *pal, uint32_t *all);

/* What a fade, a flash or a dimmed screen does to the colors: a straight line for each of red, green and blue, fitted over the
 * STEADY numbers and what they are NOW. PLAIN: nothing. */
typedef struct { float a[3], b[3]; int plain; } OwnFade;
static inline OwnFade own_fade(const uint32_t *steady, const uint32_t *now)
{
    OwnFade f = {.plain = 1};
    for (int i = 0; i < 256 && f.plain; i++) f.plain = !steady[i] || !((steady[i] ^ now[i]) & 0xFFFFFF);
    for (int k = 0; k < 3; k++) {
        int at = 16 - 8*k;
        float n = 0, sx = 0, sy = 0, sxx = 0, sxy = 0;
        for (int i = 0; i < 256; i++) {
            if (!steady[i]) continue;
            float x = (float)(steady[i] >> at & 255), y = (float)(now[i] >> at & 255);
            n++; sx += x; sy += y; sxx += x*x; sxy += x*y;
        }
        float d = n*sxx - sx*sx;
        f.a[k] = d > 0 ? (n*sxy - sx*sy)/d : 1;
        f.b[k] = n > 0 ? (sy - f.a[k]*sx)/n : 0;
    }
    return f;
}

/* PART 256ths of the way from color A to B, channel by channel. */
static inline uint32_t color_mix(uint32_t a, uint32_t b, unsigned part)
{
    uint32_t rb = ((a & 0xFF00FF) * (256-part) + (b & 0xFF00FF) * part) >> 8;
    uint32_t g = ((a & 0x00FF00) * (256-part) + (b & 0x00FF00) * part) >> 8;
    return 0xFF000000 | (rb & 0xFF00FF) | (g & 0x00FF00);
}
static inline uint32_t own_byte(float v) { return (uint32_t)(v < 0 ? 0 : v > 254.5f ? 255 : v + .5f); }
/* COLOR as the fade leaves it. */
static inline uint32_t own_fade_color(const OwnFade *f, uint32_t color)
{
    uint32_t c = 0xFF;
    if (f->plain) return color;
    for (int k = 0; k < 3; k++) c = c << 8 | own_byte(f->a[k]*(float)(color >> (16 - 8*k) & 255) + f->b[k]);
    return c;
}
/* How much of the light the fade has left, 0 to 1. */
static inline float own_fade_left(const OwnFade *f)
{
    float left = f->plain ? 1 : (f->a[0] + f->a[1] + f->a[2])/3;
    return left < 0 ? 0 : left > 1 ? 1 : left;
}
/* The color the fade left as COLOR; in a red, green or blue it left next to nothing of, COLOR's own. */
static inline uint32_t own_unfaded(const OwnFade *f, uint32_t color)
{
    uint32_t c = 0xFF;
    if (f->plain) return color;
    for (int k = 0; k < 3; k++) {
        float v = (float)(color >> (16 - 8*k) & 255);
        c = c << 8 | own_byte(f->a[k] > .03f ? (v - f->b[k])/f->a[k] : v);
    }
    return c;
}
#endif
