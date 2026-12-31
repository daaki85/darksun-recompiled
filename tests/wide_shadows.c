/* The figures' shadows in the wide map's passes (runtime/wide_shadows.h, #412): each pass begins with the shadows the passes
 * before it learned, of the figures round its view, in the helper's own table; what isn't known yet is asked for, a few times at
 * most. Both games' tables, on a memory of the test's. */
#include "../runtime/wide_shadows.h"
#include <assert.h>
#include <stdio.h>

static uint32_t code_base[DS_CODE_N];
uint32_t *ds_code_base = code_base;
int recomp_mem_read8(CPU *c, uint32_t at, uint8_t *v) { (void)c; (void)at; (void)v; return 0; }
int recomp_mem_write8(CPU *c, uint32_t at, uint8_t v) { (void)c; (void)at; (void)v; return 0; }

static CPU cpu;
enum { DS = 0x6000, HELPER = 0x9000, FAR_BLOCK = 0x5000 };
static void byte(unsigned seg, unsigned off, int v) { cpu.mem[seg*16u + off] = (uint8_t)v; }
static void word(unsigned seg, unsigned off, int v) { byte(seg, off, v); byte(seg, off+1, v >> 8); }

/* Thing N at X, Y, 30 by 40, showing FRAME of the picture in cache slot N+1, number 1000+N, in memory or not. */
static void figure(int ravager, unsigned n, int x, int y, int frame, int in_memory)
{
    Things g = { &cpu, DS, ravager };
    unsigned at = thing_at(g, n), size = ravager ? 0x13 : 0x12, cache = DS - (ravager ? 0x53E : 0x4F6), slot = (ravager ? 0xCA8 : 0) + (n+1)*16;
    byte(DS, at, 0x10); word(DS, at+3, x); word(DS, at+5, y);
    word(DS, at + (ravager ? 0x10 : 0x0F), n+1); byte(DS, at + (ravager ? 0x12 : 0x11), frame);
    byte(DS, at+size, 30); byte(DS, at+size+1, 40);
    word(cache, slot, ravager ? 7 : 0); word(cache, slot+6, 1000+n); word(cache, slot+8, 0); byte(cache, slot+14, in_memory ? 3 : 1);
    if (ravager) byte(DS - (0x47E0-0x3F49), 0x0C33 + 3*n, 2);
    else byte(HELPER, 0x700 + n/8, cpu.mem[HELPER*16 + 0x700 + n/8] | 1 << n%8);
}

/* Slot I of T as the helper fills it: thing N's FRAME, with RUNS runs. */
static void keep(ShadowTable t, int ravager, int i, unsigned n, int frame, int runs)
{
    uint8_t *s = t.at + i*t.size;
    unsigned key = ravager ? 7 | (1000+n) << 16 : 1000+n;
    for (int k = 0; k < 4; k++) s[k] = (uint8_t)(key >> 8*k);
    s[4] = (uint8_t)frame; s[7] = (uint8_t)runs; s[8] = (uint8_t)(100+n);
}

/* The slot with thing N's shadow of FRAME in T, -1 none; no picture's frame stands there twice. */
static int lent(ShadowTable t, unsigned n, int frame)
{
    int found = -1;
    for (int i = 0; i < t.slots; i++) if (t.at[i*t.size + 7] && t.at[i*t.size + 8] == 100+n && t.at[i*t.size + 4] == frame) {
        assert(found < 0);
        found = i;
    }
    return found;
}

