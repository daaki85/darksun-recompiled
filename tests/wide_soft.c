/* Shade, dust and see-through figures in full color (runtime/wide_soft.h), and how the passes tell the helper's drawing of them from other
 * drawing (runtime/vga.c). */
#include "../runtime/vga.c"
#include <assert.h>
#include <stdio.h>

int wide_pointer_pixel(unsigned a, unsigned plane, uint8_t colour) { (void)a; (void)plane; (void)colour; return 0; }
void wide_pointer_tag(int on) { (void)on; }
void trace(const char *fmt, ...) { (void)fmt; }
static uint32_t bases[DS_CODE_N];
uint32_t *ds_code_base = bases;
void dispatch_backtrace(void) {}
static int asked, dot_x, dot_y;
unsigned see_through_dot(CPU *cpu, int x, int y, int again) { (void)cpu; (void)again; asked++; dot_x = x; dot_y = y; return 77; }

enum { FAR_BLOCK = 0x3000, GHOSTS = 0x4000, OTHER = 0x5000, LIGHT = 0x500, DARK = 0x800, PAGE = 0xA400 };
static uint8_t memory[MEM_SIZE];
static CPU cpu = {.mem = memory};
static uint32_t row[SOFT_COLORS];
static int part(uint32_t color, int k) { return (int)(color >> (16 - 8*k) & 255); }

static void colors(void)
{
    row[10] = 0xFFC86432; row[20] = 0xFF204060; row[300] = 0xFF00FF00; row[SOFT_WHITE] = 0xFFFFFFFF;
    soft_steps(1);
    assert(soft_color(row, 10) == row[10]);
    uint32_t m = soft_shaded(0, 10), shade = soft_color(row, (m & 255) + (m & SOFT_ALL));
    assert((m & OWN_AREA) && (m & 255) == 10);
    for (int k = 0; k < 3; k++) assert(abs(part(shade, k) - part(row[10], k)*74/100) <= 1);
    /* Shattered Lands' own shade is warm */
    soft_steps(0);
    shade = soft_color(row, (m & 255) + (m & SOFT_ALL));
    assert(abs(part(shade, 0) - 166) <= 1 && abs(part(shade, 1) - 69) <= 1 && abs(part(shade, 2) - 36) <= 1);
    /* dust goes toward white, further the more of it there is, and has an end */
    int last = part(row[10], 2);
    for (int i = 1; i <= 5; i++) {
        uint32_t d = soft_dusted(0, 10, (unsigned)i);
        int now = part(soft_color(row, (d & 255) + (d & SOFT_ALL)), 2);
        assert(now >= last && now < 255 && (i > 3 || now > last));
        last = now;
    }
    /* a figure half over a shaded dot: half of each; its own colors too; the number under it stays the first one's */
    uint32_t g = soft_ghosted(m, 99, 300), both = soft_color(row, (g & 255) + (g & SOFT_ALL));
    assert((g & 255) == 10 && part(both, 0) == part(shade, 0)/2 && abs(part(both, 1) - (part(shade, 1) + 255)/2) <= 1);
    g = soft_ghosted(g, 98, 20);
    assert((g >> GHOST_AT) == 20 && (g & 255) == 10);
    /* what stands there already stays: its own number, and that it is a figure */
    m = soft_shaded(OWN_FIGURE | OWN_NUMBER | 5, 42);
    assert((m & 255) == 5 && (m & OWN_NUMBER) && (m & OWN_FIGURE) && !(m & OWN_AREA));
}

static void floors(void)
{
    static uint32_t marks[64000];
    static uint8_t numbers[64000], takes[256];
    memset(numbers, 10, sizeof numbers);
    takes[10] = 1;
    assert(!soft_floor(marks, numbers, takes));
    /* a shadow's edge: whole inside, some of it a dot outside, none two dots away */
    for (int y = 50; y < 60; y++) for (int x = 100; x < 120; x++) marks[y*320 + x] = soft_shaded(0, 10);
    /* the view's own corner is no edge */
    for (int y = 0; y < 5; y++) for (int x = 0; x < 5; x++) marks[y*320 + x] = soft_shaded(0, 10);
    assert(soft_floor(marks, numbers, takes));
#define SHADE(x, y) (marks[(y)*320 + (x)] >> SHADE_AT & SHADE_MOST)
#define DUST(x, y) (marks[(y)*320 + (x)] >> DUST_AT & DUST_MOST)
    assert(SHADE(110, 55) == SHADE_ONE && SHADE(100, 55) > SHADE(99, 55) && SHADE(99, 55) && !marks[55*320 + 98]);
    assert(SHADE(0, 0) == SHADE_ONE && (marks[55*320 + 99] & 255) == 10);
    /* every other dot of a puff: one even cloud, on ground alone */
    memset(marks, 0, sizeof marks);
    for (int y = 40; y < 80; y++) for (int x = 40; x < 80; x++) if ((x + y) & 1) marks[y*320 + x] = soft_dusted(0, 10, 1);
    numbers[60*320 + 60] = 11;
    assert(soft_floor(marks, numbers, takes));
    for (int y = 50; y < 70; y++) for (int x = 50; x < 70; x++)
        assert(x == 60 && y == 60 ? !marks[y*320 + x] : DUST(x, y) == DUST_ONE/2);
    assert(DUST(39, 60) < DUST_ONE/2 && DUST(39, 60) && !marks[60*320 + 30]);
}

