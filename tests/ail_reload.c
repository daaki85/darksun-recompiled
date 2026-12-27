/* aildrv.c: a call into a sound driver the game loaded is the driver's whose first SIG_LEN bytes are at its segment.
 * A segment where one driver was, reused for another (the heap block freed and given again), runs the new driver's
 * routine: it ran the first one's at the same offset, from a cache of segments. A driver that changes data of its
 * own in those bytes stays the driver it was. Both games' drivers go through ail_driver_call (dispatch.c). */
#include "runtime.h"
#include <assert.h>
#include <string.h>

const GameDesc *g_game;
static uint32_t code_base[DS_CODE_N];
uint32_t *ds_code_base = code_base;
void trace(const char *fmt, ...) { (void)fmt; }
static uint64_t clock_us = 1000000;
uint64_t host_us(void) { return clock_us; }
int recomp_mem_read8(CPU *cpu, uint32_t a, uint8_t *v) { (void)cpu; (void)a; (void)v; return 0; }
int recomp_mem_write8(CPU *cpu, uint32_t a, uint8_t v) { (void)cpu; (void)a; (void)v; return 0; }
int ail_driver_call(CPU *, unsigned, unsigned);

static uint32_t crc(const uint8_t *p, size_t n)             /* CRC-32 (IEEE), tools/lift_drivers.py's */
{
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) { c ^= p[i]; for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1))); }
    return ~c;
}
static void first(CPU *cpu) { cpu->ax = 8; cpu->sp += 4; }
static void second(CPU *cpu) { cpu->ax = 11; cpu->sp += 4; }
static int services;
static void service(CPU *cpu) { services++; cpu->sp += 4; }

int main(void)
{
    static uint8_t mem[MEM_SIZE];
    CPU cpu = { .mem = mem, .ss = 0x1200, .sp = 0x8000 };
    DrvEntry one[] = { { 0x120, first }, { 0 } }, two[] = { { 0x120, second }, { 0x140, service }, { 0 } };
    memset(mem + 0x40000, 1, SIG_LEN); memset(mem + 0x50000, 2, SIG_LEN);
    int n = 2;
    DrvImage drivers[] = { { 8, crc(mem + 0x40000, SIG_LEN), 1024, one }, { 11, crc(mem + 0x50000, SIG_LEN), 1024, two } };
    for (int game = 1; game <= 2; game++) {
        static GameDesc desc;
        desc = (GameDesc){ .tag = game == 1 ? "ds1" : "ds2", .drivers = drivers, .ndrivers = &n };
        g_game = &desc;
        memset(mem + 0x40000, 1, SIG_LEN);
        assert(ail_driver_call(&cpu, 0x4000, 0x120) && cpu.ax == 8);
        assert(ail_driver_call(&cpu, 0x5000, 0x120) && cpu.ax == 11);
        mem[0x40000 + 100] = 0x5A;                           /* (the driver's own data changed: still driver 8) */
        assert(ail_driver_call(&cpu, 0x4000, 0x120) && cpu.ax == 8);
        memcpy(mem + 0x40000, mem + 0x50000, SIG_LEN);       /* driver 11 loaded where 8 was */
        assert(ail_driver_call(&cpu, 0x4000, 0x120));
        if (cpu.ax != 11) { fprintf(stderr, "%s: a driver loaded where another was ran the other's routine (%u)\n", desc.tag, cpu.ax); return 1; }
    }
    /* the music driver's service routine (function 67h of its table), as the game's timer calls it, called for the timer */
    static const uint8_t table[] = { 0x02, 0, 0x64, 0, 0x20, 0x01, 0x67, 0, 0x40, 0x01, 0xFF, 0xFF };
    memcpy(mem + 0x50000, table, sizeof table);
    drivers[1].crc = crc(mem + 0x50000, SIG_LEN);
    memset(mem + 0x40000, 3, SIG_LEN);                       /* (the segments' drivers looked up again) */
    ail_driver_call(&cpu, 0x4000, 0x120);
    assert(!ail_music_plays());
    assert(ail_driver_call(&cpu, 0x5000, 0x120) && !ail_music_plays());
    assert(ail_driver_call(&cpu, 0x5000, 0x140) && services == 1 && ail_music_plays());
    uint16_t sp = cpu.sp;
    ail_serve_music(&cpu);
    assert(services == 2 && cpu.sp == sp);
    clock_us += 1000000;                                     /* (a second with no service: the game has stopped it) */
    assert(!ail_music_plays());
    puts("sound driver reload tests passed");
    return 0;
}