int main(void)
{
    for (unsigned i = 0; i < DS_CODE_N; i++) code_base[i] = (DS_CODE_LO + i) << 4;
    cpu.mem = calloc(1, MEM_SIZE);
    assert(cpu.mem);
    for (int ravager = 0; ravager < 2; ravager++) {
        Things g = { &cpu, DS, ravager };
        memset(cpu.mem, 0, MEM_SIZE);
        memset(&shadows, 0, sizeof shadows);
        for (unsigned n = 0; n < (unsigned)(ravager ? RAV_THINGS_MAX : SL_THINGS_MAX); n++) byte(DS, thing_at(g, n), 0xFF);
        assert(!shadow_table(g, 0).at && !shadow_table(g, HELPER).at);     /* (no helper, or not its mark) */
        memcpy(cpu.mem + HELPER*16, ravager ? "DSCLOGR1" : "DSCLOGvf", 8);
        word(HELPER, 142, FAR_BLOCK); word(HELPER, 222, 0x700);
        if (ravager) { word(HELPER, 246, 0x400); word(HELPER, 1988, 0x400 + 520 + 64*152 + 3000); }
        else { word(HELPER, 140, 0x400); word(HELPER, 128, 0x400 + 2000 + 80*208); }
        assert(!shadow_table(g, HELPER).at);                               /* (its shadows are off) */
        word(HELPER, ravager ? 1960 : 220, 1);
        ShadowTable t = shadow_table(g, HELPER);
        assert(t.at == cpu.mem + FAR_BLOCK*16 + 0x400 + (ravager ? 520 : 2000));
        t.at[7] = 200;                                                     /* (another layout: something else stands there) */
        assert(!shadow_table(g, HELPER).at);
        t.at[7] = 0;

        figure(ravager, 1, 700, 500, 3, 0);
        figure(ravager, 2, 750, 500, 0, !ravager);  /* (its picture is in memory: Shattered Lands' helper casts it itself) */
        figure(ravager, 3, 1600, 500, 0, 0);        /* (far from the view) */
        figure(ravager, 4, 620, 500, 0, 0);         /* (just left of it: its shadow may reach in) */
        assert(lend_shadows(g, &t, 660, 400, NULL) == (ravager ? 2 : 1) && lent(t, 1, 3) < 0);
        keep(t, ravager, 5, 1, 3, 9);               /* (the pass draws them, and the helper keeps what it has seen) */
        keep(t, ravager, 6, 4, 0, 9);
        learn_shadows(&t);
        assert(found_shadows() == 1);
        for (int i = 0; i < t.slots; i++) keep(t, ravager, i, 9, i, 5);    /* (the next pass's copy: the game's own table) */
        learn_shadows(&t);
        assert(lend_shadows(g, &t, 660, 400, NULL) == (ravager ? 1 : 0));
        assert(lent(t, 1, 3) >= 0 && lent(t, 4, 0) >= 0 && lent(t, 9, 0) < 0);

        figure(ravager, 1, 700, 500, 6, 0);         /* (a step on: the nearest one known, till that one is) */
        shadows.count = shadows.next = 0;
        keep(t, ravager, 0, 1, 3, 9); keep(t, ravager, 1, 1, 7, 9); keep(t, ravager, 2, 1, 12, 9);
        learn_shadows(&t);
        figure(ravager, 2, 1600, 500, 0, 0);
        assert(lend_shadows(g, &t, 660, 400, NULL) == 1 && lent(t, 1, 7) >= 0 && lent(t, 1, 3) < 0);
        for (int i = 0; i < SHADOW_TRIES; i++) {    /* (never found: asked for a few times, no more) */
            assert(lend_shadows(g, &t, 660, 400, NULL) == 1 && !found_shadows());
        }
        assert(!lend_shadows(g, &t, 660, 400, NULL) && lent(t, 1, 7) >= 0);
        keep(t, ravager, 9, 1, 6, 9);               /* (and if it is seen after all, it is taken) */
        learn_shadows(&t);
        assert(!lend_shadows(g, &t, 660, 400, NULL) && lent(t, 1, 6) >= 0 && lent(t, 1, 7) < 0);

        figure(ravager, 1, 700, 500, 27, 0);        /* (one of its size, not the nearest by number: that shows it from another side) */
        shadows.count = shadows.next = 0;
        for (int i = 0; i < t.slots; i++) t.at[i*t.size + 7] = 0;
        keep(t, ravager, 0, 1, 2, 9); keep(t, ravager, 1, 1, 20, 9);
        t.at[5] = 30; t.at[6] = 38; t.at[t.size + 5] = 24; t.at[t.size + 6] = 47;
        learn_shadows(&t);
        assert(lend_shadows(g, &t, 660, 400, NULL) == 1 && lent(t, 1, 2) >= 0 && lent(t, 1, 20) < 0);
        assert(shadows.slot[figure_outline(1ull*27 << 32 | (ravager ? 7 | 1001u << 16 : 1001), 30, 40)][4] == 2);

        for (int i = 0; i < 3*SHADOWS_KNOWN; i++) { keep(t, ravager, i % t.slots, 100 + i/200, i % 200, 5); if (i % t.slots == t.slots-1) learn_shadows(&t); }
        assert(shadows.count == SHADOWS_KNOWN && known_shadow(ravager ? 7 | 1001u << 16 | 6ull << 32 : 1001 | 6ull << 32) < 0);
        for (unsigned n = 10; n < 120; n++) figure(ravager, n, 700, 500, 0, 0);     /* (a crowd larger than the table) */
        shadows.count = shadows.next = 0;
        for (unsigned n = 10; n < 120; n++) { keep(t, ravager, 0, n, 0, 5); learn_shadows(&t); }
        lend_shadows(g, &t, 660, 400, NULL);
        for (int i = 0; i < t.slots; i++) assert(t.at[i*t.size + 7]);
        assert(shadow_table(g, HELPER).at == t.at);
    }
    /* Wake's largest creatures are planar pictures, which its helper reads no shadow from: only what was kept. */
    figure(1, 1, 700, 500, 2, 1);
    unsigned slot = 0xCA8 + 2*16, cache = DS - 0x53E;
    word(cache, slot+10, 0); word(cache, slot+12, 0x2000);
    word(0x2000, 6 + 4*2, 0x100); byte(0x2000, 0x104, 3);
    assert(shadow_from_picture((Things){&cpu, DS, 1}, cache, slot, 2));
    byte(0x2000, 0x104, 0xFF);
    assert(!shadow_from_picture((Things){&cpu, DS, 1}, cache, slot, 2));
    puts("wide shadow tests passed");
    return 0;
}