static void others(void)
{
    /* what differs from the game's page by a puff or a shadow alone, by day and through a night's table */
    static SoftPairs p;
    static uint8_t night[512];
    for (int i = 0; i < 256; i++) night[i] = (uint8_t)(i + 1), night[256 + i] = (uint8_t)(i + 100);
    soft_learn(&p, 10, 20); soft_learn(&p, 10, 20); soft_learn(&p, 20, 30); soft_learn(&p, 30, 40);
    assert(soft_only(&p, 0, 10, 20, NULL, 0) && soft_only(&p, 0, 10, 40, NULL, 0) && !soft_only(&p, 0, 10, 50, NULL, 0));
    assert(soft_only(&p, OWN_AREA | 10, 20, 10, NULL, 0) && !soft_only(&p, 0, 20, 10, NULL, 0));
    assert(soft_only(&p, 0, 10, 31, night, 2) && soft_only(&p, 0, 10, 130, night, 2) && !soft_only(&p, 0, 10, 30, night, 2));
    for (int i = 1; i <= 9; i++) soft_learn(&p, 10, (uint8_t)(100 + i));
    assert(!soft_only(&p, 0, 10, 20, NULL, 0) && soft_only(&p, 0, 10, 109, NULL, 0));
}

static uint32_t mark_at(int x, int y) { return own[x & 3][(PAGE - 0xA000)*16 + y*80 + (x >> 2)]; }
/* The helper's way: this plane alone, a read, a write at the same place. */
static void change(int x, int y, uint8_t to)
{
    uint32_t at = 0xA0000 + (PAGE - 0xA000)*16 + (unsigned)(y*80 + (x >> 2));
    uint8_t was;
    g_seq[2] = (uint8_t)(1 << (x & 3)); g_gc[4] = (uint8_t)(x & 3); g_gc[5] = 0x40;
    assert(recomp_mem_read8(&cpu, at, &was));
    recomp_mem_write8(&cpu, at, to);
}
static void plain(int x, int y, uint8_t to)
{
    g_seq[2] = (uint8_t)(1 << (x & 3)); g_gc[5] = 0x40;
    recomp_mem_write8(&cpu, 0xA0000 + (PAGE - 0xA000)*16 + (unsigned)(y*80 + (x >> 2)), to);
}

static void drawing(void)
{
    vga_init();
    g_seq[4] = 6;
    wide_vga_begin();
    wide_vga_soft(FAR_BLOCK, LIGHT, GHOSTS);
    uint8_t *far_block = cpu.mem + FAR_BLOCK*16;
    far_block[DARK + 10] = 20; far_block[LIGHT + 10] = 30; far_block[LIGHT + 30] = 40; far_block[LIGHT + 20] = 25;
    for (int x = 0; x < 16; x++) plain(x, 7, 10);
    assert(!mark_at(5, 7));
    /* a shadow (DS:BX its table) */
    cpu.es = PAGE; cpu.ds = FAR_BLOCK; cpu.bx = DARK; cpu.fs = OTHER; cpu.gs = OTHER;
    change(5, 7, 20);
    assert(mark_at(5, 7) == soft_shaded(0, 10));
    /* dust (FS the far block, BP the dot), over ground and over the shadow, and in a puff's core */
    cpu.ds = OTHER; cpu.fs = FAR_BLOCK;
    cpu.bp = 7*80 + 1; change(6, 7, 30); assert(mark_at(6, 7) == soft_dusted(0, 10, 1));
    change(5, 7, 25); assert(mark_at(5, 7) == soft_dusted(soft_shaded(0, 10), 20, 1));
    change(7, 7, 40); assert(mark_at(7, 7) == soft_dusted(0, 10, 2));
    /* a ring through the same table, its place elsewhere: as drawn */
    cpu.bp = 0; change(8, 7, 30); assert(!mark_at(8, 7));
    /* a see-through figure's dot, which it looks for at the dot's place */
    cpu.fs = GHOSTS; cpu.bx = 0x0300 + 10;
    change(9, 7, 55);
    assert(asked == 1 && dot_x == 9 && dot_y == 7 && mark_at(9, 7) == soft_ghosted(0, 10, 77));
    /* ... and all of it gone where something is drawn over it; a write to all the planes is none of these */
    plain(9, 7, 60); assert(!mark_at(9, 7));
    cpu.ds = FAR_BLOCK; cpu.bx = DARK; plain(10, 7, 10); change(10, 7, 21); assert(!mark_at(10, 7));
    /* with no helper's block, nothing */
    wide_vga_soft(0, 0, 0);
    change(11, 7, 20); assert(!mark_at(11, 7));
    wide_vga_end();
    /* the game's own page has none */
    wide_vga_soft(FAR_BLOCK, LIGHT, GHOSTS);
    memset(own, 0, sizeof own);
    plain(5, 7, 10); change(5, 7, 20); assert(!mark_at(5, 7));
}

int main(void)
{
    colors(); floors(); others(); drawing();
    puts("wide_soft: ok");
    return 0;
}
