/* The painted pictures (paints.h), read from the Loader's PAINTS.DAT (Wake's PAINTS2.DAT), drive D: (the mod's dsloader/paints.py): "PAINTS1" and
 * a zero, then a record for each frame: the CRC-32 of its width, height and unpacked numbers, the width and height (16 bits each), and
 * red, green and blue for each dot (all 0: the dot stays as it is). */
#include "paints.h"
#include "runtime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int dos_host_path(const char *dos, char *out, size_t n, int must_exist);

enum { SLOTS = 1 << 10, HEAD = 8, MOST = 1 << 26, PLACES = 1 << 18 };
typedef struct Frame { struct Frame *next; uint32_t crc; uint16_t w, h; uint8_t rgb[]; } Frame;
static Frame *frames[SLOTS];
static unsigned news;

/* The colors of the frames drawn so far. The game's thread adds them, the window's reads those before COLOR_COUNT (as shines.c's kinds). */
static uint32_t colors[PAINT_MOST];
static struct { uint32_t color; unsigned place; } met[PLACES];     /* (every color asked for and its place; color 0: free) */
static unsigned met_count;
static volatile unsigned color_count;

static unsigned word(const uint8_t *p) { return p[0] | (unsigned)p[1] << 8; }

static int read_all(int sequel)
{
    char path[1024];
    if (!dos_host_path(sequel ? "D:PAINTS2.DAT" : "D:PAINTS.DAT", path, sizeof path, 1)) return 0;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    uint8_t at[HEAD];
    long size = HEAD;
    if (fread(at, 1, HEAD, f) == HEAD && !memcmp(at, "PAINTS1", 8)) while (fread(at, 1, 8, f) == 8) {
        unsigned w = word(at+4), h = word(at+6), n = w*h*3;
        if (!w || !h || w > 320 || h > 200 || (size += 8 + (long)n) > MOST) break;
        Frame *r = malloc(sizeof *r + n);
        if (!r || fread(r->rgb, 1, n, f) != n) { free(r); break; }
        r->crc = word(at) | (uint32_t)word(at+2) << 16;
        r->w = (uint16_t)w; r->h = (uint16_t)h;
        r->next = frames[r->crc % SLOTS];
        frames[r->crc % SLOTS] = r;
        news++;
    }
    fclose(f);
    return 1;
}

int paints_known(int sequel, unsigned *changed)
{
    static int wanted = -1;
    static uint64_t next;
    if (wanted < 0) { const char *s = getenv("DS_WIDE_PAINT"); wanted = !(s && !strcmp(s, "0")); }
    if (wanted) {
        uint64_t now = host_us();
        if (now >= next) { wanted = !read_all(sequel); next = now + 250000; }     /* (the Loader has written it whole before the game starts) */
    }
    if (changed) *changed = news;
    return news != 0;
}

/* The place of the color nearest COLOR once there is no room for more: among so many there is one the eye can't tell from it. */
static unsigned nearest(uint32_t color)
{
    unsigned best = 0;
    int least = 1 << 30;
    for (unsigned i = 0; i < PAINT_MOST && least; i++) {
        int r = (int)(colors[i] >> 16 & 255) - (int)(color >> 16 & 255), g = (int)(colors[i] >> 8 & 255) - (int)(color >> 8 & 255);
        int b = (int)(colors[i] & 255) - (int)(color & 255), far = 3*r*r + 4*g*g + 2*b*b;
        if (far < least) { least = far; best = i; }
    }
    return best;
}

/* The place of COLOR (0xFFRRGGBB) among the colors, a new one if it hasn't been met and there is room. */
static unsigned place_of(uint32_t color)
{
    unsigned h = (color*2654435761u) >> 14, k = color_count;
    for (; met[h].color; h = (h+1) % PLACES) if (met[h].color == color) return met[h].place;
    if (k == PAINT_MOST) k = nearest(color);
    else { colors[k] = color; color_count = k+1; }
    if (met_count < PLACES - 1) { met_count++; met[h].color = color; met[h].place = k; }
    return k;
}

int paints_ink(const uint8_t *pixels, unsigned w, unsigned h, uint16_t *ink)
{
    uint32_t crc = own_crc(pixels, w, h);
    for (const Frame *r = frames[crc % SLOTS]; r; r = r->next) {
        if (r->crc != crc || r->w != w || r->h != h) continue;
        for (unsigned i = 0; i < w*h; i++) {
            const uint8_t *c = r->rgb + 3*i;
            if (!pixels[i] || !(c[0] | c[1] | c[2])) continue;
            ink[i] = (uint16_t)(PAINT_FIRST + place_of(0xFF000000u | (uint32_t)c[0] << 16 | (uint32_t)c[1] << 8 | c[2]));
        }
        return 1;
    }
    return 0;
}

void paints_window(uint32_t *pal)
{
    unsigned count = color_count;
    uint32_t home[256], steady[256];
    if (!count) return;
    OwnFade fade = {.plain = 1};
    if (own_palette(home, steady)) fade = own_fade(steady, pal);
    if (fade.plain) memcpy(pal + PAINT_FIRST, colors, count*sizeof *colors);
    else for (unsigned i = 0; i < count; i++) pal[PAINT_FIRST + i] = own_fade_color(&fade, colors[i]);
}
