/* wide_lift.c: the sequel's lighter map (runtime/wide_lift.h) without a game. */
#include "../runtime/wide_lift.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static int near(uint32_t a, uint32_t b, int by)
{
    for (int at = 0; at < 24; at += 8) if (abs((int)(a >> at & 255) - (int)(b >> at & 255)) > by) return 0;
    return 1;
}

int main(void)
{
    assert(lift_color(0xFF000000) == 0xFF000000 && near(lift_color(0xFFFFFFFF), 0xFFFFFFFF, 1));
    assert(near(lift_color(0xFF040408), 0xFF040408, 2));                /* (the dark round a cave) */
    assert(near(lift_color(0xFF707070), 0xFF919191, 2));                /* (L* 47 to 60; a gray stays gray) */
    uint32_t red = lift_color(0xFFC00000);                              /* (red stays red) */
    assert((red >> 16 & 255) > 0xC0 && (red >> 8 & 255) < 0x30);
    uint32_t brown = lift_color(0xFF403018);
    assert((brown >> 16 & 255) > 0x40 && (brown >> 8 & 255) > 0x30 && (brown >> 16 & 255) > (brown & 255));
    for (uint32_t v = 1, last = 0; v < 256; v++) {                      /* (never darker, and never past a lighter one) */
        uint32_t out = lift_color(0xFF000000 | v*0x10101) & 255;
        assert(out + 1 >= v && out >= last);
        last = out;
    }

    /* half way to black: the same as the lifted color half way to black; all the way: black */
    uint32_t steady[256] = {0}, day[256], now[256], lit[256], out[256];
    for (int i = 0; i < 256; i++) day[i] = 0xFF000000 | (uint32_t)i << 16 | (uint32_t)(255-i) << 8 | (uint32_t)i >> 1;
    for (int i = 10; i < 250; i += 40) steady[i] = day[i];
    OwnFade fade = own_fade(steady, day);
    assert(fade.plain);
    lift_colors(day, &fade, lit);
    for (int share = 1; share >= 0; share--) {
        for (int i = 0; i < 256; i++) now[i] = 0xFF000000 | (share ? day[i] >> 1 & 0x7F7F7F : 0);
        fade = own_fade(steady, now);
        lift_colors(now, &fade, out);
        for (int i = 0; i < 256; i++) assert(near(out[i], share ? lit[i] >> 1 & 0x7F7F7F : 0, 6));
    }
    puts("wide lift: ok");
    return 0;
}
