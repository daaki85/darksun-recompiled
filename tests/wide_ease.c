/* The glide of a standing figure's dots from step to step (runtime/wide_ease.h). */
#include "../runtime/wide_ease.h"
#include <assert.h>
#include <stdio.h>

static uint32_t pal[256];
static uint16_t picture = 65530;     /* (its count wraps in here) */
static uint32_t look(EaseDot *d, int to, int ms, unsigned now) { return ease_dot(d, (uint8_t)to, ms, (uint16_t)now, ++picture, pal); }
static int red(uint32_t c) { assert(c >> 24 == 0xFF); return c >> 16 & 255; }

int main(void)
{
    pal[1] = 0xFF000000; pal[2] = 0xFFC86432; pal[3] = 0xFF10FF10;
    EaseDot d = {0};
    /* The first look shows the dot as it is; a change goes to the new color evenly and stays there. */
    assert(look(&d, 1, 200, 65500) == pal[1]);
    assert(look(&d, 2, 200, 65510) == pal[1]);
    int last = 0;
    for (unsigned t = 0; t <= 200; t += 10) {            /* (the clock's 16 bits wrap in here) */
        int now = red(look(&d, 2, 200, 65510 + t));
        assert(now >= last && now <= 200 && now >= (int)t - 2 && now <= (int)t + 1);
        last = now;
    }
    assert(look(&d, 2, 200, 65510 + 201) == pal[2]);
    assert(look(&d, 2, 200, 65510 + 65536) == pal[2]);   /* (a whole turn of the clock later it still rests) */
    /* Halfway and back again: from where it is, not from the far end. */
    look(&d, 1, 200, 1000);
    int half = red(look(&d, 1, 200, 1100)), back = red(look(&d, 2, 200, 1100));
    assert(half == 100 && back >= 99 && back <= 101 && red(look(&d, 2, 200, 1150)) >= 149);
    assert(look(&d, 2, 200, 1201) == pal[2]);
    /* A third color on the way: from the nearer of the two. */
    look(&d, 1, 200, 2000);
    look(&d, 1, 200, 2150);
    assert(look(&d, 3, 200, 2150) == pal[1]);
    /* A color that runs in the palette itself is shown as it is now. */
    assert(look(&d, 3, 200, 2400) == pal[3]);
    pal[3] = 0xFF20FF20;
    assert(look(&d, 3, 200, 2410) == pal[3]);
    /* A dot that wasn't looked at in the last picture (the map moved) starts afresh. */
    picture++;
    assert(look(&d, 1, 200, 2420) == pal[1]);
    printf("wide_ease: ok\n");
    return 0;
}
