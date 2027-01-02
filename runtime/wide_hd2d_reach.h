/* How much of the map the tilted view shows, and how far its camera goes on where the flat picture stands still at the map's edge.
 *
 * A tilted camera sees less than the flat picture, least of all in front, so with the flat picture at the map's edge a strip of the map
 * stayed out of sight (Daaki, 1 January 2027). So the player's scrolling goes on for those dots (wide.c's camera_range), and the
 * camera moves within the flat picture, which has all that is drawn. Sideways it moves by its eye, not its picture: with the
 * eye over the map's edge that edge stands upright at the window's, and nothing beyond it shows.
 *
 * Numbers alone, with no game and no graphics card, for tests/wide_hd2d_reach.c. */
#ifndef WIDE_HD2D_REACH_H
#define WIDE_HD2D_REACH_H
#include <math.h>

#define HD_ROW 1.41421356f                      /* (how deep a row of the map lies) */
typedef struct {
    float span;                                 /* (the width it shows in its middle row) */
    float front, back;                          /* (the front row's width and the back row's, in parts of that) */
    float up, down;                             /* (rows it shows behind its middle and before it) */
    float across, behind, before, rest;         /* (how far the camera may go to either side, back and on; the row it rests at, from the flat picture's middle) */
    int whole;                                  /* (1: the map is no wider than the flat picture, so the picture itself moves) */
} HdReach;
enum { HD_VIEW_W = 320, HD_VIEW_H = 200, HD_STEP = 8 };     /* (the games' own view, whose camera has to do the scrolling, and its steps) */

/* For a camera of PITCH and FOV degrees (PARALLEL: with no perspective), a flat picture of W by H and a map of MAP_W by MAP_H. */
static inline HdReach hd_reach(float pitch, float fov, int parallel, float w, float h, float map_w, float map_h)
{
    HdReach r = {0};
    float si = sinf(pitch*3.14159265f/180), t = parallel ? 0 : tanf(fov*3.14159265f/360), high = h/w;
    float up = high/2/(HD_ROW*(si - t)), down = high/2/(HD_ROW*(si + t));       /* (for each dot of the span) */
    r.back = 1 + t*up*HD_ROW/(high/2); r.front = 1 - t*down*HD_ROW/(high/2);
    /* all the ground it shows is in the flat picture, but where the map itself ends */
    float tall = h/2/up, wide = w/r.back, most = w*2, a = map_w < w ? map_w : w, b = map_h < h ? map_h : h;
    r.span = fminf(w, fminf(tall, wide));
    if (map_h > h) most = fminf(most, tall);
    if (map_w > w) most = fminf(most, wide);
    /* (a room so small that the games' camera can't scroll in it: a little more at once) */
    if (a - HD_VIEW_W < 2*HD_STEP) r.span = fmaxf(r.span, fminf(most, a/r.front));
    if (b - HD_VIEW_H < 2*HD_STEP) r.span = fmaxf(r.span, fminf(most, b/(up + down)));
    r.up = up*r.span; r.down = down*r.span;
    r.whole = map_w <= w;
    r.across = fmaxf(0, (a - r.front*r.span)/2);
    if (r.up + r.down >= b) { r.rest = (r.up - r.down)/2; return r; }
    r.rest = r.up > b/2 ? r.up - b/2 : r.down > b/2 ? b/2 - r.down : 0;
    r.behind = b/2 - r.up + r.rest; r.before = b/2 - r.down - r.rest;
    return r;
}
/* How many dots the player scrolls for the camera's WAY beyond the flat picture's last place, in PICTURE dots of a map of MAP: no more than the games' own view, VIEW dots, can go. */
static inline int hd_travel(float way, int picture, int map, int view)
{
    int room = ((map < picture ? map : picture) - view)/2, want = (int)ceilf(way/HD_STEP)*HD_STEP;
    return room < HD_STEP || want <= 0 ? 0 : want < room ? want : room;
}
#endif
