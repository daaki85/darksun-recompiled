/* The colors of their own that the Loader gives the program (runtime/own_colors.c). */
#include "../runtime/own_colors.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint64_t clock_us = 1;
static int home_asked, sequel_asked;
uint64_t host_us(void) { return clock_us; }
int dos_host_path(const char *name, char *out, size_t n, int must_exist)
{
    if (!strcmp(name, "D:OWNHOME.DAT")) { home_asked++; return 0; }
    assert((!strcmp(name, "D:OWNCOLOR.DAT") || !strcmp(name, "D:OWNSCRN.DAT")) && must_exist && n > 12);
    sequel_asked++;
    strcpy(out, name + 2);
    FILE *f = fopen(out, "rb");
    return f ? fclose(f), 1 : 0;
}

static void put_in(const char *name, const char *mode, const void *bytes, size_t n)
{
    FILE *f = fopen(name, mode);
    assert(f && fwrite(bytes, 1, n, f) == n);
    fclose(f);
}
static void put(const char *mode, const void *bytes, size_t n) { put_in("OWNCOLOR.DAT", mode, bytes, n); }

/* The windows: HEAD is the first file's, with the numbers 100 to 102 the same in every area. */
static void windows(const uint8_t *head, size_t n)
{
    /* zlib.crc32(b"\2\0\1\0" + bytes((9, 9))) and the own numbers 50, 0 */
    static const uint8_t art[] = {9, 9}, record[] = {0x20, 0x64, 0xA8, 0xEC, 2, 0, 1, 0, 50, 0};
    static uint8_t pixels[64000];
    static uint16_t own[64000];                                         /* (each dot's color, 0: the area's) */
    uint32_t pal[256] = {0}, all[LIFT_FIRST];
    assert(own_art_ink(art, 2, 1, 0) == 9);                             /* (the windows' file isn't there yet) */
    put_in("OWNSCRN.DAT", "wb", head, n);
    put_in("OWNSCRN.DAT", "ab", record, sizeof record);
    clock_us += 300000;
    own_news(1);

    pal[100] = 0xFF000000; pal[101] = 0xFFC8C8C8; pal[7] = 0xFF010203;
    own_window_colors(pal, all);
    assert(all[7] == 0xFF010203 && all[OWN_FIRST + 40] == 0xFF64320A);
    assert(own_art_ink(art, 2, 1, 0) == OWN_FIRST + 50 && own_art_ink(art, 2, 1, 1) == 9);

    assert(own_ink(5, 7) == 7 && own_ink(64000, 7) == 7 && own_ink_now(64000, 7) == 7);
    pixels[5] = 7; own[5] = OWN_FIRST + 40;
    own_shown(pixels, own, 1);
    assert(own_ink(5, 7) == OWN_FIRST + 40 && own_ink_now(5, 7) == OWN_FIRST + 40 && own_ink(6, 7) == 7);
    pixels[5] = 8; own[5] = 0;                                          /* (a window over it: the picture kept from before still has its color) */
    own_shown(pixels, own, 1);
    assert(own_ink(5, 7) == OWN_FIRST + 40 && own_ink_now(5, 7) == 7 && own_ink(5, 8) == 8);
    pixels[5] = 7;                                                      /* (the same number drawn anew without one: what stands there now wins) */
    own_shown(pixels, own, 1);
    assert(own_ink(5, 7) == 7);
    pixels[5] = 0;
    own_shown(pixels, own, 1);
    for (int i = 1; i <= 7; i++) {                                      /* (the map's page: remembered, but not what the screen shows; six at most) */
        pixels[5] = (uint8_t)(10 + i); own[5] = (uint16_t)(OWN_FIRST + 40 + i);
        own_shown(pixels, own, 0);
    }
    assert(own_ink(5, 17) == OWN_FIRST + 47 && own_ink(5, 12) == OWN_FIRST + 42 && own_ink(5, 11) == 11 && own_ink_now(5, 17) == 17);

    /* a kept picture has the shines and colors its dots had then, whatever stood there before it or comes after */
    static uint8_t shelf[64000], board[64000], again[64000];
    static uint16_t none[64000];
    enum { SHINE = 512 + 3 };
    pixels[7] = 30; own[7] = SHINE; pixels[8] = 31; own[8] = OWN_FIRST + 60;
    own_shown(pixels, own, 1);
    assert(own_ink_in(pixels, 7) == SHINE && own_ink(7, 30) == SHINE);
    own_keep(board, pixels);
    own[7] = own[8] = 0;                                                /* (an empty slot in the same numbers) */
    own_shown(pixels, own, 1);
    own_keep(shelf, pixels);
    own_keep(again, board);
    pixels[7] = 90; own[7] = 0;                                         /* (a box over all of it) */
    pixels[8] = 91;
    own_shown(pixels, own, 1);
    assert(own_ink_in(board, 7) == SHINE && own_ink_in(again, 7) == SHINE && own_ink_in(again, 8) == OWN_FIRST + 60);
    assert(own_ink_in(shelf, 7) == 30 && own_ink_in(shelf, 8) == 31);
    assert(own_ink_in(pixels, 7) == 90 && own_ink(7, 30) == 30);        /* (no shine is remembered by its number) */
    again[7] = 33;                                                      /* (changed since) */
    assert(own_ink_in(again, 7) == 33);
    own[7] = SHINE; shelf[7] = 30;
    own_shown(shelf, own, 0);                                           /* (a page of a shop, drawn aside) */
    assert(own_ink_in(shelf, 7) == SHINE && own_ink_now(7, 30) == 30);
    own_shown(shelf, none, 0);
    assert(own_ink_in(shelf, 7) == 30);
    own[7] = own[8] = 0;

    pal[101] = 0xFF646464;                                              /* (a fade half way to black) */
    own_window_colors(pal, all);
    assert(all[OWN_FIRST + 40] == 0xFF321905 && own_ink(5, 17) == OWN_FIRST + 47);
    pal[102] = 0xFFFFFFFF;                                              /* (the title's colors, no area's: black there is white here) */
    own_window_colors(pal, all);
    assert(own_ink(5, 17) == 17 && own_art_ink(art, 2, 1, 0) == 9);
    remove("OWNSCRN.DAT");
}

