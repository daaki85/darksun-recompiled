/* The colors kept from one shown picture to the next (runtime/wide_shown.h), and the light's rows when a few numbers of the palette move. */
#include "../runtime/wide_shown.h"
#include <assert.h>
#include <stdio.h>

static Shown s;
static LightRows a, b;
static uint32_t pal[LIGHT_COLORS];

enum { WIDE = 200 };
static uint8_t number[WIDE], visible[WIDE];
static uint32_t mark[WIDE];
static uint16_t light[WIDE];
static GlowDot glow[WIDE];
static LightAim aim[WIDE];

static ShownFrom from_dot(int i, int lit) { return (ShownFrom){number+i, visible+i, mark+i, lit ? light+i : NULL, lit ? glow+i : NULL, lit ? aim+i : NULL}; }

/* The span of the area's X, Y from its dot FROM up to TO as wide.c looks at it, the row's dot 0 being the span's: how many were worked out. */
static int look(int x, int y, int from, int to, uint32_t made)
{
    ShownFrom f = from_dot(from, 1);
    if (shown_good(&s, x, y, from, to, made, &f)) return 0;
    int was, was_to, n = 0, row = shown_row(y), at = (x & (SHOWN_SIDE-1)) + from;
    shown_renew(&s, x, y, from, to, made, &was, &was_to);
    for (int i = 0; i < to-from; i++) {
        if (from+i >= was && from+i < was_to && shown_dot_same(s.map, row, at+i, &f, i)) continue;
        shown_dot_keep(s.map, row, at+i, &f, i, 0xFF000000u + number[from+i]);
        n++;
    }
    for (int i = 0; i < to-from; i++) assert(s.map->color[row][at+i] == 0xFF000000u + number[from+i]);
    return n;
}

int main(void)
{
    ShownBy by;
    memset(&by, 0, sizeof by);
    by.region = 0x29; by.share = 256;
    for (int i = 0; i < LIGHT_COLORS; i++) pal[i] = 0xFF000000u | (uint32_t)i*7919u;
    for (int i = 0; i < WIDE; i++) { number[i] = (uint8_t)i; visible[i] = 1; }

    /* Kept while the map isn't redrawn, and through a redraw that leaves the span as it was. */
    uint32_t made = 1;
    shown_begin(&s, pal, &by, 1000);
    assert(look(128, 50, 0, 64, made) == 64 && look(128, 50, 0, 64, made) == 0);
    assert(look(128, 50, 0, 64, ++made) == 0);
    /* A changed number, light, glow, side the light comes from, figure or edge works out that dot alone. */
    number[7] ^= 1; assert(look(128, 50, 0, 64, ++made) == 1);
    light[8] = 5;   assert(look(128, 50, 0, 64, ++made) == 1);
    glow[9].light[0] = 1; assert(look(128, 50, 0, 64, ++made) == 1);
    ((uint8_t *)&aim[11])[0] ^= 1; assert(look(128, 50, 0, 64, ++made) == 1);
    mark[10] = 1;   assert(look(128, 50, 0, 64, ++made) == 1);
    visible[63] = 0; assert(look(128, 50, 0, 64, ++made) == 1);
    /* A part of the span is good by the whole; then only that part is known of this redraw, and the rest is looked at again. */
    assert(look(128, 50, 20, 40, ++made) == 0);
    number[50] ^= 1;
    assert(look(128, 50, 0, 64, made) == 44);
    /* The next span and the next row are their own; the place 1024 dots on, right, down or before the area's edge, is another one. */
    assert(look(192, 50, 0, 64, made) == 64 && look(128, 51, 0, 64, made) == 64 && look(128, 50, 0, 64, made) == 0);
    assert(look(1152, 50, 0, 64, made) == 64 && look(128, 50, 0, 64, made) == 64);
    assert(look(128, 1074, 0, 64, made) == 64 && look(128, 50, 0, 64, made) == 64);
    assert(look(-896, 50, 0, 64, made) == 64 && look(128, 50, 0, 64, made) == 64);

    /* Forgotten round a dot: its span, those the reach touches in other rows and columns, and no more; good again once looked at. */
    look(192, 50, 0, 64, made); look(192, 75, 0, 64, made); look(256, 50, 0, 64, made);
    shown_forget(&s, 188, 51, 24);
    assert(look(128, 50, 0, 64, made) == 64 && look(192, 50, 0, 64, made) == 64 && look(192, 75, 0, 64, made) == 64);
    assert(look(256, 50, 0, 64, made) == 0 && look(128, 50, 0, 64, made) == 0);
    shown_forget(&s, 100, 26, 24);
    assert(look(128, 50, 0, 64, made) == 0);

    /* A number that moves is left out with its run of eight, also under a see-through figure and as dust's white; and what was kept
     * before it moved is void. */
    pal[42] ^= 0xFF;
    shown_begin(&s, pal, &by, 1020);
    assert(!shown_keeps(&s, 42) && !shown_keeps(&s, 40) && shown_keeps(&s, 5) && !shown_keeps(&s, 5 | 42u << GHOST_AT));
    assert(!shown_keeps(&s, 5 | MARK_SHINE) && shown_keeps(&s, 5 | 1u << DUST_AT));
    assert(look(128, 50, 0, 64, made) == 64);
    /* It moves on: the rest stays. */
    pal[42] ^= 0xFF;
    shown_begin(&s, pal, &by, 1025);
    assert(look(128, 50, 0, 64, made) == 0);
    pal[SOFT_WHITE] ^= 0xFF;
    shown_begin(&s, pal, &by, 1030);
    assert(!shown_keeps(&s, 5 | 1u << DUST_AT) && shown_keeps(&s, 5));
    /* Still for a while, it is kept again, and what was kept before is void. */
    look(128, 50, 0, 64, made);
    shown_begin(&s, pal, &by, 1030 + SHOWN_LIVE_MS + 1);
    assert(shown_keeps(&s, 42) && !s.lives && look(128, 50, 0, 64, made) == 64);

    /* Another hour, sheet or window, and a fade: all void. */
    uint32_t now = 9000;
    for (int i = 0; i < 3; i++) {
        shown_begin(&s, pal, &by, now);
        look(128, 50, 0, 64, made);
        if (i == 0) by.hour[1] = .5f;
        if (i == 1) by.dim = 1;
        if (i == 2) for (int k = 0; k < 256; k++) pal[k] ^= 0x010101;
        shown_begin(&s, pal, &by, now += 10);
        assert(look(128, 50, 0, 64, made) == 64 && !s.lives);
    }
    /* The count of rounds comes round: nothing old is good again. */
    for (int i = 0; i < 65535; i++) shown_void(&s);
    assert(s.round && look(128, 50, 0, 64, made) == 64);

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
