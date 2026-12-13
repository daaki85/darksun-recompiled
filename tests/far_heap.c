/* The far heap's upper-memory blocks (runtime/code_names.c's recomp_far_heap), which the translated
 * farmalloc, farfree and farrealloc ask first: "answered here" (1) means the translated routine
 * returns at once, so the answer must also take the caller's far return address off the stack, as
 * the routine's own retf would. That holds in a wide pass too (both games).
 *
 * farrealloc is tested through stand-ins for the three translated routines, which do what Borland's
 * do on a small heap of the test's own: what is not answered up here is theirs, and a block they
 * move comes back through the upper heap's farmalloc and farfree. */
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

static CPU cpu, *at = &cpu;                                 /* the game's, and the one the calls below run on */
static void args(uint16_t a, uint16_t b, uint16_t c, uint16_t d)   /* a far call's frame: the return address, then the arguments */
{
    at->ss = 0x3000; at->sp = 0x800;
    mem_write16(at, at->ss, at->sp + 4, a); mem_write16(at, at->ss, at->sp + 6, b);
    mem_write16(at, at->ss, at->sp + 8, c); mem_write16(at, at->ss, at->sp + 10, d);
}

/* ---- the translated farmalloc, farfree and farrealloc ----
 * Stand-ins for what tools/lift.py makes of Borland's three: each asks recomp_far_heap first and returns
 * at once when that answers, else does Borland's part, here on a heap of the test's own from OWN up (in
 * the guest's memory, as Borland's: a block's paragraphs at seg:0, a word that is 0 for a free one at
 * seg:2, the pointer seg:4). As in Borland's, farrealloc of no block is a call of farmalloc, of size 0 a
 * call of farfree, and a block that grows is never grown in place: a farmalloc of the new size, the old
 * block's bytes (as many as the paragraphs at its seg:0 say), a farfree of the old block. Those are far
 * calls of the translated routines themselves, so they ask recomp_far_heap again. A block that is not
 * this heap's must never get as far as being freed or cut in two here: Borland's would link an upper
 * block's room into its own lists and write its links over the neighbours. And as Borland's, they
 * refuse more than MOST bytes: no pointer, and nothing changed. */
#define OWN 0x4000u
#define MOST 0xFFFECu                                       /* bytes: with the header's 4, in paragraphs, the most a word holds */
static uint16_t own_end;
static void own_reset(uint16_t paras)                       /* the heap again: one free block that long (0: no room at all) */
{
    own_end = (uint16_t)(OWN + paras);
    mem_write16(at, OWN, 0, paras); mem_write16(at, OWN, 2, 0);
}
static int own(uint16_t seg) { return seg >= OWN && seg < own_end; }
static uint16_t arg(CPU *c, unsigned n) { return mem_read16(c, c->ss, (uint16_t)(c->sp + n)); }

static void t_farmalloc(CPU *c)
{
    if (recomp_far_heap(c, 0)) return;
    uint32_t n = arg(c, 4) | (uint32_t)arg(c, 6) << 16, need = (n + 4 + 15) >> 4;
    c->dx = c->ax = 0;
    for (uint16_t s = OWN; n && n <= MOST && s < own_end; s = (uint16_t)(s + mem_read16(c, s, 0))) {
        uint16_t have = mem_read16(c, s, 0);
        if (mem_read16(c, s, 2) || have < need) continue;
        if (have > need) { mem_write16(c, (uint16_t)(s + need), 0, (uint16_t)(have - need)); mem_write16(c, (uint16_t)(s + need), 2, 0); }
        mem_write16(c, s, 0, (uint16_t)need); mem_write16(c, s, 2, 1);
        c->dx = s; c->ax = 4;
        break;
    }
    c->sp += 4;                                             /* its retf */
}

