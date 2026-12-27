/* The area's picture kept as it is drawn (TRIAL, DS_WIDE_KEPT=0 turns it off): ground, scenery and the figures that stand
 * on it, in the game's own colours, at their places in the area. Every pass leaves its whole 320x200 view here, not only the part the
 * window shows, so the strip a step of the camera uncovers is copied, not drawn, once a pass has been there. Passes go ahead of
 * the camera one at a time (kept_gap), so the next strips are here before they come into view.
 *
 * What is kept goes out of date only where a figure moved or changed: its box is forgotten (kept_forget), wherever in the
 * area it is. Lights, the hour's colours and the pointer are put on later and never lie in here.
 * In cells of 4x4 dots, as the games scroll by four. */
#ifndef DS_WIDE_KEPT_H
#define DS_WIDE_KEPT_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { KEPT_CELL = 4, KEPT_MOST = 8192, KEPT_EDGE = 16, KEPT_AHEAD = 64 };
typedef struct {
    int on, x, y, w, h, cw, ch;       /* (the area's corner and size, and its size in cells) */
    uint8_t *dots, *known;
} Kept;

static void kept_clear(Kept *k) { if (k->known) memset(k->known, 0, (size_t)k->cw * k->ch); }

/* The store for an area from X0, Y0 to X1, Y1; emptied when that is another one. */
static void kept_area(Kept *k, int x0, int y0, int x1, int y1)
{
    int w = x1 - x0, h = y1 - y0;
    if (k->dots && k->x == x0 && k->y == y0 && k->w == w && k->h == h) return;
    free(k->dots);
    free(k->known);
    k->dots = k->known = NULL;
    k->x = x0; k->y = y0; k->w = w; k->h = h;
    k->cw = w / KEPT_CELL; k->ch = h / KEPT_CELL;
    if (w < 320 || h < 200 || w > KEPT_MOST || h > KEPT_MOST) return;
    k->dots = calloc((size_t)w, h);
    k->known = calloc((size_t)k->cw, k->ch);
    if (!k->dots || !k->known) { free(k->dots); free(k->known); k->dots = k->known = NULL; }
}

static int kept_floor(int v) { return v < 0 ? -((-v + KEPT_CELL-1) / KEPT_CELL) : v / KEPT_CELL; }
static int kept_limit(int v, int most) { return v < 0 ? 0 : v > most ? most : v; }

/* A pass's view at X, Y, whole cells of it. The games leave out part of a wall that begins left of the view, so its first
 * KEPT_EDGE columns count only at the area's own edge. */
static void kept_put(Kept *k, const uint8_t *view, int x, int y)
{
    if (!k->dots) return;
    int from = x > k->x ? x + KEPT_EDGE : x;
    int c0 = kept_limit(kept_floor(from - k->x + KEPT_CELL-1), k->cw), c1 = kept_limit(kept_floor(x + 320 - k->x), k->cw);
    int r0 = kept_limit(kept_floor(y - k->y + KEPT_CELL-1), k->ch), r1 = kept_limit(kept_floor(y + 200 - k->y), k->ch);
    if (c0 >= c1) return;
    for (int r = r0; r < r1; r++) {
        memset(k->known + (size_t)r*k->cw + c0, 1, c1 - c0);
        for (int d = 0; d < KEPT_CELL; d++) {
            int wy = r*KEPT_CELL + d;
            memcpy(k->dots + (size_t)wy*k->w + c0*KEPT_CELL, view + (wy + k->y - y)*320 + (c0*KEPT_CELL + k->x - x), (c1-c0)*KEPT_CELL);
        }
    }
}

/* The cells X0..X1, Y0..Y1 touches, inside the area. */
static int kept_cells(const Kept *k, int x0, int y0, int x1, int y1, int *c)
{
    c[0] = kept_limit(kept_floor(x0 - k->x), k->cw);
    c[1] = kept_limit(kept_floor(y0 - k->y), k->ch);
    c[2] = kept_limit(kept_floor(x1 - k->x + KEPT_CELL-1), k->cw);
    c[3] = kept_limit(kept_floor(y1 - k->y + KEPT_CELL-1), k->ch);
    return c[0] < c[2] && c[1] < c[3];
}

static void kept_forget(Kept *k, int x0, int y0, int x1, int y1)
{
    int c[4];
    if (!k->dots || !kept_cells(k, x0, y0, x1, y1, c)) return;
    for (int r = c[1]; r < c[3]; r++) memset(k->known + (size_t)r*k->cw + c[0], 0, c[2] - c[0]);
}

/* Whether all of it is here (what lies outside the area needs nothing). */
static int kept_whole(const Kept *k, int x0, int y0, int x1, int y1)
{
    int c[4];
    if (!k->dots) return 0;
    if (!kept_cells(k, x0, y0, x1, y1, c)) return 1;
    for (int r = c[1]; r < c[3]; r++)
        if (memchr(k->known + (size_t)r*k->cw + c[0], 0, c[2] - c[0])) return 0;
    return 1;
}

/* X0..X1, Y0..Y1 of the area into a picture of WIDTH columns whose corner stands at LEFT, TOP. */
static void kept_get(const Kept *k, uint8_t *to, int width, int left, int top, int x0, int y0, int x1, int y1)
{
    if (x0 < k->x) x0 = k->x;
    if (y0 < k->y) y0 = k->y;
    if (x1 > k->x + k->w) x1 = k->x + k->w;
    if (y1 > k->y + k->h) y1 = k->y + k->h;
    if (x0 >= x1) return;
    for (int y = y0; y < y1; y++)
        memcpy(to + (size_t)(y-top)*width + (x0-left), k->dots + (size_t)(y - k->y)*k->w + (x0 - k->x), x1 - x0);
}

/* The next pass to draw ahead of a window at LEFT, TOP of W x H that moves by DX, DY (0, 0: at rest, every side): the view
 * beyond that edge whose part within KEPT_AHEAD of the window isn't all here. 0: none. */
static int kept_gap(const Kept *k, int left, int top, int w, int h, int dx, int dy, int *x, int *y)
{
    int still = !dx && !dy;
    if (!k->dots) return 0;
    for (int side = 0; side < 4; side++) {
        int across = side < 2;                     /* (right, left, down, up) */
        if (!still && !(side == 0 ? dx > 0 : side == 1 ? dx < 0 : side == 2 ? dy > 0 : dy < 0)) continue;
        int length = across ? h : w, view = across ? 200 : 320-KEPT_EDGE, n = (length + view-1) / view;
        for (int i = 0; i < n; i++) {
            int at = n > 1 ? i*(length-view)/(n-1) : 0;
            int x0 = side == 0 ? left+w : side == 1 ? left-KEPT_AHEAD : left+at, y0 = side == 2 ? top+h : side == 3 ? top-KEPT_AHEAD : top+at;
            int x1 = across ? x0+KEPT_AHEAD : x0+view, y1 = across ? y0+view : y0+KEPT_AHEAD;
            if (kept_whole(k, x0, y0, x1, y1)) continue;
            int vx = side == 1 ? left-320 : x0-KEPT_EDGE, vy = side == 3 ? top-200 : y0;
            *x = k->x + kept_limit(vx - k->x, k->w - 320);
            *y = k->y + kept_limit(vy - k->y, k->h - 200);
            return 1;
        }
    }
    return 0;
}
#endif
