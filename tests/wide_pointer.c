/* Exercise the VGA writes and reads the two games use for the pointer. */
#include "../runtime/wide_pointer.h"
#include "../runtime/vga.c"
#include <assert.h>

static WidePointer stroke, last;
static int wide = 1, drawing;
int wide_enabled(void) { return wide; }
void trace(const char *fmt, ...) { (void)fmt; }
uint32_t *ds_code_base;
uint32_t see_through_dot(CPU *cpu, int x, int y, int again) { (void)cpu; (void)x; (void)y; (void)again; return 0; }
void wide_pointer_tag(int on)
{
    drawing = on;
    if (on) stroke = (WidePointer){.at_x=10, .at_y=8, .tip_x=11, .tip_y=10};
    else wide_pointer_finish(&last, &stroke);
}
int wide_pointer_pixel(unsigned a, unsigned plane, uint8_t colour)
{
    return drawing && wide_pointer_write(&stroke, a, plane, colour) && wide;
}

void wide_pointer_painted(unsigned a, unsigned plane, uint8_t number, uint16_t ink) { if (drawing) wide_pointer_paint(&stroke, a, plane, number, ink); }

int main(void)
{
    vga_init();
    /* The Ravager intro uses chained mode 13h. Its save-under reads
     * must see the film even after the helper draws at this address. */
    g_seq[4] = 8;
    unsigned pixel = 0xA0000 + 8*320 + 10;
    uint8_t background;
    video_write(NULL, pixel, 27);
    vga_tag(1);
    video_write(NULL, pixel, 233);
    vga_tag(0);
    video_read(pixel, &background);
    assert(background == 27 && last.mask[0][0] && last.shape[0][0] == 233);
    last = (WidePointer){0};
    g_seq[4] = 0;
    g_seq[2] = 4;
    g_gc[4] = 2;
    unsigned at = 8*80 + 2, other = 0x4000 + at;
    planar_write(at, 7);
    planar_write(other, 9);
    planar_write(at+20, 200);  /* an identical item remains in its slot */
    uint8_t saved = planar_read(at);
    vga_tag(1);
    planar_write(at, 200);
    planar_write(other, 200);
    assert(!last.have_shape);
    vga_tag(0);
    assert(last.have_shape && last.mask[0][0] && last.shape[0][0] == 200);
    assert(last.dx == -1 && last.dy == -2);
    assert(planar_read(at) == 7 && planar_read(other) == 9);
    assert(planar_read(at+20) == 200);

    /* Copy a page through the latches, then restore a saved byte. */
    g_gc[5] = 1;
    planar_read(other);
    planar_write(at, 0);
    assert(planar_read(at) == 9 && !g_tag[2][at]);
    g_gc[5] = 0;
    planar_write(at, saved);
    assert(planar_read(at) == 7);

    /* A latch copy can itself be the tagged drawing. */
    planar_read(at+20);
    g_gc[5] = 1;
    vga_tag(1);
    planar_write(at+1, 0);
    vga_tag(0);
    assert(!last.mask[0][0] && last.shape[0][4] == 200 && planar_read(at+1) == 0);
    g_gc[5] = 0;
    vga_tag(1);
    planar_write(0x8000, 12);
    vga_tag(0);
    assert(planar_read(0x8000) == 12 && last.shape[0][4] == 200);

    /* Only the same picture can supply pixels cut off by the guest edge. */
    WidePointer whole = {.at_x=100, .at_y=100, .tip_x=100, .tip_y=100, .mode=2, .sprite=9, .have_shape=1};
    whole.mask[0][0] = whole.mask[0][4] = whole.mask[4][0] = 1;
    whole.shape[0][0] = 201; whole.shape[0][4] = 202; whole.shape[4][0] = 203;
    WidePointer twin = whole, cut = {.at_x=319, .at_y=8, .tip_x=319, .tip_y=8, .mode=2, .sprite=9, .have_shape=1};
    twin.shape[0][0] = 77; twin.mask[4][0] = 0;
    wide_pointer_finish(&last, &whole);
    wide_pointer_finish(&last, &twin);     /* (another picture in the same memory, under the same handle) */
    cut.mask[0][0] = cut.mask[4][0] = 1;
    cut.shape[0][0] = 201; cut.shape[4][0] = 203;
    wide_pointer_finish(&last, &cut);
    assert(last.mask[0][4] && last.shape[0][4] == 202 && last.at_x == 319);
    cut.at_x = 40; cut.at_y = 199;
    cut.mask[4][0] = 0; cut.mask[0][4] = 1; cut.shape[0][4] = 202;
    wide_pointer_finish(&last, &cut);
    assert(last.mask[4][0] && last.shape[4][0] == 203);
    cut.shape[0][0] = 77;
    wide_pointer_finish(&last, &cut);
    assert(!last.mask[4][0]);
    cut.kind++;
    cut.shape[0][0] = 201;
    wide_pointer_finish(&last, &cut);
    assert(!last.mask[4][0] && last.shape[0][0] == 201);
    /* A picture first seen cut is never taken for a whole one. */
    cut.at_y = 198;
    wide_pointer_finish(&last, &cut);
    cut.at_y = 100; cut.mask[4][0] = 1; cut.shape[4][0] = 9;
    wide_pointer_finish(&last, &cut);
    cut.at_y = 199; cut.mask[4][0] = 0;
    wide_pointer_finish(&last, &cut);
    assert(last.mask[4][0] && last.shape[4][0] == 9);

    uint32_t pal[256] = {[201]=123, [255]=0xffffffff}, dst[80*100] = {0};
    wide_pointer_initial(&last, pal);
    wide_pointer_draw(&last, dst, 100, 80, pal, 98, 79, 5);
    assert(dst[7998] == pal[255] && dst[7999] == pal[255] && dst[7997] == 0);

    /* The pointer keeps its colours while the picture fades to one colour and until the next picture is there. */
    static PointerColours kept;
    uint32_t next[256], bright[256] = {[255]=0xffffff}, fading[256];
    assert(wide_pointer_colours(&kept, &last, bright, 1000) == bright);
    for (int step = 1; step <= 60; step++) {
        for (int i = 0; i < 256; i++) {
            int level = ((int)(bright[i] & 255)*(60-step) + 90*step)/60;
            fading[i] = (uint32_t)level * 0x10101;
        }
        const uint32_t *in = wide_pointer_colours(&kept, &last, fading, 1000+step*15);
        assert(step < 10 || (in == kept.palette && in[255] == bright[255] && in[0] == bright[0]));
    }
    assert(wide_pointer_colours(&kept, &last, fading, 9000) == kept.palette);
    memcpy(next, bright, sizeof next);
    next[255] = 0xc0c0c0;                   /* (a picture whose pointer is a little darker: its own once it stays) */
    assert(wide_pointer_colours(&kept, &last, next, 9100) == kept.palette);
    assert(wide_pointer_colours(&kept, &last, next, 9500) == next);

    /* The 4:3 game still reads its own pixels and the panel sees their marks. */
    wide = 0;
    vga_tag(1);
    planar_write(at, 200);
    vga_tag(0);
    assert(planar_read(at) == 200 && g_tag[2][at]);
    g_seq[4] = 8;
    vga_tag(1);
    video_write(NULL, pixel, 90);
    vga_tag(0);
    video_read(pixel, &background);
    assert(background == 90);
    puts("wide pointer: ok");
    /* A new mode shows video memory from its start, whichever page was on show: Wake of the Ravager's films
     * start as often from the second page. */
    static uint8_t pixels[64000], tags[64000];
    g_crtc[0x0C] = 0x40;
    vga_set_mode(NULL, 0x13);
    g_seq[4] = 0x0E;
    video_write(NULL, 0xA0000 + 5*320 + 7, 99);
    wide_vga_live(pixels, tags);
    assert(pixels[5*320 + 7] == 99);

    /* A blow's burst with its damage: its dots are known on the game's page, on a copy of it too, until they are drawn over. */
    static uint8_t burst[64000];
    unsigned where = 5*80 + 2, page_two = 0x4000;
    g_seq[2] = 15; g_gc[5] = 0; g_gc[1] = 0; g_gc[3] = 0; g_gc[8] = 0xFF;
    g_crtc[0x0C] = 0; g_crtc[0x13] = 40;
    planar_write((uint16_t)where, 30);                      /* (the floor there) */
    vga_burst(1);
    planar_write((uint16_t)where, 90);
    vga_burst(0);
    planar_write((uint16_t)(where + 1), 30);
    wide_vga_live_burst(burst);
    for (int i = 0; i < 12; i++) assert(burst[5*320 + 4 + i] == (i >= 4 && i < 8));
    g_gc[5] = 1;                                            /* (the page copied to the other one, which is shown) */
    planar_read((uint16_t)where);
    planar_write((uint16_t)(page_two + where), 0);
    g_crtc[0x0C] = 0x40;
    wide_vga_live_burst(burst);
    assert(burst[5*320 + 8] && !burst[5*320 + 12]);
    planar_read((uint16_t)(where + 1));                     /* (what was under it put back) */
    planar_write((uint16_t)(page_two + where), 0);
    wide_vga_live_burst(burst);
    assert(!burst[5*320 + 8]);
    /* what a map pass draws is no burst of the game's */
    vga_burst(1);
    wide_vga_begin();
    g_gc[5] = 0;
    planar_write((uint16_t)(page_two + where), 90);
    wide_vga_end();
    vga_burst(0);
    wide_vga_live_burst(burst);
    assert(!burst[5*320 + 8]);

    /* An item on the pointer painted in colors of its own: a dot's paint goes with its number alone, and in a fade the pointer keeps its look. */
    static uint32_t look[256], out[4];
    static const uint8_t item[2] = {200, 201};
    static const uint16_t inks[2] = {PAINT_FIRST + 5, 0};
    static const int page[4] = {0, 0, 319, 199};
    g_gc[5] = 0;
    paint_color[5] = 0xFF123456; look[200] = 0xFF0000FF; look[201] = 0xFF00FF00;
    vga_tag(1);
    wide_vga_inks(0, 80, 10, 8, 2, 1, item, inks, 0, page);
    g_seq[2] = 4; planar_write(8*80 + 2, 200);
    g_seq[2] = 8; planar_write(8*80 + 2, 201);
    vga_tag(0);
    wide_pointer_draw(&last, out, 2, 1, look, 1, 2, 1);
    assert(out[0] == 0xFF123456 && out[1] == 0xFF00FF00 && !live_ink[2][8*80 + 2]);
    paint_is[5] = PAINT_OFF;
    assert(wide_pointer_dot(&last, 0, 0, look) == 0xFF0000FF);
    vga_tag(1);
    wide_vga_inks(0, 80, 10, 8, 2, 1, item, inks, 0, page);
    g_seq[2] = 4; planar_write(8*80 + 2, 199);
    vga_tag(0);
    assert(!last.ink[0][0]);
    return 0;
}
