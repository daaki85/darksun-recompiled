/* The wide map in the game's fades (runtime/wide_fade.h). */
#include <stdio.h>
#include "wide_fade.h"

static int bad;
#define CHECK(x) do { if (!(x)) { printf("wide_fade.c:%d: %s\n", __LINE__, #x); bad = 1; } } while (0)

static uint32_t grey(int v) { return 0xFF000000u | (uint32_t)(v << 16 | v << 8 | v); }

/* Every second colour from 32 on is in the game's own picture, and faded; the others it leaves. */
static void area(uint32_t *pal) { for (int i = 0; i < 256; i++) pal[i] = grey(i < 32 ? 200 : 40 + i % 200); }

int main(void)
{
    WideFade f = {{0}, 0, 0, 0};
    uint32_t pal[256], day[256];
    area(day);
    memcpy(pal, day, sizeof pal);
    wide_fade(&f, pal, 16);
    CHECK(!memcmp(pal, day, sizeof pal) && !f.dark);
    for (int step = 9; step >= 0; step--) {                                 /* down: all by the same part */
        memcpy(pal, day, sizeof pal);
        for (int i = 32; i < 256; i += 2) pal[i] = grey((int)(day[i] & 255)*step/10);
        wide_fade(&f, pal, 16);
        for (int i = 33; i < 256; i += 2) CHECK(fade_near((int)(pal[i] & 255), (int)(day[i] & 255)*step/10));
        CHECK(pal[7] == day[7]);
        CHECK(fade_near((int)(pal[20] & 255), 200*step/10));
        CHECK(f.dark == (step == 0));
    }
    for (int top = 0; top <= 255; top += 5) {                              /* up: all to one brightness */
        memcpy(pal, day, sizeof pal);
        for (int i = 32; i < 256; i += 2) if ((int)(day[i] & 255) > top) pal[i] = grey(top);
        wide_fade(&f, pal, 16);
        for (int i = 33; i < 256; i += 2) CHECK((int)(pal[i] & 255) <= top + FADE_SLACK);
    }
    CHECK(!memcmp(pal, day, sizeof pal) && !f.dark);                         /* itself again */
    for (int i = 32; i < 256; i++) pal[i] = grey(255 - i);                   /* another area: let through, and known */
    memcpy(day, pal, sizeof day);
    wide_fade(&f, pal, 16);
    CHECK(!memcmp(pal, day, sizeof pal));
    pal[40] = grey(0);                                                       /* a colour or two is no fade */
    wide_fade(&f, pal, 16);
    CHECK(pal[41] == day[41]);
    wide_fade_cap(pal, 60);
    CHECK(pal[50] == grey(60) && pal[240] == grey(15) && pal[7] == day[7]);
    /* Shattered Lands' fade to its colour 0, a violet: the colours it leaves, and the first 32, go there too */
    f = (WideFade){{0}, 0, 0, 0};
    area(day);
    day[0] = 0xFF555575u;
    for (int step = 10; step >= 0; step--) {
        memcpy(pal, day, sizeof pal);
        for (int i = 32; i < 256; i += 2) {
            pal[i] = 0xFF000000u;
            for (int k = 0; k < 3; k++) {
                int g = fade_part(day[0], k);
                pal[i] |= (uint32_t)(g + (fade_part(day[i], k) - g)*step/10) << (16 - 8*k);
            }
        }
        wide_fade(&f, pal, 1);
        for (int k = 0; k < 3; k++) {
            int g = fade_part(day[0], k);
            for (int i = 33; i < 256; i += 2) CHECK(fade_near(fade_part(pal[i], k), g + (fade_part(day[i], k) - g)*step/10));
            CHECK(fade_near(fade_part(pal[3], k), g + (200 - g)*step/10));
        }
        CHECK(!f.dark);
    }
    if (!bad) puts("wide fade ok");
    return bad;
}