int main(void)
{
    own_news(0);                                                        /* (Shattered Lands looks for its own file alone) */
    assert(home_asked == 1 && !sequel_asked);
    clock_us += 300000;
    /* zlib.crc32(b"\3\0\1\0" + bytes((5, 0, 200))) and the frame's own numbers 40, 0, 60 */
    static const uint8_t pixels[] = {5, 0, 200}, record[] = {0x3A, 0x64, 0x90, 0x02, 3, 0, 1, 0, 40, 0, 60};
    static uint8_t head[8 + 768 + 1024] = "OWNCOL1";
    uint32_t home[256], steady[256], now[256], out[256];
    assert(!own_palette(home, steady));                                 /* (no file: every color is the area's) */
    own_news(1);
    assert(!own_palette(home, steady) && !own_frame(pixels, 3, 1));

    memcpy(head + 8 + 3*40, "\x64\x32\x0A", 3);
    memcpy(head + 776 + 4*100, "\1\x00\x00\x00", 4);
    memcpy(head + 776 + 4*101, "\1\xC8\xC8\xC8", 4);
    memcpy(head + 776 + 4*102, "\1\x00\x00\x00", 4);
    put("wb", head, sizeof head);
    put("ab", record, sizeof record - 1);                               /* (a record still being written) */
    unsigned news = own_news(1);
    assert(!own_palette(home, steady));                                 /* (looked at four times a second) */
    clock_us += 300000;
    assert(own_news(1) == news && own_palette(home, steady) && !own_frame(pixels, 3, 1));
    assert(home[40] == 0xFF64320A && steady[101] == 0xFFC8C8C8 && !steady[40]);
    put("wb", head, sizeof head);
    put("ab", record, sizeof record);
    clock_us += 300000;
    assert(own_news(1) != news);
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
    now[100] = now[102] = 0xFFFFFFFF; now[101] = 0xFFFFFFFF;
    fade = own_fade(steady, now);
    for (int i = 0; i < 256; i++) out[i] = own_fade_color(&fade, home[i]);
    assert(out[40] == 0xFFFFFFFF);                                      /* (a white flash) */
    windows(head, sizeof head);
    remove("OWNCOLOR.DAT");
    puts("own colors: ok");
    return 0;
}
