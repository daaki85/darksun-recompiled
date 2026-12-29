/*
 * dispatch.c - calls and jumps through addresses known only at run time.
 *
 * The lifter turns every direct call into a C call. What is left -- function
 * pointers, `call far [vector]`, a far return that is really a jump -- comes
 * here with the guest's segment:offset, and is looked up by linear address in
 * the table lift.py generates. Two native areas sit beside the game's code:
 * the BIOS's default interrupt handlers and the XMS driver's entry point.
 *
 * Addresses no function covers are remembered and written to misses.txt on
 * exit; find_funcs.py turns them into entry points on the next build.
 */
#include "wide.h"
#include "inside_list.h"
#include <stdlib.h>
#include <string.h>
#ifdef __linux__
#include <execinfo.h>
#endif

#define RING 4096
static const char *g_ring[RING];
static unsigned g_ring_i;
#define MAXMISS 4096
static unsigned g_miss[MAXMISS];
static int g_nmiss;
static int g_depth;

void dispatch_backtrace(void);
void recomp_trace_last(int n);

static int inside_function(unsigned lin);
recomp_fn dispatch_lookup(unsigned lin);
/* the game's own code: below the video memory, or an overlay above it (the helper sits in B000) */
/* The helper's code that stays: its segment and its tail (code too, run with CS the tail's
 * segment), from tsr_code to tsr_end (past C0000h, where Shattered Lands' overlays start). */
static int helper_code(unsigned lin)
{
    unsigned h = (unsigned)g_game->tsr_code << 4;
    return h && lin >= h && lin < (g_game->tsr_end ? g_game->tsr_end : h + 0x10000);
}
/* The game's code, not the helper's: below the video memory, or above the helper. */
static int game_code(unsigned lin)
{
    if (lin < 0xA0000) return 1;
    return g_game->tsr_code ? !helper_code(lin) && lin >= ((unsigned)g_game->tsr_code << 4) : lin >= 0xC0000;
}

static void note_miss(unsigned lin)
{
    /* Something built on the stack (Borland's int86x thunk, on the program's own stack, SS its data
     * segment): not a function. A stack of a code segment's own is no sign: the sound library's
     * timer handler runs on a stack in its code segment (SS = CS, DS the game's) and far-calls its
     * timers' routines there, one of them the chain to the BIOS's timer (the clock at 0040:006C,
     * which then never moved: the mod's helper times its keys and waits by it). */
    unsigned stack = (g_cpu->ss & 0xFFFF) << 4;
    if (g_cpu->ss == g_cpu->ds && lin >= stack && lin < stack + 0x10000) return;
    /* With the mod's helper, a return into the middle of the game's code is
     * the helper sending the game on (recomp_return), not an entry point:
     * recorded, it would be lifted as a function and called as one. */
    if (g_game->tsr_cs && game_code(lin) && inside_function(lin)) return;
    /* In the helper, the code after a near CALL, inside a lifted function, is a way back from a
     * routine that left by a pushed address and RETF (DSCLOG's TAIL_CALL, TAIL_GO): the caller's
     * resume block carries on there (inside.txt). Lifted as a function of its own it was called as
     * one, and Shattered Lands' fight went astray (2026-11-28: BCC0E, after `call build_dark`). */
    if (g_game->tsr_cs && !game_code(lin) && lin >= 3 && g_cpu->mem[lin - 3] == 0xE8 && inside_function(lin)) return;
    for (int i = 0; i < g_nmiss; i++)
        if (g_miss[i] == lin) return;
    if (g_nmiss < MAXMISS) g_miss[g_nmiss++] = lin;
    trace("[dispatch] no function at %05X (ds=%04X ss:sp=%04X:%04X)\n",
          lin, g_cpu->ds, g_cpu->ss, g_cpu->sp);
    if (g_nmiss <= 12) { dispatch_backtrace(); recomp_trace_last(40); }
    const char *dump = getenv("DS_DUMP");            /* DS_DUMP=<linear>:<bytes> shown at each miss */
    if (dump && g_nmiss <= 12) {
        unsigned at = (unsigned)strtoul(dump, NULL, 16), n = 32;
        const char *c = strchr(dump, ':');
        if (c) n = (unsigned)strtoul(c + 1, NULL, 0);
        fprintf(stderr, "           %05X:", at);
        for (unsigned i = 0; i < n && at + i < MEM_SIZE; i++) fprintf(stderr, "%s%02X", (i % 2) ? "" : " ", g_cpu->mem[at + i]);
        fprintf(stderr, "\n");
    }
    /* (only the bytes in memory: a miss at 00003, the game's far call through a null pointer, read 13
     * bytes before it and Windows stopped the program, 2026-12-06) */
    if (lin < 0xA0000 && g_nmiss <= 4) {
        fprintf(stderr, "           bytes there:");
        for (int i = lin < 16 ? -(int)lin : -16; i < 32; i++) fprintf(stderr, "%s%02X", i == 0 ? " [" : " ", g_cpu->mem[lin + i]);
        fprintf(stderr, "\n");
    }
}

