/* Scroll the real compositor under a synthetic Loader picture. Check every
 * canvas pixel for displaced borders, including after a busy-frame repeat. */
#define main ravager_wide_main
#include "ravager_wide.c"
#undef main
#include "../runtime/wide.c"

enum { W = WIDE_OUTPUT_W, H = WIDE_OUTPUT_H, PW = 180 };
static uint32_t canvas[H*W], clean[H*W];

static int ink(int x, int y, int h, int scroll)
{
    return x == 0 || x == PW-1 || y == 0 || y == h-1 ? 1 : 2 + (x+y+scroll)%4;
}

static void frame(int h, int scroll)
{
    picture.pw = h ? PW : 0;
    picture.ph = h;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < PW; x++)
            picture.panel[y*PW + (x%4)*(PW/4) + x/4] = ink(x,y,h,scroll);
    select_panel(1);
    start_glide(1, scroll%2 ? 4 : -4, scroll%2 ? -2 : 2);
    compose(canvas, report_palette, picture.pixels, picture.tags);
    memcpy(clean, canvas, sizeof clean);
    /* The next game frame must not alter the selected picture. */
    memset(picture.panel, 0, sizeof picture.panel);
    int left = W-5*PW, top = H-5*h;
    for (int inside = 0; inside <= 1; inside++) {
        wide_window_overlays(canvas, inside, left, top);
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
            uint32_t expected = clean[y*W+x];
            assert(expected != report_palette[1]);
            if (x >= left && y >= top) {
                expected = report_palette[ink((x-left)/5, (y-top)/5, h, scroll)];
                if (inside && x < left+5 && y < top+5) expected = report_palette[6];
            }
            assert(canvas[y*W+x] == expected);
        }
        wide_window_restore(canvas);
        assert(!memcmp(canvas, clean, sizeof clean));
    }
}

int main(void)
{
    for (int i = 0; i < 256; i++) report_palette[i] = 0xff000000u+i;
    memset(map.visible, 1, sizeof map.visible);
    for (int y = 0; y < WIDE_H; y++) for (int x = 0; x < WIDE_W; x++)
        map.world[y][x] = 7 + (x+y)%100;
    report_own = host_pointer.have_shape = host_pointer.mask[0][0] = 1;
    host_pointer.shape[0][0] = 6;
    draw_scale = 5;
    for (int i = 0; i < ZOOM_LEVELS; i++) {
        zoom = zoom_levels[i];
        crop_w = zoom_crop_w(zoom); crop_h = zoom_crop_h(zoom);
        inset_x = (crop_w-320)/2; inset_y = (crop_h-200)/2;
        frame(78, 0);
        frame(78, 1);
        frame(130, 2);
        frame(15, 3);
        frame(0, 4);
    }
    puts("wide combat log layer tests passed");
}
