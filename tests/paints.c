/* The painted pictures (runtime/paints.c): the Loader's two files, the color of each dot, those that move, and the night's light on them. */
#include "../runtime/paints.h"
#include "../runtime/wide_soft.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint64_t clock_us = 1;
uint64_t host_us(void) { return clock_us; }
int dos_host_path(const char *name, char *out, size_t n, int must_exist)
{
    assert(!strncmp(name, "D:", 2) && must_exist && n > 12);
    strcpy(out, name + 2);
    FILE *f = fopen(out, "rb");
    return f ? fclose(f), 1 : 0;
}
static void put(const char *name, const char *mode, const void *bytes, size_t n)
{
    FILE *f = fopen(name, mode);
    assert(f && fwrite(bytes, 1, n, f) == n);
    fclose(f);
}
static void crc_into(uint8_t *at, const uint8_t *pixels, unsigned w, unsigned h)
{
    uint32_t crc = own_crc(pixels, w, h);
    for (int i = 0; i < 4; i++) at[i] = (uint8_t)(crc >> 8*i);
    at[4] = (uint8_t)w; at[6] = (uint8_t)h;
}
static void three(uint8_t *at, uint32_t c) { at[0] = (uint8_t)(c >> 16); at[1] = (uint8_t)(c >> 8); at[2] = (uint8_t)c; }
static int part(uint32_t c, int k) { return (int)(c >> (16 - 8*k) & 255); }
static uint32_t turn_of(const uint32_t *four, int k) { return four[k & 3]; }

