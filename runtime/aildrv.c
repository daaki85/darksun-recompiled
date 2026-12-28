/*
 * aildrv.c - calls into a Miles AIL 2 driver (.ADV) the game loaded.
 *
 * Dark Sun's sound library loads its drivers from RESOURCE.GFF into heap
 * memory and calls their functions by far call, so they are code no build
 * step saw. A driver image starts with the offset of its function table,
 * then "Copyright (C) 1991,1992 Miles Design, Inc."; the table pairs AIL
 * function numbers with offsets. A call that lands on one of those offsets
 * is answered here.
 *
 * For now the answer is a sound card that makes no sound: describe_driver
 * returns the driver's own description table (so the game reads what the file
 * says), detect_device succeeds (Dark Sun's sound library stops with "MIDI
 * Detect Fail" otherwise), and everything else does nothing and returns 0. Real sound is the
 * next step: either these drivers translated like the game, against emulated
 * hardware, or AIL 2.14's drivers in C (Exhume's runtime/port/sound, MIT).
 */
#include "guest_data.h"
#include "runtime.h"
#include <string.h>

uint16_t g_drv_seg[64];

/* Drivers that run as translated code. The digital ones would need a Sound
 * Blaster DSP and its DMA, which the runtime does not have yet; they keep the
 * silent answers below. */
static int lifted_ok(int id)
{
    switch (id) {
    case 3: case 13: case 18: case 20: return 0;   /* PAS, AdLib Gold, GUS, Aria digital: no such cards here (the GUS's music driver, ADV 17, runs: gus.c) */
    }
    return 1;
}

/* CRC-32 (IEEE), the same polynomial zlib's crc32 and tools/lift_drivers.py use */
static uint32_t crc32_of(const uint8_t *p, size_t n)
{
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) {
        c ^= p[i];
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1)));
    }
    return ~c;
}

static const DrvImage *driver_by_crc(uint32_t crc)
{
    const DrvImage *drivers = g_game->drivers;
    for (int i = 0; i < *g_game->ndrivers; i++) if (drivers[i].crc == crc) return &drivers[i];
    return NULL;
}

/* The driver loaded at BASE. A base seen before keeps its driver while its first bytes are still that driver's,
 * or are no known driver's (a driver may keep data of its own there and change it); when they are another
 * known driver's, that one has been loaded in the same heap block since, and it is the one called (the first
 * one's routine at the same offset ran instead). */
static const DrvImage *which_driver(CPU *cpu, uint32_t base)
{
    static uint32_t cache_base[8]; static const DrvImage *cache_img[8]; static int ncache;
    if (!guest_data(base, SIG_LEN)) return NULL;   /* (the game's memory, or upper memory: the far heap's blocks) */
    uint32_t crc = crc32_of(cpu->mem + base, SIG_LEN);
    for (int i = 0; i < ncache; i++) if (cache_base[i] == base) {
        if (cache_img[i]->crc != crc) {
            const DrvImage *now = driver_by_crc(crc);
            if (now) { cache_img[i] = now; trace("[ail] ADV %d is loaded at %04X:0000, where another was\n", now->id, base >> 4); }
        }
        return cache_img[i];
    }
    const DrvImage *d = driver_by_crc(crc);
    if (d) {
        if (ncache < 8) { cache_base[ncache] = base; cache_img[ncache++] = d; }
        trace("[ail] ADV %d is loaded at %04X:0000\n", d->id, base >> 4);
    }
    return d;
}

/* how often each driver function ran, for the report at exit */
static struct { int id; unsigned off; unsigned long n; } g_calls[128];
static int g_ncalls;

static void ail_count(int id, unsigned off)
{
    for (int i = 0; i < g_ncalls; i++)
        if (g_calls[i].id == id && g_calls[i].off == off) { g_calls[i].n++; return; }
    if (g_ncalls < 128) { g_calls[g_ncalls].id = id; g_calls[g_ncalls].off = off; g_calls[g_ncalls++].n = 1; }
}

void ail_report(void)
{
    for (int i = 0; i < g_ncalls; i++)
        fprintf(stderr, "[ail] ADV %d +%04X ran %lu times\n", g_calls[i].id, g_calls[i].off, g_calls[i].n);
}

#define AIL_SERVE_DRIVER 0x67

/* SEG's driver's function FN, its offset in the driver's own table, or 0 */
static unsigned driver_function(CPU *cpu, unsigned seg, unsigned fn)
{
    uint16_t table = mem_read16(cpu, (uint16_t)seg, 0);
    for (int i = 0; i < 64; i++) {
        uint16_t f = mem_read16(cpu, (uint16_t)seg, (uint16_t)(table + 4 * i));
        if (f == 0xFFFF) break;
        if (f == fn) return mem_read16(cpu, (uint16_t)seg, (uint16_t)(table + 4 * i + 2));
    }
    return 0;
}

