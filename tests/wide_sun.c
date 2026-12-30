/* Shadows that follow the clock (runtime/wide_sun.h) without a game: a made-up area with a wall, a roof, painted shade and a post, and
 * the Loader's file and hour made here too. */
#include "../runtime/wide_sun.h"
#include "../runtime/wide_soft.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static uint32_t code_base[DS_CODE_N];
uint32_t *ds_code_base = code_base;
int recomp_mem_read8(CPU *c, uint32_t at, uint8_t *v) { (void)c; (void)at; (void)v; return 0; }
int recomp_mem_write8(CPU *c, uint32_t at, uint8_t v) { (void)c; (void)at; (void)v; return 0; }

enum { AREA = 0x29, ROWS = 98, COLUMNS = 128, SAND = 10, SHADED = 11, POST = 40, WALL_X = 40, WALL_Y = 30, HEAD = 14+3+8, SKY = ROWS*COLUMNS/8 };
static uint8_t file[HEAD + SKY + 512 + 2 + 36], numbers[SUN_H][SUN_W], squares[ROWS*COLUMNS];
static void two(uint8_t *p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

static void write_file(size_t n)
{
    FILE *f = fopen("SUN.DAT", "wb");
    assert(f && fwrite(file, 1, n, f) == n && !fclose(f));
}

/* The Loader's record for MINUTE of the day, 0 none (sunshade.record). */
static SunNow at_minute(int minute)
{
    uint8_t record[SUN_SIZE] = "SUN1";
    unsigned sum = 0;
    two(record+4, (unsigned)minute);
    for (int i = 0; i < SUN_SIZE-1; i++) sum += record[i];
    record[SUN_SIZE-1] = (uint8_t)sum;
    SunNow now = sun_now(record);
    record[SUN_SIZE-1]++;
    assert(!sun_now(record).on);                                        /* (half written) */
    return now;
}
static SunNow at_hour(float hour) { return at_minute(1 + (int)(hour*60)); }

static SunMap *made(void)
{
    static float colors[256][3];
    for (int k = 0; k < 3; k++) { colors[SAND][k] = 200; colors[SHADED][k] = 100; }
    SunMap *m = sun_make("SUN.DAT", 0, AREA);
    if (!m) return NULL;
    uint8_t post[3*40];
    memset(post, 5, sizeof post);
    sun_kind(m, 7, POST, post, 3, 40, 0, 0);
    sun_kind(m, 8, POST+1, post, 3, 40, 0, 0);                          /* (a picture that casts none) */
    assert(m->of[7] && !m->of[8]);
    sun_ground(m, numbers[0], squares, colors);
    return m;
}

int main(void)
{
    for (unsigned i = 0; i < DS_CODE_N; i++) code_base[i] = (DS_CODE_LO + i) << 4;
    /* The hours: left in the morning, right in the afternoon, none at the change and in the dark of the night. */
    assert(!at_minute(0).on && !at_minute(24*60+1).on);
    assert(at_hour(8).lean < -.5f && fabsf(at_hour(12).lean) < .01f && at_hour(16).lean > .5f && fabsf(at_hour(8).lean + at_hour(16).lean) < .01f);
    assert(at_hour(12).strength == SHADE_ONE && !at_hour(12).moon && at_hour(12).on);
    assert(!at_hour(6).strength && !at_hour(18).strength);
    for (float h = 0; h <= 3; h += .5f) assert(at_hour(h).on && !at_hour(h).strength);
    assert(at_hour(21).moon && at_hour(21).strength && at_hour(21).strength < SHADE_ONE && at_hour(21).lean > 0);
    assert(at_hour(4.5f).moon && at_hour(4.5f).strength && at_hour(4.5f).lean < 0);
    for (int minute = 0; minute < 24*60; minute++) assert(fabsf(at_minute(1+minute).lean) <= SUN_MOST);

    /* The area: a wall of one square, its shade painted at its foot, and a roof to the far right. */
    memcpy(file, "SUNSHD1", 8);
    two(file+8, 1); two(file+12, 1);
    two(file+14, POST); file[16] = 1;
    two(file+17, AREA); two(file+21, HEAD);
    uint8_t *part = file+HEAD;
    for (int i = 0; i < ROWS*COLUMNS; i++) if (i%COLUMNS < 100) part[i/8] |= (uint8_t)(1 << i%8);
    part[SKY+SHADED] = SAND; part[SKY+256+SHADED] = 2;
    two(part+SKY+512, 1);
    uint8_t *foot = part+SKY+514;
    two(foot, WALL_Y*COLUMNS+WALL_X); foot[2] = 32; memset(foot+4, 0xFF, 32);
    squares[WALL_Y*COLUMNS+WALL_X] = 192;
    memset(numbers, SAND, sizeof numbers);
    int x = WALL_X*16, y = WALL_Y*16;
    for (int r = 0; r < 8; r++) numbers[y+18+r][x+18] = SHADED;         /* (painted shade, by the wall's foot) */
    numbers[900][900] = SHADED;                                         /* (the same color where no wall shades) */

    assert(!sun_make("NONE.DAT", 0, AREA));
    for (size_t n = 0; n < sizeof file; n = n*2 + 5) {
        remove("SUN.DAT"); write_file(n);
        SunMap *m = made();
        assert(!m || n >= sizeof file);
        sun_free(m);
    }
    remove("SUN.DAT"); write_file(sizeof file);
    assert(sun_make("./SUN.DAT", 0, AREA+1) == NULL);
    SunMap *m = made();
    assert(m && m->foots == 16);
    assert(m->lift[y+20][x+18] == SAND && !m->lift[900][900] && !m->lift[y+20][x+30]);
    /* (the game's page keeps the shade: its number there is the painted one, elsewhere the same) */
    assert(sun_painted(m, x+18, y+20, SAND) == m->ground[y+20][x+18] && m->ground[y+20][x+18] != SAND);
    assert(sun_painted(m, x+18, y+20, SAND+1) == SAND+1 && sun_painted(m, x+30, y+20, SAND) == SAND && sun_painted(m, -1, SUN_H, 7) == 7);
    assert(sun_sky(m, x+8, y+8) == SUN_TOP && sun_sky(m, x+20, y+8) == SUN_OPEN && !sun_sky(m, 101*16, 8) && !sun_sky(m, -1, 5) && !sun_sky(NULL, 5, 5));
    assert(fabsf(m->left[0] - soft_whole[0][0]) < .001f);               /* (too little painted shade to take its color) */

    /* The wall's shade by the hour, and a post's, which the game's list has at 800, 800. */
    CPU *cpu = calloc(1, sizeof *cpu);
    assert(cpu && (cpu->mem = calloc(1, MEM_SIZE)));
    Things g = {cpu, 0x6000, 0};
    uint8_t *data = cpu->mem + 0x60000, *entry = cpu->mem + 0x70000;
    two(data+0x6692, 0x7000); two(data+0x1F72, 1);
    two(entry, 800); two(entry+2, 760); two(entry+6, 0x10000-7);
    sun_cast(m, g, at_hour(16));
    assert(m->still[799+10][800+17] && !m->still[799+10][800-14]);
    two(entry+6, 9); two(data + SL_THINGS + 9*SL_THING_SIZE + 0x18, POST);      /* (the same as one of the game's things) */
    sun_cast(m, g, at_hour(16));
    assert(m->still[799+10][800+17]);
    entry[5] = 0x10;                                                    /* (hidden) */
    sun_cast(m, g, at_hour(16));
    assert(!m->still[799+10][800+17]);
    sun_cast(m, g, at_hour(8));
    assert(m->still[y+20][x-10] && !m->still[y+20][x+30]);
    sun_cast(m, g, at_hour(16));
    assert(m->still[y+20][x+24] && !m->still[y+20][x-6]);
    sun_cast(m, g, at_hour(12));
    assert(m->still[y+20][x+8] && !m->still[y+20][x-6] && !m->still[y+20][x+24] && !m->still[y+40][x+8]);

    /* The floor of a view: painted shade off, the hour's on, nothing under the roof. */
    static DotMark marks[200*320];
    static uint8_t view[200*320], figures[200*320];
    int left = x-100, top = y-50;
    for (int r = 0; r < 200; r++) memcpy(view+r*320, numbers[top+r]+left, 320);
    SunNow now = at_hour(8);
    sun_cast(m, g, now);
    marks[70*320+5] = OWN_AREA | SAND | (uint32_t)SHADE_ONE << SHADE_AT;        /* (the helper's own shade there) */
    figures[80*320+200] = 255;
    assert(sun_floor(m, marks, view, figures, now, left, top));
    assert((marks[70*320+118] & 255) == SAND && marks[70*320+118] & OWN_AREA && !(marks[70*320+118] & SOFT_SHADE));
    assert((marks[70*320+90] >> SHADE_AT & SHADE_MOST) == (unsigned)now.strength);
    assert(!(marks[70*320+5] & SOFT_SHADE) && (marks[80*320+200] >> SHADE_AT & SHADE_MOST) == (unsigned)now.strength);
    assert(!marks[55*320+108]);                                         /* (the wall's own top) */
    memset(marks, 0, sizeof marks); memset(figures, 255, sizeof figures);
    assert(!sun_floor(m, marks, view, figures, now, 101*16, 0));

    /* A figure's outline, at the edges of its view too. */
    uint8_t slot[8+3*2] = {0}, *out = calloc(200, 320);
    slot[5] = 10; slot[6] = 30; slot[7] = 2;
    slot[8] = 0; slot[9] = 2; slot[10] = 6; slot[11] = 20; slot[12] = 3; slot[13] = 4;
    assert(out);
    Cut *cut = cut_of_outline(slot);
    assert(cut);
    sun_figure(out, cut, 100, 80, 0, -1, 0, 0);
    assert(out[80*320+104] == 255 && out[78*320+104] == 255 && out[81*320+104] && out[90*320+84] && !out[90*320+104]);
    sun_figure(out, cut, 100, 80, 1, 1, 0, 0);
    assert(out[90*320+124]);
    for (int i = -60; i < 360; i += 7) sun_figure(out, cut, i, i, i & 1, 2, 0, 0);
    sun_free(m); sun_free(NULL);
    free(cut); free(out); free(cpu->mem); free(cpu);
    puts("the clock's shadows: ok");
    return 0;
}