int main(void)
{
    static const uint8_t pixels[] = {50, 17, 0, 50};
    uint8_t record[8 + 12] = {0};
    crc_into(record, pixels, 4, 1);
    static const uint8_t rgb[] = {200, 100, 50, 1, 2, 3, 0, 0, 0, 200, 100, 50};
    memcpy(record + 8, rgb, sizeof rgb);

    unsigned news = 0, first;
    uint16_t ink[4] = {5, 5, 5, 5};
    remove("PAINTS.DAT"); remove("COLORS.DAT");
    assert(!paints_known(0, &first) && !paints_ink(pixels, 4, 1, ink) && ink[0] == 5);      /* (no file: the games' colors) */
    put("PAINTS.DAT", "wb", "PAINTS1\0", 8);
    put("PAINTS.DAT", "ab", record, sizeof record);
    static uint8_t big[60000], all[8 + 3*60000];
    static uint16_t inks[60000];
    memset(big, 9, sizeof big);
    crc_into(all, big, 300, 200);
    all[4] = 300 & 255; all[5] = 300 >> 8;
    for (int i = 0; i < 60000; i++) { all[8+3*i] = (uint8_t)(i & 255); all[9+3*i] = (uint8_t)(i >> 8); all[10+3*i] = 7; }
    put("PAINTS.DAT", "ab", all, sizeof all);

    /* COLORS.DAT: the areas' palette and a scene's, a run of four numbers in each, a frame with a dot that moves and one of the scene's */
    static uint8_t head[12 + 3*1024 + 2*(4+12)];
    static const uint32_t water[4] = {0xFF000060, 0xFF000090, 0xFF0000C0, 0xFF0000F0};
    memcpy(head, "COLORS1\0", 8);
    head[8] = 3; head[9] = 2;
    static uint32_t area[256], scene[256];
    for (int i = 0; i < 256; i++) {
        area[i] = 0xFF000000u | (uint32_t)i*0x010101u; scene[i] = 0xFF000000u | (uint32_t)(255-i) << 16 | (uint32_t)(i*7 & 255) << 8;
        head[12 + 4*i] = i < 40 || i > 43; three(head + 13 + 4*i, area[i]);
        head[12 + 1024 + 4*i] = i < 40 || i > 43; three(head + 13 + 1024 + 4*i, scene[i]);
        head[12 + 2048 + 4*i] = 1; three(head + 13 + 2048 + 4*i, i & 3 ? area[i] : area[i] ^ 0xFFFFFF);       /* (nothing moves in this one) */
    }
    for (int r = 0; r < 2; r++) {
        uint8_t *at = head + 12 + 3072 + 16*r;
        at[0] = (uint8_t)r; at[1] = 40; at[2] = 4;
        for (int i = 0; i < 4; i++) three(at + 4 + 3*i, water[i]);
    }
    put("COLORS.DAT", "wb", head, sizeof head);
    static const uint8_t wet[2] = {41, 60}, film[1] = {77};
    static const uint32_t foam[4] = {0xFF102030, 0xFF405060, 0xFF708090, 0xFFA0B0C0};
    uint8_t moves[16 + 6 + 4 + 12] = {0}, still[16 + 3] = {0};
    crc_into(moves, wet, 2, 1);
    moves[10] = 1; moves[12] = 2;
    three(moves + 16, foam[0]); three(moves + 19, 0xFF112233);
    for (int i = 0; i < 4; i++) three(moves + 26 + 3*i, foam[i]);
    crc_into(still, film, 1, 1);
    still[8] = 1; still[12] = 1; three(still + 16, 0xFF654321);
    put("COLORS.DAT", "ab", moves, sizeof moves - 5);       /* (not all there yet) */

    clock_us += 5000000;
    assert(paints_known(0, &news) && news != first);
    assert(paints_ink(pixels, 4, 1, ink));
    assert(ink[0] >= PAINT_FIRST && ink[1] >= PAINT_FIRST && ink[0] != ink[1] && ink[3] == ink[0] && ink[2] == 5);
    uint16_t other[4] = {5, 5, 5, 5}, wets[2] = {0}, films[1] = {0};
    assert(!paints_ink(pixels, 1, 4, other) && !paints_ink(pixels, 2, 1, other) && other[0] == 5);   /* (another picture) */
    assert(!paints_ink(wet, 2, 1, wets) && PAINT_IS(ink[0]) & PAINT_OFF);      /* (the colors come with the next picture) */
    FILE *f = fopen("COLORS.DAT", "rb+");
    assert(f && !fseek(f, sizeof head, SEEK_SET) && fwrite(moves, 1, sizeof moves, f) == sizeof moves && fwrite(still, 1, sizeof still, f) == sizeof still);
    fclose(f);
    clock_us += 5000000;
    assert(paints_known(0, &first) && first == news + 2);
    assert(paints_ink(wet, 2, 1, wets) && paints_ink(film, 1, 1, films));

    static uint32_t pal[INK_COLORS];
    unsigned turn = 0;
    for (int step = 0; step < 9; step++) {
        memcpy(pal, area, sizeof area);
        for (int i = 0; i < 4; i++) pal[40+i] = turn_of(water, i + step);
        paints_now(pal);
        paints_window(pal);
        assert(pal[ink[0]] == 0xFFC86432 && pal[ink[1]] == 0xFF010203 && pal[50] == 0xFF323232);
        assert(pal[wets[0]] == foam[step & 3] && pal[wets[1]] == 0xFF112233 && PAINT_IS(wets[0]) == PAINT_MOVES && !PAINT_IS(wets[1]));
        assert(PAINT_IS(films[0]) == (PAINT_OFF | PAINT_SCENE));
        assert(!step || paint_turn == turn);      /* (a step of the water is no new light for the rest) */
        turn = paint_turn;
    }
    paints_now(pal);
    assert(paint_turn == turn);
    /* a fade takes the painted colors with it, moving ones too */
    for (int i = 0; i < 256; i++) pal[i] = 0xFF000000 | (area[i] >> 1 & 0x7F7F7F);
    for (int i = 0; i < 4; i++) pal[40+i] = 0xFF000000 | (water[(i+2) & 3] >> 1 & 0x7F7F7F);
    paints_now(pal);
    assert(paint_turn != turn && abs(part(paint_color[ink[0]-PAINT_FIRST], 0) - 100) <= 1 && abs(part(paint_color[wets[0]-PAINT_FIRST], 1) - 0x40) <= 1);
    /* the scene's palette: its painted dots are there, and what moves in it, no longer the areas' */
    memcpy(pal, scene, sizeof scene);
    memcpy(pal + 40, water, sizeof water);
    paints_now(pal);
    assert(PAINT_IS(films[0]) == PAINT_SCENE && paint_color[films[0]-PAINT_FIRST] == 0xFF654321);

    /* on the map: the paint in a dot's mark, by day, at night, in shade, under a see-through painted figure, and a number that shines by itself */
    static LightRows rows;
    static uint32_t day[LIGHT_ROW];
    static const float dark[3] = {.4f, .5f, .8f};
    memcpy(pal, area, sizeof area);
    memcpy(pal + 40, water, sizeof water);
    paints_now(pal);
    memcpy(day, area, sizeof area);
    light_use(&rows, day, dark, 0, 0);
    const uint32_t *night = light_row(&rows, 0);
    soft_steps(0);
    DotMark mark = OWN_AREA | 50 | (DotMark)ink[0] << MARK_PAINT, key = (mark & 255) + (mark & SOFT_ALL);
    assert(soft_color(day, key) == 0xFFC86432 && soft_color(night, key) == light_color(0xFFC86432, dark));
    DotMark shine_by = OWN_AREA | 3 | (DotMark)ink[0] << MARK_PAINT;
    assert(soft_color(night, (shine_by & 255) + (shine_by & SOFT_ALL)) == 0xFFC86432);
    DotMark shaded = soft_shaded(mark, 50);
    assert(shaded >> MARK_PAINT == ink[0] && soft_number(shaded, 9) == 50);
    uint32_t c = soft_color(day, (shaded & 255) + (shaded & SOFT_ALL));
    assert(part(c, 0) == 200*soft_left[SHADE_ONE][0] >> 8 && part(c, 2) == 50*soft_left[SHADE_ONE][2] >> 8);
    DotMark ghost = soft_ghosted(mark, 50, 17 | (uint32_t)ink[1] << 16);
    c = soft_color(day, (ghost & 255) + (ghost & SOFT_ALL));
    assert(abs(part(c, 0) - 100) <= 1 && abs(part(c, 1) - 51) <= 1);
    assert(soft_color(day, LIFT_FIRST + key) == paint_lifted(ink[0]-PAINT_FIRST) && paint_lifted(ink[0]-PAINT_FIRST) != 0xFFC86432);

    /* with little room left, a dot gets the nearest of the colors of its small part of all there are */
    assert(paints_ink(big, 300, 200, inks));
    paints_now(pal);
    int far_off = 0, exact = 0;
    for (int i = 0; i < 60000; i++) {
        assert(inks[i] >= PAINT_FIRST);
        uint32_t is = paint_color[inks[i]-PAINT_FIRST];
        int d = abs(part(is, 0) - (i & 255)) + abs(part(is, 1) - (i >> 8)) + abs(part(is, 2) - 7);
        exact += !d;
        if (d > far_off) far_off = d;
    }
    assert(exact > 38000 && far_off <= 32);
    uint16_t late[4] = {0};
    static const uint8_t odd[4] = {8, 8, 8, 8};
    uint8_t last[16 + 12] = {0};
    crc_into(last, odd, 4, 1);
    last[12] = 4;
    three(last + 16, 0xFF10E0F0); three(last + 19, 0xFFF0E010); three(last + 22, 0xFFF010E0); three(last + 25, 0xFF8080FF);
    put("COLORS.DAT", "ab", last, sizeof last);
    clock_us += 5000000;
    paints_known(0, NULL);
    assert(paints_ink(odd, 4, 1, late));
    paints_now(pal);
    assert(paint_color[late[0]-PAINT_FIRST] == 0xFF10E0F0 && paint_color[late[3]-PAINT_FIRST] == 0xFF8080FF);     /* (one there is nothing near of has a place) */
    remove("PAINTS.DAT"); remove("COLORS.DAT");
    puts("ok");
    return 0;
}
