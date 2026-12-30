/* The wide picture stands still while the game moves its own view about in it (Daaki, 27 December 2026: "Only for what
 * you can't see"). Both games centre their 320x200 view on whoever acts, walks or is shot at, and wait for them there;
 * the wide picture shows several times as much, so most of those moves only shook it. The picture has a camera of its
 * own, the place the game's view would have in its middle, and the game's view roams within the picture. The picture
 * goes along when the player moves the map, and goes to what the game shows when that is not in the picture.
 *
 * Here is the picture's camera alone, with no map and no game, for tests/wide_still.c; wide.c asks still_next at each
 * redraw. */
#ifndef WIDE_STILL_H
#define WIDE_STILL_H
#include <stdint.h>
#include <stdlib.h>

enum { STILL_STEP = 4 };            /* (the picture stands only at whole steps of the games' own scrolling: a view between them comes out in
                                     * strips of other ground, seen for a second or two after H, 27 December 2026) */
enum { STILL_PAN_US = 350000, STILL_NEAR = 48 };    /* (the way to a new place; the most the player's scrolling moves between two redraws) */
typedef struct {
    int x, y;                   /* the picture's camera */
    int game_x, game_y;         /* the game's at the last redraw */
    int panning, from_x, from_y, to_x, to_y;
    uint64_t since;
} StillView;

/* A softer way for the picture, for the trial of 30 December 2026 (DS_WIDE_CAMERA): it is drawn after its goal as by a
 * spring, with no start or stop to be seen, and a goal that goes on with a walk is followed at the walk's pace. */
typedef struct { int on, goal_x, goal_y; double x, y, vx, vy; uint64_t last; } StillChase;

static inline double still_spring(double at, double goal, double *v, double t, double soft)
{
    double w = 2/soft, k = w*t, e = 1/(1 + k + 0.48*k*k + 0.235*k*k*k), d = at - goal, u = (*v + w*d)*t;
    *v = (*v - w*u)*e;
    return goal + (d + u)*e;
}

/* The picture a redraw nearer to the goal, SOFT seconds behind it. LOW_X, LOW_Y: where the map begins (STILL_STEP). */
static inline void still_chase(StillView *v, StillChase *c, uint64_t now, double soft, int low_x, int low_y)
{
    if (!c->on) { c->x = v->x; c->y = v->y; c->vx = c->vy = 0; c->last = now; c->on = 1; }
    double t = (double)(now - c->last)/1e6;
    c->last = now;
    if (t > 0.1) t = 0.1;
    if (t > 0) { c->x = still_spring(c->x, c->goal_x, &c->vx, t, soft); c->y = still_spring(c->y, c->goal_y, &c->vy, t, soft); }
    v->x = low_x + (int)((c->x - low_x)/STILL_STEP + 0.5)*STILL_STEP;
    v->y = low_y + (int)((c->y - low_y)/STILL_STEP + 0.5)*STILL_STEP;
    if (v->x == c->goal_x && v->y == c->goal_y && c->vx*c->vx + c->vy*c->vy < 64) c->on = 0;
}

/* What moved the game's view since the last redraw: a new area, the player's scrolling, their
 * drag (HELD: the view is where the hand has the map, however far that was at once), their wish to see what
 * the game shows (H, Center in the game menu, a click on the overhead map), or the game itself. */
typedef enum { STILL_GAME, STILL_AREA, STILL_HAND, STILL_HELD, STILL_FOLLOW } StillWhy;

static inline int still_way(int from, int to, uint64_t gone)
{
    if (gone >= STILL_PAN_US) return to;
    double t = (double)gone / STILL_PAN_US;
    return from + (int)((to - from) * t*t*(3 - 2*t)) / STILL_STEP * STILL_STEP;
}

/* Where a pan has the picture at NOW. */
static inline void still_pan(StillView *v, uint64_t now)
{
    if (!v->panning) return;
    v->x = still_way(v->from_x, v->to_x, now - v->since);
    v->y = still_way(v->from_y, v->to_y, now - v->since);
    v->panning = now - v->since < STILL_PAN_US;
}

/* The picture to the place of a view at X, Y: at once with no ground in common between the two (ACROSS, DOWN: the
 * picture's size). */
static inline void still_go(StillView *v, int x, int y, uint64_t now, int across, int down)
{
    if (v->panning && v->to_x == x && v->to_y == y) return;
    v->to_x = x; v->to_y = y;
    v->panning = (v->x != x || v->y != y) && abs(v->x - x) < across && abs(v->y - y) < down;
    if (!v->panning) { v->x = x; v->y = y; return; }
    v->from_x = v->x; v->from_y = v->y;
    v->since = now;
}

/* Where the picture stands, or is on its way to. */
static inline void still_place(const StillView *v, int *x, int *y)
{
    *x = v->panning ? v->to_x : v->x;
    *y = v->panning ? v->to_y : v->y;
}

/* A redraw with the game's view at X, Y. Returns 1 when wide.c is to look whether what the game shows is in the picture
 * (then still_go to where it is, when it is not). */
static inline int still_next(StillView *v, int x, int y, StillWhy why, uint64_t now, int across, int down)
{
    v->game_x = x; v->game_y = y;
    if (why == STILL_AREA || why == STILL_HELD) { v->x = x; v->y = y; v->panning = 0; return 0; }
    if (why == STILL_HAND) {
        /* (the game's view is brought to the picture first: until it is there the picture waits) */
        v->panning = 0;
        if (abs(x - v->x) <= STILL_NEAR && abs(y - v->y) <= STILL_NEAR) { v->x = x; v->y = y; }
        return 0;
    }
    if (why == STILL_FOLLOW) still_go(v, x, y, now, across, down);
    still_pan(v, now);
    return why == STILL_GAME;
}
#endif
