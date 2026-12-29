/* The area's picture kept as it is drawn, and the views drawn ahead of the camera (runtime/wide_kept.h). */
#include "../runtime/wide_kept.h"
#include <stdio.h>

static int failed;
#define CHECK(what) do { if (!(what)) { printf("wide_kept: line %d: %s\n", __LINE__, #what); failed = 1; } } while (0)

static uint8_t dot(int x, int y) { return (uint8_t)(1 + (x*7 + y*13) % 250); }

/* The view a pass would draw; the first columns wrong, as the games leave them. */
static void draw(Kept *k, int x, int y, uint16_t now)
{
    static uint8_t view[64000];
    for (int r = 0; r < 200; r++) for (int c = 0; c < 320; c++)
        view[r*320 + c] = c < KEPT_EDGE && x > k->x ? 0 : dot(x+c, y+r);
    kept_put(k, view, NULL, x, y, now);
}

/* A window that goes by DX, DY a step from LEFT, TOP: each strip right, and how many views a step takes at most once it is on its way. */
static int most_views(int left, int top, int dx, int dy, int steps, int *all)
{
    enum { W = 960, H = 540 };
    static uint8_t strip[H][W];
    Kept k = {1};
    kept_area(&k, 0, 0, 2048, 1568, 0);
    int most = 0, x, y;
    *all = 0;
    for (int n = 0; n < steps; n++) {
        left += dx; top += dy;
        int views = 0, x0 = dx > 0 ? left+W-dx : left, x1 = dx > 0 ? left+W : left-dx;
        int y0 = dy > 0 ? top+H-dy : top, y1 = dy > 0 ? top+H : top-dy;
        for (int side = 0; side < 2; side++) {
            int a = side ? left : x0, b = side ? y0 : top, c = side ? left+W : x1, d = side ? y1 : top+H;
            if (side ? !dy : !dx) continue;
            while (kept_gap(&k, a, b, c, d, NULL, 0, dx, dy, &x, &y)) { draw(&k, x, y, 1); if (++views > 12) return 99; }
            CHECK(kept_whole(&k, a, b, c, d));
            kept_get(&k, strip[0], NULL, W, left, top, a, b, c, d);
            for (int r = b; r < d; r++) for (int q = a; q < c; q++)
                if (strip[r-top][q-left] != dot(q, r)) { CHECK(!"a kept dot is another place's"); return 99; }
        }
        const int window[4] = {left, top, left+W, top+H};
        if (kept_gap(&k, left-(dx<0)*KEPT_AHEAD, top-(dy<0)*KEPT_AHEAD, left+W+(dx>0)*KEPT_AHEAD, top+H+(dy>0)*KEPT_AHEAD,
                     window, 1, dx, dy, &x, &y)) { draw(&k, x, y, 1); views++; }
        if (n && views > most) most = views;
        *all += views;
    }
    free(k.dots);
    free(k.known);
    return most;
}

int main(void)
{
    int all;
    /* (the window's corner stands at places between the cells too: 70 in the slave pens) */
    CHECK(most_views(8, 70, 4, 0, 200, &all) == 1 && all <= 16);
    CHECK(most_views(1000, 70, -4, 0, 200, &all) == 1 && all <= 16);
    CHECK(most_views(500, 71, 0, 4, 200, &all) == 1 && all <= 24);
    CHECK(most_views(500, 1001, 0, -4, 200, &all) == 1 && all <= 24);
    CHECK(most_views(40, 70, 4, 4, 200, &all) == 1 && all <= 40);
    CHECK(most_views(1000, 903, -4, -4, 200, &all) == 1 && all <= 40);
    CHECK(most_views(1000, 70, -4, 4, 200, &all) == 1 && all <= 40);

    Kept k = {1};
    int x, y;
    kept_area(&k, 0, 0, 2048, 1568, 0);
    draw(&k, 304, 200, 10);
    CHECK(!kept_whole(&k, 304, 200, 624, 400));                             /* (the first columns aren't believed) */
    CHECK(kept_whole(&k, 320, 200, 624, 400));
    CHECK(kept_whole(&k, 2048, 0, 2100, 1568));                             /* (past the area: nothing is needed) */
    CHECK(!kept_gap(&k, 320, 200, 624, 400, NULL, 14, 1, 0, &x, &y));
    CHECK(kept_gap(&k, 320, 200, 624, 400, NULL, 15, 1, 0, &x, &y));        /* (old) */
    CHECK(!kept_gap(&k, 320, 200, 624, 400, NULL, 0, 1, 0, &x, &y));        /* (old, but it will do for a strip) */
    kept_forget(&k, 401, 301, 402, 302);                                    /* (a figure moved there) */
    CHECK(!kept_whole(&k, 320, 200, 624, 400) && kept_whole(&k, 404, 200, 624, 400));
    CHECK(kept_gap(&k, 320, 200, 624, 400, NULL, 0, 1, 0, &x, &y) && x <= 384 && y <= 300);
    const int hole[4] = {396, 296, 420, 320};
    CHECK(!kept_gap(&k, 320, 200, 624, 400, hole, 0, 1, 0, &x, &y));        /* (in the window: not looked at) */
    draw(&k, 0, 0, 10);
    CHECK(kept_whole(&k, 0, 0, 320, 200));                                  /* (the area's own edge: its first columns are right) */
    kept_area(&k, 0, 0, 2048, 1568, 0);
    CHECK(kept_whole(&k, 0, 0, 320, 200));
    kept_area(&k, 0, 0, 1024, 800, 0);                                         /* (another area: nothing of the old one) */
    CHECK(!kept_whole(&k, 0, 0, 320, 200));
    kept_area(&k, 0, 0, 300, 100, 0);                                          /* (smaller than a view: nothing is kept) */
    CHECK(!kept_whole(&k, 0, 0, 4, 4) && !kept_gap(&k, 0, 0, 4, 4, NULL, 0, 1, 0, &x, &y));
    CHECK(kept_age(kept_second(65534999999ULL + 3000000), kept_second(65534999999ULL)) == 3);   /* (18 hours on) */
    if (!failed) printf("wide_kept: ok\n");
    return failed;
}
