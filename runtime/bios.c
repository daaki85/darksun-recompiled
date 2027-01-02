/*
 * bios.c - the interrupt vector table, the BIOS services, the PIC and PIT,
 * port I/O, the mouse driver and the XMS driver.
 *
 * Every vector starts out pointing at F000:FE00+n, which dispatch.c answers
 * natively. When the game installs a handler of its own (INT 21h AH=25h, or
 * by writing the table), interrupts through that vector run the guest's code
 * instead, with a real FLAGS/CS/IP frame, and its `call far [old]` reaches
 * the native handler again. That is how a PC does it, and it keeps chaining
 * correct without knowing what the game hooks.
 */
#include "wide.h"
#include "wide_light.h"
#include "wide_sun.h"
#include "calendar.h"
#include "wide_creation.h"
#include "wide_view.h"
#include "fight_text.h"
#include "xms.h"
#include "ivt.h"
#include "sound_place.h"
#include "rtc.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

int g_recomp_tick_budget = 1000;

/* ---- interrupt vectors ---------------------------------------------------- */
static uint32_t ivt_get(CPU *cpu, int vec)
{
    return mem_read16(cpu, 0, (uint16_t)(vec * 4)) |
           ((uint32_t)mem_read16(cpu, 0, (uint16_t)(vec * 4 + 2)) << 16);
}

static int ivt_is_default(CPU *cpu, int vec)
{
    uint32_t v = ivt_get(cpu, vec);
    return (v >> 16) == IVT_STUB_SEG(vec) && (v & 0xFFFF) == IVT_STUB_OFF(vec);
}

static int g_in_irq;
static int g_int_vectors[16];   /* the vector of each guest handler running, outermost first */

/* Whether the guest is running the game itself: no hardware interrupt and
 * no guest handler in progress, but for the mod's helper's INT 21h that
 * started the game (its EXEC call stays open while the game runs). */
int bios_game_level(void)
{
    return !g_in_irq && (g_in_int == 0 || (g_in_int == 1 && g_int_vectors[0] == 0x21));
}

static volatile unsigned g_irq_pending;
/* A poll found an interrupt pending and the guest's interrupts off: it waits for the first tick or function
 * entry that finds them on (recomp_tick, recomp_enter), as the hardware delivers it at the sti or popf. Left to
 * the next poll it could wait for ever: a loop that polls a sound driver with interrupts off most of the time
 * passes the polls, 32 function entries or 2000 ticks apart, always at the same places (issue 388: the
 * narrator's next piece in Wake of the Ravager's opening was never asked for). */
int g_irq_held;
void irq_poll(CPU *cpu);
void wide_interrupt(CPU *cpu, int vec)
{
    if (vec == 0x21 && (cpu->ah == 0x3F || cpu->ah == 0x42)) {
        wide_dos_read(cpu);
        return;
    }
    if (vec == 0x21 && cpu->ah == 0x4A) {
        dos_service(cpu);
        return;
    }
    if (getenv("DS_WIDE_STATS"))
        fprintf(stderr, "[wide-service] int %02x ax=%04x cs:ip=%04x:%04x\n",
                vec, cpu->ax, cpu->cs, cpu->ip);
    wide_abort("BIOS interrupt");
}

void run_guest_interrupt(CPU *cpu, int vec)
{
    if (wide_drawing && ivt_is_default(cpu, vec)) {
        wide_interrupt(cpu, vec);
        return;
    }
    if (ivt_is_default(cpu, vec)) { bios_service(cpu, vec); return; }
    uint32_t v = ivt_get(cpu, vec);
    /* The frame carries CS:IP as the code keeps them: the mod's helper reads
     * the byte after the INT through it and moves it to send the game on
     * (tools/lift.py sets them before each such INT). The lifted iret pops
     * them back into cpu->cs:ip and returns to C. */
    push16(cpu, cpu->flags);
    push16(cpu, cpu->cs);
    push16(cpu, cpu->ip);
    cpu->flags &= ~(FLAG_IF | FLAG_TF);
    uint16_t sp = cpu->sp;
    static int watch = -2;                     /* DS_TRACE_INT=<vector hex>: registers around each one */
    if (watch == -2) { const char *w = getenv("DS_TRACE_INT"); watch = !w ? -1 : !strcmp(w, "all") ? -3 : (int)strtol(w, NULL, 16); }
    int watched = vec == watch || (watch == -3 && vec >= 0x60);   /* "all": every user vector (the mod's) */
    if (watched)
        fprintf(stderr, "[int %02X] in  cs:ip=%04X:%04X ds=%04X ss:sp=%04X:%04X ax=%04X bx=%04X [ds:9C]=%04X above=%04X:%04X\n", vec,
                cpu->cs, cpu->ip, cpu->ds, cpu->ss, cpu->sp, cpu->ax, cpu->bx, mem_read16(cpu, cpu->ds, 0x9C),
                mem_read16(cpu, cpu->ss, cpu->sp + 8), mem_read16(cpu, cpu->ss, cpu->sp + 6));   /* the far return address a handler standing in for a routine's start sees */
    if (g_in_int < 16) g_int_vectors[g_in_int] = vec;
    g_in_int++;
    helper_site_enter(cpu);
    int ok = recomp_dispatch(cpu, v >> 16, v & 0xFFFF);
    helper_site_leave(cpu);
    g_in_int--;
    /* A loop the game closes through an INT (the mod's scene-player check,
     * whose handler runs with interrupts off and spends the tick budget on
     * polls that find them off): deliver what is pending now that the iret
     * has them on again, or the timer never fires and the scene never moves. */
    irq_if_on(cpu);
    if (watched)
        fprintf(stderr, "[int %02X] out cs:ip=%04X:%04X ds=%04X ss:sp=%04X:%04X ax=%04X flags=%04X\n", vec,
                cpu->cs, cpu->ip, cpu->ds, cpu->ss, cpu->sp, cpu->ax, cpu->flags);
    if (!ok) {
        trace("[int] vector %02X -> %04X:%04X is not code\n", vec, v >> 16, v & 0xFFFF);
        cpu->sp = sp;
        cpu->sp += 4; cpu->flags = pop16(cpu);
    }
}
int g_in_int;

void int_handler(CPU *cpu, int vec)
{
    run_guest_interrupt(cpu, vec & 0xFF);
}

void dos_int21(CPU *cpu)  { int_handler(cpu, 0x21); }
void bios_int10(CPU *cpu) { int_handler(cpu, 0x10); }
void bios_int16(CPU *cpu) { int_handler(cpu, 0x16); }
void mouse_int33(CPU *cpu){ int_handler(cpu, 0x33); }

/* A hardware interrupt arrives between two instructions of whatever was
 * running: everything it changes it must put back, so make that so. */
static void hw_interrupt(CPU *cpu, int vec)
{
    CPU saved = *cpu;
    g_in_irq++;
    run_guest_interrupt(cpu, vec);
    g_in_irq--;
    uint8_t *mem = cpu->mem;
    *cpu = saved;
    cpu->mem = mem;
}

/* ---- PIC and PIT ------------------------------------------------------------ */
static uint8_t g_pic_mask, g_pic_mask2;
static unsigned g_pit_div = 65536;
static uint64_t g_pit_last;
static int g_pit_latch_hi, g_pit_wlo, g_pit_mode;
static uint16_t g_pit_latch;
static uint16_t g_pit_load;
static uint8_t g_port61;

static unsigned long g_ticks_delivered;
/* Timer periods gone by whose interrupt the guest has not had yet. Wake of the Ravager runs the timer at
 * 1000 Hz and the polls come about a millisecond apart, so two periods often pass between two of them: with
 * one interrupt for both, its clock ran some 4% slow. They are delivered one after the other instead, up to
 * PIT_CATCH_UP microseconds' worth, so that a longer stall is not made up for in a burst. The wide view's
 * passes are such stalls (no interrupt reaches the game in one): two or three views of a crowd take 20 to 40 ms,
 * twice that on a busy computer. At 20 ms' worth, two of Shattered Lands' 120 Hz periods, its clock lost the
 * rest of each: 91 to 95 ticks a second for 96 with the mod's figures moving in the slave pens (#413). */
enum { PIT_CATCH_UP = 100000 };
static unsigned g_pit_owed;
static unsigned long g_pit_lost;        /* periods past that, never delivered (DS_TRACE_IRQ) */

void irq_raise(int irq) { __atomic_fetch_or(&g_irq_pending, 1u << irq, __ATOMIC_SEQ_CST); }