void dispatch_backtrace(void)
{
    {
#ifdef __linux__
        /* the guest's call chain is the host's: lifted functions are C functions */
        void *bt[24];
        int n = backtrace(bt, 24);
        char **sym = backtrace_symbols(bt, n);
        fprintf(stderr, "           called from:");
        for (int i = 2; i < n && sym; i++) {
            char *p = strstr(sym[i], "_fn_");
            if (p) { char *e = strchr(p, '+'); fprintf(stderr, " %.*s", (int)(e ? e - p - 4 : 8), p + 4); }
        }
        fprintf(stderr, "\n");
        if (getenv("DS_SITES")) {           /* for addr2line -e dsun */
            fprintf(stderr, "           sites:");
            for (int i = 2; i < n && i < 5 && sym; i++) fprintf(stderr, " %s", sym[i]);
            fprintf(stderr, "\n");
        }
        free(sym);
#endif
    }
}

/* ---- entries in the middle of a function ---------------------------------------
 * The mod's helper jumps far into the middle of the game's code (the die
 * routine's tail, after a recall): an address a lifted function's resume
 * block cannot continue at and no entry covers. Noted here and written to
 * inside.txt, it gets an entry of its own on the next build (tools/lift.py:
 * a wrapper sets recomp_enter_ip and the function starts at that ip). */
uint16_t recomp_enter_ip;
static unsigned g_inside[NINSIDE];
static unsigned g_inside_chain[NINSIDE][NCHAIN];  /* the lifted functions on the way there (0-ended) */
static int g_ninside;

void recomp_inside_miss(unsigned seg, unsigned off)
{
    unsigned lin = code_key(seg, off);
    if ((off & 0xFFFF) == 0xFFFF || recomp_real_return_is(seg, off) || dispatch_lookup(lin) || !inside_function(lin)) return;
    for (int i = 0; i < g_ninside; i++) if (g_inside[i] == lin) return;
    if (g_ninside >= NINSIDE) return;
    int k = g_ninside++, n = 0;
    g_inside[k] = lin;
    /* The functions on the host's stack: one of them may be the one the
     * address is in (a caller's resume block carries on there): the lifter
     * keeps only the addresses no function on the way owns. */
#ifdef __linux__
    void *bt[32];
    int m = backtrace(bt, 32);
    char **sym = backtrace_symbols(bt, m);
    for (int i = 1; i < m && sym && n < NCHAIN - 1; i++) {
        const char *p = strstr(sym[i], "_fn_");
        if (p) g_inside_chain[k][n++] = (unsigned)strtoul(p + 4, NULL, 16);
    }
    free(sym);
#endif
    g_inside_chain[k][n] = 0;
    trace("[dispatch] the game is sent on to %04X:%04X, inside a function: noted in inside.txt\n", seg, off);
}

static void dump_inside(const char *path)
{
    char q[1024]; strncpy(q, path, sizeof q - 1); q[sizeof q - 1] = 0;
    char *slash = strrchr(q, '/');
    snprintf(slash ? slash + 1 : q, sizeof q - (slash ? (size_t)(slash + 1 - q) : 0), "inside.txt");
    inside_list_add(q, g_inside, g_inside_chain, g_ninside);
    fprintf(stderr, "[dispatch] %d interior address(es) for the next build -> %s\n", g_ninside, q);
}

