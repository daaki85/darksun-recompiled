/* Slopes read from the ground's drawing, wet ground and lava's glow (runtime/wide_relief.h). */
#include "wide_relief.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { N = RELIEF_W*RELIEF_H, LAVA = 1, WATER = 2 };
static int always(void) { return 1; }
static int never(void) { return 0; }
static int bright(uint32_t c) { return (int)((c >> 16 & 255) + (c >> 8 & 255) + (c & 255)); }

int main(void)
{
    ReliefDot *dots = malloc(N*sizeof *dots);
    uint8_t *ground = malloc(N), *things = calloc(N, 1), *is = calloc(N, 1);
    static float colors[256][3];
    for (int i = 0; i < 256; i++) for (int k = 0; k < 3; k++) colors[i][k] = (float)(60 + i/2);
    /* flat ground, with ripples (columns of light and dark) on a stretch of it, and a pool of lava */
    memset(ground, 100, N);
    for (int y = 100; y < 300; y++) for (int x = 100; x < 300; x++) ground[y*RELIEF_W+x] = (uint8_t)(x/4 & 1 ? 130 : 80);
    for (int y = 600; y < 680; y++) for (int x = 600; x < 680; x++) is[y*RELIEF_W+x] = LAVA;
    for (int y = 900; y < 980; y++) for (int x = 600; x < 680; x++) is[y*RELIEF_W+x] = WATER;
    assert(!relief_make(dots, ground, things, is, LAVA, WATER, (const float (*)[3])colors, 0, never));
    assert(relief_make(dots, ground, things, is, LAVA, WATER, (const float (*)[3])colors, 0, always));
    const ReliefDot *flat = &dots[1200*RELIEF_W + 1200];
    assert(!flat->slope[0][0] && !flat->slope[0][1] && flat->wet[0] < 40 && !flat->halo);
    int left = 0, right = 0, down = 0;
    for (int x = 150; x < 250; x++) {
        const ReliefDot *d = &dots[200*RELIEF_W + x];
        left += d->slope[0][0] < -10; right += d->slope[0][0] > 10; down += abs(d->slope[0][1]);
    }
    assert(left > 15 && right > 15 && down < 300);
    assert(dots[640*RELIEF_W+640].halo > dots[640*RELIEF_W+700].halo && dots[640*RELIEF_W+700].halo > 0 && dots[940*RELIEF_W+640].wet[0] > 100);

    /* a slope is brighter toward the fire than away from it; flat dry ground is as it was; and nothing is done where there is no light */
    ReliefSky none = relief_sky(0, 0, 0, 0);
    ReliefAim fire = {.8f, 0}, dark = {0, 0};
    const int8_t to[2] = {90, 0}, from[2] = {-90, 0}, level[2] = {0, 0};
    uint32_t sand = 0xFF907860;
    int a = bright(relief_color(sand, to, 0, &none, 0, fire, 0, 1, 1)), b = bright(relief_color(sand, from, 0, &none, 0, fire, 0, 1, 1));
    assert(a != b && relief_color(sand, level, 0, &none, 0, fire, 0, 1, 1) == sand && relief_color(sand, to, 0, &none, 0, dark, 0, 1, 1) == sand);
    assert(relief_color(sand, to, 0, &none, 0, fire, 0, 0, 1) == sand);
    /* morning's sun stands on the other side than the afternoon's */
    ReliefSky morning = relief_sky(1, -1.5f, 5, 0), late = relief_sky(1, 1.5f, 5, 0);
    assert(morning.x*late.x < 0 && morning.strong > relief_sky(1, -1.5f, 5, 1).strong);
    int east = bright(relief_color(sand, to, 0, &morning, 1, dark, 0, 1, 1)) - bright(relief_color(sand, from, 0, &morning, 1, dark, 0, 1, 1));
    int west = bright(relief_color(sand, to, 0, &late, 1, dark, 0, 1, 1)) - bright(relief_color(sand, from, 0, &late, 1, dark, 0, 1, 1));
    assert(east != 0 && (long)(east - west) != 0);
    /* a wet dot's glint goes dark with the rest as the picture fades */
    const int8_t lit[2] = {40, 10};
    assert(relief_color(0xFF000000, lit, 255, &none, 0, fire, 0, 1, 1) != 0xFF000000 && relief_color(0xFF000000, lit, 255, &none, 0, fire, 0, 1, 0) == 0xFF000000);
    /* the glow: none, and black stays nearly black */
    assert(relief_halo(sand, 0) == sand && bright(relief_halo(sand, 200)) > bright(sand) && bright(relief_halo(0xFF000000, 255)) < 90);
    free(dots); free(ground); free(things); free(is);
    puts("slopes and glow: ok");
    return 0;
}
