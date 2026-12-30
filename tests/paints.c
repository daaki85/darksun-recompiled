/* The painted pictures of the windows (runtime/paints.c): the Loader's file, and the color of each of its dots. */
#include "../runtime/paints.h"
#include "../runtime/shines.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint64_t clock_us = 1;
uint64_t host_us(void) { return clock_us; }
int dos_host_path(const char *name, char *out, size_t n, int must_exist)
{
    assert(!strcmp(name, "D:PAINTS.DAT") && must_exist && n > 12);
    strcpy(out, name + 2);
    FILE *f = fopen(out, "rb");
    return f ? fclose(f), 1 : 0;
}
static void put(const char *mode, const void *bytes, size_t n)
{
    FILE *f = fopen("PAINTS.DAT", mode);
    assert(f && fwrite(bytes, 1, n, f) == n);
    fclose(f);
}

int main(void)
{
    static const uint8_t pixels[] = {50, 17, 0, 50};
    uint32_t crc = own_crc(pixels, 4, 1);
    uint8_t record[8 + 12] = {0};
    for (int i = 0; i < 4; i++) record[i] = (uint8_t)(crc >> 8*i);
    record[4] = 4; record[6] = 1;
    static const uint8_t rgb[] = {200, 100, 50, 1, 2, 3, 0, 0, 0, 200, 100, 50};
    memcpy(record + 8, rgb, sizeof rgb);

    unsigned news = 0, first;
    uint16_t ink[4] = {5, 5, 5, 5};
    remove("PAINTS.DAT");
    assert(!paints_known(0, &first) && !paints_ink(pixels, 4, 1, ink) && ink[0] == 5);      /* (no file: the games' colors) */
    put("wb", "PAINTS1\0", 8);
    put("ab", record, sizeof record);
    static uint8_t big[50000], all[8 + 3*50000];
    static uint16_t inks[50000];
    memset(big, 9, sizeof big);
    crc = own_crc(big, 250, 200);
    for (int i = 0; i < 4; i++) all[i] = (uint8_t)(crc >> 8*i);
    all[4] = 250; all[6] = 200;
    for (int i = 0; i < 50000; i++) { all[8+3*i] = (uint8_t)(i & 255); all[9+3*i] = (uint8_t)(i >> 8); all[10+3*i] = 7; }
    put("ab", all, sizeof all);
    clock_us += 5000000;
    assert(paints_known(0, &news) && news != first);
    assert(paints_ink(pixels, 4, 1, ink));
    assert(ink[0] >= PAINT_FIRST && ink[1] >= PAINT_FIRST && ink[0] != ink[1] && ink[3] == ink[0] && ink[2] == 5);
    uint16_t other[4] = {5, 5, 5, 5};
    assert(!paints_ink(pixels, 1, 4, other) && !paints_ink(pixels, 2, 1, other) && other[0] == 5);   /* (another picture) */

    static uint32_t pal[INK_COLORS];
    for (int i = 0; i < 256; i++) pal[i] = 0xFF000000u | (uint32_t)i;
    paints_window(pal);
    assert((pal[ink[0]] & 0xFFFFFF) == 0xC86432 && (pal[ink[1]] & 0xFFFFFF) == 0x010203 && pal[50] == 0xFF000032u);
    /* with no room for more, a dot gets the nearest of the colors there are */
    assert(paints_ink(big, 250, 200, inks));
    for (int i = 0; i < 256; i++) pal[i] = 0xFF000000u | (uint32_t)i;
    paints_window(pal);
    for (int i = 0; i < 50000; i++) assert(inks[i] >= PAINT_FIRST);
    assert((pal[inks[1000]] & 0xFFFFFF) == 0xE80307 && (pal[inks[49999]] & 0xFFFFFF) == 0x4FBD07);
    remove("PAINTS.DAT");
    puts("ok");
    return 0;
}