void pit_write(uint16_t port, uint8_t val)
{
    if (port == 0x43) {
        if ((val >> 6) == 0) {
            if (((val >> 4) & 3) == 0) {           /* counter latch */
                uint64_t el = host_us() - g_pit_last;
                unsigned d = g_pit_div;
                uint64_t cnt = (el * 1193182ull / 1000000ull) % d;
                g_pit_latch = (uint16_t)(d - cnt);
                g_pit_latch_hi = 0;
            } else {
                g_pit_mode = (val >> 1) & 7;
                g_pit_wlo = 1;
            }
        }
        return;
    }
    if (port == 0x40) {
        if (g_pit_wlo) { g_pit_load = val; g_pit_wlo = 0; }
        else {
            g_pit_load |= (uint16_t)val << 8; g_pit_wlo = 1;
            g_pit_div = g_pit_load ? g_pit_load : 65536;
            g_pit_last = host_us();
            g_pit_owed = 0;
            trace("[pit] channel 0 divisor %u (%.1f Hz)\n", g_pit_div, 1193182.0 / g_pit_div);
        }
    }
}

uint8_t pit_read(uint16_t port)
{
    if (port != 0x40) return 0;
    uint8_t v = g_pit_latch_hi ? (uint8_t)(g_pit_latch >> 8) : (uint8_t)g_pit_latch;
    g_pit_latch_hi ^= 1;
    if (!g_pit_latch_hi) {                         /* next read pair re-latches */
        uint64_t el = host_us() - g_pit_last;
        g_pit_latch = (uint16_t)(g_pit_div - (el * 1193182ull / 1000000ull) % g_pit_div);
    }
    return v;
}

static void pit_update(void)
{
    uint64_t now = host_us();
    if (!g_pit_last) g_pit_last = now;
    uint64_t period = (uint64_t)g_pit_div * 1000000ull / 1193182ull;
    if (period == 0) period = 1;
    if (now - g_pit_last >= period) {
        uint64_t n = (now - g_pit_last) / period;
        g_pit_last += n * period;
        if (now - g_pit_last > 100000) g_pit_last = now;   /* do not catch up forever */
        uint64_t most = PIT_CATCH_UP / period;
        if (most < 1) most = 1;
        n += g_pit_owed;
        if (n > most) { g_pit_lost += (unsigned long)(n - most); n = most; }
        g_pit_owed = (unsigned)n;
        irq_raise(0);
    }
}

void mouse_poll(CPU *cpu);
void kbd_irq(CPU *cpu);

/* What is pending, delivered if interrupts are on: after an INT's iret (above), and after the
 * helper's code run from a lifted function's resume block (recomp_return), where a site's handler
 * irets straight back into the game's function without coming through the INT's return here. */
void irq_if_on(CPU *cpu)
{
    if (wide_drawing) return;
    if ((cpu->flags & FLAG_IF) && g_irq_pending && !g_in_irq) irq_poll(cpu);
}

/* The game still under one of the Loader's pages (calendar.c). Only what plays by itself goes on: the music's
 * driver is called as often as the game's timer would call it, and the Sound Blaster's interrupts are delivered,
 * so a sound that had begun plays to its end. The game's own timers get nothing: its clock, its fights and its
 * creatures are where they were. */
static void page_hold(CPU *cpu)
{
    static int held;
    int open = !g_in_irq && (cpu->flags & FLAG_IF);
    if (held || !calendar_hold(open)) return;
    held = 1;
    int music = open && ail_music_plays();
    uint64_t from = host_us(), due = from, strike = g_pit_last;
    unsigned owed = g_pit_owed, struck = g_irq_pending & 1;
    while (calendar_hold(open)) {
        host_sleep_us(1000);
        uint64_t now = host_us();
        if (now > due + PIT_CATCH_UP) due = now;         /* (the computer asleep: not made up for in a burst) */
        for (; music && due <= now; due += 1000000 / AIL_MUSIC_HZ) {
            CPU saved = *cpu;                            /* (as an interrupt's: interrupts off, all put back) */
            g_in_irq++;
            cpu->flags &= ~(FLAG_IF | FLAG_TF);
            ail_serve_music(cpu);
            g_in_irq--;
            *cpu = saved;
        }
        if (open && (g_irq_pending & 1u << SB_IRQ) && !(g_pic_mask & 1u << SB_IRQ)) {
            __atomic_fetch_and(&g_irq_pending, ~(1u << SB_IRQ), __ATOMIC_SEQ_CST);
            hw_interrupt(cpu, 0x08 + SB_IRQ);
        }
    }
    /* The timer as it was: no strike is owed for the time under the page. (The polls in the driver's code count them.) */
    g_pit_last = strike ? strike + (host_us() - from) : 0;
    g_pit_owed = owed;
    if (!struck) __atomic_fetch_and(&g_irq_pending, ~1u, __ATOMIC_SEQ_CST);
    held = 0;
}

void irq_poll(CPU *cpu)
{
    if (!wide_drawing) page_hold(cpu);
    pit_update();
    static unsigned polls, no_if, in_irq, had0; static uint64_t last;   /* DS_TRACE_IRQ: a line a second */
    static int dbg = -1; if (dbg < 0) dbg = getenv("DS_TRACE_IRQ") != NULL;
    if (dbg) {
        polls++; if (!(cpu->flags & FLAG_IF)) no_if++; if (g_in_irq) in_irq++; if (g_irq_pending & 1) had0++;
        uint64_t now = host_us();
        if (now - last > 1000000) { last = now; trace("[irq] polls %u, IF off %u, in irq %u, irq0 pending %u, mask %02X, delivered %lu, lost %lu, div %u\n",
                                                    polls, no_if, in_irq, had0, g_pic_mask, g_ticks_delivered, g_pit_lost, g_pit_div); polls = no_if = in_irq = had0 = 0; }
    }
    g_irq_held = !g_in_irq && !(cpu->flags & FLAG_IF) && (g_irq_pending & ~g_pic_mask) != 0;
    if (g_in_irq || !(cpu->flags & FLAG_IF)) {
        static int mdbg = -1; static uint64_t mlast; if (mdbg < 0) mdbg = getenv("DS_TRACE_MOUSE") != NULL;
        if (mdbg && host_us() - mlast > 1000000) { mlast = host_us(); fprintf(stderr, "[mouse] polls blocked: in_irq %d IF %d (cs:ip %04X:%04X)\n", g_in_irq, (cpu->flags & FLAG_IF) != 0, cpu->cs, cpu->ip); }
        return;
    }
    for (int irq = 0; irq < 8; irq++) {
        unsigned bit = 1u << irq;
        if (!(g_irq_pending & bit) || (g_pic_mask & bit)) continue;
        __atomic_fetch_and(&g_irq_pending, ~bit, __ATOMIC_SEQ_CST);
        if (irq == 0) {
            /* (those owed as it starts: a handler slower than the timer must not keep the game out) */
            for (unsigned n = g_pit_owed ? g_pit_owed : 1; n && !(g_pic_mask & 1); n--) {
                if (g_pit_owed) g_pit_owed--;
                g_ticks_delivered++;
                hw_interrupt(cpu, 0x08);
            }
            if (g_pit_owed) irq_raise(0);
            else __atomic_fetch_and(&g_irq_pending, ~1u, __ATOMIC_SEQ_CST);
        }
        else if (irq == 1) kbd_irq(cpu);
        else hw_interrupt(cpu, 0x08 + irq);
    }
    mouse_poll(cpu);
}

volatile int g_want_backtrace;
volatile unsigned g_game_pictures;

static void tick_poll(CPU *cpu);

void recomp_tick_timed(CPU *cpu)        /* from function entries: poll when a millisecond has passed */
{
    static uint64_t last;
    uint64_t now = host_us();
    if (now - last < 1000) return;
    last = now;
    tick_poll(cpu);
}

/* DS_PEEK=<lin>:<bytes>[,<lin>:<bytes>...] (hex): those guest bytes printed whenever they change
 * (checked once a second), to watch a flag from outside. */
static void peek_tick(CPU *cpu)
{
    static int on = -1; static uint64_t last; static unsigned at[8], len[8]; static int n; static uint8_t was[8][32];
    if (on < 0) {
        const char *e = getenv("DS_PEEK"); on = 0;
        if (e) { char buf[256]; strncpy(buf, e, sizeof buf - 1); buf[sizeof buf - 1] = 0;
            for (char *t = strtok(buf, ","); t && n < 8; t = strtok(NULL, ",")) {
                char *c = strchr(t, ':'); at[n] = (unsigned)strtoul(t, NULL, 16); len[n] = c ? (unsigned)strtoul(c + 1, NULL, 16) : 1;
                if (len[n] > 32) len[n] = 32; memset(was[n], 0xEE, 32); n++; }
            on = n > 0; }
    }
    if (!on || host_us() - last < 1000000) return;
    last = host_us();
    for (int i = 0; i < n; i++) {
        if (!memcmp(was[i], cpu->mem + at[i], len[i])) continue;
        memcpy(was[i], cpu->mem + at[i], len[i]);
        fprintf(stderr, "%8.3f [peek] %05X:", host_us() / 1e6, at[i]);
        for (unsigned k = 0; k < len[i]; k++) fprintf(stderr, " %02X", cpu->mem[at[i] + k]);
        fprintf(stderr, "\n");
    }
}

