/* Walls, shut doors, people and things in the way of the lights (runtime/wide_walls.h). */
#include "wide_walls.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { WALL = 0xC0, TAKEN = 0x40, SOMEBODY = 0x20 };
static uint8_t squares[WALLS_ROWS*WALLS_COLUMNS], slim[WALLS_ROWS*WALLS_COLUMNS];
static void at(int c, int r, int is) { squares[r*WALLS_COLUMNS + c] = (uint8_t)is; }
static int mid(int square) { return square*16 + 8; }

int main(void)
{
    enum { X = 40*16+8, Y = 40*16+8, REACH = 120 };
    walls_now(squares, NULL);
    assert(!walls_sight(X, Y, REACH));                              /* (open ground: all there is) */

    /* a wall across, two squares above the light, with a gap */
    for (int c = 30; c <= 50; c++) if (c != 40) at(c, 37, WALL);
    walls_now(squares, NULL);
    const LightSight *s = walls_sight(X, Y, REACH);
    assert(s && sight_at(s, X+20, Y) == 255 && sight_at(s, X, Y-90) == 255);        /* (this side; and through the gap) */
    assert(sight_at(s, X+48, Y-90) == 0 && sight_at(s, X-48, Y-90) == 0);
    assert(sight_at(s, mid(43), mid(37)) == 255);                   /* (the wall's face, seen from the front) */
    assert(sight_of(s, X+48, Y-90, 60) == 255);                     /* (a tall thing whose foot is on this side) */
    assert(sight_at(s, X+3*REACH, Y) == 0);
    assert(walls_sight(X, Y, REACH) == s);                          /* (kept) */

    /* from behind, the face stays dark */
    s = walls_sight(mid(43), mid(35), REACH);
    assert(s && sight_at(s, mid(43), mid(37)) == 0 && sight_at(s, mid(43), mid(39)) == 0);

    /* the gap is shut: a door; somebody's step is no wall, nor is a chair */
    at(40, 37, WALL); at(41, 39, SOMEBODY | TAKEN); at(42, 39, TAKEN);
    walls_now(squares, NULL);
    s = walls_sight(X, Y, REACH);
    assert(s && sight_at(s, X, Y-90) == 0 && sight_at(s, mid(44), mid(38)) == 255);
    at(40, 37, 0);
    walls_now(squares, NULL);
    assert(sight_at(walls_sight(X, Y, REACH), X, Y-90) == 255);

    /* a torch on the wall burns before it */
    s = walls_sight(mid(45), mid(37), REACH);
    assert(s && s->y > 38*16 && sight_at(s, mid(45), mid(39)) == 255 && sight_at(s, mid(45), mid(35)) == 0);

    /* a tree's square is no wall */
    memset(squares, 0, sizeof squares);
    at(40, 37, WALL); slim[37*WALLS_COLUMNS + 40] = 1;
    walls_now(squares, slim);
    assert(!walls_sight(X, Y, REACH));

    /* people: a shadow away from the light, none toward it, and none of the one who holds it */
    LightPost posts[2] = {{X+40, Y, 5, 72, .6f}, {X+2, Y, 5, 72, .6f}};
    walls_posts(posts, 2);
    s = walls_sight(X, Y, REACH);
    assert(s && sight_at(s, X+20, Y) == 255 && sight_at(s, X-40, Y) == 255 && sight_at(s, X+40, Y+40) == 255);
    assert(sight_at(s, X+52, Y) < 160 && sight_at(s, X+52, Y) > 60 && sight_at(s, X+100, Y) > sight_at(s, X+60, Y));
    assert(sight_at(s, X+118, Y) > 230);
    walls_posts(posts+1, 1);
    assert(!walls_sight(X, Y, REACH));

    /* the light laid on a view: light_shed's own where all is open, none behind the wall, and its direction toward the light */
    enum { W = 200, H = 200 };
    static uint16_t open[H*W], shut[H*W];
    static uint8_t feet[H*W];
    static LightAim aims[H*W];
    static LightFall f;
    static const uint8_t radius[3] = {60, 40, 20}, level[3] = {1, 2, 3};
    light_fall(&f, radius, level);
    memset(squares, 0, sizeof squares);
    at(20, 20, WALL);
    walls_now(squares, NULL);
    walls_posts(NULL, 0);
    s = walls_sight(X, Y, 90);
    LightLayer l = {W, W, H, X-100, Y-100, feet};
    light_shed(open, W, W, H, &f, 100, 100, 1);
    for (int c = 36; c <= 44; c++) at(c, 38, WALL);
    walls_now(squares, NULL);
    s = walls_sight(X, Y, 90);
    sight_shed(&l, shut, aims, &f, 100, 100, 1, s);
    for (int y = 90; y < H; y++) for (int x = 0; x < W; x++) assert(open[y*W+x] == shut[y*W+x]);
    assert(open[55*W+100] && !shut[55*W+100]);
    assert(aims[100*W+130].x < 0 && aims[100*W+70].x > 0 && aims[130*W+100].y < 0);
    puts("walls stop the light: ok");
    return 0;
}
