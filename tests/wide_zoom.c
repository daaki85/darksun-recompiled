/* The wide map's zoom arithmetic (runtime/wide_zoom.h): levels, crops, pages, canvas mapping. */
#include "../runtime/wide_zoom.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    /* Each level fills the 1920x1080 canvas with a whole number of crop pixels. */
    static const int crop[ZOOM_LEVELS][2] = {{960,540},{768,432},{640,360},{480,270},{384,216}};
    for (int i = 0; i < ZOOM_LEVELS; i++) {
        int z = zoom_levels[i];
        assert(zoom_crop_w(z) == crop[i][0] && zoom_crop_h(z) == crop[i][1]);
        assert(zoom_crop_w(z)*z == 4*ZOOM_CANVAS_W && zoom_crop_h(z)*z == 4*ZOOM_CANVAS_H);
        /* The native 320x200 view always fits inside the crop. */
        assert(zoom_crop_w(z) >= 320 && zoom_crop_h(z) >= 200);
        /* Pages cover the crop without a gap, and the last ends at its edge. */
        for (int side = 0; side < 2; side++) {
            int size = side ? zoom_crop_h(z) : zoom_crop_w(z), page = side ? 200 : 320;
            int n = zoom_pages(size, page), covered = 0;
            assert(n >= 1 && n <= 3);
            for (int p = 0; p < n; p++) {
                int at = zoom_page_origin(p, n, size, page);
                assert(at <= covered && at >= 0);
                covered = at + page;
            }
            assert(covered == size);
        }
        /* Canvas -> crop -> canvas lands on the crop pixel's first canvas pixel. */
        for (int c = 0; c < zoom_crop_w(z); c++) {
            int x = zoom_to_canvas(c, z);
            assert(zoom_to_crop(x, z) == c && (x == 0 || zoom_to_crop(x-1, z) == c-1));
        }
        assert(zoom_to_crop(ZOOM_CANVAS_W-1, z) == zoom_crop_w(z)-1);
        assert(zoom_to_crop(ZOOM_CANVAS_H-1, z) == zoom_crop_h(z)-1);
    }
    /* The 3x of today, as before: pages at 0/320 across and 0/160 down. */
    assert(zoom_page_origin(1, 2, 640, 320) == 320 && zoom_page_origin(1, 2, 360, 200) == 160);
    assert(zoom_to_canvas(160, 12) == 480 && zoom_to_crop(1439, 12) == 479);
    /* Steps hold at the ends; settings snap to a level. */
    assert(zoom_step(12, 1) == 16 && zoom_step(12, -1) == 10 && zoom_step(20, 1) == 20 && zoom_step(8, -1) == 8);
    assert(zoom_step(12, 5) == 20 && zoom_step(12, -5) == 8);
    assert(zoom_nearest(12) == 12 && zoom_nearest(10) == 10 && zoom_nearest(15) == 16 && zoom_nearest(0) == 8 &&
           zoom_nearest(99) == 20);
    puts("wide zoom checks passed");
    return 0;
}