void dispatch_dump_misses(const char *path)
{
    if (g_ninside) dump_inside(path);
    if (!g_nmiss) return;
    /* merge with what is there: the list only grows */
    unsigned old[MAXMISS]; int n = 0;
    FILE *f = fopen(path, "r");
    if (f) { while (n < MAXMISS && fscanf(f, "%x", &old[n]) == 1) n++; fclose(f); }
    f = fopen(path, "w");
    if (!f) return;
    for (int i = 0; i < n; i++) fprintf(f, "%05X\n", old[i]);
    for (int i = 0; i < g_nmiss; i++) {
        int dup = 0;
        for (int k = 0; k < n; k++) if (old[k] == g_miss[i]) dup = 1;
        if (!dup) fprintf(f, "%05X\n", g_miss[i]);
    }
    fclose(f);
    fprintf(stderr, "[dispatch] %d new address(es) for the next build -> %s\n", g_nmiss, path);
}

recomp_fn dispatch_lookup(unsigned lin)
{
    const DispEntry *d = g_game->dispatch;
    int lo = 0, hi = g_game->ndispatch - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (d[mid].addr == lin) return d[mid].fn;
        if (d[mid].addr < lin) lo = mid + 1; else hi = mid - 1;
    }
    return NULL;
}

/* The real return addresses pushed by the calls now running (innermost last): the call sites
 * whose return address the helper reads off the stack (tools/lift.py, real_ret_sites). A callee's
 * ret that pops one of them is returning to its C caller, as with the stand-in FFFFh. A call that
 * finds the list full pushes the stand-in instead. */
#define NREAL 1024
static unsigned g_real[NREAL];
static int g_nreal;
static unsigned saved_real[NREAL];
static int saved_count, saved_sites;
static int g_nsite;                              /* (helper_site_enter) */

void wide_returns_save(void)
{
    saved_count = g_nreal;
    saved_sites = g_nsite;
    memcpy(saved_real, g_real, saved_count * sizeof *g_real);
}
void wide_returns_restore(void)
{
    g_nreal = saved_count;
    g_nsite = saved_sites;
    memcpy(g_real, saved_real, saved_count * sizeof *g_real);
}
int recomp_real_return_push(unsigned lin) { if (g_nreal >= NREAL) return 0; g_real[g_nreal++] = lin; return 1; }
void recomp_real_return_pop(void) { if (g_nreal) g_nreal--; }
/* back past the innermost entry for this call site: entries a callee left (it returned early,
 * a frame unwound past) go with it */
void recomp_real_return_pop_to(unsigned lin)
{
    for (int i = g_nreal - 1; i >= 0; i--)
        if (g_real[i] == lin) { g_nreal = i; return; }
}
int recomp_real_return_is(unsigned seg, unsigned off)
{
    unsigned lin = code_key(seg, off);
    for (int i = g_nreal - 1; i >= 0; i--)
        if (g_real[i] == lin) return 1;
    return 0;
}

