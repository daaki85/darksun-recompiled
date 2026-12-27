/* The wide picture stands still while the game moves its own view about in it (Daaki, 27 December 2026: "Only for what
 * you can't see"). Both games centre their 320x200 view on whoever acts, walks or is shot at, and wait for them there;
 * the wide picture shows several times as much, so most of those moves only shook it. The picture has a camera of its
 * own, the place the game's view would have in its middle, and the game's view roams within the picture. The picture
 * goes along when the player moves the map, and goes to the game's view when what that shows is not in the picture.
 *
 * Here is the picture's camera alone, with no map and no game, for tests/wide_still.c; wide.c asks still_next at each
 * redraw. */
#ifndef WIDE_STILL_H
#define WIDE_STILL_H
#include <stdint.h>
#include <stdlib.h>

enum { STILL_PAN_US = 350000, STILL_NEAR = 48 };    /* (the way to a new place; the most the player's scrolling moves between two redraws) */
typedef struct {
    int x, y;                   /* the picture's camera */
    int game_x, game_y;         /* the game's at the last redraw */
    int panning, from_x, from_y, to_x, to_y;
    uint64_t since;
} StillView;

/* What moved the game's view since the last redraw: a new area, the player's scrolling or drag, their wish to see what
 * the game shows (Space, a click on the overhead map), or the game itself. */
typedef enum { STILL_GAME, STILL_AREA, STILL_HAND, STILL_FOLLOW } StillWhy;

static inline int still_way(int from, int to, uint64_t gone)
{
    if (gone >= STILL_PAN_US) return to;
    double t = (double)gone / STILL_PAN_US;
    return from + (int)((to - from) * t*t*(3 - 2*t));
}

/* Where a pan has the picture at NOW. */
static inline void still_pan(StillView *v, uint64_t now)
{
    if (!v->panning) return;
    v->x = still_way(v->from_x, v->to_x, now - v->since);
    v->y = still_way(v->from_y, v->to_y, now - v->since);
    v->panning = now - v->since < STILL_PAN_US;
}

/* The picture to the game's view: at once with no ground in common between the two (ACROSS, DOWN: the picture's size). */
static inline void still_go(StillView *v, uint64_t now, int across, int down)
{
    if (v->panning && v->to_x == v->game_x && v->to_y == v->game_y) return;
    v->to_x = v->game_x; v->to_y = v->game_y;
    v->panning = (v->x != v->to_x || v->y != v->to_y) && abs(v->x - v->to_x) < across && abs(v->y - v->to_y) < down;
    if (!v->panning) { v->x = v->to_x; v->y = v->to_y; return; }
    v->from_x = v->x; v->from_y = v->y;
    v->since = now;
}

/* A redraw with the game's view at X, Y. Returns 1 when wide.c is to look whether what the game shows is in the picture
 * (then still_go, when it is not). */
static inline int still_next(StillView *v, int x, int y, StillWhy why, uint64_t now, int across, int down)
{
    int moved = x != v->game_x || y != v->game_y;
    v->game_x = x; v->game_y = y;
    if (why == STILL_AREA) { v->x = x; v->y = y; v->panning = 0; return 0; }
    if (why == STILL_HAND) {
        /* (the game's view is brought to the picture first: until it is there the picture waits) */
        v->panning = 0;
        if (abs(x - v->x) <= STILL_NEAR && abs(y - v->y) <= STILL_NEAR) { v->x = x; v->y = y; }
        return 0;
    }
    if (why == STILL_FOLLOW) still_go(v, now, across, down);
    /* (on the way to a view the game has left meanwhile: the way goes on to where it is) */
    else if (v->panning && moved) still_go(v, now, across, down);
    still_pan(v, now);
    return !v->panning && why == STILL_GAME;
}
#endif
