/* The magic items' shine (runtime/shines.c): the Loader's file, the kinds of dot, and their colors at a moment. */
#include "../runtime/shines.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint64_t clock_us = 1;
uint64_t host_us(void) { return clock_us; }
int dos_host_path(const char *name, char *out, size_t n, int must_exist)
{
    assert(!strcmp(name, "D:SHINES2.DAT") && must_exist && n > 12);
    strcpy(out, name + 2);
    FILE *f = fopen(out, "rb");
    return f ? fclose(f), 1 : 0;
}
static void put(const char *mode, const void *bytes, size_t n)
{
    FILE *f = fopen("SHINES2.DAT", mode);
    assert(f && fwrite(bytes, 1, n, f) == n);
    fclose(f);
}
static int light(uint32_t c) { return (int)((c >> 16 & 255) + (c >> 8 & 255) + (c & 255)); }

int main(void)
{
    /* a blade of three dots, 50 17 50: the game moves the middle one; zlib.crc32(b"\3\0\1\0" + bytes((50, 17, 50))) */
    static const uint8_t pixels[] = {50, 17, 50, 0};
    uint32_t crc = own_crc(pixels, 3, 1);
    uint8_t head[8 + 72] = "SHINES1", glint[14 + 3*7] = {0}, fire[14 + 7] = {0};
    head[8] = 2; head[9] = 16; head[10] = 17;
    for (int i = 0; i < 4; i++) glint[i] = fire[i] = (uint8_t)(crc >> 8*i);
    glint[4] = fire[4] = 3; glint[6] = fire[6] = 1;
    glint[8] = 3; glint[13] = 2;
    static const uint8_t dots[3][7] = {{0, 0, 0, 0, 0, 50, 0}, {1, 0, 1, 1, 0, 50, 0}, {2, 0, 2, 0, 0, 50, 0}};
    memcpy(glint + 14, dots, sizeof dots);
    fire[8] = 1; fire[10] = 1; fire[14] = 2; fire[17] = 255; fire[19] = 50; fire[20] = 9;   /* (the last dot is another item's) */

    unsigned before = 7, news;
    uint16_t ink[3] = {0};
    remove("SHINES2.DAT");
    assert(!shines_known(1, &before) && !shines_ink(pixels, 3, 1, NULL, ink));          /* (no file: the games' own shine) */
    put("wb", head, sizeof head);
    put("ab", glint, sizeof glint - 1);                                                 /* (a record still being written) */
    assert(!shines_known(1, &news));                                                    /* (looked at four times a second) */
    clock_us += 300000;
    assert(!shines_known(1, &news) && news == before);
    put("wb", head, sizeof head);
    put("ab", glint, sizeof glint);
    clock_us += 300000;
    assert(shines_known(1, &news) && news != before);
    assert(shines_ink(pixels, 3, 1, NULL, ink) && ink[0] >= SHINE_FIRST && ink[1] >= SHINE_FIRST && ink[2] >= SHINE_FIRST);
    assert(ink[0] != ink[1] && ink[1] != ink[2] && !shines_ink(pixels, 1, 3, NULL, ink));
    uint16_t again[3] = {0};
    assert(shines_ink(pixels, 3, 1, NULL, again) && !memcmp(ink, again, sizeof ink));    /* (the same dots are of the same kinds) */

    uint32_t mark = shine_mark(ink[1] - SHINE_FIRST);
    assert((mark & MARK_SHINE) && (mark & 255) == 50 && (mark & SHINE_KIND) >> SHINE_AT == ink[1] - SHINE_FIRST);

    static uint32_t pal[SHINE_COLORS];
    pal[16] = 0xFF400000; pal[17] = 0xFFFF4000; pal[50] = 0xFF606060;
    int least = 999, most = 0, rest = 0;
    for (uint64_t t = 0; t < 3000000; t += 16667) {                                      /* (the glint passes once in three seconds) */
        shines_now(pal, t);
        shines_window(pal);
        uint32_t end = pal[ink[2]];
        assert(end >> 24 == 0xFF && shine_part[ink[2] - SHINE_FIRST] <= 256);
        if (light(end) < least) least = light(end);
        if (light(end) > most) most = light(end);
        rest += end == pal[50];
        assert(light(pal[ink[1]]) != light(pal[50]) || shine_part[ink[1] - SHINE_FIRST]);  /* (what the game moves is never dull) */
    }
    assert(most > 400 && least >= light(pal[50]) - 60 && rest > 60);                      /* (and the steel is steel in between) */
    memset(pal, 0, 256*sizeof *pal);                                                      /* (a fade to black takes the shine along) */
    shines_now(pal, 1000000);
    shines_window(pal);
    assert(!(pal[ink[0]] & 0xFFFFFF) && !(pal[ink[1]] & 0xFFFFFF));

    put("ab", fire, sizeof fire);                                                        /* (a second thing on the same figure) */
    clock_us += 300000;
    assert(shines_known(1, &before) && before != news);
    assert(shines_ink(pixels, 3, 1, NULL, again) && again[1] == ink[1] && again[2] >= SHINE_FIRST);
    remove("SHINES2.DAT");
    puts("shines: ok");
    return 0;
}