int recomp_dispatch(CPU *cpu, unsigned seg, unsigned off)
{
    unsigned lin = code_key(seg, off);
    if (wide_drawing) {
        if (lin >= BIOS_LIN(BIOS_VEC_OFF) && lin < BIOS_LIN(BIOS_VEC_OFF) + 256) {
            wide_interrupt(cpu, lin - BIOS_LIN(BIOS_VEC_OFF));
            cpu->sp += 4;
            uint16_t flags = pop16(cpu);
            cpu->flags = (flags & ~(FLAG_CF | FLAG_ZF)) | (cpu->flags & (FLAG_CF | FLAG_ZF));
            return 1;
        }
        if (lin == BIOS_LIN(XMS_ENTRY_OFF) && cpu->ah == 0x0B) {
            xms_service(cpu);
            cpu->sp += 4;
            return 1;
        }
        if (off == 0xFFFF || recomp_real_return_is(seg, off)) return 1;
        recomp_fn fn = dispatch_lookup(lin);
        if (!fn) {
            if (getenv("DS_WIDE_STATS")) fprintf(stderr, "[wide-service] call %04x:%04x ax=%04x\n", seg,off,cpu->ax);
            wide_abort("indirect call");
        }
        fn(cpu);
        return 1;
    }
    if (lin >= BIOS_LIN(BIOS_VEC_OFF) && lin < BIOS_LIN(BIOS_VEC_OFF) + 0x100) {
        /* A guest handler chaining to the BIOS's (`pushf / call far [old]`
         * or `jmp far [old]`): do the work, then the default handler's iret. */
        /* Services report in CF (and ZF for the keyboard), which the real
         * handlers write into the flags they return to. */
        bios_service(cpu, (int)(lin - BIOS_LIN(BIOS_VEC_OFF)));
        cpu->sp += 4;
        uint16_t keep = FLAG_CF | FLAG_ZF;
        cpu->flags = (pop16(cpu) & ~keep) | (cpu->flags & keep);
        return 1;
    }
    if (lin == BIOS_LIN(XMS_ENTRY_OFF)) {
        xms_service(cpu);
        cpu->sp += 4;                          /* the driver's retf */
        return 1;
    }
    if (lin == 0) return 0;
    /* The real address a call site pushed because the mod's helper reads it off the stack: that
     * callee is returning to its C caller (before anything else reads the code there). */
    if (recomp_real_return_is(seg, off)) return 1;
    /* Borland's int86x builds `int nn / retf [n]` on the stack and far-calls
     * it, so the interrupt comes with a real return address. The game's
     * builds vary: `push bp` before, `mov bp,[bp+d8]` before, `pop bp` after.
     * Run the pieces and the return. */
    {
        unsigned at = SEG_OFF(seg, off);            /* (the bytes there: a module's by its name) */
        int pushed_bp = 0, moved_bp = -1;
        if (cpu->mem[at] == 0x55) { pushed_bp = 1; at++; }
        if (cpu->mem[at] == 0x8B && cpu->mem[at + 1] == 0x6E) { moved_bp = (int8_t)cpu->mem[at + 2]; at += 3; }
        if (cpu->mem[at] == 0xCD) {
            unsigned after = at + 2;
            int pops_bp = cpu->mem[after] == 0x5D;
            if (pops_bp) after++;
            if (cpu->mem[after] == 0xCB || cpu->mem[after] == 0xCA) {
                if (pushed_bp) push16(cpu, cpu->bp);
                if (moved_bp != -1) {
                    unsigned a = ((cpu->ss & 0xFFFF) << 4) + ((cpu->bp + moved_bp) & 0xFFFF);
                    cpu->bp = cpu->mem[a] | (cpu->mem[a + 1] << 8);
                }
                run_guest_interrupt(cpu, cpu->mem[at + 1]);
                if (pops_bp) cpu->bp = pop16(cpu);
                unsigned extra = cpu->mem[after] == 0xCA ? (cpu->mem[after + 1] | (cpu->mem[after + 2] << 8)) : 0;
                cpu->sp += 4 + extra;
                return 1;
            }
        }
    }
    /* Offset FFFF is the return address every lifted call site pushes. Code
     * that pops its own return address and later jumps to it (Borland's
     * _setargv does: `pop [x] ... jmp [x]`) is returning to its C caller. */
    if ((off & 0xFFFF) == 0xFFFF) return 1;
    recomp_fn fn = dispatch_lookup(lin);
    if (!fn) {
        extern int ail_driver_call(CPU *, unsigned, unsigned);
        extern int gus_call(CPU *, unsigned, unsigned);
        if (gus_call(cpu, seg, off)) return 1;
        if (ail_driver_call(cpu, seg, off)) return 1;
        /* Inside an interrupt handler, a jump into the middle of the game's
         * code is the mod's helper sending the game on from the INT it came
         * from: leave the address in CS:IP, and the code after that INT
         * continues there (tools/lift.py, SiteLifter). */
        note_miss(lin);
        return 0;
    }
    if (++g_depth > 2000) { dispatch_backtrace(); fatal("dispatch nested %d deep at %05X", g_depth, lin); }
    fn(cpu);
    g_depth--;
    return 1;
}

void dispatch_reset_depth(void) { g_depth = 0; g_nsite = 0; }