void recomp_tick(CPU *cpu)
{
    if (wide_drawing) { wide_pass_tick(cpu); return; }   /* (a pass: only its clock, wide.c) */
    static int waited;                                   /* ticks an interrupt has been held for, since the last poll */
    if (g_irq_held && !(cpu->flags & FLAG_IF) && ++waited < 2000) { g_recomp_tick_budget = 1; return; }
    waited = 0;
    uint64_t from = host_us();
    tick_poll(cpu);
    vga_was_away(from, host_us());
}

static void tick_poll(CPU *cpu)
{
    g_recomp_tick_budget = 2000;
    peek_tick(cpu);
    wide_sample_windows(cpu);
    /* (the creation board's pick buttons open the game's own windows here, on the game's thread
     * and outside an interrupt: wide_creation.c. Not in a guest handler either: a tick inside one of
     * the helper's INT sites (the free look's pass in the main loop, 2026-12-18) opened the window with
     * the INT's interrupts off, and no mouse or timer reached it; and so with interrupts off anywhere) */
    if (bios_game_level() && (cpu->flags & FLAG_IF)) wide_creation_tick(cpu);
    { static int dbg = -1; static unsigned n; static uint64_t last; if (dbg < 0) dbg = getenv("DS_TRACE_MOUSE") != NULL;
      if (dbg) { n++; if (host_us() - last > 1000000) { last = host_us(); fprintf(stderr, "[mouse] %u tick polls in the last second (cs:ip %04X:%04X in_irq %d IF %d)\n", n, cpu->cs, cpu->ip, g_in_irq, (cpu->flags & FLAG_IF) != 0); n = 0; } } }
    if (g_want_backtrace) {
        extern void dispatch_backtrace(void);
        g_want_backtrace = 0;
        trace("[tick] the game is in:\n");
        dispatch_backtrace();
    }
    irq_poll(cpu);
    if (g_irq_held) g_recomp_tick_budget = 1;            /* (from here on every tick looks) */
}

/* ---- keyboard ---------------------------------------------------------------- */
static uint8_t g_port60;
static int g_keyboard_irq;

void kbd_irq(CPU *cpu)
{
    g_port60 = host_scancode();
    g_keyboard_irq++;
    g_in_irq++;
    {
        CPU saved = *cpu;
        run_guest_interrupt(cpu, 0x09);
        uint8_t *mem = cpu->mem; *cpu = saved; cpu->mem = mem;
    }
    g_in_irq--;
    g_keyboard_irq--;
}

/* ---- ports ---------------------------------------------------------------------- */
int opl_port_in(uint16_t port, uint8_t *v);
int opl_port_out(uint16_t port, uint8_t v);
int sb_port_in(uint16_t port, uint8_t *v);
int audio_sb_out(uint16_t port, uint8_t v);
int mpu_port_in(uint16_t port, uint8_t *v);
int mpu_port_out(uint16_t port, uint8_t v);

/* A missile, a thrown weapon or a spell's bolt was drawn 4 pixels further on. The game's loop has no
 * timer (the PC's own speed was its pace), and here a whole flight fell between two pictures of the
 * window, so nothing was seen to fly. Each step now takes FLIGHT_STEP_US, DOSBox's pace at the mod's
 * speed: some 100 pixels in three pictures. The steps keep to a clock, so a long sleep of the system's
 * is made up in the next ones. */
#define FLIGHT_STEP_US 2000
static void flight_step(CPU *cpu)
{
    wide_flight_step(cpu);
    static uint64_t due;
    uint64_t now = host_us();
    if (now > due + 20 * FLIGHT_STEP_US) due = now;      /* (a new flight) */
    due += FLIGHT_STEP_US;
    if (due > now) host_sleep_us((unsigned)(due - now));
}

uint8_t port_in8(CPU *cpu, uint16_t port)
{
    if (port == PORT_RAVAGER_TILE) return ravager_tile(cpu) ? 0x71 : 0;
    if (port == PORT_RAVAGER_PLNR) return ravager_blit(cpu) ? 0x71 : 0;
    if (port == PORT_RAVAGER_OBJECT) return ravager_object(cpu) ? 0x71 : 0;
    if (port == PORT_WIDE_TEXT) return wide_far_thing(cpu) != 0;
    if (port == PORT_HOST_LABELS) return wide_drawing || fight_text_host();
    if (wide_drawing && port == PORT_HOST_PANEL) return 1;
    if (wide_drawing && port != 0x3C4 && port != 0x3C5 && port != 0x3CE && port != 0x3CF && port != 0x3C9) {
        if (getenv("DS_WIDE_STATS")) fprintf(stderr, "[wide-service] in %04x\n", port);
        wide_abort("input port");
    }
    (void)cpu;
    if (port >= 0x3B0 && port <= 0x3DF) return vga_port_in(port);
    { uint8_t v; if (panel_port_in(port, &v)) return v; if (opl_port_in(port, &v)) return v; if (sb_port_in(port, &v)) return v; if (mpu_port_in(port, &v)) return v; }
    switch (port) {
    case 0x20: return 0;
    case 0x21: return g_pic_mask;
    case 0xA1: return g_pic_mask2;
    case 0x40: return pit_read(port);
    case 0x60: return g_port60;
    case 0x61: return g_port61 ^= 0x10;          /* refresh toggle */
    case 0x64: return 0x14;
    case 0x201: return 0xFF;                      /* no joystick */
    case 0x71: return rtc_read();
    }
    { static int n; if (n++ < 40) trace("[port] in %03X: nothing there\n", port); }
    return 0xFF;                                  /* nothing there: no sound card */
}

void port_out8(CPU *cpu, uint16_t port, uint8_t val)
{
    if (port == PORT_WIDE_TEXT) { wide_text_event(cpu,val); return; }
    if (port == PORT_FLIGHT_STEP) { if (!wide_drawing) flight_step(cpu); return; }
    if (port == PORT_SOUND_FROM) { if (!wide_drawing) sound_place_event(cpu, val); return; }
    if (port == PORT_DAMAGE_BURST) { if (!wide_drawing) vga_burst(val); return; }
    if (port == PORT_PICTURE_STORE) { wide_store_scope(val); return; }
    if (port == PORT_RAVAGER_FRAME) { wide_frame_scope(val); return; }
    if (port == PORT_RAVAGER_OBJECT) { ravager_object_done(cpu); return; }
    if (wide_drawing && port == PORT_POINTER_TAG) return;
    /* (the sequence and graphics registers, and the palette's read position: a
     * pass may read the palette, never write it) */
    if (wide_drawing && port != 0x3C4 && port != 0x3C5 && port != 0x3CE && port != 0x3CF && port != 0x3C7) {
        if (getenv("DS_WIDE_STATS")) fprintf(stderr, "[wide-service] out %04x\n", port);
        wide_abort("output port");
    }
    (void)cpu;
    if (port >= 0x3B0 && port <= 0x3DF) { vga_port_out(port, val); return; }
    if (panel_port_out(port, val)) return;
    if (opl_port_out(port, val)) return;
    if (audio_sb_out(port, val)) return;
    if (mpu_port_out(port, val)) return;
    switch (port) {
    case 0x20: case 0xA0: return;                 /* EOI */
    case 0x21: g_pic_mask = val; return;
    case 0xA1: g_pic_mask2 = val; return;
    case 0x40: case 0x41: case 0x42: case 0x43: pit_write(port, val); return;
    case 0x61: g_port61 = val; return;
    case 0x70: rtc_select(val); return;
    case 0x71: return;                              /* the clock is the host's: not set */
    }
    { static int n; if (n++ < 40) trace("[port] out %03X %02X: nothing there\n", port, val); }
}

uint16_t port_in16(CPU *cpu, uint16_t port)
{
    return port_in8(cpu, port) | ((uint16_t)port_in8(cpu, (uint16_t)(port + 1)) << 8);
}

void port_out16(CPU *cpu, uint16_t port, uint16_t val)
{
    /* The lifted intro routine uses a word to distinguish its pointer
     * from the game's byte tags. No port writes reach the guest. */
    if (port == PORT_POINTER_TAG) {
        if (!wide_drawing && wide_enabled()) wide_cine_pointer(cpu, val);
        return;
    }
    port_out8(cpu, port, (uint8_t)val);
    port_out8(cpu, (uint16_t)(port + 1), (uint8_t)(val >> 8));
    if (port == 0x3D4 && (uint8_t)val == 0x0C) { g_game_pictures++; wide_flip(cpu); }
}

