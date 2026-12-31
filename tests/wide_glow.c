/* The colored light round each flame (runtime/wide_glow.h). */
#include "../runtime/wide_glow.h"
#include "light_by_dots.h"
#include <assert.h>
#include <stdio.h>

enum { W = 400, H = 90, X = 200, Y = 45 };
static GlowDot dots[W*H];
static GlowFall fall;

int main(void)
{
    /* The Player's Handbook's order: candle, torch, lantern, campfire, bonfire, continual light. */
    assert(glow_book[3] < glow_book[0] && glow_book[0] < glow_book[1] && glow_book[1] < glow_book[8] &&
           glow_book[8] < glow_book[9] && glow_book[9] < glow_book[2]);
    assert(glow_book[2] == 60/5*16 && glow_book[6] == glow_book[0] && glow_book[7] == glow_book[1]);
    /* A campfire and the signal pyre by their pictures; a torch, a brazier and the unlit pyre stay what they are. */
    assert(fire_kind(1, 158, 0) == 9 && fire_kind(2, 260, 0) == 9 && fire_kind(1, 648, 1) == 9 && fire_kind(1, 8104, 1) == 9);
    assert(fire_kind(2, 23349, 1) == 9 && fire_kind(1, 8181, 1) == 10 && fire_kind(1, 1636, 0) == 10);
    assert(fire_kind(1, 140, 0) == 1 && fire_kind(1, 8180, 0) == 1 && fire_kind(1, 8103, 0) == 1 && fire_kind(1, 23350, 0) == 1);
    assert(fire_kind(1, 158, 1) == 1 && fire_kind(2, 648, 0) == 2 && fire_kind(4, 158, 0) == 4 && fire_kind(6, 8104, 0) == 6);

    /* Strongest at the flame, less with each dot, none at its reach, in the source's own color; the edge of the layer is kept. */
    GlowSource torch = {60, 40, .30f, .16f, {1, .5f, 0}};
    glow_fall(&fall, &torch);
    glow_shed(dots, W, W, H, &fall, X, Y);
    for (int x = X; x < X+60; x++) assert(dots[Y*W+x+1].light[0] <= dots[Y*W+x].light[0]);
    GlowDot at = dots[Y*W+X], out = dots[Y*W+X+60];
    assert(at.light[0] == 77 && at.light[1] == 38 && !at.light[2] && at.halo[0] == 41);
    assert(!out.light[0] && !out.halo[0] && !dots[Y*W+X+40].halo[0]);
    glow_shed(dots, W, W, H, &fall, -5, H+5);
    glow_shed(dots, W, W, H, &fall, W+30, -30);
    /* Many together stop at the most a layer holds. */
    for (int i = 0; i < 9; i++) glow_shed(dots, W, W, H, &fall, X, Y);
    assert(dots[Y*W+X].light[0] == 255);

    /* A light made to reach past the kept table fades on as evenly beyond it (480 dots: continual light with DS_WIDE_GLOW=1,1,2). */
    GlowSource far = {480, 40, .30f, .16f, {1, .56f, .20f}};
    memset(dots, 0, sizeof dots);
    glow_fall(&fall, &far);
    glow_shed(dots, W, W, H, &fall, 0, Y);
    assert(dots[Y*W+300].light[0] > 0);
    for (int x = 0; x < W-1; x++) assert((unsigned)(dots[Y*W+x].light[0] - dots[Y*W+x+1].light[0]) <= 1);

    /* On a color: toward its daylight, never past it by the light; one brighter already stays; the halo shows over black. */
    GlowDot light = {{255, 128, 0}, {0, 0, 0}}, halo = {{0, 0, 0}, {51, 0, 0}}, none = {{0, 0, 0}, {0, 0, 0}};
    assert(glow_color(0xFF102030, 0xFF808080, &none) == 0xFF102030);
    assert(glow_color(0xFF102030, 0xFF808080, &light) == 0xFF806030);
    assert(glow_color(0xFFFF2030, 0xFF808080, &light) == 0xFFFF6030);
    assert(glow_color(0xFF000000, 0xFF000000, &light) == 0xFF000000);
    assert(glow_color(0xFF000000, 0xFF000000, &halo) == 0xFF330000);
    printf("wide glow: ok\n");
    return 0;
}