/* The INTs now running, innermost last: the address each one's frame carries, and the stack as it stood before
 * the INT. A handler of the mod's helper that ends in `retf 2`, or in a far jump, comes back through
 * recomp_return, which has to tell a return into the function the INT is in from a jump to an entry point. The
 * entry lists can't say: inside.txt gathers addresses in the middle of functions, and 0.3.2's held the one after
 * the inventory's two-handed test (96EBh:35C1h). The rest of that function was then run as a call and a second
 * time after it, the stack a frame off, and the game closed (2026-12-28).
 * The stack tells: at a return it is back where it stood before the INT, or above it. A handler may also call
 * its INT's own function from the middle (PROBE_ADND_SLOTS, the game's count of spell slots): that call's return
 * address is on the stack, which is lower.
 * And a handler may go on in the helper past its iret: the INT's resume block (tools/lift.py) runs that part,
 * and its return is the same INT's. G_MOVED holds the INT from its end to that call. */
#define NSITE 64
typedef struct { unsigned lin; uint16_t ss, sp; } Site;
static Site g_site[NSITE], g_moved;              /* (lin 0: none) */

static void site_push(Site s) { if (g_nsite < NSITE) g_site[g_nsite] = s; g_nsite++; }
static void site_pop(CPU *cpu)
{
    if (g_nsite <= 0) return;
    g_nsite--;
    g_moved = (Site){0};
    if (g_nsite < NSITE && helper_code(code_key(cpu->cs, cpu->ip))) g_moved = g_site[g_nsite];
}
/* (the INT's frame, three words, is on the stack) */
void helper_site_enter(CPU *cpu) { g_moved = (Site){0}; site_push((Site){code_key(cpu->cs, cpu->ip), cpu->ss, (uint16_t)(cpu->sp + 6)}); }
void helper_site_leave(CPU *cpu) { site_pop(cpu); }

/* Whether a jump to LIN is the return of the INT now running: LIN in its function, not its first address, and
 * the stack back from the handler. */
static int returns_to_site(CPU *cpu, unsigned lin)
{
    if (!g_nsite || g_nsite > NSITE || !game_code(lin)) return 0;
    Site s = g_site[g_nsite - 1];
    if (cpu->ss != s.ss || cpu->sp < s.sp) return 0;
    int in = 0;
    for (int i = 0; i < g_game->nranges && g_game->ranges[i][0] <= lin; i++) {     /* (sorted by start) */
        if (g_game->ranges[i][0] == lin) return 0;
        if (lin < g_game->ranges[i][1] && g_game->ranges[i][0] <= s.lin && s.lin < g_game->ranges[i][1]) in = 1;
    }
    return in;
}

/* A far return to an address that is not the sentinel: to a function's entry
 * it is a tail call; to the middle of the game's code, from inside an
 * interrupt handler, it is the mod's helper returning with `retf 2` or to
 * the address it put in the frame -- CS:IP are left for the code after the
 * INT to act on (tools/lift.py, SiteLifter). */
static int inside_function(unsigned lin)       /* in the middle of a lifted function's code? */
{
    int lo = 0, hi = g_game->nranges - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (g_game->ranges[mid][0] <= lin && lin < g_game->ranges[mid][1]) return 1;
        if (g_game->ranges[mid][0] < lin) lo = mid + 1; else hi = mid - 1;
    }
    return 0;
}

void recomp_return(CPU *cpu, unsigned seg, unsigned off)
{
    unsigned lin = code_key(seg, off);
    /* The lifter's sentinel return offset: the helper, standing in for a
     * routine the game called (rand starts with its INT), returned through
     * that routine's far return to the lifted caller. The function the INT
     * is in returns too (its resume block returns after this). */
    if ((off & 0xFFFF) == 0xFFFF) return;
    /* ... or a real return address a call site pushed for the helper to read (the same) */
    if (recomp_real_return_is(seg, off)) return;
    /* Only into the game's own code (below the video memory): a return into
     * the middle of the helper is a continuation the finder has not seen,
     * which the miss list turns into an entry on the next build. */
    /* ... inside a handler, or from the helper's own code later (its floor
     * probe comes back through a far jump after the game's routine returned
     * to it). */
    if (!dispatch_lookup(lin) && g_game->tsr_cs && (g_in_int || helper_code(code_key(cpu->cs, 0))) && game_code(lin) && inside_function(lin)) {
        static int shown;
        if (shown++ < 200 && getenv("DS_TRACE_INT")) { trace("[dispatch] a handler sends the game on to %04X:%04X (ss:sp %04X:%04X)\n", seg, off, cpu->ss, cpu->sp); dispatch_backtrace(); }
        cpu->cs = (uint16_t)seg; cpu->ip = (uint16_t)off;
        return;
    }
    /* The INT's own function carries on past it, whatever the entry lists hold (helper_site_enter). */
    if (g_game->tsr_cs && returns_to_site(cpu, lin)) { cpu->cs = (uint16_t)seg; cpu->ip = (uint16_t)off; return; }
    Site moved = helper_code(lin) ? g_moved : (Site){0};
    g_moved = (Site){0};
    if (moved.lin) site_push(moved);
    recomp_dispatch(cpu, seg, off);
    if (moved.lin) site_pop(cpu);
    if (!helper_code(lin)) return;
    /* A resume block runs the helper's code this way (a SITE's handler, its INT taken by a resume)
     * and carries on where its iret went: the timer's due ticks go now, as after any INT, or a
     * game loop closed through such a site (Shattered Lands' scene player, the mod's CINE_STEP:
     * its polls all land in the handler, interrupts off) never sees its timer and stalls. */
    irq_if_on(cpu);
}

