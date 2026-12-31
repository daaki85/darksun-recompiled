/* The lights laid on the map a row at a time (runtime/wide_shed.h) against the same worked out dot by dot (light_by_dots.h): every dot the same, for lights
 * of every kind among walls, doorways, things and people, at the map's edges and beyond. With a number: that many rounds more, and the time both took. */
#include "light_by_dots.h"
#include "../runtime/wide_shed.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { W = 640, STRIDE = 700, H = 360, LIGHTS = 6 };
static uint16_t codes[2][H*STRIDE];
static LightAim aims[2][H*STRIDE];
static GlowDot glows[2][H*STRIDE];
static uint8_t feet[H*STRIDE], squares[WALLS_ROWS*WALLS_COLUMNS], person[40*20];
static const uint8_t kinds[5][2][3] = {{{48,31,14}, {1,2,3}}, {{96,63,30}, {1,2,2}}, {{192,134,72}, {1,4,5}}, {{16,10,3}, {1,1,2}}, {{160,104,48}, {1,2,3}}};

static unsigned long long seed = 1;
static int any(int n) { seed = seed*6364136223846793005ull + 1442695040888963407ull; return (int)((seed >> 33) % (unsigned)n); }
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec*1e3 + (double)t.tv_nsec/1e6; }

int main(int argc, char **argv)
{
    static LightFall falls[5];
    static GlowFall shines[5];
    static LightStamp stamps[5];
    double took[2] = {0, 0};
    int rounds = argc > 1 ? atoi(argv[1]) : 24;
    for (int i = 0; i < (int)sizeof person; i++) person[i] = abs(i%20-10) < 3 + i/20/8;
    Cut *cut = cut_make(person, 20, 40, 39);
    assert(cut);
    for (int round = 0; round < rounds; round++) {
        int left = any(3) ? any(WALLS_COLUMNS*16-W) : any(2) ? -any(300) : WALLS_COLUMNS*16-W+any(300), top = any(WALLS_ROWS*16-H+80)-40;
        memset(squares, 0, sizeof squares);
        for (int n = any(4) ? 60 : 0; n > 0; n--) {
            int c = any(WALLS_COLUMNS-16), r = any(WALLS_ROWS-15), across = any(2), length = 4 + any(11);
            for (int i = 0; i < length; i++) if (i != length/2) squares[(r + (across ? 0 : i))*WALLS_COLUMNS + c + (across ? i : 0)] = 0xC0;
        }
        walls_now(squares, NULL);
        LightPost posts[40];
        int people = any(3) ? 40 : 0;
        for (int i = 0; i < people; i++) posts[i] = (LightPost){left+any(W), top+any(H), 5, 72, .6f, any(4) ? cut : NULL, 10, any(2)};
        walls_posts(posts, people);
        memset(feet, 0, sizeof feet);
        for (int n = 0; n < 60; n++) {
            int x0 = any(W-40), y0 = any(H-60), kind = any(4);
            for (int y = 0; y < 60; y++) for (int x = 0; x < 40; x++) feet[(y0+y)*STRIDE + x0+x] = (uint8_t)(kind == 0 ? WALL_BESIDE : kind == 1 ? WALL_OVER : 60-y);
        }
        LightLayer l = {STRIDE, W, H, left, top, feet};
        memset(codes, 0, sizeof codes); memset(aims, 0, sizeof aims); memset(glows, 0, sizeof glows);
        for (int i = 0; i < LIGHTS; i++) {
            int k = any(5), cx = any(W+200)-100, cy = any(H+200)-100, shift = k == 2 ? LIGHT_STEPS : 1, aimed = any(5) != 0, shines_too = any(5) != 0;
            GlowSource s = {(float)kinds[k][0][0]*1.25f, k == 3 ? 12 : 40, .30f, .16f, {1.f, .56f, .20f}};
            if (!any(12)) s.reach *= 2.2f;                      /* (DS_WIDE_GLOW) */
            const LightSight *sight = any(5) ? walls_sight(left+cx, top+cy+8, (int)((float)kinds[k][0][0]*1.25f)+1) : NULL;
            light_fall(&falls[k], kinds[k][0], kinds[k][1]);
            glow_fall(&shines[k], &s);
            assert(stamp_fall(&stamps[k], kinds[k][0], kinds[k][1]) && stamp_glow(&stamps[k], &s));
            double from = now();
            if (sight) {
                sight_shed(&l, codes[0], aimed ? aims[0] : NULL, &falls[k], cx, cy, shift, sight);
                if (shines_too) sight_glow(&l, glows[0], &shines[k], cx, cy, sight);
            } else {
                if (aimed) light_aim(aims[0], STRIDE, W, H, &falls[k], cx, cy);
                light_shed(codes[0], STRIDE, W, H, &falls[k], cx, cy, shift);
                if (shines_too) glow_shed(glows[0], STRIDE, W, H, &shines[k], cx, cy);
            }
            double middle = now();
            stamp_put(&l, codes[1], aimed ? aims[1] : NULL, shines_too ? glows[1] : NULL, &stamps[k], cx, cy, shift, sight);
            took[0] += middle-from; took[1] += now()-middle;
        }
        assert(!memcmp(codes[0], codes[1], sizeof codes[0]));
        assert(!memcmp(aims[0], aims[1], sizeof aims[0]));
        assert(!memcmp(glows[0], glows[1], sizeof glows[0]));
    }
    for (int k = 0; k < 5; k++) { free(stamps[k].aim); free(stamps[k].glow); }
    if (argc > 1) printf("%d rounds of %d lights: dot by dot %.2f ms a round, by rows %.2f ms\n", rounds, LIGHTS, took[0]/rounds, took[1]/rounds);
    walls_posts(NULL, 0);
    free(cut);
    puts("lights laid a row at a time, each dot the same: ok");
    return 0;
}
