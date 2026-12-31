/* Walls, shut doors, people and things in the way of the lights (runtime/wide_walls.h). */
#include "wide_walls.h"
#include "light_by_dots.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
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
    assert(s && sight_at(s, s->see, X+20, Y) == 255 && sight_at(s, s->see, X, Y-90) == 255);        /* (this side; and through the gap) */
    assert(sight_at(s, s->see, X+48, Y-90) == 0 && sight_at(s, s->see, X-48, Y-90) == 0);
    assert(sight_at(s, s->see, mid(43), mid(37)) == 255);                   /* (the wall's face, seen from the front) */
    assert(sight_of(s, X+48, Y-90, 60) == 255);                     /* (a tall thing whose foot is on this side) */
    assert(sight_at(s, s->see, X+3*REACH, Y) == 0);
    assert(walls_sight(X, Y, REACH) == s);                          /* (kept) */

    /* from behind, the face stays dark */
    s = walls_sight(mid(43), mid(35), REACH);
    assert(s && sight_at(s, s->see, mid(43), mid(37)) == 0 && sight_at(s, s->see, mid(43), mid(39)) == 0);

    /* the gap is shut: a door; somebody's step is no wall, nor is a chair */
    at(40, 37, WALL); at(41, 39, SOMEBODY | TAKEN); at(42, 39, TAKEN);
    walls_now(squares, NULL);
    s = walls_sight(X, Y, REACH);
    assert(s && sight_at(s, s->see, X, Y-90) == 0 && sight_at(s, s->see, mid(44), mid(38)) == 255);
    at(40, 37, 0);
    walls_now(squares, NULL);
    assert(sight_of(walls_sight(X, Y, REACH), X, Y-90, 0) == 255);

    /* a torch on the wall burns before it */
    s = walls_sight(mid(45), mid(37), REACH);
    assert(s && s->y > 38*16 && sight_at(s, s->see, mid(45), mid(39)) == 255 && sight_at(s, s->see, mid(45), mid(35)) == 0);

    /* a wall two squares thick that runs down the map is lit as the ground on the light's side of it, and what shows of the ground behind it is dark */
    memset(squares, 0, sizeof squares);
    for (int r = 34; r <= 46; r++) { at(43, r, WALL); at(44, r, WALL); }
    walls_now(squares, NULL);
    s = walls_sight(X, Y, REACH);
    assert(s && sight_of(s, mid(43), Y, WALL_BESIDE) == 255 && sight_of(s, mid(44), Y, WALL_BESIDE) == 255 && sight_of(s, mid(45), Y, 0) == 0);
    assert(wall_foot(mid(43), Y, 20) == WALL_BESIDE && wall_foot(mid(43), Y, 20 | FOOT_FACE) == 20 && wall_foot(X, Y, 20) == 20 && !wall_foot(mid(43), Y, 0));

    /* the wall over a doorway is lit from the front, and not by what shines through the door from behind */
    memset(squares, 0, sizeof squares);
    for (int c = 30; c <= 50; c++) if (c != 40) at(c, 37, WALL);
    walls_now(squares, NULL);
    assert(wall_foot(X, mid(37)-60, 60 | FOOT_FACE) == WALL_OVER && wall_foot(X, mid(37)-30, 30 | FOOT_FACE) == 30 && wall_foot(mid(44), mid(37)-60, 60 | FOOT_FACE) == 60);
    assert(sight_of(walls_sight(X, Y, REACH), X, mid(37)-60, WALL_OVER) == 255);
    assert(sight_of(walls_sight(X, mid(33), REACH), X, mid(37)-60, WALL_OVER) == 0);

    /* a tree's square is no wall */
    memset(squares, 0, sizeof squares);
    at(40, 37, WALL); slim[37*WALLS_COLUMNS + 40] = 1;
    walls_now(squares, slim);
    assert(!walls_sight(X, Y, REACH));

    /* people: a shadow away from the light, none toward it, and none of the one who holds it */
    LightPost posts[2] = {{X+40, Y, 5, 72, .6f}, {X+2, Y, 5, 72, .6f}};
    walls_posts(posts, 2);
    s = walls_sight(X, Y, REACH);
    assert(s && sight_at(s, s->see, X+20, Y) == 255 && sight_at(s, s->see, X-40, Y) == 255 && sight_at(s, s->see, X+40, Y+40) == 255);
    assert(sight_at(s, s->see, X+52, Y) < 160 && sight_at(s, s->see, X+52, Y) > 60 && sight_at(s, s->see, X+100, Y) > sight_at(s, s->see, X+60, Y));
    assert(sight_at(s, s->see, X+118, Y) > 230);
    walls_posts(posts+1, 1);
    assert(!walls_sight(X, Y, REACH));

    /* somebody with an outline: legs with a gap, a staff to their right. On the ground the shadow has that shape and grows softer; what stands there has the wedge */
    uint8_t person[40][20] = {{0}};
    for (int r = 0; r < 40; r++) { memset(person[r]+2, 1, r < 20 ? 10 : 3); memset(person[r]+9, 1, 3); person[r][17] = 1; }
    Cut *cut = cut_make(person[0], 20, 40, 39);
    assert(cut && cut_at(cut, 3.5f, 5, 1) > .9f && cut_at(cut, 7.5f, 5, 1) < .4f && cut_at(cut, 7.5f, 30, 1) > .9f && cut_at(cut, -9, 5, 1) == 0 && cut_at(cut, 5, 60, 7) == 0);
    assert(cut_at(cut, 17.5f, 30, 1) > cut_at(cut, 17.5f, 30, 6) && !cut_make(person[0], 20, 40, 40) && !cut_make(NULL, 20, 40, 39));
    /* (a foot behind the other comes down to the ground, and the ground is dark right under them) */
    uint8_t apart[40][20] = {{0}};
    for (int r = 0; r < 40; r++) { if (r < 35) memset(apart[r]+2, 1, 3); memset(apart[r]+9, 1, 3); }
    Cut *two = cut_make(apart[0], 20, 40, 39);
    assert(two && cut_at(two, 3.5f, .5f, 1) > .9f && cut_at(two, 7, .5f, 1) < .4f && two->feet == 1 && two->foot[0].at == 7 && two->foot[0].half == 5);
    assert(cut_spot(two, 7, 1) == 1 && cut_spot(two, 7, -1) > .5f && cut_spot(two, 7, CUT_SPOT_UP) == 0 && cut_spot(two, 7, -CUT_SPOT_DOWN) == 0 && cut_spot(two, 12+CUT_SPOT_ASIDE, 1) == 0);
    free(two);
    /* (an open gate's two posts: light between them) */
    uint8_t gate[40][30] = {{0}};
    for (int r = 0; r < 40; r++) { memset(gate[r]+2, 1, 3); memset(gate[r]+24, 1, 3); }
    Cut *stood = cut_make(gate[0], 30, 40, 39);
    assert(stood && stood->feet == 2 && cut_spot(stood, 3.5f, 1) == 1 && cut_spot(stood, 25.5f, 1) == 1 && cut_spot(stood, 14, 1) == 0);
    free(stood);
    for (int mirrored = 0; mirrored < 2; mirrored++) for (int below = -1; below <= 1; below += 2) {
        LightPost one = {X, Y+40*below, 8, 72, .6f, cut, 7, mirrored};
        walls_posts(&one, 1);
        s = walls_sight(X, Y, REACH);
        /* (30 dots past them all is 7/4 as wide, and 26 dots up) */
        int staff = mirrored ? -18 : 18, body = 0, y = Y + 70*below;
        assert(s && s->cast && sight_of(s, X+body, y, 0) < 150 && sight_of(s, X+staff, y, 0) < 235 && sight_of(s, X-staff, y, 0) == 255 && sight_of(s, X, Y-40*below, 0) == 255);
        assert(sight_of(s, X, Y+40*below, 0) < 130 && sight_of(s, X, Y+40*below, 0) > 80);     /* (at its feet, whichever side the light is on, and no darker than one shadow) */
        assert(sight_of(s, X, y - 20, 20) == sight_at(s, s->see, X, y));
        assert(walls_sight(X, Y, REACH)->cast == s->cast);
    }
    free(cut);
    walls_posts(NULL, 0);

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
    /* a house of Shattered Lands: walls three squares wide on its sides, two deep and their tops across, a doorway in the front, a garden wall below it */
    enum { L = 20, R = 40, T = 20, B = 40, TOP = 1 };
    static uint8_t sky[WALLS_ROWS][WALLS_COLUMNS], bare[WALLS_ROWS][WALLS_COLUMNS];
    memset(squares, 0, sizeof squares);
    memset(sky, 1, sizeof sky);
    for (int r = T; r <= B; r++) for (int c = L; c <= R; c++) {
        int side = c < L+3 || c > R-3, across = r == T+1 || r == T+2 || r >= B-1;
        sky[r][c] = 0;
        at(c, r, side || across ? WALL : r == T || r == B-2 ? TOP : 0);
        if (r >= B-2 && c == 30) at(c, r, 0);
    }
    for (int r = B+1; r < B+8; r++) for (int c = L+6; c < L+9; c++) at(c, r, WALL);
    at(35, B, TAKEN);                                               /* (a hole to look through, but not a way) */
    walls_now(squares, NULL);
    walls_open(squares, sky, bare);
    for (int c = L+4; c < R-3; c++) for (int r = T; r <= B; r++) if (c != 30) assert(bare[r][c] == (r >= B-2));     /* (the back wall as its room, the front as the street) */
    assert(!bare[B][30] && !bare[30][30] && bare[B+3][30] && bare[T-1][30]);
    assert(bare[30][L] && !bare[30][L+1] && !bare[30][L+2] && !bare[30][R-2] && bare[30][R]);     /* (a side wall: each face as the ground on its side, its top as the room) */
    for (int r = B+1; r < B+8; r++) for (int c = L+6; c < L+9; c++) assert(bare[r][c]);

    puts("walls stop the light: ok");
    return 0;
}