/* The music driver the game's timer serves, noted as it does: its service routine, and when it last ran.
 * (Only the music drivers have one; the digital ones run from the card's interrupts.) */
static struct { unsigned seg, off; uint64_t at; } g_served;

static void note_service(CPU *cpu, unsigned seg, unsigned off)
{
    if (seg != g_served.seg || off != g_served.off) {
        if (off != driver_function(cpu, seg, AIL_SERVE_DRIVER)) return;
        g_served.seg = seg;
        g_served.off = off;
    }
    g_served.at = host_us();
}

int ail_music_plays(void) { return g_served.at && host_us() - g_served.at < 250000; }

static int run_lifted(CPU *cpu, unsigned seg, unsigned off)
{
    const DrvImage *d = which_driver(cpu, (uint32_t)seg << 4);
    if (!d || !lifted_ok(d->id)) return 0;
    for (const DrvEntry *e = d->fns; e->fn; e++)
        if (e->off == off) {
            g_drv_seg[d->id] = (uint16_t)seg;
            note_service(cpu, seg, off);
            uint16_t args[4];
            for (int k = 0; k < 4; k++) args[k] = mem_read16(cpu, cpu->ss, (uint16_t)(cpu->sp + 4 + 2 * k));
            e->fn(cpu);
            ail_count(d->id, off);
            static int logged;
            if (logged++ < 60)
                trace("[ail] ADV %d +%04X (%04X %04X %04X %04X) -> DX:AX %04X:%04X\n",
                      d->id, off, args[0], args[1], args[2], args[3], cpu->dx, cpu->ax);
            return 1;
        }
    trace("[ail] ADV %d has no function at %04X\n", d->id, off);
    return 0;
}

#define AIL_DESCRIBE_DRIVER 0x64
#define AIL_DETECT_DEVICE   0x65
#define AIL_TIMBRE_REQUEST  0x9B    /* next timbre the sequence needs; FFFF: none */

static int is_driver(CPU *cpu, uint32_t base)
{
    if (!guest_data(base, 0x40) || memcmp(cpu->mem + base + 2, "Copyright (C) 199", 17)) return 0;
    for (int i = 2; i < 0x40 - 12; i++)                  /* MinGW has no memmem */
        if (!memcmp(cpu->mem + base + i, "Miles Design", 12)) return 1;
    return 0;
}

/* 1 if (seg, off) is a function of a loaded AIL driver, which is then done */
int ail_driver_call(CPU *cpu, unsigned seg, unsigned off)
{
    uint32_t base = (uint32_t)seg << 4;
    if (run_lifted(cpu, seg, off)) return 1;
    if (!is_driver(cpu, base)) return 0;
    uint16_t table = mem_read16(cpu, (uint16_t)seg, 0);
    int fn = -1;
    for (int i = 0; i < 64; i++) {
        uint16_t f = mem_read16(cpu, (uint16_t)seg, (uint16_t)(table + 4 * i));
        uint16_t o = mem_read16(cpu, (uint16_t)seg, (uint16_t)(table + 4 * i + 2));
        if (f == 0xFFFF) break;
        if (o == off) { fn = f; break; }
    }
    if (fn < 0) return 0;
    cpu->ax = 0; cpu->dx = 0;
    if (fn == AIL_DESCRIBE_DRIVER) {
        /* mov dx,cs / mov cs:[name_seg],dx / mov ax,OFFSET ddt */
        const uint8_t *p = cpu->mem + base + off;
        for (int k = 0; k < 24; k++)
            if (p[k] == 0x8C && p[k + 1] == 0xCA && p[k + 2] == 0x2E && p[k + 3] == 0x89 && p[k + 7] == 0xB8) {
                mem_write16(cpu, (uint16_t)seg, (uint16_t)(p[k + 5] | p[k + 6] << 8), (uint16_t)seg);
                cpu->ax = (uint16_t)(p[k + 8] | p[k + 9] << 8);
                cpu->dx = (uint16_t)seg;
                break;
            }
    }
    if (fn == AIL_DETECT_DEVICE) cpu->ax = 1;
    if (fn == AIL_TIMBRE_REQUEST) cpu->ax = 0xFFFF;
    static int logged;
    if (logged++ < 40)
        trace("[ail] driver %04X function %02X -> %04X:%04X\n", seg, fn, cpu->dx, cpu->ax);
    cpu->sp += 4;                                       /* its retf */
    return 1;
}

/* The timer's call, made for it while the game is held (bios.c, page_hold) */
void ail_serve_music(CPU *cpu)
{
    push16(cpu, 0xFFFF);                                /* (a return to C: runtime/dispatch.c) */
    push16(cpu, 0xFFFF);
    run_lifted(cpu, g_served.seg, g_served.off);
}
