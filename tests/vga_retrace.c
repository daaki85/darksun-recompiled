/* The vertical retrace (vga.c, port 3DAh): a game that waits for one sees each, also one that passed while the program did
 * work of its own between two reads. A bag stands shut for 15 retraces before it opens (both games): 0.2 s, not 0.6. */
#include <assert.h>
#include <stdio.h>
#include "runtime.h"
#include "wide.h"
#include "paints.h"
#include "shines.h"

CPU *g_cpu;
uint32_t *ds_code_base;
int wide_world_terrain;
uint8_t *bios_text_mem(CPU *cpu) { (void)cpu; return NULL; }
void dispatch_backtrace(void) {}
static uint64_t now = 1000000;
uint64_t host_us(void) { return now; }
void panel_overlay(uint32_t *rgba, int w, int h, const uint32_t *pal) { (void)rgba; (void)w; (void)h; (void)pal; }
void wide_texts_overlay(uint32_t *rgba, int w, int h, const uint32_t *pal) { (void)rgba; (void)w; (void)h; (void)pal; }
uint32_t see_through_dot(CPU *cpu, int x, int y, int again) { (void)cpu; (void)x; (void)y; (void)again; return 0; }
DotMark shine_mark(unsigned kind) { (void)kind; return 0; }
void trace(const char *fmt, ...) { (void)fmt; }
int wide_enabled(void) { return 1; }
int wide_present(uint32_t *rgba) { (void)rgba; return 0; }
void wide_pointer_painted(unsigned a, unsigned p, uint8_t n, uint16_t i) { (void)a; (void)p; (void)n; (void)i; }
int wide_pointer_pixel(unsigned a, unsigned p, uint8_t c) { (void)a; (void)p; (void)c; return 0; }
void wide_pointer_tag(int on) { (void)on; }

/* The program's own work: every BETWEEN reads of the port, for AWAY us. */
enum { READS = 2000 };
static unsigned away, reads;
static uint8_t look(void)
{
    uint8_t v = vga_port_in(0x3DA);
    now++;
    if (++reads % READS == 0) { uint64_t from = now; now += away; vga_was_away(from, now); }
    return v & 8;
}

/* The games' wait (1980:2A74): out of this retrace, then to the start of the next. */
static uint64_t wait_for(int n)
{
    uint64_t from = now;
    while (n--) { while (look()) {} while (!look()) {} }
    return now - from;
}

int main(void)
{
    away = 0;
    uint64_t t = wait_for(15);
    assert(t > 14*14286 && t <= 15*14286 + 2);
    /* work longer than a retrace, as the wide view's: still a retrace for each wait, several passed at once too */
    for (away = 1000; away <= 60000; away += 500) {
        t = wait_for(15);
        if (t + away <= 14*14286 || t > 15*14286 + 2 + away) { printf("15 retraces took %u us with %u us of work between reads\n", (unsigned)t, away); return 1; }
    }
    /* a game that was drawing, not reading the port: the retrace that passed meanwhile is not shown late */
    now = 14286ull*1000 + 5000;
    vga_port_in(0x3DA);
    now += 5000;                                /* (the game draws) */
    uint64_t from = now;
    now += 6000;                                /* (the program's work, over a retrace) */
    vga_was_away(from, now);
    assert(now % 14286 < 12886 && !look());
    /* and one that passed is shown once, at the next read */
    now = 14286ull*2000 + 5000;
    assert(!(vga_port_in(0x3DA) & 8));
    from = now; now += 12000;
    vga_was_away(from, now);
    assert(vga_port_in(0x3DA) & 8);
    assert(!(vga_port_in(0x3DA) & 8));
    puts("retrace tests passed");
    return 0;
}
