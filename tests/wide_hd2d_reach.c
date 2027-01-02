/* The tilted view reaches the map's edges (wide_hd2d_reach.h): for each camera, zoom and size of map, scrolled all the way, the front
 * and the back row, where it shows least, come to the edge, and no ground outside the flat picture shows but where the map ends. */
#include <stdio.h>
#include <stdlib.h>
#include "../runtime/wide_hd2d_reach.h"

int main(void)
{
    static const struct { float pitch, fov; int parallel; } cameras[] = {{45, 10, 0}, {38, 10, 0}, {38, 10, 1}, {60, 10, 0}, {45, 10, 1}};
    static const int pictures[][2] = {{960, 540}, {768, 432}, {640, 360}, {480, 270}, {384, 216}};
    static const int maps[][2] = {{2048, 1568}, {320, 208}, {320, 200}, {640, 400}, {800, 1568}, {2048, 300}, {400, 240}, {960, 540}, {1000, 560}, {344, 1568}};
    int wrong = 0, seen = 0;
    for (int c = 0; c < 5; c++) for (int p = 0; p < 5; p++) for (int m = 0; m < 10; m++) {
        float w = (float)pictures[p][0], h = (float)pictures[p][1]; int mw = maps[m][0], mh = maps[m][1];
        HdReach r = hd_reach(cameras[c].pitch, cameras[c].fov, cameras[c].parallel, w, h, (float)mw, (float)mh);
        float a = (float)mw < w ? (float)mw : w, b = (float)mh < h ? (float)mh : h;
        int across = hd_travel(r.across, (int)w, mw, 320), up = hd_travel(r.behind, (int)h, mh, 200), down = hd_travel(r.before, (int)h, mh, 200);
        int shift = r.whole || cameras[c].parallel;
        float push = across ? 1 : 0, left[2], miss = 0, over = 0;
        for (int row = 0; row < 2; row++) {                 /* (the left edge, from the flat picture's middle) */
            float part = row ? r.back : r.front, middle = -push*(shift ? r.across : (w - r.span)/2), eye = shift ? 0 : -push;
            float at = middle + eye*r.span/2;
            left[row] = at - part*r.span/2*(1 + eye);
        }
        miss = fmaxf(miss, left[0] + a/2);
        miss = fmaxf(miss, r.rest - (up ? r.behind : 0) - r.up + b/2);
        miss = fmaxf(miss, b/2 - (r.rest + (down ? r.before : 0) + r.down));
        if (mw > w) over = fmaxf(over, -w/2 - left[1]);
        if (mh > h) { over = fmaxf(over, -h/2 - (r.rest - (up ? r.behind : 0) - r.up)); over = fmaxf(over, r.rest + (down ? r.before : 0) + r.down - h/2); }
        seen++;
        if (miss > 1 || over > 1) { wrong++; printf("camera %d, picture %.0f by %.0f, map %d by %d: %.0f dots short, %.0f too far (span %.0f, travel %d %d %d)\n", c+1, w, h, mw, mh, miss, over, r.span, across, up, down); }
    }
    printf("wide_hd2d_reach: %d of %d right\n", seen - wrong, seen);
    return wrong != 0;
}