/* ---- the status record ------------------------------------------------------
 * What the mod's Loader reads for its freeze report (dsloader/freeze.py), at
 * F000:FF40, the 128 bytes below our name: written by the window's thread
 * after every frame, so its clock stops when the window does, and the game's
 * counters stop when the game's thread does. On DOSBox the report goes by the
 * helper's notes of where the timer struck; here those carry the last call's
 * place, not the code running, so the functions entered stand in for them.
 *   +0  "DSRSTAT1"            +8  u32 the window's clock (ms, after a frame)
 *   +12 u32 functions entered  +16 u32 timer ticks delivered
 *   +20 u32 map passes run     +24 u32 passes run away
 *   +28 u32 ms the pass now running has taken (0: none)
 *   +32 u32 ms the window has gone without the map (0: it has it)
 *   +36 u8 in a pass, u8 in an interrupt (hardware), u8 INT depth, u8 calendar paused
 *   +40 char[24] who held the map while the window waited (NUL-padded)
 *   +64 u32[16] the last functions entered (their addresses), oldest first */
enum { STATUS_AT = 0xFFF40, STATUS_SIZE = 0x80, STATUS_LAST = 16 };
static uint8_t *g_status_mem;   /* the game's memory (a map pass runs on a copy) */

static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

void bios_status(void)
{
    if (!g_status_mem) return;
    extern unsigned long recomp_entered(void);
    extern void recomp_last_entered(uint32_t *out, int n);
    uint8_t rec[STATUS_SIZE] = "DSRSTAT1";
    WideStatus w;
    wide_status(&w);
    put32(rec + 8, (uint32_t)(host_us() / 1000));
    put32(rec + 12, (uint32_t)recomp_entered());
    put32(rec + 16, (uint32_t)g_ticks_delivered);
    put32(rec + 20, w.passes);
    put32(rec + 24, w.runaways);
    put32(rec + 28, w.pass_ms);
    put32(rec + 32, w.window_waited_ms);
    rec[36] = (uint8_t)(w.drawing != 0);
    rec[37] = (uint8_t)(g_in_irq != 0);
    rec[38] = (uint8_t)(g_in_int > 255 ? 255 : g_in_int);
    rec[39] = (uint8_t)calendar_active();
    if (w.holder) strncpy((char *)rec + 40, w.holder, 23);
    uint32_t last[STATUS_LAST];
    recomp_last_entered(last, STATUS_LAST);
    for (int k = 0; k < STATUS_LAST; k++) put32(rec + 64 + 4 * k, last[k]);
    memcpy(g_status_mem + STATUS_AT, rec, STATUS_SIZE);
}

/* ---- BIOS data area --------------------------------------------------------------- */
#define BDA(o) (0x400 + (o))
#define KEYS_FIRST 0x1E   /* the keyboard buffer: its first word, and the end of its last (bda_key) */
#define KEYS_END 0x3E

void bios_init(CPU *cpu)
{
    for (int v = 0; v < 256; v++) {
        mem_write16(cpu, 0, (uint16_t)(v * 4), (uint16_t)IVT_STUB_OFF(v));
        mem_write16(cpu, 0, (uint16_t)(v * 4 + 2), (uint16_t)IVT_STUB_SEG(v));
        cpu->mem[BIOS_LIN(BIOS_VEC_OFF) + v] = 0xCF;     /* iret, for anyone who looks */
    }
    /* Marks the mod's Loader can find this memory by: DOSBox's BIOS date at
     * F000:FFF5 (the helper's ring, in the HMA, overwrites it) and our own
     * name at F000:FFC0, which stays. */
    memcpy(cpu->mem + 0xFFFF5, "01/01/92", 8);
    memcpy(cpu->mem + 0xFFFC0, "DARKSUN-RECOMPILED", 19);
    memcpy(cpu->mem + LIGHT_RECORD_AT, "LIT1", 4);      /* (the hour's light, the Loader's to tell: wide_light.h) */
    if (wide_sun_on()) {
        memcpy(cpu->mem + SUN_AT, "SUN1", 4);           /* (the hour itself, for the shadows: wide_sun.h) */
        memcpy(cpu->mem + OTHER_RECORD_AT, "LIT2", 4);  /* (the light in the houses or out of them: told by the same map of the open sky) */
    }
    g_status_mem = cpu->mem;                            /* (bios_status: the record below the name) */
    cpu->mem[BIOS_LIN(XMS_ENTRY_OFF)] = 0xCB;            /* retf */
    uint8_t *m = cpu->mem;
    m[BDA(0x10)] = 0x26; m[BDA(0x11)] = 0x00;            /* equipment: VGA, mouse port */
    m[BDA(0x13)] = 0x80; m[BDA(0x14)] = 0x02;            /* 640 KB */
    m[BDA(0x1A)] = m[BDA(0x1C)] = KEYS_FIRST;            /* the keyboard buffer, empty */
    m[BDA(0x49)] = 0x03;                                 /* video mode */
    m[BDA(0x4A)] = 80;
    m[BDA(0x84)] = 24;
    m[BDA(0x63)] = 0xD4; m[BDA(0x64)] = 0x03;            /* CRTC at 3D4 */
    m[BDA(0x60)] = 0x07; m[BDA(0x61)] = 0x06;            /* the cursor: lines 6-7, shown */
    { uint8_t *v = bios_text_mem(cpu); for (int i = 0; i < 80 * 25; i++) { v[i * 2] = ' '; v[i * 2 + 1] = 0x07; } }
    view_seen(cpu, 0, 0, 320, 200);                      /* (till the wide map says more) */
    memcpy(&m[0xFFFF5], "01/01/92", 8);
    m[0xFFFFE] = 0xFC;                                   /* an AT */
}

/* The BIOS's own keyboard buffer, beside the host's queue that INT 16h reads: sixteen words from
 * 0040:001E, the next free one at 0040:001C. The mod's Loader reads the keys pressed from it, as it
 * does in DOSBox (dsloader/keywatch.py: R, the squares in reach). The next word to read, 0040:001A,
 * goes along with it, so the buffer is empty to a program that asks. */
static void bda_key(CPU *cpu, uint16_t word)
{
    uint16_t at = mem_read16(cpu, 0x40, 0x1C);
    mem_write16(cpu, 0x40, at, word);
    at = (uint16_t)(at + 2 < KEYS_END ? at + 2 : KEYS_FIRST);
    mem_write16(cpu, 0x40, 0x1A, at);
    mem_write16(cpu, 0x40, 0x1C, at);
}

static void bda_tick(CPU *cpu)
{
    uint32_t t = mem_read16(cpu, 0x40, 0x6C) | ((uint32_t)mem_read16(cpu, 0x40, 0x6E) << 16);
    t++;
    if (t >= 0x1800B0) { t = 0; cpu->mem[BDA(0x70)] = 1; }
    mem_write16(cpu, 0x40, 0x6C, (uint16_t)t);
    mem_write16(cpu, 0x40, 0x6E, (uint16_t)(t >> 16));
}

static void set_cf(CPU *cpu, int on)
{
    if (on) cpu->flags |= FLAG_CF; else cpu->flags &= ~FLAG_CF;
}

/* ---- text mode (INT 10h's character services, used through DOS as well) ----
 * The screen is 80x25 cells of character and attribute at B800:0000; the
 * cursor is kept in the BIOS data area (0040:0050), as programs read it. */
#define TEXT_BASE 0xB8000u
#define COLS 80
#define ROWS 25
/* The text screen's cells. At B800:0000, where a program writes them itself
 * (the character transfer utility), unless a resident helper is loaded over
 * that memory (the mod's, at B000 and larger than 32 KB): then in a buffer of
 * the runtime's own, since the game only ever writes text through DOS and
 * the BIOS. (The first helper that reached B8000 had its table of file names
 * cleared to spaces by the screen's clearing.) */
static uint8_t g_text_own[COLS * ROWS * 2];
uint8_t *bios_text_mem(CPU *cpu)
{
    return (g_game && g_game->tsr_cs) ? g_text_own : cpu->mem + TEXT_BASE;
}

