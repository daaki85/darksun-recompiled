/* The area's picture kept as it is drawn (DS_WIDE_KEPT=0 turns it off): ground, scenery and the figures that stand
 * on it, in the game's own colours, at their places in the area. Every pass leaves its whole 320x200 view here, not only the part the
 * window shows, so the strip a step of the camera uncovers is copied, not drawn, once a pass has been there. Passes go ahead of
 * the camera one at a time (kept_gap), so the next strips are here before they come into view.
 *
 * What is kept goes out of date where a figure moved or changed, or a thing of the map did: its box is forgotten (kept_forget),
 * wherever in the area it is. What no list shows (a tile that a script changed, a shadow learned since) is why everything
 * near the window is drawn again once it is KEPT_OLD seconds old. Lights, the hour's colours and the pointer are put on later
 * and never lie in here.
 * In cells of 4x4 dots, as the games scroll by four. */
#ifndef DS_WIDE_KEPT_H
#define DS_WIDE_KEPT_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "own_colors.h"

enum { KEPT_CELL = 4, KEPT_MOST = 8192, KEPT_EDGE = 16, KEPT_AHEAD = 64, KEPT_OLD = 5 };
typedef struct {
    int on, x, y, w, h, cw, ch;       /* (the area's corner and size, and its size in cells) */
    uint8_t *dots;
    DotMark *own;                     /* (each dot's mark, own_colors.h; NULL: none kept) */
    uint16_t *known;                  /* (the second a cell was drawn in, from 1; 0: not here) */
} Kept;

static inline void kept_clear(Kept *k) { if (k->known) memset(k->known, 0, (size_t)k->cw * k->ch * sizeof *k->known); }

/* The store for an area from X0, Y0 to X1, Y1, WITH_OWN the dots' marks too; emptied when that is another one. */
static inline void kept_area(Kept *k, int x0, int y0, int x1, int y1, int with_own)
{
    int w = x1 - x0, h = y1 - y0;
    if (k->dots && k->x == x0 && k->y == y0 && k->w == w && k->h == h) return;
    free(k->dots);
    free(k->known);
    free(k->own);
    k->dots = NULL;
    k->known = NULL;
    k->own = NULL;
    k->x = x0; k->y = y0; k->w = w; k->h = h;
    k->cw = w / KEPT_CELL; k->ch = h / KEPT_CELL;
    if (w < 320 || h < 200 || w > KEPT_MOST || h > KEPT_MOST) return;
    k->dots = calloc((size_t)w, h);
    k->known = calloc((size_t)k->cw * k->ch, sizeof *k->known);
    if (with_own) k->own = calloc((size_t)w * h, sizeof *k->own);
    if (!k->dots || !k->known || (with_own && !k->own)) {
        free(k->dots); free(k->known); free(k->own);
        k->dots = NULL; k->known = NULL; k->own = NULL;
    }
}

static inline int kept_floor(int v) { return v < 0 ? -((-v + KEPT_CELL-1) / KEPT_CELL) : v / KEPT_CELL; }
static inline int kept_limit(int v, int most) { return v < 0 ? 0 : v > most ? most : v; }

static inline uint16_t kept_second(uint64_t us) { return (uint16_t)(us / 1000000 % 65535 + 1); }
static inline int kept_age(uint16_t now, uint16_t then) { return (now - then + 65535) % 65535; }

/* A pass's view at X, Y, whole cells of it, drawn in second NOW (kept_second). The games leave out part of a wall that begins left of the view, so its first
 * KEPT_EDGE columns count only at the area's own edge. */
static inline void kept_put(Kept *k, const uint8_t *view, const DotMark *own, int x, int y, uint16_t now)
{
    if (!k->dots) return;
    int from = x > k->x ? x + KEPT_EDGE : x;
    int c0 = kept_limit(kept_floor(from - k->x + KEPT_CELL-1), k->cw), c1 = kept_limit(kept_floor(x + 320 - k->x), k->cw);
    int r0 = kept_limit(kept_floor(y - k->y + KEPT_CELL-1), k->ch), r1 = kept_limit(kept_floor(y + 200 - k->y), k->ch);
    if (c0 >= c1) return;
    for (int r = r0; r < r1; r++) {
        for (int c = c0; c < c1; c++) k->known[(size_t)r*k->cw + c] = now;
        for (int d = 0; d < KEPT_CELL; d++) {
            int wy = r*KEPT_CELL + d;
            memcpy(k->dots + (size_t)wy*k->w + c0*KEPT_CELL, view + (wy + k->y - y)*320 + (c0*KEPT_CELL + k->x - x), (c1-c0)*KEPT_CELL);
            if (k->own) memcpy(k->own + (size_t)wy*k->w + c0*KEPT_CELL, own + (wy + k->y - y)*320 + (c0*KEPT_CELL + k->x - x), (c1-c0)*KEPT_CELL*sizeof *own);
        }
    }
}

