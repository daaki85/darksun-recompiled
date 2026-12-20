#include "wide_pointer.h"
#include <string.h>

int wide_pointer_write(WidePointer *p, unsigned address, unsigned plane, uint8_t colour)
{
    /* The two display pages start at A000:0 and A400:0. Leave the rest
     * of the aperture available for the game's scratch storage. */
    if (address >= 0x8000 || (address & 0x3fff) >= 16000) return 0;
    unsigned offset = address & 0x3fff;
    unsigned x = offset % 80 * 4 + plane - p->at_x;
    unsigned y = offset / 80 - p->at_y;
    if (x < WIDE_POINTER_MAX && y < WIDE_POINTER_MAX) {
        p->shape[y][x] = colour;
        p->mask[y][x] = 1;
        p->have_shape = 1;
    }
    return 1;
}

void wide_pointer_finish(WidePointer *last, const WidePointer *draw)
{
    if (!draw->have_shape) return;
    WidePointer next = *draw;
    next.dx = next.at_x - next.tip_x;
    next.dy = next.at_y - next.tip_y;
    /* The guest clips the sprite to 320 by 200 even when the host has
     * room. Keep only the clipped rows and columns of the same frame. */
    if (last->have_shape && last->sprite == next.sprite && last->kind == next.kind &&
        last->mode == next.mode) {
        for (int y = 0; y < WIDE_POINTER_MAX; y++)
            for (int x = 0; x < WIDE_POINTER_MAX; x++)
                if ((unsigned)(next.at_x + x) >= 320 || (unsigned)(next.at_y + y) >= 200) {
                    next.shape[y][x] = last->shape[y][x];
                    next.mask[y][x] = last->mask[y][x];
                }
    }
    *last = next;
}

/* A move into a margin can precede the game's first draw. Use a small
 * outlined arrow in the lightest and darkest colours of the current palette. */
void wide_pointer_initial(WidePointer *p, const uint32_t *palette)
{
    static const char *rows[] = {
        "#", "##", "#.#", "#..#", "#...#", "#....#", "#.....#", "#......#",
        "#.......#", "#....####", "#..#..#", "#.# #..#", "##  #..#", "     ##"
    };
    int light = 0, dark = 0, high = -1, low = 2560;
    for (int i = 0; i < 256; i++) {
        uint32_t c = palette[i];
        int value = 3*((c>>16)&255) + 6*((c>>8)&255) + (c&255);
        if (value > high) { high = value; light = i; }
        if (value < low) { low = value; dark = i; }
    }
    memset(p, 0, sizeof *p);
    for (unsigned y = 0; y < sizeof rows / sizeof *rows; y++)
        for (int x = 0; rows[y][x]; x++) {
            p->mask[y][x] = rows[y][x] != ' ';
            p->shape[y][x] = rows[y][x] == '#' ? light : dark;
        }
    p->have_shape = 1;
}

void wide_pointer_draw(const WidePointer *p, uint32_t *dst, int w, int h, const uint32_t *palette,
                       int x, int y, int scale)
{
    if (!p->have_shape || scale < 1) return;
    for (int sy = 0; sy < WIDE_POINTER_MAX; sy++)
        for (int sx = 0; sx < WIDE_POINTER_MAX; sx++) {
            if (!p->mask[sy][sx]) continue;
            int left = x + (p->dx + sx)*scale, top = y + (p->dy + sy)*scale;
            for (int r = 0; r < scale; r++) {
                if (top + r < 0 || top + r >= h) continue;
                for (int c = 0; c < scale; c++)
                    if (left + c >= 0 && left + c < w) dst[(top + r)*w + left + c] = palette[p->shape[sy][sx]];
            }
        }
}
