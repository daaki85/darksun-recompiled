/* The frames-a-second display (F12, dsun.ini's fps=1, DS_FPS=1): how many pictures the window showed in the last second, and
 * how many new ones the game itself finished in it. The game draws one when something in it has moved, so its number is low on
 * a quiet screen; the window draws every picture again, for the pointer and the gliding map. */
#ifndef DS_FRAME_RATE_H
#define DS_FRAME_RATE_H
#include <stdio.h>
#include <string.h>

enum { RATE_PARTS = 4 };                        /* the last second, a quarter at a time */
typedef struct {
    double from;                                /* when the quarter being counted began (0: nothing counted yet) */
    unsigned shown, game;                       /* the counts then */
    struct { double took; unsigned shown, game; } part[RATE_PARTS];
    int next, full;
    char text[48];                              /* "" until the first quarter is over */
} FrameRate;

/* The display at NOW (seconds), with SHOWN pictures shown and GAME of the game's own finished since the program began. */
static inline const char *frame_rate(FrameRate *r, double now, unsigned shown, unsigned game)
{
    double took = now - r->from;
    if (!r->from || took < 0 || took > 3) {     /* (switched on just now, or the program stood still) */
        memset(r, 0, sizeof *r);
        r->from = now; r->shown = shown; r->game = game;
        return r->text;
    }
    if (took < 0.25) return r->text;
    r->part[r->next].took = took;
    r->part[r->next].shown = shown - r->shown;
    r->part[r->next].game = game - r->game;
    r->next = (r->next + 1) % RATE_PARTS;
    if (r->full < RATE_PARTS) r->full++;
    r->from = now; r->shown = shown; r->game = game;
    double time = 0, a = 0, b = 0;
    for (int i = 0; i < r->full; i++) { time += r->part[i].took; a += r->part[i].shown; b += r->part[i].game; }
    snprintf(r->text, sizeof r->text, "FPS %.0f  Game %.0f", a / time, b / time);
    return r->text;
}
#endif