/* The cells X0..X1, Y0..Y1 touches, inside the area. */
static inline int kept_cells(const Kept *k, int x0, int y0, int x1, int y1, int *c)
{
    c[0] = kept_limit(kept_floor(x0 - k->x), k->cw);
    c[1] = kept_limit(kept_floor(y0 - k->y), k->ch);
    c[2] = kept_limit(kept_floor(x1 - k->x + KEPT_CELL-1), k->cw);
    c[3] = kept_limit(kept_floor(y1 - k->y + KEPT_CELL-1), k->ch);
    return c[0] < c[2] && c[1] < c[3];
}

static inline void kept_forget(Kept *k, int x0, int y0, int x1, int y1)
{
    int c[4];
    if (!k->dots || !kept_cells(k, x0, y0, x1, y1, c)) return;
    for (int r = c[1]; r < c[3]; r++) memset(k->known + (size_t)r*k->cw + c[0], 0, (c[2] - c[0]) * sizeof *k->known);
}

/* Whether all of it is here (what lies outside the area needs nothing). */
static inline int kept_whole(const Kept *k, int x0, int y0, int x1, int y1)
{
    int c[4];
    if (!k->dots) return 0;
    if (!kept_cells(k, x0, y0, x1, y1, c)) return 1;
    for (int r = c[1]; r < c[3]; r++) for (int q = c[0]; q < c[2]; q++) if (!k->known[(size_t)r*k->cw + q]) return 0;
    return 1;
}

/* X0..X1, Y0..Y1 of the area into a picture of WIDTH columns whose corner stands at LEFT, TOP. */
static inline void kept_get(const Kept *k, uint8_t *to, DotMark *to_own, int width, int left, int top, int x0, int y0, int x1, int y1)
{
    if (x0 < k->x) x0 = k->x;
    if (y0 < k->y) y0 = k->y;
    if (x1 > k->x + k->w) x1 = k->x + k->w;
    if (y1 > k->y + k->h) y1 = k->y + k->h;
    if (x0 >= x1) return;
    for (int y = y0; y < y1; y++) {
        memcpy(to + (size_t)(y-top)*width + (x0-left), k->dots + (size_t)(y - k->y)*k->w + (x0 - k->x), x1 - x0);
        if (k->own) memcpy(to_own + (size_t)(y-top)*width + (x0-left), k->own + (size_t)(y - k->y)*k->w + (x0 - k->x), (x1 - x0)*sizeof *to_own);
    }
}

/* The view to draw for the first cell of X0..X1, Y0..Y1 that isn't here, reaching on from it the way the camera goes (DX, DY),
 * so that it lasts for the most steps. HOLE (or NULL): a part not looked at, the window. NOW (or 0): what is
 * KEPT_OLD seconds old then counts as not here. 0: all of it is here. */
static inline int kept_gap(const Kept *k, int x0, int y0, int x1, int y1, const int *hole, uint16_t now,
                    int dx, int dy, int *x, int *y)
{
    int c[4], h[4] = {0};
    if (!k->dots || !kept_cells(k, x0, y0, x1, y1, c)) return 0;
    if (hole && !kept_cells(k, hole[0], hole[1], hole[2], hole[3], h)) hole = NULL;
    for (int n = 0; n < c[3]-c[1]; n++) {
        int r = dy < 0 ? c[3]-1-n : c[1]+n, at = -1;
        const uint16_t *row = k->known + (size_t)r*k->cw;
        for (int i = 0; i < c[2]-c[0]; i++) {
            int q = dx < 0 ? c[2]-1-i : c[0]+i;
            if (hole && r >= h[1] && r < h[3] && q >= h[0] && q < h[2]) { i += dx < 0 ? q-h[0] : h[2]-1-q; continue; }
            if (!row[q] || (now && kept_age(now, row[q]) >= KEPT_OLD)) { at = q; break; }
        }
        if (at < 0) continue;
        *x = k->x + kept_limit(dx < 0 ? (at+1)*KEPT_CELL - 320 : at*KEPT_CELL - KEPT_EDGE, k->w - 320);
        *y = k->y + kept_limit(dy < 0 ? (r+1)*KEPT_CELL - 200 : r*KEPT_CELL, k->h - 200);
        return 1;
    }
    return 0;
}
#endif
