/* wide_pointer.c: the pointer drawn over the wide view's own drawings (runtime/wide_pointer.c). */
#include "../runtime/wide_pointer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

int main(void)
{
    static WidePointer p;
    static uint8_t live[64000], pointer[64000], out[64000], none[64000];
    static uint32_t pal[256], dst[100*80];
    for (int i = 0; i < 256; i++) pal[i] = 0xff000000u | i;
    /* A board of 7s; the game's pointer, a 2x3 block of 200 with its tip at (50,40) (the mouse) */
    memset(live, 7, sizeof live);
    for (int y = 40; y < 43; y++) for (int x = 50; x < 52; x++) { live[y*320+x] = 200; pointer[y*320+x] = 1; }
    wide_pointer_track(&p, live, pointer, 50, 40);
    CHECK(p.have_shape && p.seen && p.dx == 0 && p.dy == 0);
    /* What was under it the first time is the pointer's own colour; learn the board from a picture
     * with the pointer elsewhere, then hide it at its old place */
    static uint8_t live2[64000], pointer2[64000];
    memset(live2, 7, sizeof live2);
    live2[10*320+10] = 200; pointer2[10*320+10] = 1;   /* (a one-pixel pointer, the mouse at 9,9) */
    wide_pointer_track(&p, live2, pointer2, 9, 9);
    CHECK(p.dx == 1 && p.dy == 1 && p.mask[0][0] && !p.mask[0][1]);
    wide_pointer_track(&p, live, pointer, 50, 40);
    wide_pointer_hide(&p, live, pointer, out, none);
    CHECK(out[40*320+50] == 7 && out[42*320+51] == 7 && out[0] == 7);
    for (int i = 0; i < 64000; i++) if (none[i]) { CHECK(!"pointer mask left"); break; }
    /* Hiding in place (out == live) works too */
    memcpy(out, live, sizeof out);
    wide_pointer_hide(&p, out, pointer, out, none);
    CHECK(out[41*320+51] == 7);
    /* Drawn at 4x where the mouse is: its tip there, clipped at the picture's edge */
    wide_pointer_draw(&p, dst, 100, 80, pal, 20, 30, 4);
    CHECK(dst[30*100+20] == pal[200] && dst[(30+11)*100+20+7] == pal[200]);
    CHECK(dst[(30+12)*100+20] == 0 && dst[30*100+28] == 0 && dst[29*100+20] == 0);
    memset(dst, 0, sizeof dst);
    wide_pointer_draw(&p, dst, 100, 80, pal, 96, 78, 4);
    CHECK(dst[78*100+99] == pal[200] && dst[79*100+96] == pal[200]);
    /* A picture with no pointer keeps the shape it had */
    static uint8_t blank[64000];
    wide_pointer_track(&p, live2, blank, 0, 0);
    CHECK(p.have_shape && !p.seen && p.dx == 0 && p.dy == 0 && p.mask[2][1]);
    if (failures) return 1;
    printf("wide pointer: ok\n");
    return 0;
}
