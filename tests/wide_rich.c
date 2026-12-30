/* wide_rich.c: the maps' richer colors (runtime/wide_rich.h) without a game: a made-up area of sand with a pool, a lake of lava and a fire. */
#include "../runtime/wide_rich.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { AREA = 0x29, POOL = 171, SAND = 10, WATER = 20, LAVA = 230, LAVA_2 = 231, FLAME = 244, BLOCK = 30, MAP_W = 128, MAP_H = 98, MOST = 1 << 17 };
int dos_host_path(const char *dos, char *out, size_t n, int must_exist) { (void)dos; (void)out; (void)n; (void)must_exist; return 0; }
static uint8_t file[MOST];
static size_t used;
static struct { char kind[5]; unsigned id, at, n; } chunks[16];
static int count;

static void two(uint8_t *p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void four(uint8_t *p, unsigned v) { two(p, v); two(p+2, v >> 16); }
static uint8_t *add(const char *kind, unsigned id, size_t n)
{
    assert(used + n < MOST);
    strcpy(chunks[count].kind, kind);
    chunks[count].id = id; chunks[count].at = (unsigned)used; chunks[count++].n = (unsigned)n;
    uint8_t *p = file+used;
    used += n;
    return p;
}
/* A picture of W by H dots of one number. */
static void picture(const char *kind, unsigned id, unsigned w, unsigned h, uint8_t number)
{
    uint8_t *p = add(kind, id, 10 + 4 + 7*h + 1);
    four(p+6, 10);
    two(p+10, w); two(p+12, h);
    p += 14;
    for (unsigned y = 0; y < h; y++, p += 7) { p[0] = (uint8_t)y; p[2] = 0x80; p[4] = 2; p[5] = (uint8_t)((w-1) << 1 | 1); p[6] = number; }
    *p = 0xFF;
}
static void write_file(const char *name, size_t n)
{
    FILE *f = fopen(name, "wb");
    assert(f && fwrite(file, 1, n, f) == n && !fclose(f));
}
static unsigned part(uint32_t color, int k) { return color >> (16 - 8*k) & 255; }

int main(void)
{
    static uint32_t colors[256];
    memcpy(file, "GFFI", 4);
    used = 16;
    uint8_t *walls = add("GMAP", AREA, MAP_W*MAP_H), *tiles = add("RMAP", AREA, MAP_W*MAP_H), *pal = add("PAL ", AREA, 768);
    (void)walls;                                                        /* (nothing in the way anywhere) */
    memset(tiles, 1, MAP_W*MAP_H);
    for (int y = 10; y < 40; y++) for (int x = 10; x < 40; x++) tiles[y*MAP_W+x] = POOL;
    for (int y = 10; y < 40; y++) for (int x = 60; x < 90; x++) tiles[y*MAP_W+x] = 2;
    static const uint8_t used_colors[][4] = {{SAND, 45, 36, 24}, {WATER, 10, 24, 30}, {LAVA, 55, 20, 0}, {LAVA_2, 60, 30, 2}, {FLAME, 63, 40, 5}, {BLOCK, 20, 20, 50}};
    for (int i = 0; i < 6; i++) {
        memcpy(pal + 3*used_colors[i][0], used_colors[i]+1, 3);
        colors[used_colors[i][0]] = 0xFF000000 | (uint32_t)used_colors[i][1]*4 << 16 | (uint32_t)used_colors[i][2]*4 << 8 | (uint32_t)used_colors[i][3]*4;
    }
    picture("TILE", 1, 16, 16, SAND); picture("TILE", 2, 16, 16, LAVA); picture("TILE", POOL, 16, 16, WATER);
    picture("BMP ", 900, 40, 40, BLOCK);
    picture("BMP ", 140, 12, 12, FLAME);                                /* (one that burns) */
    uint8_t *thing = add("ETAB", AREA, 16), *object = add("OJFF", 2000, 14), *block = add("OJFF", 2001, 14);
    two(thing, 1600); two(thing+2, 800); two(thing+6, 2000);
    two(object+12, 140);
    two(thing+8, 400); two(thing+10, 1300); two(thing+14, 2001);
    two(block+12, 900);
    size_t at = used;
    four(file+12, (unsigned)at);
    two(file+at+8, (unsigned)count);
    used += 10;
    for (int i = 0; i < count; i++, used += 20) {
        memcpy(file+used, chunks[i].kind, 4); four(file+used+4, 1);
        four(file+used+8, chunks[i].id); four(file+used+12, chunks[i].at); four(file+used+16, chunks[i].n);
    }

    RichMap *m = malloc(sizeof *m);
    const char *files[] = {"area.gff", "none.gff"};
    assert(m && !rich_make(m, NULL, NULL, 0, files+1, 1));              /* (no such file) */
    write_file(files[0], used);
    assert(rich_make(m, NULL, NULL, 0, files, 2) && m->region == AREA);

    /* sand: no two places quite alike, and none far from what was drawn */
    int kinds = 0;
    uint32_t last = 0;
    for (int x = 0; x < RICH_W; x += 16) {
        uint32_t c = rich_color(m, x, 1200, SAND, colors[SAND], 256, 1);
        kinds += c != last;
        last = c;
        for (int k = 0; k < 3; k++) assert(abs((int)part(c, k) - (int)part(colors[SAND], k)) < 24);
    }
    assert(kinds > 30);
    /* the pool is darker in the middle than at its shore */
    uint32_t shore = rich_color(m, 164, 400, WATER, colors[WATER], 256, 1), middle = rich_color(m, 400, 400, WATER, colors[WATER], 256, 1);
    assert(part(shore, 1) > part(middle, 1) + 8 && part(middle, 2) > part(middle, 0));
    /* lava lights the sand beside it, by day and night, and its other numbers, which cycle or come with the next frame, change as it does */
    uint32_t beside = rich_color(m, 955, 400, SAND, colors[SAND], 0, 1), away = rich_color(m, 800, 400, SAND, colors[SAND], 0, 1);
    assert(part(beside, 0) > part(away, 0) + 8);
    assert(m->like[LAVA_2] && rich_color(m, 1200, 400, LAVA_2, colors[LAVA_2], 0, 1) != colors[LAVA_2]);
    /* a fire lights the ground by day; by night the map's own lights do */
    assert(part(rich_color(m, 1606, 816, SAND, colors[SAND], 256, 1), 0) > part(rich_color(m, 1606, 816, SAND, colors[SAND], 0, 1), 0) + 8);
    /* the ground to the lower right of a thing is in its shade while it stands, and not once the ground is seen where it stood;
     * a passer-by before it changes nothing */
    enum { BX = 400, BY = 1300, BW = 40, BH = 40 };
    int from_it = 0, was_shaded = 0;
    for (int step = 0; step < 4; step++) {
        static const uint8_t there[] = {BLOCK, 99, SAND, BLOCK};
        for (int y = BY; y < BY+BH; y++) for (int x = BX; x < BX+BW; x++) rich_color(m, x, y, there[step], colors[there[step]], 256, 1);
        /* (each dot that turns is counted once, for the colors kept in its shade: wide_shown.h) */
        assert(m->turns == (step < 2 ? 0 : (unsigned)(step-1)*BW*BH));
        int bright = 0;
        for (int y = BY+10; y < BY+30; y++) bright += (int)part(rich_color(m, BX+BW+2, y, SAND, colors[SAND], 256, 1), 0);
        if (!step) was_shaded = bright;
        else if (step == 2) from_it = bright - was_shaded;
        else assert(bright == was_shaded);
    }
    assert(from_it > 20*8);
    /* (and the ground it stood on is as light as that beside it) */
    assert(abs((int)part(rich_color(m, BX+BW-3, BY+20, SAND, colors[SAND], 256, 1), 0) - (int)part(rich_color(m, BX+BW+30, BY+20, SAND, colors[SAND], 256, 1), 0)) < 12);
    /* what isn't in the area's file stays as it is: a person, a dot off the map, no dot */
    assert(rich_color(m, 400, 1200, 99, 0xFF123456, 256, 1) == 0xFF123456);
    assert(rich_color(m, -1, 5, SAND, colors[SAND], 256, 1) == colors[SAND] && rich_color(m, 5, RICH_H, SAND, colors[SAND], 256, 1) == colors[SAND]);
    assert(rich_color(m, 400, 400, 0, 0xFF000000, 256, 1) == 0xFF000000);

    /* a file that is cut short or broken anywhere is refused or half read, and never read past */
    for (size_t n = 0; n < used; n = n*3 + 7) { write_file(files[0], n); rich_make(m, NULL, NULL, 0, files, 1); }
    srand(1);
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 40; j++) file[at + (size_t)rand() % (used-at)] = (uint8_t)rand();
        write_file(files[0], used); rich_make(m, NULL, NULL, i & 1, files, 1);
    }

    /* the area a game opens: its sheet comes from a thread, for that area alone, and only after rich_start */
    rich_opened("area.gff", files[0]);
    assert(!rich_sheet(AREA));
    rich_start(0, 1);
    assert(!rich_sheet(AREA));
    rich_free(m);
    puts("wide_rich: ok");
    return 0;
}
