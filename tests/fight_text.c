/* The names over figures (runtime/fight_text.c): read from the helper's slots as the Loader writes them, placed
 * whole on the picture, clear of the interface, the log and one another, and drawn with their edge. */
#include "../runtime/fight_text.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint64_t clock_us = 1000000;
uint64_t host_us(void) { return clock_us; }
int panel_host(void) { return 1; }
const GameDesc *g_game;
static uint32_t code_base[0x10000];
uint32_t *ds_code_base = code_base;
int recomp_mem_read8(CPU *c, uint32_t at, uint8_t *v) { (void)c; (void)at; (void)v; return 0; }
int recomp_mem_write8(CPU *c, uint32_t at, uint8_t v) { (void)c; (void)at; (void)v; return 0; }

enum { DS = 0x3000, HDR = 0x2000, TAIL = 0x5000, W = 1920, H = 1080 };
static CPU cpu;
static uint8_t *slot(int i) { return cpu.mem + TAIL*16 + i*TEXT_SIZE; }

static void thing(int n, int x, int y, int shown)
{
    unsigned at = SL_THINGS + n*SL_THING_SIZE;
    mem_write8(&cpu, DS, at, shown ? 0x10 : 0);
    mem_write16(&cpu, DS, at+9, (uint16_t)x);
    mem_write16(&cpu, DS, at+11, (uint16_t)y);
}

static void text(int i, int number, int w, int n)
{
    uint8_t *s = slot(i);
    memset(s, 0, TEXT_SIZE);
    s[1] = (uint8_t)w; s[2] = 9; s[3] = 34; s[4] = 7; s[5] = 8; s[6] = (uint8_t)n;
    for (int x = 1; x < w-1; x++) s[8 + 4*TEXT_ROW + x/8] |= 1 << x%8;      /* (one row of ink) */
    s[0] = (uint8_t)number;
}

static const TextScale three = {3, 3, 3};

/* Marked as the Loader does a moving text, for TENTHS of a second. */
static void moving(int i, int number, int w, int n, int kind, int tenths)
{
    text(i, 0, w, n);
    uint8_t *s = slot(i);
    s[2] = TEXT_ROWS;
    s[8 + TEXT_ROW*(TEXT_ROWS-1) + 14] = (uint8_t)kind;
    s[8 + TEXT_ROW*(TEXT_ROWS-1) + 15] = (uint8_t)tenths;
    s[0] = (uint8_t)number;
}

static int moving_now(const FightTexts *t)
{
    int n = 0;
    for (int i = 0; i < TEXT_MOVING; i++) n += t->moving[i].number != 0;
    return n;
}

static int overlap(TextBox a, TextBox b) { return a.x0 < b.x1 && b.x0 < a.x1 && a.y0 < b.y1 && b.y0 < a.y1; }
static uint32_t picture[W*H], pal[256];