static void text_scroll(CPU *cpu, int up, int n, int top, int left, int bottom, int right, uint8_t attr)
{
    uint8_t *v = bios_text_mem(cpu);
    if (right >= COLS) right = COLS - 1;
    if (bottom >= ROWS) bottom = ROWS - 1;
    if (top > bottom || left > right) return;
    int h = bottom - top + 1;
    if (n <= 0 || n > h) n = h;
    for (int r = 0; r < h; r++) {
        int dst = up ? top + r : bottom - r, src = up ? dst + n : dst - n;
        for (int c = left; c <= right; c++) {
            uint8_t *d = v + (dst * COLS + c) * 2;
            if (src >= top && src <= bottom) { d[0] = v[(src * COLS + c) * 2]; d[1] = v[(src * COLS + c) * 2 + 1]; }
            else { d[0] = ' '; d[1] = attr; }
        }
    }
}

/* The cursor may be anywhere (INT 10h AH=02h takes any row and column; row 25 hides it): 1 if the
 * cell it names, counted along the rows as the BIOS does, is one of the screen's. */
static int text_cell(int col, int row) { return row * COLS + col < COLS * ROWS; }

static void text_set_cursor(CPU *cpu, int col, int row)
{
    cpu->mem[BDA(0x50)] = (uint8_t)col; cpu->mem[BDA(0x51)] = (uint8_t)row;
}

/* Write one character at the cursor and advance it, as INT 10h AH=0Eh does:
 * BEL, BS, CR and LF act, the rest print; the screen scrolls at the bottom. */
void bios_teletype(CPU *cpu, uint8_t ch)
{
    int col = cpu->mem[BDA(0x50)], row = cpu->mem[BDA(0x51)];
    uint8_t *v = bios_text_mem(cpu);
    switch (ch) {
    case 7: break;
    case 8: if (col > 0) col--; break;
    case '\r': col = 0; break;
    case '\n': row++; break;
    default:
        if (text_cell(col, row)) {
            v[(row * COLS + col) * 2] = ch;
            if (v[(row * COLS + col) * 2 + 1] == 0) v[(row * COLS + col) * 2 + 1] = 0x07;
        }
        if (++col >= COLS) { col = 0; row++; }
    }
    if (row >= ROWS) { text_scroll(cpu, 1, 1, 0, 0, ROWS - 1, COLS - 1, 0x07); row = ROWS - 1; }
    text_set_cursor(cpu, col, row);
}

static void text_clear(CPU *cpu)
{
    uint8_t *v = bios_text_mem(cpu);
    for (int i = 0; i < COLS * ROWS; i++) { v[i * 2] = ' '; v[i * 2 + 1] = 0x07; }
    text_set_cursor(cpu, 0, 0);
}

static void int10(CPU *cpu)
{
    uint8_t *m = cpu->mem;
    switch (cpu->ah) {
    case 0x00:
        vga_set_mode(cpu, cpu->al & 0x7F); m[BDA(0x49)] = cpu->al & 0x7F;
        if (vga_text_mode()) { text_clear(cpu); m[BDA(0x60)] = 0x07; m[BDA(0x61)] = 0x06; }
        break;
    case 0x01: m[BDA(0x60)] = cpu->cl; m[BDA(0x61)] = cpu->ch; break;             /* cursor shape */
    case 0x02: if (cpu->bh == 0) text_set_cursor(cpu, cpu->dl, cpu->dh); break;
    case 0x03: cpu->dl = m[BDA(0x50)]; cpu->dh = m[BDA(0x51)]; cpu->cl = m[BDA(0x60)]; cpu->ch = m[BDA(0x61)]; break;
    case 0x05: break;                                                            /* page: only 0 */
    case 0x06: text_scroll(cpu, 1, cpu->al, cpu->ch, cpu->cl, cpu->dh, cpu->dl, cpu->bh); break;
    case 0x07: text_scroll(cpu, 0, cpu->al, cpu->ch, cpu->cl, cpu->dh, cpu->dl, cpu->bh); break;
    case 0x08: { uint8_t *v = bios_text_mem(cpu); unsigned o = (m[BDA(0x51)] * COLS + m[BDA(0x50)]) * 2;
                 if (text_cell(m[BDA(0x50)], m[BDA(0x51)])) { cpu->al = v[o]; cpu->ah = v[o + 1]; }
                 else { cpu->al = ' '; cpu->ah = 0x07; }                            /* (off the screen: a blank) */
                 break; }
    case 0x09: case 0x0A: {                                                      /* n copies, cursor kept */
        int col = m[BDA(0x50)], row = m[BDA(0x51)];
        for (unsigned i = 0; i < cpu->cx && row < ROWS; i++) {
            uint8_t *v = bios_text_mem(cpu); unsigned o = (row * COLS + col) * 2;
            if (text_cell(col, row)) { v[o] = cpu->al; if (cpu->ah == 0x09) v[o + 1] = cpu->bl; }
            if (++col >= COLS) { col = 0; row++; }
        }
        break; }
    case 0x0E: if (vga_text_mode()) bios_teletype(cpu, cpu->al); else fputc(cpu->al, stderr); break;
    case 0x13: {                                                                 /* write string */
        int col = m[BDA(0x50)], row = m[BDA(0x51)];
        text_set_cursor(cpu, cpu->dl, cpu->dh);
        for (unsigned i = 0; i < cpu->cx; i++) {
            uint8_t ch = mem_read8(cpu, cpu->es, (uint16_t)(cpu->bp + i));
            int c = m[BDA(0x50)], r = m[BDA(0x51)];
            bios_teletype(cpu, ch);
            if (ch >= ' ' && r < ROWS && text_cell(c, r)) bios_text_mem(cpu)[(r * COLS + c) * 2 + 1] = cpu->bl;
        }
        if (!(cpu->al & 1)) text_set_cursor(cpu, col, row);
        break; }
    case 0x0F: cpu->al = (uint8_t)vga_mode(); cpu->ah = 80; cpu->bh = 0; break;
    case 0x10:
        if (cpu->al == 0x10) {
            vga_port_out(0x3C8, cpu->bl); vga_port_out(0x3C9, cpu->dh);
            vga_port_out(0x3C9, cpu->ch); vga_port_out(0x3C9, cpu->cl);
        } else if (cpu->al == 0x12) {
            vga_port_out(0x3C8, cpu->bl);
            for (unsigned i = 0; i < cpu->cx * 3u; i++)
                vga_port_out(0x3C9, mem_read8(cpu, cpu->es, (uint16_t)(cpu->dx + i)));
        } else if (cpu->al == 0x15) {
            vga_port_out(0x3C7, cpu->bl);
            cpu->dh = vga_port_in(0x3C9); cpu->ch = vga_port_in(0x3C9); cpu->cl = vga_port_in(0x3C9);
        } else if (cpu->al == 0x17) {
            vga_port_out(0x3C7, cpu->bl);
            for (unsigned i = 0; i < cpu->cx * 3u; i++)
                mem_write8(cpu, cpu->es, (uint16_t)(cpu->dx + i), vga_port_in(0x3C9));
        }
        break;
    case 0x12: if (cpu->bl == 0x10) { cpu->bh = 0; cpu->bl = 3; cpu->cx = 0; } break;
    case 0x1A: if (cpu->al == 0) { cpu->al = 0x1A; cpu->bx = 0x0008; } break;
    case 0x4F: cpu->ax = 0x0100; break;          /* no VESA */
    default: break;
    }
}

/* Both games copy the complete BIOS word into their UI events. Numbered dialogue
 * choices match the top-row scan as well as the digit. Give their IRQ 1 handler
 * that binding for numeric keypad digits. Raw port 60h and other BIOS clients
 * still see the physical key, and the navigation keys have no digit. */
static uint16_t ui_key_word(uint16_t word)
{
    static const uint8_t pad[] = {0x52, 0x4f, 0x50, 0x51, 0x4b, 0x4c, 0x4d, 0x47, 0x48, 0x49};
    unsigned digit = (unsigned)(word & 0xff) - '0';
    if (g_keyboard_irq && digit < sizeof pad && (word >> 8) == pad[digit]) {
        unsigned scan = digit ? digit + 1 : 0x0b;
        return (uint16_t)((scan << 8) | (word & 0xff));
    }
    return word;
}

static void int16(CPU *cpu)
{
    uint16_t w;
    switch (cpu->ah) {
    case 0x00: case 0x10:
        while (!host_key_pop(&w, 0)) { irq_poll(cpu); host_sleep_us(2000); }
        cpu->ax = ui_key_word(w);
        break;
    case 0x01: case 0x11:
        if (host_key_pop(&w, 1)) { cpu->ax = ui_key_word(w); cpu->flags &= ~FLAG_ZF; }
        else cpu->flags |= FLAG_ZF;
        break;
    case 0x02: case 0x12: cpu->al = cpu->mem[BDA(0x17)]; break;
    default: break;
    }
}

