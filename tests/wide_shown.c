/* The colors kept from one shown picture to the next (runtime/wide_shown.h), and the light's rows when a few numbers of the palette move. */
#include "../runtime/wide_shown.h"
#include <assert.h>
#include <stdio.h>

static Shown s;
static LightRows a, b;
static uint32_t pal[LIGHT_COLORS];

static void keep(int x, int y, uint32_t index, uint16_t light, GlowDot g)
{
    *shown_at(&s, x, y) = (ShownDot){0xFF123456, index, light, s.round, g};
}

int main(void)
{
    ShownBy by;
    memset(&by, 0, sizeof by);
    by.region = 0x29; by.share = 256;
    GlowDot none = {{0}, {0}}, some = {{1, 0, 0}, {0, 0, 0}};
    for (int i = 0; i < LIGHT_COLORS; i++) pal[i] = 0xFF000000u | (uint32_t)i*7919u;

    /* Kept while all of it is the same; not with another number, light, glow, figure or place 1024 dots on. */
    shown_begin(&s, pal, &by, 1000);
    uint16_t light = shown_light(100, 50, 63, 0);
    keep(100, 50, 5, light, none);
    shown_begin(&s, pal, &by, 1010);
    const ShownDot *d = shown_at(&s, 100, 50);
    assert(shown_same(&s, d, 5, light, &none) && !shown_same(&s, d, 6, light, &none) && !shown_same(&s, d, 5, light, &some));
    assert(shown_at(&s, 1124, 50) == d && shown_at(&s, 100, 1074) == d);
    assert(!shown_same(&s, d, 5, shown_light(1124, 50, 63, 0), &none) && !shown_same(&s, d, 5, shown_light(100, 1074, 63, 0), &none));
    assert(!shown_same(&s, d, 5, shown_light(100, 50, 62, 0), &none) && !shown_same(&s, d, 5, shown_light(100, 50, 63, 1), &none));
    assert(shown_light(0, 0, LIGHT_CODES-1, 0) < 0x2000);

    /* A number that moves is left out with its run of eight, also under a see-through figure and as dust's white; the rest stays. */
    pal[42] ^= 0xFF;
    shown_begin(&s, pal, &by, 1020);
    assert(!shown_keeps(&s, 42) && !shown_keeps(&s, 40) && shown_keeps(&s, 5) && !shown_keeps(&s, 5 | 42u << GHOST_AT));
    assert(!shown_keeps(&s, 5 | MARK_SHINE) && shown_keeps(&s, 5 | 1u << DUST_AT));
    assert(shown_same(&s, d, 5, light, &none));
    pal[SOFT_WHITE] ^= 0xFF;
    shown_begin(&s, pal, &by, 1030);
    assert(!shown_keeps(&s, 5 | 1u << DUST_AT) && shown_keeps(&s, 5));
    /* Still for a while, it is kept again, and what was kept before it moved is void. */
    shown_begin(&s, pal, &by, 1030 + SHOWN_LIVE_MS + 1);
    assert(shown_keeps(&s, 42) && !s.lives && !shown_same(&s, d, 5, light, &none));

    /* Another hour, sheet or window, and a fade: all void. */
    uint32_t now = 9000;
    for (int i = 0; i < 3; i++) {
        shown_begin(&s, pal, &by, now);
        keep(100, 50, 5, light, none);
        if (i == 0) by.hour[1] = .5f;
        if (i == 1) by.dim = 1;
        if (i == 2) for (int k = 0; k < 256; k++) pal[k] ^= 0x010101;
        shown_begin(&s, pal, &by, now += 10);
        assert(!shown_same(&s, d, 5, light, &none) && !s.lives);
    }
    /* The count of rounds comes round: nothing old is good again. */
    keep(100, 50, 5, light, none);
    for (int i = 0; i < 65535; i++) shown_void(&s);
    assert(s.round && !shown_same(&s, d, 5, light, &none));

    /* The rows brought up to date a few numbers at a time are the rows made afresh, lava (a run of eight) or not. */
    static const float hour[3] = {.36f, .44f, .74f};
    static const int codes[] = {0, 1, 40, 63, 63*64, 20 + 30*64, LIGHT_DARK, LIGHT_DARK + 50};
    for (int sequel = 0; sequel < 2; sequel++) for (int round = 0; round < 40; round++) {
        for (int i = 0; i < 8; i++) {
            int at = (sequel ? 40 : 224) + i;
            pal[at] = pal[at + 512] = round % 10 < 7 ? 0xFF800000u + (uint32_t)((round+i) % 8*0x040400) : 0xFF808080u + (uint32_t)i;
        }
        light_use(&a, pal, hour, sequel, 1);
        memset(&b, 0, sizeof b);
        light_use(&b, pal, hour, sequel, 1);
        for (size_t c = 0; c < sizeof codes/sizeof *codes; c++)
            assert(!memcmp(light_row(&a, codes[c]), light_row(&b, codes[c]), sizeof *a.row));
    }
    printf("wide shown: ok\n");
    return 0;
}