int main(void)
{
    static GameDesc game;
    static FightTexts t;
    Things g = {&cpu, DS, 0};
    TextBox place[TEXT_MOST];
    TextBox keep_off[2] = {{1020, 690, W, H}, {160, 40, 400, 240}};     /* (the log, a portrait) */
    game.tsr_code = HDR;
    g_game = &game;
    cpu.mem = calloc(1, MEM_SIZE);
    for (int i = 0; i < 256; i++) pal[i] = 0xFF000000u + i;
    mem_write16(&cpu, HDR, 1834, TAIL);

    /* Read: a slot written as the Loader does, its number last; held through a moment's 0, then gone. */
    thing(5, 1000, 700, 1);
    text(0, 0, 20, 5);
    fight_text_read(&cpu, g, 1, &t);
    assert(!t.slot[0].number);
    text(0, 3, 20, 5);
    fight_text_read(&cpu, g, 1, &t);
    assert(t.slot[0].number == 3 && t.slot[0].feet_x == 1000 && t.slot[0].feet_y == 700);
    slot(0)[0] = 0;
    clock_us += 10000;
    fight_text_read(&cpu, g, 1, &t);
    assert(t.slot[0].number == 3);
    clock_us += 100000;
    fight_text_read(&cpu, g, 1, &t);
    assert(!t.slot[0].number);
    /* A figure that isn't shown gets none; one that goes from sight under its text leaves it there. */
    thing(5, 1000, 700, 0);
    text(0, 4, 20, 5);
    fight_text_read(&cpu, g, 1, &t);
    assert(!t.slot[0].number);
    thing(5, 1000, 700, 1);
    fight_text_read(&cpu, g, 1, &t);
    thing(5, 0, 0, 0);
    fight_text_read(&cpu, g, 1, &t);
    assert(t.slot[0].number == 4 && t.slot[0].feet_x == 1000);
    /* A size past the slot's is not taken. */
    text(1, 5, 129, 5);
    fight_text_read(&cpu, g, 1, &t);
    assert(!t.slot[1].number);

    /* Placed: over the feet, centred, at every zoom. */
    int zooms[] = {8, 10, 12, 16, 20};
    thing(5, 1000, 700, 1);
    text(0, 6, 20, 5);
    fight_text_read(&cpu, g, 1, &t);
    for (int i = 0; i < 5; i++) {
        int z = zooms[i], s = (z+2)/4;
        TextScale at = {s, s, s};
        TextView v = {(1000 - W*2/z)*64, (700 - H*2/z)*64, z};         /* (the feet in the middle) */
        fight_text_place(&t, v, at, W, H, NULL, 0, place);
        assert(place[0].x0 == W/2 - 10*s && place[0].x1 - place[0].x0 == 20*s);
        assert(place[0].y1 == H/2 - 34*z/4 && place[0].y1 - place[0].y0 == 9*s);
    }
    /* Whole, in the picture, and off all else wherever four figures stand together. */
    for (int i = 0; i < 4; i++) text(i, 10+i, 100, 5+i);
    for (int y = 0; y < 360; y += 7) for (int x = 0; x < 640; x += 9) {
        for (int i = 0; i < 4; i++) thing(5+i, x + 16*(i%2), y + 16*(i/2), 1);
        fight_text_read(&cpu, g, 1, &t);
        fight_text_place(&t, (TextView){0, 0, 12}, three, W, H, keep_off, 2, place);
        for (int i = 0; i < 4; i++) {
            TextBox b = place[i];
            if (x + 16*(i%2) >= 640) { assert(b.x0 == b.x1); continue; }
            assert(b.x1 - b.x0 == 300 && b.y1 - b.y0 == 27 && b.x0 >= 0 && b.y0 >= 0 && b.x1 <= W && b.y1 <= H);
            for (int k = 0; k < 2; k++) assert(!overlap(b, keep_off[k]));
            for (int k = 0; k < i; k++) assert(!overlap(b, place[k]));
        }
    }
    /* One that comes later doesn't move one that is up, whatever slot it has. */
    memset(&t, 0, sizeof t);
    for (int i = 0; i < 4; i++) { slot(i)[0] = 0; thing(5+i, 300, 200, 1); }
    text(2, 20, 60, 5);
    fight_text_read(&cpu, g, 1, &t);
    fight_text_place(&t, (TextView){0, 0, 12}, three, W, H, NULL, 0, place);
    TextBox first = place[2];
    clock_us += 1000;
    text(0, 21, 60, 6);
    fight_text_read(&cpu, g, 1, &t);
    fight_text_place(&t, (TextView){0, 0, 12}, three, W, H, NULL, 0, place);
    assert(!memcmp(&first, &place[2], sizeof first) && place[0].x1 > place[0].x0 && !overlap(place[0], place[2]));
    /* A figure off the picture gets none. */
    thing(6, 700, 200, 1);
    fight_text_read(&cpu, g, 1, &t);
    fight_text_place(&t, (TextView){0, 0, 12}, three, W, H, NULL, 0, place);
    assert(place[0].x0 == place[0].x1);

    /* Out of a fight each stays where the helper reckons it (LABEL_WHERE), a click on a name goes there: under the feet
     * near the view's top, inside the view's edges, over another, under the log. */
    mem_write16(&cpu, DS, 0x1178, 100);
    mem_write16(&cpu, DS, 0x117A, 50);
    for (int i = 0; i < 4; i++) slot(i)[0] = 0;
    thing(5, 300, 200, 1); text(0, 30, 60, 5);
    thing(6, 310, 100, 1); text(1, 31, 60, 6);
    thing(7, 415, 200, 1); text(2, 32, 60, 7);
    thing(8, 303, 202, 1); text(3, 33, 60, 8);
    fight_text_read(&cpu, g, 0, &t);
    fight_text_place(&t, (TextView){100*64, 50*64, 12}, three, W, H, NULL, 0, place);
    int at[4][2] = {{200-30, 150-34-9}, {210-30, 50+2}, {320-60, 150-34-9}, {203-30, 152-34-9}};
    for (int i = 0; i < 4; i++) assert(place[i].x0 == at[i][0]*3 && place[i].y0 == at[i][1]*3 && place[i].x1 == at[i][0]*3 + 180);
    TextBox covered[TEXT_MOST];
    fight_text_place(&t, (TextView){100*64, 50*64, 12}, three, W, H, &(TextBox){500, 300, 700, 400}, 1, covered);
    assert(!memcmp(covered, place, sizeof covered));
    for (int i = 1; i < 4; i++) slot(i)[0] = 0;
    clock_us += 100000;
    text(2, 22, 60, 6);
    fight_text_read(&cpu, g, 1, &t);

    /* Drawn: the row of ink and its edge, nothing else. */
    slot(0)[0] = 0;
    clock_us += 100000;
    fight_text_read(&cpu, g, 1, &t);
    fight_text_place(&t, (TextView){0, 0, 12}, three, W, H, NULL, 0, place);
    fight_text_draw(&t, place, three, picture, W, H, pal, NULL);
    unsigned ink = 0, edge = 0, other = 0;
    for (int i = 0; i < W*H; i++) { ink += picture[i] == pal[7]; edge += picture[i] == pal[8]; other += picture[i] != 0; }
    assert(ink == 58*9 && edge == (60*3 - 58)*9 && other == ink + edge);

    /* Moving texts: one for each blow, though the words and the slot are the same; each goes on once its slot is another's. */
    memset(&t, 0, sizeof t);
    for (int i = 0; i < 4; i++) slot(i)[0] = 0;
    thing(5, 300, 200, 1);
    thing(6, 330, 200, 1);
    moving(0, 40, 20, 5, TEXT_WORD, 13);
    fight_text_read(&cpu, g, 1, &t);
    fight_text_read(&cpu, g, 1, &t);
    assert(moving_now(&t) == 1 && fight_text_any(&t));
    fight_text_place(&t, (TextView){0, 0, 12}, three, W, H, NULL, 0, place);
    TextBox was = place[TEXT_SLOTS];
    assert(place[0].x0 == place[0].x1 && was.x1 - was.x0 == 60 && was.y1 == (200 - 34)*3 && was.x0 == 300*3 - 30);
    clock_us += 400000;
    moving(0, 41, 20, 5, TEXT_WORD, 13);
    fight_text_read(&cpu, g, 1, &t);
    assert(moving_now(&t) == 2);
    fight_text_place(&t, (TextView){0, 0, 12}, three, W, H, NULL, 0, place);
    assert(place[TEXT_SLOTS].y1 < was.y1);                               /* (it rises) */
    clock_us += 200000;
    fight_text_place(&t, (TextView){0, 0, 12}, three, W, H, NULL, 0, place);
    assert(place[TEXT_SLOTS].y1 <= place[TEXT_SLOTS+1].y0);              /* (and the newer one has pushed it up) */
    /* Whole, in the picture, clear of the boxes, and no pile over another's, as they rise and at every step. */
    assert(slot(0)[8 + TEXT_ROW*(TEXT_ROWS-1) + 15] == (13 | 0x80));     /* (the Loader told that it was taken) */
    moving(1, 42, 24, 6, TEXT_NUMBER, 13);
    fight_text_read(&cpu, g, 1, &t);
    fight_text_place(&t, (TextView){0, 0, 12}, three, W, H, NULL, 0, place);
    assert(moving_now(&t) == 3 && place[TEXT_SLOTS+2].x0 == place[TEXT_SLOTS+2].x1);     /* (a number waits for the burst's end) */
    clock_us += 300000;
    static FightTexts second;                                            /* (another picture's reader: not shown twice) */
    fight_text_read(&cpu, g, 1, &second);
    assert(moving_now(&second) == 0);
    TextScale out = fight_text_scale(8), in = fight_text_scale(20);
    assert(out.text == 2 && out.word == 3 && out.number == 4 && in.text == 5 && in.word == 5 && in.number == 5);
    for (int step = 0; step < 60; step++) {
        fight_text_place(&t, (TextView){0, 0, 8}, out, W, H, &(TextBox){560, 200, 640, 300}, 1, place);
        for (int i = TEXT_SLOTS; i < TEXT_SLOTS+3; i++) {
            if (place[i].x0 == place[i].x1) continue;
            assert(place[i].x0 >= 0 && place[i].y0 >= 0 && place[i].x1 <= W && place[i].y1 <= H);
            assert(!overlap(place[i], (TextBox){560, 200, 640, 300}));
        }
        assert(!overlap(place[TEXT_SLOTS], place[TEXT_SLOTS+2]) && !overlap(place[TEXT_SLOTS+1], place[TEXT_SLOTS+2]));
        clock_us += 5000;
    }
    /* A figure gone from the map leaves its text where it stood; each ends by itself, its slot still full. */
    thing(6, 0, 0, 0);
    fight_text_read(&cpu, g, 1, &t);
    assert(moving_now(&t) == 3 && t.moving[2].feet_x == 330);
    clock_us += 2000000;
    assert(!fight_text_any(&t));
    fight_text_read(&cpu, g, 1, &t);
    assert(moving_now(&t) == 0);
    /* A word and a shorter number under it, whichever is written first: the number stays as long, so that the word never drops back. */
    thing(6, 330, 200, 1);
    for (int late = 0; late < 2; late++) {
        moving(1, 51 + 2*late, 40, 6, late ? TEXT_NUMBER : TEXT_WORD, late ? 12 : 20);
        fight_text_read(&cpu, g, 1, &t);
        clock_us += 100000;
        moving(2, 52 + 2*late, 40, 6, late ? TEXT_WORD : TEXT_NUMBER, late ? 20 : 12);
        fight_text_read(&cpu, g, 1, &t);
        for (int y = H; clock_us += 20000, fight_text_any(&t);) {
            int word = t.moving[0].kind == TEXT_WORD ? 0 : 1;
            fight_text_place(&t, (TextView){0, 0, 12}, three, W, H, NULL, 0, place);
            assert(place[TEXT_SLOTS + word].y1 && place[TEXT_SLOTS + word].y1 <= y);
            y = place[TEXT_SLOTS + word].y1;
        }
    }
    /* Half gone, it is half as strong; TEXT_NONE takes all off. */
    thing(6, 330, 200, 1);
    moving(1, 43, 24, 6, TEXT_WORD, 10);
    fight_text_read(&cpu, g, 1, &t);
    clock_us += 1000000 - 175000;
    for (int i = 0; i < W*H; i++) picture[i] = 0xFF000000u;
    pal[7] = 0xFFFFFFFFu;
    fight_text_place(&t, (TextView){0, 0, 12}, three, W, H, NULL, 0, place);
    fight_text_draw(&t, place, three, picture, W, H, pal, NULL);
    unsigned half = 0;
    for (int i = 0; i < W*H; i++) half += (picture[i] & 255) > 120 && (picture[i] & 255) < 136;
    assert(half == 22*9);
    /* An ink in full color is drawn so, whatever the palette has; the edge stays the palette's. */
    moving(2, 44, 8, 6, TEXT_NONE, 1);
    fight_text_read(&cpu, g, 1, &t);
    moving(1, 0, 24, 6, TEXT_WORD, 10);
    uint8_t *full = slot(1) + 8 + TEXT_ROW*(TEXT_ROWS-3) + 14;
    full[0] = 85; full[1] = 255; full[TEXT_ROW] = 90; full[TEXT_ROW+1] = 1;
    slot(1)[0] = 49;
    fight_text_read(&cpu, g, 1, &t);
    for (int i = 0; i < W*H; i++) picture[i] = 0;
    fight_text_place(&t, (TextView){0, 0, 12}, three, W, H, NULL, 0, place);
    fight_text_draw(&t, place, three, picture, W, H, pal, NULL);
    unsigned green = 0, plain = 0, dark = 0;
    for (int i = 0; i < W*H; i++) { green += picture[i] == 0xFF55FF5Au; plain += picture[i] == pal[7]; dark += picture[i] == pal[8]; }
    assert(green == 22*9 && !plain && dark);
    moving(2, 50, 8, 6, TEXT_NONE, 1);
    fight_text_read(&cpu, g, 1, &t);
    /* So is a standing one's, a wide name's too, which fades as the palette's nearest does; what tells of it is no ink. */
    clock_us += 1000000;
    for (int i = 0; i < TEXT_SLOTS; i++) slot(i)[0] = 0;
    fight_text_read(&cpu, g, 1, &t);
    text(1, 0, 124, 6);
    slot(1)[2] = TEXT_ROWS;
    memcpy(slot(1) + 8, (uint8_t[]){1, 255, 236, 170, 200, 200, 100}, 7);
    slot(1)[0] = 51;
    for (int fade = 0; fade < 2; fade++) {
        pal[7] = fade ? 0xFF646432u : 0xFFC8C864u;
        for (int i = 0; i < W*H; i++) picture[i] = 0;
        fight_text_read(&cpu, g, 1, &t);
        fight_text_place(&t, (TextView){0, 0, 12}, three, W, H, NULL, 0, place);
        fight_text_draw(&t, place, three, picture, W, H, pal, NULL);
        unsigned gold = 0;
        for (int i = 0; i < W*H; i++) gold += picture[i] == (fade ? 0xFF7F7655u : 0xFFFFECAAu);
        assert(gold == 122*9);
    }
    slot(1)[0] = 0;
    clock_us += 100000;
    moving(2, 52, 8, 6, TEXT_NONE, 1);
    fight_text_read(&cpu, g, 1, &t);
    assert(moving_now(&t) == 0 && !fight_text_any(&t));
    /* A last blow's number comes just after its figure has gone: over where it stood; one long gone gets none. */
    fight_text_read(&cpu, g, 1, &t);
    thing(6, 0, 0, 0);
    clock_us += 200000;
    moving(1, 57, 16, 6, TEXT_NUMBER, 12);
    fight_text_read(&cpu, g, 1, &t);
    assert(moving_now(&t) == 1 && t.moving[0].feet_x == 330 && t.moving[0].feet_y == 200);
    clock_us += 5000000;
    moving(1, 58, 16, 6, TEXT_NUMBER, 12);
    fight_text_read(&cpu, g, 1, &t);
    assert(moving_now(&t) == 0);
    thing(6, 330, 200, 1);
    /* A count (the arrows left) takes the last one's place over the same figure. */
    moving(3, 45, 20, 5, TEXT_COUNT, 30);
    fight_text_read(&cpu, g, 1, &t);
    moving(3, 46, 20, 5, TEXT_COUNT, 30);
    fight_text_read(&cpu, g, 1, &t);
    assert(moving_now(&t) == 1);
    /* More than there is room for: the oldest go. */
    for (int i = 0; i < 20; i++) { clock_us += 1000; moving(i%4, 50+i, 20, 5 + i%2, TEXT_WORD, 13); fight_text_read(&cpu, g, 1, &t); }
    assert(moving_now(&t) == TEXT_MOVING);
    fight_text_place(&t, (TextView){0, 0, 12}, three, W, H, keep_off, 2, place);
    puts("names over figures tests passed");
    return 0;
}
