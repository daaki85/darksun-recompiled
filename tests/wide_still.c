/* The wide picture's own camera (runtime/wide_still.h): it stands still while the game's view moves about in it, goes along
 * with the player's scrolling, and pans to the game's view when the player asks for that. */
#include <assert.h>
#include <stdio.h>
#include "../runtime/wide_still.h"

enum { ACROSS = 960, DOWN = 540 };
static void next(StillView *v, int x, int y, StillWhy why, uint64_t now) { still_next(v, x, y, why, now, ACROSS, DOWN); }

int main(void)
{
    StillView v = {0};
    /* a new area: the picture is where the game's view is */
    next(&v, 400, 300, STILL_AREA, 0);
    assert(v.x == 400 && v.y == 300);
    /* the game's own moves leave it, however far they go */
    next(&v, 1900, 1400, STILL_GAME, 900);
    assert(v.x == 400 && v.y == 300 && !v.panning);
    next(&v, 640, 200, STILL_GAME, 1000);
    assert(v.x == 400 && v.y == 300 && v.game_x == 640);
    /* a pan ends exactly on its place */
    int x, y;
    still_go(&v, 640, 200, 1000, ACROSS, DOWN);
    still_place(&v, &x, &y);
    assert(v.panning && v.x == 400 && x == 640 && y == 200);
    next(&v, 640, 200, STILL_GAME, 1000 + STILL_PAN_US/2);
    assert(v.x > 480 && v.x < 560 && v.y > 220 && v.y < 280);
    /* on the way it stops only at whole steps of the games' scrolling (between them they draw strips of other ground) */
    for (int t = 0; t < STILL_PAN_US; t += 7777) { StillView w = v; still_pan(&w, 1000 + t); assert(w.x % STILL_STEP == 0 && w.y % STILL_STEP == 0); }
    /* asked for again on the way: the same pan; another place: from where the picture is */
    int halfway = v.x;
    still_go(&v, 640, 200, 1000 + STILL_PAN_US/2, ACROSS, DOWN);
    assert(v.since == 1000);
    still_go(&v, 700, 200, 1000 + STILL_PAN_US/2, ACROSS, DOWN);
    assert(v.x == halfway && v.to_x == 700 && v.panning);
    next(&v, 700, 200, STILL_GAME, 1000 + 2*STILL_PAN_US);
    assert(v.x == 700 && v.y == 200 && !v.panning);
    /* nothing in common with the picture: there at once */
    still_go(&v, 1720, 200, 0, ACROSS, DOWN);
    assert(!v.panning && v.x == 1720);
    /* the player's scrolling takes it along, step by step */
    for (int x = 1720; x >= 1600; x -= 8) { next(&v, x, 200, STILL_HAND, 0); assert(v.x == x); }
    /* ... but waits for the game's view to be brought to it first */
    next(&v, 1300, 260, STILL_GAME, 0);
    next(&v, 1296, 260, STILL_HAND, 0);
    assert(v.x == 1600 && v.y == 200);
    next(&v, 1592, 200, STILL_HAND, 0);
    assert(v.x == 1592);
    /* H: to the game's view, though that is in the picture */
    next(&v, 1400, 200, STILL_GAME, 0);
    next(&v, 1400, 200, STILL_FOLLOW, 5000);
    assert(v.panning && v.x == 1592);
    next(&v, 1400, 200, STILL_FOLLOW, 5000 + STILL_PAN_US);
    assert(!v.panning && v.x == 1400);
    /* a scroll ends a pan where the picture is */
    next(&v, 1000, 200, STILL_GAME, 0);
    still_go(&v, 1000, 200, 0, ACROSS, DOWN);
    next(&v, 1000, 200, STILL_GAME, STILL_PAN_US/2);
    int at = v.x;
    /* a quick drag goes hundreds of dots between two redraws: the picture is where the hand has it at once */
    StillView held = {.x = 1264, .y = 1228, .game_x = 1264, .game_y = 1200};
    next(&held, 1424, 1200, STILL_HELD, 0); assert(held.x == 1424 && held.y == 1200 && !held.panning);
    next(&v, 1000, 200, STILL_HAND, STILL_PAN_US);
    assert(!v.panning && v.x == at);
    puts("wide_still: ok");
    return 0;
}