static void int2f(CPU *cpu)
{
    if (cpu->ax == 0x4300) { cpu->al = 0x80; return; }           /* XMS present */
    if (cpu->ax == 0x4310) { cpu->es = BIOS_SEG; cpu->bx = XMS_ENTRY_OFF; return; }
    extern const char *g_cd_dir, *g_disc_dir; extern int g_disc_drive;
    int disc = g_cd_dir || g_disc_dir, drv = g_disc_dir ? g_disc_drive : 3;   /* the CD: D:, or F: beside the mod's D: (dos.c) */
    if (cpu->ax == 0x1500) { cpu->bx = disc ? 1 : 0; cpu->cx = (uint16_t)drv; return; }   /* MSCDEX: one drive */
    if (cpu->ax == 0x150B) { cpu->ax = (disc && cpu->cx == drv) ? 0x0100 : 0; cpu->bx = 0xADAD; return; }
    if (cpu->ax == 0x150C) { cpu->bx = 0x0215; return; }         /* MSCDEX 2.21 */
    if (cpu->ax == 0x150D) { if (disc) mem_write8(cpu, cpu->es, cpu->bx, (uint8_t)drv); return; }
    if (cpu->ax == 0x1600) { cpu->al = 0; return; }              /* not Windows */
    if (cpu->ax == 0x1510 && disc && cpu->cx == drv) {         /* send a device request to the CD */
        extern void cd_device_request(CPU *);
        cd_device_request(cpu);
        set_cf(cpu, 0);
        return;
    }
    if (cpu->ah == 0x15) { set_cf(cpu, 1); cpu->ax = 1; return; }  /* other MSCDEX calls: not there */
}

void bios_service(CPU *cpu, int vec)
{
    switch (vec) {
    case 0x08: bda_tick(cpu); run_guest_interrupt(cpu, 0x1C); break;
    case 0x09: {
        /* The host already queued the BIOS word with the scancode; keep the
         * shift state at 0040:0017 (right shift, left shift, ctrl, alt), which
         * programs poll through INT 16h AH=02 -- Wake of the Ravager's intro
         * skips while a Shift key is down. */
        uint8_t sc = g_port60 & 0x7F, bit = 0;
        if (sc == 0x36) bit = 1; else if (sc == 0x2A) bit = 2; else if (sc == 0x1D) bit = 4; else if (sc == 0x38) bit = 8;
        if (bit) { if (g_port60 & 0x80) cpu->mem[BDA(0x17)] &= ~bit; else cpu->mem[BDA(0x17)] |= bit; }
        if (g_port60 == 0x45) cpu->mem[BDA(0x17)] ^= 0x20;
        if (g_port60 == 0x3a) cpu->mem[BDA(0x17)] ^= 0x40;
        extern uint16_t host_key_commit(void);
        uint16_t word = host_key_commit();
        if (word) bda_key(cpu, word);
        break; }
    case 0x10: int10(cpu); break;
    case 0x11: cpu->ax = mem_read16(cpu, 0x40, 0x10); break;
    case 0x12: cpu->ax = 640; break;
    case 0x15:
        if (cpu->ah == 0x86) { host_sleep_us(((uint32_t)cpu->cx << 16 | cpu->dx)); set_cf(cpu, 0); }
        else if (cpu->ah == 0x88) { cpu->ax = 0; set_cf(cpu, 0); }
        else { cpu->ah = 0x86; set_cf(cpu, 1); }
        break;
    case 0x16: int16(cpu); break;
    case 0x1A:
        if (cpu->ah == 0) {
            cpu->cx = mem_read16(cpu, 0x40, 0x6E); cpu->dx = mem_read16(cpu, 0x40, 0x6C);
            cpu->al = cpu->mem[BDA(0x70)]; cpu->mem[BDA(0x70)] = 0;
        } else set_cf(cpu, 1);
        break;
    case 0x21: dos_service(cpu); break;
    case 0x2F: int2f(cpu); break;
    case 0x33: mouse_service(cpu); break;
    case 0x67: cpu->ah = 0x80; break;            /* no EMS */
    case 0x1C: case 0x1B: case 0x23: case 0x28: break;
    case 0x24: cpu->al = 3; break;               /* critical error: fail */
    case 0x0A: case 0x0B: case 0x0C: case 0x0D: case 0x0E: case 0x0F:
    case 0x70: case 0x71: case 0x72: case 0x73: case 0x74: case 0x75: case 0x76: case 0x77:
        break;                                   /* a hardware interrupt nobody has taken yet (IRQ 5 while the card is probed) */
    default:
        trace("[int] unhandled INT %02Xh AX=%04X\n", vec, cpu->ax);
        break;
    }
}

/* ---- mouse driver (INT 33h) ---------------------------------------------------------- */
static int g_mx_min, g_mx_max = 639, g_my_min, g_my_max = 199;
static uint16_t g_mhandler_mask, g_mhandler_seg, g_mhandler_off;
static int g_mouse_last_x = -1, g_mouse_last_y = -1, g_mouse_last_b;
static int g_press_count[3], g_release_count[3];
static int g_press_x[3], g_press_y[3], g_release_x[3], g_release_y[3];   /* where the last press / release was */
static int g_mouse_shown;

/* The button counts, the press and release positions and the handler's
 * pending events are kept up to date on every read of the host's mouse, as a
 * real driver keeps them from its hardware interrupt, so a program polling
 * the driver from inside its own mouse handler (the mod's pop-up menus poll
 * the press information there) still sees each click; only the handler's
 * call waits until the last one has returned (mouse_poll). */
static int g_mouse_ev, g_mouse_ev_x, g_mouse_ev_y, g_mouse_ev_b, g_mouse_ev_place;   /* events for the handler, not yet delivered */
int mouse_events_pending(void) { return g_mouse_ev != 0; }
void mouse_driver_point(int *x, int *y) { *x = g_mouse_last_x; *y = g_mouse_last_y; }   /* (the pointer tests' trace) */

static void mouse_pos(int *x, int *y, int *b)
{
    int place;
    host_mouse(x, y, b, &place);
    pointer_place(g_status_mem, place);
    wide_shop_mouse(x,y,b);
    /* (the last column and row reach the range's end: 319 of 0-639 is 639, not 638) */
    *x = *x >= 319 ? g_mx_max : g_mx_min + *x * (g_mx_max - g_mx_min + 1) / 320;
    *y = *y >= 199 ? g_my_max : g_my_min + *y * (g_my_max - g_my_min + 1) / 200;
    int ev = 0;
    if (g_mouse_last_x >= 0 && (*x != g_mouse_last_x || *y != g_mouse_last_y)) ev |= 1;
    for (int k = 0; k < 3; k++) {                 /* left, right, middle: events 02/04, 08/10, 20/40 */
        int was = (g_mouse_last_b >> k) & 1, is = (*b >> k) & 1;
        if (is && !was) { ev |= 2 << (2 * k); g_press_count[k]++; g_press_x[k] = *x; g_press_y[k] = *y; }
        if (!is && was) { ev |= 4 << (2 * k); g_release_count[k]++; g_release_x[k] = *x; g_release_y[k] = *y; }
    }
    g_mouse_last_x = *x; g_mouse_last_y = *y; g_mouse_last_b = *b;
    if (ev) { g_mouse_ev |= ev; g_mouse_ev_x = *x; g_mouse_ev_y = *y; g_mouse_ev_b = *b; g_mouse_ev_place = place; }
    { static int dbg = -1; static unsigned reads; static uint64_t last; if (dbg < 0) dbg = getenv("DS_TRACE_MOUSE") != NULL;
      if (dbg) { reads++; if (ev & ~1) fprintf(stderr, "[mouse] seen ev=%02X at %d,%d buttons %d (in_irq %d)\n", ev, *x, *y, *b, g_in_irq);
                 if (host_us() - last > 1000000) { last = host_us(); fprintf(stderr, "[mouse] %u driver reads in the last second (in_irq %d)\n", reads, g_in_irq); reads = 0; } } }
}