static void t_farfree(CPU *c)
{
    if (recomp_far_heap(c, 1)) return;
    uint16_t seg = arg(c, 6);
    if (seg) {
        assert(own(seg) && mem_read16(c, seg, 2));          /* (a block of this heap, in use) */
        mem_write16(c, seg, 2, 0);
        for (uint16_t s = OWN; s < own_end; ) {             /* free neighbours are one block */
            uint16_t next = (uint16_t)(s + mem_read16(c, s, 0));
            if (next < own_end && !mem_read16(c, s, 2) && !mem_read16(c, next, 2)) mem_write16(c, s, 0, (uint16_t)(next - s + mem_read16(c, next, 0)));
            else s = next;
        }
    }
    c->sp += 4;
}

static void far_call(CPU *c, void (*fn)(CPU *), uint16_t a, uint16_t b)   /* one of the three calls another: two words, a far frame, the words off after */
{
    push16(c, b); push16(c, a); push16(c, 0x00A0); push16(c, 0xFFFF);
    fn(c);
    c->sp += 4;
}

static void t_farrealloc(CPU *c)
{
    if (recomp_far_heap(c, 2)) return;
    uint16_t seg = arg(c, 6), lo = arg(c, 8), hi = arg(c, 10);
    uint32_t n = lo | (uint32_t)hi << 16, need = (n + 4 + 15) >> 4;
    if (!seg) far_call(c, t_farmalloc, lo, hi);
    else if (!n) { far_call(c, t_farfree, 0, seg); c->dx = c->ax = 0; }
    else if (n > MOST) c->dx = c->ax = 0;                   /* (no pointer, and the block as it was) */
    else {
        uint16_t have = mem_read16(c, seg, 0);
        if (need > have) {
            far_call(c, t_farmalloc, lo, hi);
            if (c->dx) {                                    /* (none: no pointer, and the old block as it was) */
                uint16_t to = c->dx;
                memcpy(c->mem + ((uint32_t)to << 4) + 4, c->mem + ((uint32_t)seg << 4) + 4, (uint32_t)have * 16 - 4);
                far_call(c, t_farfree, 0, seg);
                c->dx = to; c->ax = 4;
            }
        } else {
            if (need < have) {                              /* the rest a free block of this heap */
                assert(own(seg));
                mem_write16(c, (uint16_t)(seg + need), 0, (uint16_t)(have - need)); mem_write16(c, (uint16_t)(seg + need), 2, 0);
                mem_write16(c, seg, 0, (uint16_t)need);
            }
            c->dx = seg; c->ax = 4;
        }
    }
    c->sp += 4;
}

/* A far call of one of them as the game makes it: the answer in DX:AX, and the stack as the caller
 * expects it, the return address taken off once by whoever answered. */
static uint32_t call(void (*fn)(CPU *), uint16_t a, uint16_t b, uint16_t c, uint16_t d)
{
    args(a, b, c, d);
    at->dx = at->ax = 0xDEAD;
    fn(at);
    assert(at->ss == 0x3000 && at->sp == 0x804);
    return (uint32_t)at->dx << 16 | at->ax;
}
static uint32_t far_alloc(uint32_t n) { return call(t_farmalloc, (uint16_t)n, (uint16_t)(n >> 16), 0, 0); }
static void far_free(uint32_t p) { call(t_farfree, (uint16_t)p, (uint16_t)(p >> 16), 0, 0); }
static uint32_t far_realloc(uint32_t p, uint32_t n) { return call(t_farrealloc, (uint16_t)p, (uint16_t)(p >> 16), (uint16_t)n, (uint16_t)(n >> 16)); }

