#include "wide_pointer.h"
#include "paints.h"
#include <stdlib.h>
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
        if (p->painted[y][x] != colour) p->ink[y][x] = 0;
        p->have_shape = 1;
    }
    return 1;
}

void wide_pointer_paint(WidePointer *p, unsigned address, unsigned plane, uint8_t number, uint16_t ink)
{
    if (address >= 0x8000 || (address & 0x3fff) >= 16000) return;
    unsigned offset = address & 0x3fff;
    unsigned x = offset % 80 * 4 + plane - p->at_x, y = offset / 80 - p->at_y;
    if (x >= WIDE_POINTER_MAX || y >= WIDE_POINTER_MAX) return;
    p->painted[y][x] = number;
    p->ink[y][x] = ink;
}

uint32_t wide_pointer_dot(const WidePointer *p, int x, int y, const uint32_t *palette)
{
    unsigned ink = p->ink[y][x];
    if (!ink || PAINT_IS(ink) & PAINT_OFF) return palette[p->shape[y][x]];
    return p->steady ? paint_unfaded(ink - PAINT_FIRST) : paint_color[ink - PAINT_FIRST];
}

static int on_screen(const WidePointer *p, int x, int y)
{
    return (unsigned)(p->at_x + x) < 320 && (unsigned)(p->at_y + y) < 200;
}

/* The whole pictures drawn before. The guest clips the sprite to 320 by 200 even when the host has
 * room, and a pointer that changes near the right or bottom edge (a right-click, the edge of a foe)
 * is a new picture drawn cut there. The games put new pictures in the same memory under the same
 * handle, so a picture is known by its pixels too. */
enum { PICTURES = 32 };
static WidePointer pictures[PICTURES];
static unsigned next_picture;

static int whole(const WidePointer *p)
{
    for (int y = 0; y < WIDE_POINTER_MAX; y++)
        for (int x = 0; x < WIDE_POINTER_MAX; x++)
            if (p->mask[y][x] && (p->at_x + x == 319 || p->at_y + y == 199)) return 0;
    return p->at_x >= 0 && p->at_y >= 0 && p->at_x < 319 && p->at_y < 199;
}

/* The newest whole picture that agrees with all of p on the guest's screen, or NULL. */
static const WidePointer *known_picture(const WidePointer *p)
{
    for (unsigned n = 1; n <= PICTURES; n++) {
        const WidePointer *q = &pictures[(next_picture - n) % PICTURES];
        if (!q->have_shape || q->sprite != p->sprite || q->kind != p->kind || q->mode != p->mode) continue;
        int same = 1;
        for (int y = 0; same && y < WIDE_POINTER_MAX; y++)
            for (int x = 0; same && x < WIDE_POINTER_MAX; x++)
                same = !on_screen(p, x, y) || (q->mask[y][x] == p->mask[y][x] &&
                       (!p->mask[y][x] || q->shape[y][x] == p->shape[y][x]));
        if (same) return q;
    }
    return NULL;
}

void wide_pointer_finish(WidePointer *last, const WidePointer *draw)
{
    if (!draw->have_shape) return;
    WidePointer next = *draw;
    next.dx = next.at_x - next.tip_x;
    next.dy = next.at_y - next.tip_y;
    const WidePointer *known = known_picture(&next);
    if (!known) {
        if (whole(&next)) pictures[next_picture++ % PICTURES] = next;
    } else
        for (int y = 0; y < WIDE_POINTER_MAX; y++)
            for (int x = 0; x < WIDE_POINTER_MAX; x++)
                if (!on_screen(&next, x, y)) {
                    next.shape[y][x] = known->shape[y][x];
                    next.mask[y][x] = known->mask[y][x];
                    next.ink[y][x] = known->ink[y][x];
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

/* How far P's colours in PALETTE lie from each other: from each dot to the next, all three parts. */
static unsigned contrast(const WidePointer *p, const uint32_t *palette)
{
    unsigned sum = 0;
    int before = -1;
    for (int i = 0; i < WIDE_POINTER_MAX*WIDE_POINTER_MAX; i++) {
        int y = i/WIDE_POINTER_MAX, x = i%WIDE_POINTER_MAX;
        if (!p->mask[y][x]) continue;
        int index = p->shape[y][x];
        if (before >= 0)
            for (int bit = 0; bit < 24; bit += 8)
                sum += (unsigned)abs((int)(palette[index] >> bit & 255) - (int)(palette[before] >> bit & 255));
        before = index;
    }
    return sum;
}

const uint32_t *wide_pointer_colours(PointerColours *kept, const WidePointer *p, const uint32_t *palette, uint64_t now)
{
    enum { STILL = 300 };       /* (longer than a fade shows any one of its steps) */
    static uint32_t shown[WIDE_POINTER_MAX * WIDE_POINTER_MAX];
    for (int y = 0; y < WIDE_POINTER_MAX; y++)
        for (int x = 0; x < WIDE_POINTER_MAX; x++)
            shown[y*WIDE_POINTER_MAX + x] = p->mask[y][x] ? palette[p->shape[y][x]] : 0;
    if (memcmp(shown, kept->shown, sizeof shown)) {
        memcpy(kept->shown, shown, sizeof shown);
        kept->since = now;
    }
    unsigned here = contrast(p, palette), then = kept->have ? contrast(p, kept->palette) : 0;
    /* (a picture of other colours that stays is kept in its turn, one with none left to tell apart never) */
    if (!kept->have || (now - kept->since >= STILL && 2*here >= then)) {
        memcpy(kept->palette, palette, sizeof kept->palette);
        kept->have = 1;
        return palette;
    }
    return 10*here >= 9*then ? palette : kept->palette;
}

void wide_pointer_draw(const WidePointer *p, uint32_t *dst, int w, int h, const uint32_t *palette,
                       int x, int y, int scale)
{
    if (!p->have_shape || scale < 1) return;
    for (int sy = 0; sy < WIDE_POINTER_MAX; sy++)
        for (int sx = 0; sx < WIDE_POINTER_MAX; sx++) {
            if (!p->mask[sy][sx]) continue;
            uint32_t colour = wide_pointer_dot(p, sx, sy, palette);
            int left = x + (p->dx + sx)*scale, top = y + (p->dy + sy)*scale;
            for (int r = 0; r < scale; r++) {
                if (top + r < 0 || top + r >= h) continue;
                for (int c = 0; c < scale; c++)
                    if (left + c >= 0 && left + c < w) dst[(top + r)*w + left + c] = colour;
            }
        }
}