void mouse_service(CPU *cpu)
{
    int x, y, b;
    static int dbg = -1; if (dbg < 0) dbg = getenv("DS_TRACE_MOUSE") != NULL;
    if (dbg) {
        static uint64_t last03; static unsigned n03;
        if (cpu->ax == 3) { n03++; if (host_us() - last03 > 1000000) { mouse_pos(&x, &y, &b); fprintf(stderr, "[mouse] fn 03 x%u in the last second: position %d,%d buttons %d (host %d,%d) range x %d-%d y %d-%d handler %04X:%04X mask %02X in_irq %d IF %d\n", n03, x, y, b, g_mouse_last_x, g_mouse_last_y, g_mx_min, g_mx_max, g_my_min, g_my_max, g_mhandler_seg, g_mhandler_off, g_mhandler_mask, g_in_irq, (cpu->flags & FLAG_IF) != 0); last03 = host_us(); n03 = 0; } }
        else fprintf(stderr, "[mouse] fn %02X bx=%04X cx=%04X dx=%04X\n", cpu->ax, cpu->bx, cpu->cx, cpu->dx);
    }
    switch (cpu->ax) {
    case 0x00: case 0x21:                   /* reset (21h: the software's part of it): the driver as it starts */
        cpu->ax = 0xFFFF; cpu->bx = 2; g_mhandler_mask = 0; g_mouse_shown = 0;
        g_mx_min = 0; g_mx_max = 639; g_my_min = 0; g_my_max = 199;      /* (the whole screen, as at start) */
        for (int k = 0; k < 3; k++) g_press_count[k] = g_release_count[k] = 0;
        break;
    case 0x01: g_mouse_shown++; break;
    case 0x02: g_mouse_shown--; break;
    case 0x03: mouse_pos(&x, &y, &b); if (g_mx_max == 319 && g_my_max == 199) wide_scroll_stop(&x, &y);
               cpu->bx = (uint16_t)b; cpu->cx = (uint16_t)x; cpu->dx = (uint16_t)y; break;
    case 0x04: host_mouse_set((cpu->cx - g_mx_min) * 320 / (g_mx_max - g_mx_min + 1),
                              (cpu->dx - g_my_min) * 200 / (g_my_max - g_my_min + 1)); break;
    case 0x05: case 0x06: {                 /* button press / release information (the game's pop-up menus) */
        int press = cpu->ax == 5;
        int k = cpu->bx < 3 ? cpu->bx : 0;
        mouse_pos(&x, &y, &b);
        cpu->ax = (uint16_t)b;
        cpu->bx = (uint16_t)(press ? g_press_count[k] : g_release_count[k]);
        if (press) g_press_count[k] = 0; else g_release_count[k] = 0;
        cpu->cx = (uint16_t)(press ? g_press_x[k] : g_release_x[k]); cpu->dx = (uint16_t)(press ? g_press_y[k] : g_release_y[k]);
        if (dbg && cpu->bx) fprintf(stderr, "[mouse] fn %02X button %d -> count %u at %u,%u state %u\n", press ? 5 : 6, k, cpu->bx, cpu->cx, cpu->dx, cpu->ax);
        break; }
    /* The pointer's limits, in either order: a driver takes the smaller of the two for the minimum. (Kept
     * the wrong way round they would mirror the pointer, and a minimum one above the maximum is a range of
     * no places: nothing for function 04h to divide by.) */
    case 0x07: g_mx_min = cpu->cx < cpu->dx ? cpu->cx : cpu->dx; g_mx_max = cpu->cx < cpu->dx ? cpu->dx : cpu->cx; break;
    case 0x08: g_my_min = cpu->cx < cpu->dx ? cpu->cx : cpu->dx; g_my_max = cpu->cx < cpu->dx ? cpu->dx : cpu->cx; break;
    case 0x0C: g_mhandler_mask = cpu->cx; g_mhandler_seg = cpu->es; g_mhandler_off = cpu->dx;
               trace("[mouse] handler %04X:%04X mask %02X\n", cpu->es, cpu->dx, cpu->cx); break;
    case 0x14: { uint16_t m = g_mhandler_mask, s = g_mhandler_seg, o = g_mhandler_off;
                 g_mhandler_mask = cpu->cx; g_mhandler_seg = cpu->es; g_mhandler_off = cpu->dx;
                 cpu->cx = m; cpu->es = s; cpu->dx = o; break; }
    case 0x0F: case 0x1A: case 0x1D: case 0x0A: case 0x10: break;
    case 0x09: break;                       /* the pointer's shape: the games draw their own pointer, the driver none */
    case 0x15: cpu->bx = 64; break;
    case 0x24: cpu->bx = 0x0626; cpu->ch = 4; cpu->cl = 0; break;
    default: trace("[mouse] unhandled function %04X\n", cpu->ax); break;
    }
}

void mouse_poll(CPU *cpu)
{
    int x, y, b;
    mouse_pos(&x, &y, &b);
    int ev = g_mouse_ev;
    if (!ev) return;
    x = g_mouse_ev_x; y = g_mouse_ev_y; b = g_mouse_ev_b;
    g_mouse_ev = 0;
    if (!(ev & g_mhandler_mask) || !g_mhandler_seg) return;
    { static int dbg = -1; if (dbg < 0) dbg = getenv("DS_TRACE_MOUSE") != NULL;
      if (dbg && (ev & ~1)) fprintf(stderr, "[mouse] handler ev=%02X at %d,%d buttons %d\n", ev & g_mhandler_mask, x, y, b); }
    CPU saved = *cpu;
    g_in_irq++;
    cpu->ax = (uint16_t)(ev & g_mhandler_mask); cpu->bx = (uint16_t)b;
    cpu->cx = (uint16_t)x; cpu->dx = (uint16_t)y;
    cpu->si = 0; cpu->di = 0;
    push16(cpu, BIOS_SEG); push16(cpu, 0xFFFF);
    int panel = panel_event_begin(cpu, g_mouse_ev_place & POINT_OFF_LOG);
    if (!recomp_dispatch(cpu, g_mhandler_seg, g_mhandler_off)) cpu->sp += 4;
    panel_event_end(cpu, panel);
    g_in_irq--;
    uint8_t *mem = cpu->mem; *cpu = saved; cpu->mem = mem;
}

/* ---- XMS driver ------------------------------------------------------------------ */
#define XMS_HANDLES 64
/* The XMS blocks are carved from one pool just past the guest's memory (main.c's cpu_alloc_mem
 * makes them one allocation), as DOSBox keeps its extended memory with the rest: the mod's Loader
 * finds the game's paged pictures there (the creation screen's figure, creationfigure.py, scans
 * past 1 MB of the guest's memory for them), and blocks of their own were out of its sight
 * (2026-11-29: the class's outfit never reached the creation screen's small figure). */
static struct { uint32_t kb, at; int locks; int used; } g_xms[XMS_HANDLES];   /* at: KB into the pool */
static unsigned g_xms_used_kb;

static uint8_t *xms_mem(CPU *cpu, int h) { return cpu->mem + MEM_SIZE + (size_t)g_xms[h].at * 1024u; }

/* Sprite eviction in the fountain fight can write to XMS. Materialize only the
 * 4 KiB blocks a speculative move addresses, including sources for overlapping moves. */
static uint8_t xms_shadow[XMS_KB * 1024u], xms_copied[XMS_KB / 4];
void wide_xms_reset(void) { memset(xms_copied, 0, sizeof xms_copied); }

static uint8_t *xms_ptr(CPU *cpu, uint16_t h, uint32_t off, uint32_t len)
{
    if (h == 0) {                                 /* conventional seg:off */
        uint32_t lin = SEG_OFF(off >> 16, off & 0xFFFF);
        return lin <= MEM_SIZE && len <= MEM_SIZE - lin ? cpu->mem + lin : NULL;
    }
    if (h >= XMS_HANDLES || !g_xms[h].used) return NULL;
    uint32_t size = g_xms[h].kb * 1024u;
    if (off > size || len > size - off) return NULL;
    if (wide_drawing) {
        size_t at = g_xms[h].at * 1024u + off;
        for (size_t block = at / 4096; block * 4096 < at + len; block++) {
            if (!xms_copied[block]) {
                memcpy(xms_shadow + 4096*block, g_cpu->mem + MEM_SIZE + 4096*block, 4096);
                xms_copied[block] = 1;
            }
        }
        return xms_shadow + at;
    }
    return xms_mem(cpu, h) + off;
}

/* handle 0's seg:off for LEN bytes that reach into video memory (A000h-AFFFh), all of them or some: its linear
 * address in *LIN. Those bytes go through the VGA, the rest to memory, one by one (a move that starts below
 * A0000h and ends in it is half the one, half the other). */
static int xms_vga(uint16_t h, uint32_t off, uint32_t len, uint32_t *lin)
{
    if (h) return 0;
    *lin = SEG_OFF(off >> 16, off & 0xFFFF);
    /* (LEN against the room left, not *LIN + LEN against the end: with a LEN near 4 GB that sum comes round to a small number) */
    if (*lin > MEM_SIZE || len > MEM_SIZE - *lin) return 0;
    return *lin < 0xB0000 && len > 0 && *lin + len > 0xA0000;
}

