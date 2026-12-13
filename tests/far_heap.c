/* The far heap's upper-memory blocks (runtime/code_names.c's recomp_far_heap), which the translated
 * farmalloc, farfree and farrealloc ask first: "answered here" (1) means the translated routine
 * returns at once, so the answer must also take the caller's far return address off the stack, as
 * the routine's own retf would. That holds in a wide pass too (both games). */
#include "../runtime/wide.h"
#include <assert.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

static const GameDesc game = { .ncode_names = 1 };
const GameDesc *g_game = &game;
CPU *g_cpu;
int wide_drawing;
int recomp_mem_write8(CPU *cpu, uint32_t addr, uint8_t val) { (void)cpu; (void)addr; (void)val; return 0; }
int recomp_mem_read8(CPU *cpu, uint32_t addr, uint8_t *out) { (void)cpu; (void)addr; (void)out; return 0; }
int dos_umb_rest(uint16_t *start, uint16_t *paras) { *start = 0xD000; *paras = 0x1000; return 1; }
void trace(const char *fmt, ...) { (void)fmt; }
void fatal(const char *fmt, ...) { (void)fmt; abort(); }

static CPU cpu;
static void args(uint16_t a, uint16_t b, uint16_t c, uint16_t d)   /* a far call's frame: the return address, then the arguments */
{
    cpu.ss = 0x3000; cpu.sp = 0x800;
    mem_write16(&cpu, cpu.ss, cpu.sp + 4, a); mem_write16(&cpu, cpu.ss, cpu.sp + 6, b);
    mem_write16(&cpu, cpu.ss, cpu.sp + 8, c); mem_write16(&cpu, cpu.ss, cpu.sp + 10, d);
}

int main(void)
{
    cpu.mem = calloc(1, MEM_SIZE); assert(cpu.mem);

    args(0x2000, 0, 0, 0);                                  /* farmalloc(8192) */
    assert(recomp_far_heap(&cpu, 0) == 1 && cpu.sp == 0x804);
    uint16_t seg = cpu.dx;
    assert(seg >= 0xD000 && seg < 0xE000 && cpu.ax == 4);

    wide_drawing = 1;                                       /* in a pass: the block is kept, the call answered */
    args(4, seg, 0x1000, 0);                                /* farrealloc(p, 4096): it fits where it is */
    assert(recomp_far_heap(&cpu, 2) == 1 && cpu.dx == seg && cpu.ax == 4);
    assert(cpu.sp == 0x804);
    args(4, seg, 0, 0);                                     /* farfree(p) */
    assert(recomp_far_heap(&cpu, 1) == 1);
    assert(cpu.sp == 0x804);
    wide_drawing = 0;

    args(4, seg, 0, 0);                                     /* the real game still owns it, and frees it */
    assert(recomp_far_heap(&cpu, 1) == 1 && cpu.sp == 0x804);
    args(4, seg, 0, 0);                                     /* (no longer a block of the upper heap: Borland's to answer) */
    assert(recomp_far_heap(&cpu, 1) == 0 && cpu.sp == 0x800);
    puts("far heap tests passed");
    return 0;
}
