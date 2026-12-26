/* A helper routine that pops its way back and jumps to it (DSCLOG2's PP_DRAW), after a call into the game has left CS:IP
 * elsewhere: runtime/dispatch.c gives the caller the way back in CS:IP and keeps it out of misses.txt. Any other address
 * no function covers leaves CS:IP alone. */
#include "../runtime/runtime.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

static const unsigned ranges[][2] = {{0xB0100, 0xB0200}};       /* one lifted function of the helper's */
static const GameDesc game = { .tsr_cs = 0xB000, .tsr_code = 0xB000, .ranges = ranges, .nranges = 1 };
const GameDesc *g_game = &game;
static uint8_t memory[0x110000];
static CPU cpu = { .mem = memory };
CPU *g_cpu = &cpu;
int wide_drawing, g_in_int;
static uint32_t code_base[DS_CODE_N];
uint32_t *ds_code_base = code_base;
unsigned code_key(unsigned seg, unsigned off) { return seg * 16 + off; }
int ail_driver_call(CPU *c, unsigned seg, unsigned off) { return 0; }
int gus_call(CPU *c, unsigned seg, unsigned off) { return 0; }
int recomp_mem_read8(CPU *c, uint32_t addr, uint8_t *out) { return 0; }
int recomp_mem_write8(CPU *c, uint32_t addr, uint8_t val) { return 0; }
void trace(const char *fmt, ...) {}
void fatal(const char *fmt, ...) { abort(); }
/* what dispatch.c calls elsewhere, and these cases never reach */
void bios_service(CPU *c, int vec) { abort(); }
void run_guest_interrupt(CPU *c, int vec) { abort(); }
void irq_if_on(CPU *c) { abort(); }
void xms_service(CPU *c) { abort(); }
void recomp_tick_timed(void) { abort(); }
void wide_interrupt(CPU *c, int vec) { abort(); }
void wide_abort(const char *why) { abort(); }

static int fails;
static void check(const char *what, unsigned off, int back)
{
    cpu.cs = 0x1234; cpu.ip = 0x5678;                           /* (left by the call into the game) */
    int ran = recomp_dispatch(&cpu, 0xB000, off);
    int is_back = cpu.cs == 0xB000 && cpu.ip == off;
    if (ran || is_back != back || (!back && (cpu.cs != 0x1234 || cpu.ip != 0x5678))) {
        printf("dispatch_back: %s: ran %d, CS:IP %04X:%04X\n", what, ran, cpu.cs, cpu.ip); fails++;
    }
}

int main(void)
{
    memory[0xB0150 - 3] = 0xE8;                                 /* a near CALL ends at 0150h */
    memory[0xB0250 - 3] = 0xE8;
    check("the code after a near CALL", 0x150, 1);
    check("code after no CALL", 0x160, 0);
    check("a CALL outside every lifted function", 0x250, 0);
    return fails != 0;
}