void dispatch_near(CPU *cpu, unsigned seg, unsigned off)
{
    if (!recomp_dispatch(cpu, seg, off)) cpu->sp += 2;
}

void dispatch_far(CPU *cpu, unsigned seg, unsigned off)
{
    uint16_t s0 = cpu->sp, ss0 = cpu->ss;
    if (!recomp_dispatch(cpu, seg, off)) cpu->sp += 4;
    /* DS_TRACE_INT: a far call whose callee came back with the stack not where a retf leaves it */
    static int dbg = -1; if (dbg < 0) dbg = getenv("DS_TRACE_INT") != NULL;
    if (dbg && (cpu->ss != ss0 || cpu->sp != (uint16_t)(s0 + 4)))
        trace("[dispatch] far call to %04X:%04X came back with ss:sp %04X:%04X, not %04X:%04X (cs:ip now %04X:%04X)\n",
              seg, off, cpu->ss, cpu->sp, ss0, (uint16_t)(s0 + 4), cpu->cs, cpu->ip);
}

void recomp_missing(CPU *cpu, const char *name)
{
    (void)cpu;
    trace("[dispatch] call to unresolved %s\n", name);
}

void recomp_unlifted(CPU *cpu, unsigned lin)
{
    (void)cpu;
    fatal("function %05X could not be lifted", lin);
}

/* The lifted code sets CS:IP to the divide before it calls this. The program goes on (the
 * quotient registers left as they were); the place, the dividend and the likely divisor
 * registers are printed so the divide can be found (DS_DIV0_TRACE=1: where it was called from). */
void recomp_div0(const char *kind)
{
    CPU *c = g_cpu;
    unsigned lin = code_key(c->cs, c->ip);
    const char *fn = g_ring_i ? g_ring[(g_ring_i - 1) & (RING - 1)] : "?";
    static int n;
    if (n++ < 40)
        trace("[cpu] divide error (%s) at %04X:%04X (image %05X) in %s: dx:ax %04X:%04X bx %04X cx %04X si %04X di %04X\n",
              kind, c->cs, c->ip, lin - ((unsigned)g_game->entry_cs << 4), fn,
              c->dx, c->ax, c->bx, c->cx, c->si, c->di);
    if (n <= 4 && getenv("DS_DIV0_TRACE")) dispatch_backtrace();
}

/* ---- where it was -------------------------------------------------------------
 * Every lifted function announces itself (RECOMP_ENTER); the last few hundred
 * names are kept, with how often each was entered, and printed when a run
 * ends by timeout -- which turns "it hangs" into the loop it hangs in. */
static unsigned long g_entered;

static uint16_t g_ring_sp[RING];                 /* SP as each was entered: where the stack goes */