#define BYTES(paras) ((uint32_t)(paras) * 16 - 4)           /* the most bytes a block of that many paragraphs holds */
#define FAR(seg) ((uint32_t)(seg) << 16 | 4)                /* the pointer of the block at that segment */
static uint8_t *bytes(uint32_t p) { return at->mem + ((p >> 16) << 4) + (p & 0xFFFF); }
static void fill(uint32_t p, uint32_t n, unsigned mark) { for (uint32_t k = 0; k < n; k++) bytes(p)[k] = (uint8_t)(k * 7 + mark); }
static int filled(uint32_t p, uint32_t n, unsigned mark)
{
    for (uint32_t k = 0; k < n; k++) if (bytes(p)[k] != (uint8_t)(k * 7 + mark)) return 0;
    return 1;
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

    /* ---- farrealloc of an upper block (upper memory here: D000h, 1000h paragraphs, all free again) ---- */
    own_reset(0);                                           /* Borland's heap has no room yet */
    uint32_t a = far_alloc(BYTES(0x400)), b = far_alloc(BYTES(0x400));
    assert(a == FAR(0xD000) && b == FAR(0xD400));
    assert(mem_read16(&cpu, 0xD000, 0) == 0x400);           /* (its paragraphs at seg:0, as on a block of Borland's) */

    uint32_t c = far_realloc(0, BYTES(0x200));              /* no block: a farmalloc, a big one from up here */
    assert(c == FAR(0xD800));
    assert(far_realloc(0, 100) == 0);                       /* ... a small one Borland's (which has no room) */
    own_reset(0x100);
    uint32_t small = far_realloc(0, 100);
    assert(small == FAR(OWN));
    far_free(small);

    assert(far_realloc(c, 0) == 0);                         /* size 0: freed, no pointer, and its room is given out again */
    assert(far_alloc(BYTES(0x200)) == c);

    fill(c, BYTES(0x200), 1);                               /* a smaller size, the same size: where it is, its bytes kept */
    assert(far_realloc(c, BYTES(0x100)) == c && far_realloc(c, BYTES(0x100)) == c);
    assert(far_realloc(c + 0x10, BYTES(0x100)) == c);       /* (the block is told by the segment alone, as Borland's does: its own pointer) */
    assert(filled(c, BYTES(0x100), 1));
    far_free(c);

    fill(a, BYTES(0x400), 2);                               /* it grows, B in its way, a free piece after B: moved there */
    uint32_t d = far_realloc(a, BYTES(0x500));
    assert(d == FAR(0xD800) && filled(d, BYTES(0x400), 2));
    assert(far_alloc(BYTES(0x400)) == a);                   /* ... and the room it had is given out again */

    /* It grows and upper memory has no piece for it (300h paragraphs are free): Borland's own heap has, and
     * the block moves there, as it would have moved within Borland's heap. Its bytes go with it, all of
     * them, even with the paragraphs at seg:0 overwritten (a stray write below the pointer). */
    own_reset(0x2000);
    fill(b, BYTES(0x400), 3);
    mem_write16(&cpu, (uint16_t)(b >> 16), 0, 0x123);
    uint32_t e = far_realloc(b, BYTES(0x480));
    assert(e == FAR(OWN) && filled(e, BYTES(0x400), 3));
    assert(far_alloc(BYTES(0x400)) == b);                   /* (the room it had up here, given out again) */

    /* More bytes than an upper block can have (the size's two words: 11000h, then 10000h, which is not
     * the 0 of its low word): Borland's heap again, the whole size asked of it. And farmalloc of that
     * many is no upper block of its low word's 1000h bytes, though there is room for one now. */
    fill(d, BYTES(0x500), 4);
    uint32_t f = far_realloc(d, 0x11000);
    assert(f == FAR(OWN + 0x480) && filled(f, BYTES(0x500), 4) && mem_read16(&cpu, OWN + 0x480, 0) == 0x1101);
    far_free(f);
    assert(far_alloc(BYTES(0x500)) == d);
    fill(d, BYTES(0x500), 8);
    f = far_realloc(d, 0x10000);
    assert(f == FAR(OWN + 0x480) && filled(f, BYTES(0x500), 8) && mem_read16(&cpu, OWN + 0x480, 0) == 0x1001);
    far_free(f);
    f = far_alloc(0x11000);
    assert(f == FAR(OWN + 0x480) && mem_read16(&cpu, OWN + 0x480, 0) == 0x1101);
    /* More bytes than any heap has, which Borland's refuses: no pointer, the block as it was, and nothing
     * done for the few bytes (or the 0, a free) of such a size's low word, though both heaps have room. */
    fill(a, BYTES(0x400), 5);
    assert(far_alloc(0x100000) == 0 && far_realloc(0, 0xFFFFFFFF) == 0);
    assert(far_realloc(a, 0x100000) == 0 && far_realloc(a, 0xFFFFFFFF) == 0);
    assert(far_alloc(BYTES(0x800)) == FAR(0xD800));         /* (D's room and the free piece after it, one piece now) */

    /* No room anywhere (upper memory is full; so is Borland's heap after this): no pointer, and the block
     * stays as it was, an upper block still. */
    assert(far_alloc(BYTES(0xA7F)) == FAR(OWN + 0x1581));
    assert(far_realloc(a, BYTES(0x480)) == 0);
    assert(filled(a, BYTES(0x400), 5) && mem_read16(&cpu, 0xD000, 0) == 0x400);
    far_free(a);
    assert(far_alloc(BYTES(0x400)) == a);

    /* A block of Borland's heap that grows is Borland's to move, and its farmalloc asks up here first: with
     * room only in upper memory the block moves there, and Borland's frees the old one. */
    far_free(f);
    uint32_t g = far_alloc(100);
    assert(g == FAR(OWN + 0x480));
    fill(g, 100, 6);
    assert(far_alloc(BYTES(0x10FA)) == FAR(OWN + 0x487));   /* (Borland's heap full again) */
    far_free(FAR(0xD800));
    uint32_t h = far_realloc(g, BYTES(0x200));
    assert(h == FAR(0xD800) && filled(h, 100, 6));
    assert(far_alloc(100) == g);

    /* ---- in a wide pass: the memory is a copy of the game's (wide.c's start_pass), thrown away after, and
     * the upper blocks stay the real game's (A, B and H now, 600h paragraphs free after H) ---- */
    static CPU pass;
    uint8_t *copy = malloc(MEM_SIZE), *real = malloc(MEM_SIZE); assert(copy && real);
    own_reset(0x2000);
    fill(a, BYTES(0x400), 7); fill(b, BYTES(0x400), 9);
    memcpy(real, cpu.mem, MEM_SIZE); memcpy(copy, cpu.mem, MEM_SIZE);
    pass = cpu; pass.mem = copy; at = &pass; wide_drawing = 1;

    assert(far_realloc(a, BYTES(0x100)) == a);              /* a smaller size: where it is */
    assert(far_realloc(a + 0x10, BYTES(0x100)) == a);       /* (its own pointer, as outside a pass) */
    /* It grows: the pass may take no upper memory (the free piece is the real game's to give out), so it
     * moves into Borland's heap, the copy's, with its bytes; a farmalloc in a pass goes there too. */
    uint32_t q = far_realloc(a, BYTES(0x600));
    assert(q == FAR(OWN) && filled(q, BYTES(0x400), 7));
    assert(far_alloc(BYTES(0x200)) == FAR(OWN + 0x600));
    q = far_realloc(b, 0x10000);                            /* (10000h bytes, not the 0 of the size's low word) */
    assert(q == FAR(OWN + 0x800) && filled(q, BYTES(0x400), 9) && mem_read16(&pass, OWN + 0x800, 0) == 0x1001);
    assert(far_realloc(b, 0) == 0);                         /* size 0: no pointer */
    assert(far_realloc(h, BYTES(0xC00)) == 0);              /* no room in the copy's heap (7FFh paragraphs): no pointer */
    assert(far_realloc(h, 0x100000) == 0 && far_realloc(h, 0xFFFFFFFF) == 0);   /* (nor for more than any heap has) */
    wide_drawing = 0; at = &cpu;

    assert(!memcmp(real, cpu.mem, MEM_SIZE));               /* nothing of the real game's memory changed */
    far_free(a); far_free(b); far_free(h);                  /* ... and the three are its upper blocks still; freed, */
    assert(far_alloc(BYTES(0xFFF)) == FAR(0xD000));         /* upper memory is one piece: the pass took none of it */
    free(copy); free(real);

    puts("far heap tests passed");
    return 0;
}