/* the largest gap in the pool, in KB: what function 09h can give one handle (the free KB in all may lie in pieces) */
static unsigned xms_largest(void)
{
    unsigned best = 0;
    for (int c = 0; c < XMS_HANDLES; c++) {                /* each gap starts at the pool's start (c = 0) or a block's end */
        if (c && !g_xms[c].used) continue;
        unsigned start = c ? g_xms[c].at + g_xms[c].kb : 0, end = XMS_KB;
        int inside = 0;
        for (int h = 1; h < XMS_HANDLES; h++) {
            if (!g_xms[h].used || !g_xms[h].kb) continue;
            if (g_xms[h].at <= start && start < g_xms[h].at + g_xms[h].kb) { inside = 1; break; }
            if (g_xms[h].at >= start && g_xms[h].at < end) end = g_xms[h].at;
        }
        if (!inside && start <= XMS_KB && end - start > best) best = end - start;
    }
    return best;
}

int recomp_mem_read8(CPU *cpu, uint32_t addr, uint8_t *out);
int recomp_mem_write8(CPU *cpu, uint32_t addr, uint8_t val);

/* the first gap of KB kilobytes in the pool, leaving out handle SKIP's block; -1 if none */
static long xms_gap(unsigned kb, int skip)
{
    unsigned at = 0;
    for (;;) {
        int moved = 0;
        for (int h = 1; h < XMS_HANDLES; h++)
            if (h != skip && g_xms[h].used && g_xms[h].kb && at < g_xms[h].at + g_xms[h].kb && g_xms[h].at < at + (kb ? kb : 1)) {   /* (an empty block takes no room) */
                at = g_xms[h].at + g_xms[h].kb; moved = 1;
            }
        if (!moved) return at + kb <= XMS_KB ? (long)at : -1;
    }
}

/* Who has the HMA: 0 nobody, 1 XMS's holder (function 01h), 2 the DOS upper-memory allocator
 * (a block at FFFF, dos.c). Either keeps the other out. */
int g_hma_owner;

void xms_service(CPU *cpu)
{
    static int quiet = -1;
    if (quiet < 0) quiet = getenv("DS_TRACE_XMS") == NULL;
    if (!quiet) trace("[xms] AH=%02X BX=%04X DX=%04X\n", cpu->ah, cpu->bx, cpu->dx);
    switch (cpu->ah) {
    case 0x00: cpu->ax = 0x0300; cpu->bx = 0x0300; cpu->dx = 1; break;
    case 0x01:                                 /* request the HMA (the mod's helper keeps its big buffers there) */
        if (g_hma_owner) { cpu->ax = 0; cpu->bl = 0x91; }          /* in use */
        else { g_hma_owner = 1; cpu->ax = 1; cpu->bl = 0; trace("[xms] the HMA is given out\n"); }
        break;
    case 0x02: if (g_hma_owner == 1) g_hma_owner = 0; cpu->ax = 1; cpu->bl = 0; break;   /* release the HMA */
    case 0x03: case 0x04: case 0x05: case 0x06: cpu->ax = 1; cpu->bl = 0; break;
    case 0x07: cpu->ax = 1; cpu->bl = 0; break;
    case 0x08: {
        unsigned freek = XMS_KB - g_xms_used_kb;            /* (AX the largest block 09h can give, DX all that is free) */
        cpu->ax = (uint16_t)xms_largest(); cpu->dx = (uint16_t)freek; cpu->bl = 0;
        break; }
    case 0x09: {
        unsigned kb = cpu->dx;
        if (g_xms_used_kb + kb > XMS_KB) { cpu->ax = 0; cpu->bl = 0xA0; break; }
        for (int h = 1; h < XMS_HANDLES; h++) if (!g_xms[h].used) {
            long at = xms_gap(kb, 0);
            if (at < 0) { cpu->ax = 0; cpu->bl = 0xA0; return; }
            g_xms[h].used = 1; g_xms[h].kb = kb; g_xms[h].at = (uint32_t)at; g_xms[h].locks = 0;
            memset(xms_mem(cpu, h), 0, kb * 1024u);
            g_xms_used_kb += kb;
            cpu->ax = 1; cpu->dx = (uint16_t)h;
            trace("[xms] allocated %u KB as handle %d\n", kb, h);
            return;
        }
        cpu->ax = 0; cpu->bl = 0xA1;
        break; }
    case 0x0A: {
        uint16_t h = cpu->dx;
        if (h && h < XMS_HANDLES && g_xms[h].used) {
            g_xms_used_kb -= g_xms[h].kb; memset(&g_xms[h], 0, sizeof g_xms[h]);
            cpu->ax = 1;
        } else { cpu->ax = 0; cpu->bl = 0xA2; }
        break; }
    case 0x0B: {
        uint16_t si = cpu->si, ds = cpu->ds;
        uint32_t len = mem_read32(cpu, ds, si);
        uint16_t sh = mem_read16(cpu, ds, (uint16_t)(si + 4));
        uint32_t so = mem_read32(cpu, ds, (uint16_t)(si + 6));
        uint16_t dh = mem_read16(cpu, ds, (uint16_t)(si + 10));
        uint32_t dof = mem_read32(cpu, ds, (uint16_t)(si + 12));
        uint32_t sv, dv;
        int s_vga = xms_vga(sh, so, len, &sv), d_vga = xms_vga(dh, dof, len, &dv);
        if (s_vga || d_vga) {
            /* video memory (A000h-AFFFh) through the VGA, as a real driver's copy reads and writes it:
             * the read map and the map mask choose the plane (the mod's helpers keep the creation screen
             * in a block this way, a plane at a time, before each of DONE's pick windows: SCR_KEEP) */
            uint8_t *sp = s_vga ? NULL : xms_ptr(cpu, sh, so, len), *dp = d_vga ? NULL : xms_ptr(cpu, dh, dof, len);
            if ((!s_vga && !sp) || (!d_vga && !dp) || (len & 1)) { cpu->ax = 0; cpu->bl = 0xA7; break; }
            for (uint32_t i = 0; i < len; i++) {
                uint8_t v;
                if (!s_vga) v = sp[i]; else if (!recomp_mem_read8(cpu, sv + i, &v)) v = cpu->mem[sv + i];
                if (!d_vga) dp[i] = v; else if (!recomp_mem_write8(cpu, dv + i, v)) cpu->mem[dv + i] = v;
            }
            cpu->ax = 1;
            break;
        }
        uint8_t *s = xms_ptr(cpu, sh, so, len), *d = xms_ptr(cpu, dh, dof, len);
        if (!s || !d || (len & 1)) { cpu->ax = 0; cpu->bl = 0xA7; break; }
        memmove(d, s, len);
        cpu->ax = 1;
        break; }
    case 0x0C: cpu->ax = 0; cpu->bl = 0xA4; break;     /* no locking to linear */
    case 0x0D: cpu->ax = 1; break;
    case 0x0E: {
        uint16_t h = cpu->dx;
        if (h && h < XMS_HANDLES && g_xms[h].used) {
            int left = 0;                                    /* (the handles 09h can still give: slots 1 to 63 unused) */
            for (int o = 1; o < XMS_HANDLES; o++) left += !g_xms[o].used;
            cpu->ax = 1; cpu->bh = (uint8_t)g_xms[h].locks; cpu->bl = (uint8_t)left; cpu->dx = (uint16_t)g_xms[h].kb;
        } else { cpu->ax = 0; cpu->bl = 0xA2; }
        break; }
    case 0x0F: {
        uint16_t h = cpu->dx; unsigned kb = cpu->bx;
        if (!h || h >= XMS_HANDLES || !g_xms[h].used) { cpu->ax = 0; cpu->bl = 0xA2; break; }
        unsigned keep = kb < g_xms[h].kb ? kb : g_xms[h].kb, own = g_xms[h].at;
        int fits = own + kb <= XMS_KB;                 /* (its own place first, when it fits there) */
        for (int o = 1; o < XMS_HANDLES && fits; o++)
            if (o != h && g_xms[o].used && g_xms[o].kb && own < g_xms[o].at + g_xms[o].kb && g_xms[o].at < own + (kb ? kb : 1)) fits = 0;
        long at = fits ? (long)own : xms_gap(kb, h);
        if (at < 0) { cpu->ax = 0; cpu->bl = 0xA0; break; }
        uint8_t *from = xms_mem(cpu, h);
        g_xms[h].at = (uint32_t)at;
        memmove(xms_mem(cpu, h), from, keep * 1024u);
        if (kb > keep) memset(xms_mem(cpu, h) + keep * 1024u, 0, (kb - keep) * 1024u);
        g_xms_used_kb += kb - g_xms[h].kb;
        g_xms[h].kb = kb; cpu->ax = 1;
        break; }
    case 0x10: cpu->ax = 0; cpu->bl = 0xB1; cpu->dx = 0; break;   /* no UMBs */
    default:
        trace("[xms] unhandled function %02X\n", cpu->ah);
        cpu->ax = 0; cpu->bl = 0x80;
        break;
    }
}