void recomp_enter(const char *fn)
{
    if (wide_drawing) return;
    g_ring_sp[g_ring_i & (RING - 1)] = g_cpu->sp;
    g_ring[g_ring_i++ & (RING - 1)] = fn;
    g_entered++;
    /* The lifter's tick points sit on backward jumps inside a function; a
     * loop that cycles through calls, returns and an INT (the mod's helper
     * waiting for the clock on the game's behalf) never passes one, and
     * starved the timer and the mouse. So time is checked here as well. */
    irq_at_entry(g_cpu, g_entered);
    /* DS_SP_WATCH=<ss>:<sp> (hex): the first time that stack gets below the mark, say how it got there */
    static long watch = -2, watch_ss;
    if (watch == -2) { const char *w = getenv("DS_SP_WATCH"), *c = w ? strchr(w, ':') : NULL;
        watch = c ? strtol(c + 1, NULL, 16) : -1; watch_ss = w ? strtol(w, NULL, 16) : 0; }
    if (watch >= 0 && g_cpu->ss == watch_ss && g_cpu->sp < watch) {
        watch = -1;
        fprintf(stderr, "[sp] %s entered with ss:sp=%04X:%04X, below the watch\n", fn, g_cpu->ss, g_cpu->sp);
        dispatch_backtrace();
        recomp_trace_last(80);
    }
}

/* The functions entered so far, and the last N of them as their addresses
 * (the number after "fn_" in the name; 0 for one without), oldest first:
 * for the status record (bios_status), read from the window's thread. */
unsigned long recomp_entered(void) { return g_entered; }

void recomp_last_entered(uint32_t *out, int n)
{
    unsigned at = g_ring_i;
    for (int k = 0; k < n; k++) {
        const char *nm = (unsigned)(n - k) <= at ? g_ring[(at - (n - k)) & (RING - 1)] : NULL;
        const char *f = nm ? strstr(nm, "fn_") : NULL;
        out[k] = f ? (uint32_t)strtoul(f + 3, NULL, 16) : 0;
    }
}

void recomp_trace_last(int n)
{
    fprintf(stderr, "           after (name:sp):");
    for (int k = n; k >= 1; k--)
        if (g_ring_i >= (unsigned)k) {
            unsigned i = (g_ring_i - k) & (RING - 1);
            const char *nm = g_ring[i], *f = strstr(nm, "fn_");
            fprintf(stderr, " %s:%04X", f ? f + 3 : nm, g_ring_sp[i]);
        }
    fprintf(stderr, "\n");
}

void recomp_trace_dump(const char *why)
{
    fprintf(stderr, "[trace] %s: %lu functions entered; the last %d, oldest first:\n",
            why, g_entered, RING < (int)g_ring_i ? RING : (int)g_ring_i);
    unsigned n = g_ring_i < RING ? g_ring_i : RING;
    const char *prev = NULL; int rep = 0;
    for (unsigned k = 0; k < n; k++) {
        const char *s = g_ring[(g_ring_i - n + k) & (RING - 1)];
        if (prev && s == prev) { rep++; continue; }
        if (rep) fprintf(stderr, "    (x%d)\n", rep + 1);
        fprintf(stderr, "  %s\n", s);
        prev = s; rep = 0;
    }
    if (rep) fprintf(stderr, "    (x%d)\n", rep + 1);
    fprintf(stderr, "[trace] cs=%04X ds=%04X es=%04X ss:sp=%04X:%04X ax=%04X bx=%04X cx=%04X dx=%04X\n",
            g_cpu->cs, g_cpu->ds, g_cpu->es, g_cpu->ss, g_cpu->sp, g_cpu->ax, g_cpu->bx, g_cpu->cx, g_cpu->dx);
}

/* ---- stack audit (tools/lift.py --spcheck) ------------------------------------
 * A function is entered with its return address on the guest stack and must
 * leave having popped it: +2 for a near return, +4 for a far one, plus what a
 * `ret n` clears for its caller. Anything else is a function that took stack
 * it did not own, or left some behind, and everything after it runs on a
 * stack that no longer holds what it pushed. */
void recomp_sp_check(unsigned fn, uint16_t sp0, uint16_t ss0, uint16_t bp0, CPU *cpu)
{
    static int reported;
    if (cpu->ss != ss0) return;                       /* switched stacks */
    int d = (int16_t)(uint16_t)(cpu->sp - sp0);
    if (d >= 2 && d <= 64 && !(d & 1) && cpu->bp == bp0) return;
    if (reported++ < 40)
        fprintf(stderr, "[sp] fn_%05X moved SP by %+d (%04X -> %04X), BP %04X -> %04X\n",
                fn, d, sp0, cpu->sp, bp0, cpu->bp);
}
