/* sound_place.c's rules: an effect is heard from its side of the picture shown, quieter further off, and rings under the
 * ground alone; what has no place, and both switches off, sound to the last bit as before. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sound_place.h"

static uint64_t pc_us = 5000000;
uint64_t host_us(void) { return pc_us; }
static uint8_t memory[1 << 20];
static CPU cpu;
static uint32_t code_base[DS_CODE_N];
uint32_t *ds_code_base = code_base;
int recomp_mem_read8(CPU *c, uint32_t at, uint8_t *v) { (void)c; (void)at; (void)v; return 0; }
int recomp_mem_write8(CPU *c, uint32_t at, uint8_t v) { (void)c; (void)at; (void)v; return 0; }
static const GameDesc sl = {.tag = "ds1o"}, wake = {.tag = "ds2o"};
const GameDesc *g_game = &sl;
static int failed;
#define CHECK(x) do { if (!(x)) { printf("sound_place.c:%d: %s\n", __LINE__, #x); failed = 1; } } while (0)

enum { DATA = 0x4000, FRAME = 0xF000 };
static void word(unsigned at, int v) { mem_write16(&cpu, DATA, (uint16_t)at, (uint16_t)v); }

/* A hiss for FRAMES: how loud each ear gets it (a mean square's root), and whether every frame went through as it came. */
static double left, right;
static int same;
static uint32_t seed = 1;
static void play(int frames, int loud)
{
    double l2 = 0, r2 = 0;
    same = 1;
    for (int i = 0; i < frames; i++) {
        int l, r;
        seed = seed * 1103515245 + 12345;
        int v = loud ? (int)(seed >> 16) % (2 * loud + 1) - loud : 0;
        sound_place_mix(v, v, &l, &r);
        same &= l == v && r == v;
        l2 += (double)l * l; r2 += (double)r * r;
    }
    left = sqrt(l2 / frames); right = sqrt(r2 / frames);
}

/* Figure 3 of region REGION stands at x, y and a sound of it begins. */
static void figure_at(int region, int x, int y)
{
    int ds2 = g_game == &wake, record = ds2 ? 0x67BB + 3 * 0x25 + 0xA : 0x6695 + 3 * 0x20 + 8;
    word(ds2 ? 0x140C : 0x117C, region);
    word(record, x); word(record + 2, y); word(FRAME + 6, 3);
    sound_place_event(&cpu, SOUND_FIGURE);
    sound_place_event(&cpu, SOUND_ASKED);
    sound_place_start();
}

static void hush(void) { play(4 * 49716, 0); }      /* (till no ring is left) */

int main(void)
{
    cpu.mem = memory; cpu.ss = DATA; cpu.bp = FRAME; cpu.sp = FRAME - 16;
    for (int game = 0; game < 2; game++) {
        g_game = game ? &wake : &sl;
        int sky = game ? 0x32 : 0x29, cave = game ? 0x3E : 0x1B;
        sound_place_picture(1000, 800, 480);

        figure_at(sky, 1000, 800); play(4972, 8000);                    /* in the middle: as it was */
        double middle = left;
        CHECK(fabs(left - right) < 2 && fabs(left - 8000 / sqrt(3)) < 100);
        figure_at(sky, 1200, 800); play(4972, 8000);                    /* to the right, and then as far to the left */
        double near = left, far = right;
        CHECK(right > 2 * left && left > 0);
        figure_at(sky, 800, 800); play(4972, 8000);
        CHECK(fabs(left / far - 1) < .05 && fabs(right / near - 1) < .05);
        figure_at(sky, 1000, 1100); play(4972, 8000);                   /* below the picture: quieter, in the middle */
        CHECK(fabs(left - right) < 2 && left < .8 * middle && left > .4 * middle);
        sound_place_picture(1400, 800, 480);                            /* the map scrolls under a sound: it goes to the other side */
        figure_at(sky, 1300, 800); play(4972, 8000);
        CHECK(left > 1.3 * right);
        sound_place_picture(1200, 800, 480); play(4972, 8000); play(4972, 8000);
        CHECK(right > 1.3 * left);

        sound_place_picture(0, 0, 0);                                   /* the 4:3 picture: the game's camera's */
        word(game ? 0x1408 : 0x1178, 900); word(game ? 0x140A : 0x117A, 700);
        figure_at(sky, 1060, 800); play(4972, 8000);
        CHECK(fabs(left - right) < 2);
        figure_at(sky, 1200, 800); play(4972, 8000);
        CHECK(right > 2 * left);
        sound_place_picture(1000, 800, 480);

        figure_at(sky, 1200, 800);                                      /* no place: a menu's; speech long after a sound was asked for */
        sound_place_event(&cpu, SOUND_ASKED); sound_place_start(); play(4972, 8000);
        CHECK(same);
        sound_place_event(&cpu, SOUND_SCRIPT); sound_place_event(&cpu, SOUND_ASKED); sound_place_start(); play(4972, 8000);
        CHECK(same);
        figure_at(sky, 1200, 800); sound_place_event(&cpu, SOUND_FIGURE); sound_place_event(&cpu, SOUND_ASKED);
        pc_us += 2000000; sound_place_start(); play(4972, 8000);
        CHECK(same);
        sound_place_start(); play(4972, 8000);                          /* (and a clip nobody asked the routine for) */
        CHECK(same);

        figure_at(sky, 1000, 800); play(4972, 8000); play(4972, 0);     /* the sky: nothing after the sound */
        CHECK(left == 0 && right == 0);
        figure_at(cave, 1000, 800); play(24858, 8000);                  /* a cave: as loud, and a ring after it that dies away */
        CHECK(left > .8 * middle && left < 1.2 * middle);
        play(4972, 0);
        CHECK(left > .01 * middle && right > .01 * middle && left < .5 * middle);
        hush(); play(4972, 0);
        CHECK(same && left == 0 && right == 0);
        word(game ? 0x140C : 0x117C, cave);                             /* a script's sound rings there too, from the middle */
        sound_place_event(&cpu, SOUND_SCRIPT); sound_place_event(&cpu, SOUND_ASKED); sound_place_start(); play(4972, 8000); play(4972, 0);
        CHECK(left > .01 * middle && fabs(left / right - 1) < .5);
        hush();

        g_sound_stereo = 0;                                             /* each switch alone, and both */
        figure_at(cave, 1200, 800); play(24858, 8000);
        CHECK(!same && left > .8 * right && left < 1.25 * right);
        hush();
        figure_at(sky, 1200, 800); play(4972, 8000);
        CHECK(same);
        g_sound_echo = 0;
        figure_at(cave, 1200, 800); play(4972, 8000);
        CHECK(same);
        g_sound_stereo = 1;
        figure_at(cave, 1200, 800); play(4972, 8000); CHECK(right > 2 * left);
        play(4972, 0); CHECK(left == 0 && right == 0);
        g_sound_echo = 1;

        figure_at(sky, 1000, 800); play(4972, 32767);                   /* (the loudest there is stays within its bounds) */
        CHECK(left < 32768 && right < 32768);
    }
    CHECK(sound_underground(1, 1, 100, 100) && !sound_underground(1, 1, 600, 100));     /* the forest's caves, and the forest */
    CHECK(!sound_underground(0, 0x29, 0, 0) && !sound_underground(1, 0x1B, 0, 0));
    if (!failed) printf("sound_place tests passed\n");
    return failed;
}
