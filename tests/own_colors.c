/* The colors of their own that the Loader gives the program (runtime/own_colors.c). */
#include "../runtime/own_colors.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint64_t clock_us = 1;
uint64_t host_us(void) { return clock_us; }
int dos_host_path(const char *name, char *out, size_t n, int must_exist)
{
    FILE *f = fopen("OWNCOLOR.DAT", "rb");
    assert(!strcmp(name, "D:OWNCOLOR.DAT") && must_exist && n > 12);
    strcpy(out, "OWNCOLOR.DAT");
    return f ? fclose(f), 1 : 0;
}

static void put(const char *mode, const void *bytes, size_t n)
{
    FILE *f = fopen("OWNCOLOR.DAT", mode);
    assert(f && fwrite(bytes, 1, n, f) == n);
    fclose(f);
}

int main(void)
{
    /* zlib.crc32(b"\3\0\1\0" + bytes((5, 0, 200))) and the frame's own numbers 40, 0, 60 */
    static const uint8_t pixels[] = {5, 0, 200}, record[] = {0x3A, 0x64, 0x90, 0x02, 3, 0, 1, 0, 40, 0, 60};
    static uint8_t head[8 + 768 + 1024] = "OWNCOL1";
    uint32_t home[256], steady[256], now[256], out[256];
    assert(!own_palette(home, steady));                                 /* (no file: every color is the area's) */
    own_news();
    assert(!own_palette(home, steady) && !own_frame(pixels, 3, 1));

    memcpy(head + 8 + 3*40, "\x64\x32\x0A", 3);
    memcpy(head + 776 + 4*100, "\1\x00\x00\x00", 4);
    memcpy(head + 776 + 4*101, "\1\xC8\xC8\xC8", 4);
    put("wb", head, sizeof head);
    put("ab", record, sizeof record - 1);                               /* (a record still being written) */
    unsigned news = own_news();
    assert(!own_palette(home, steady));                                 /* (looked at four times a second) */
    clock_us += 300000;
    assert(own_news() == news && own_palette(home, steady) && !own_frame(pixels, 3, 1));
    assert(home[40] == 0xFF64320A && steady[101] == 0xFFC8C8C8 && !steady[40]);
    put("wb", head, sizeof head);
    put("ab", record, sizeof record);
    clock_us += 300000;
    assert(own_news() != news);
    const uint8_t *own = own_frame(pixels, 3, 1);
    assert(own && own[0] == 40 && own[1] == 0 && own[2] == 60);
    assert(!own_frame(pixels, 1, 3));

    OwnFade fade;
    memset(now, 0, sizeof now);
    now[100] = 0xFF000000; now[101] = 0xFFC8C8C8;
    fade = own_fade(steady, now);
    for (int i = 0; i < 256; i++) out[i] = own_fade_color(&fade, home[i]);
    assert(out[40] == 0xFF64320A);                                      /* (nothing fades) */
    now[101] = 0xFF646464;
    fade = own_fade(steady, now);
    for (int i = 0; i < 256; i++) out[i] = own_fade_color(&fade, home[i]);
    assert(out[40] == 0xFF321905);                                      /* (half way to black) */
    now[100] = 0xFFFFFFFF; now[101] = 0xFFFFFFFF;
    fade = own_fade(steady, now);
    for (int i = 0; i < 256; i++) out[i] = own_fade_color(&fade, home[i]);
    assert(out[40] == 0xFFFFFFFF);                                      /* (a white flash) */
    remove("OWNCOLOR.DAT");
    puts("own colors: ok");
    return 0;
}
