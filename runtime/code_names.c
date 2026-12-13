/*
 * code_names.c - the overlays' code under names of its own, and the game's big far-heap blocks in
 * the upper memory that frees (code_names.h says why and how the names work).
 *
 * At start the image's modules (GameDesc.code_names: name, the segment the image gave the module,
 * its size) are copied to the shadow past the XMS pool and their old place is cleared: upper memory
 * from the helper's end (or C000h) to F000h, and the top of conventional memory where some modules
 * sat below the video memory, which is the game's again (its PSP's top goes back to A000h).
 *
 * Then Borland's farmalloc, farfree and farrealloc (tools/lift.py hooks their entries) come here
 * first: a block of BIG_BLOCK bytes or more is served from the upper memory the helper has not
 * taken, as plain real-mode memory (any normalised pointer into it is right), with the header
 * Borland's own blocks carry (the size in paragraphs at seg:0, the pointer at seg:4) so the game's
 * guard-byte wrappers work on it unchanged. Smaller blocks, and big ones when the upper memory is
 * full, go to Borland's heap as before, and so does an upper block that farrealloc must grow when
 * there is no room for it up here (borland_moves). DS_FAR_HEAP=0 sends every block there.
 */
#include "runtime.h"
#include "wide.h"
#include "xms.h"
#include <stdlib.h>
#include <string.h>

_Static_assert(DS_CODE_SHADOW == MEM_SIZE + XMS_KB * 1024u, "the shadow is past the XMS pool");

uint32_t g_code_base[DS_CODE_N];
uint32_t *ds_code_base = g_code_base;
static uint16_t g_code_old[DS_CODE_N];       /* the image's segment of the module with this name (0: none) */
/* The paragraphs the modules' code left: memory again (the far heap's blocks, a sound driver loaded
 * into one), never code. Their linear addresses are the lifted modules' keys, so an address there
 * reached by a plain segment gets a key no function has (CODE_FREED set): a driver's routine at
 * C9F0:27D4 is the driver's, not the module function that sat at CC6D4. */
#define CODE_FREED 0x40000000u
static uint8_t g_freed[0x11000 / 8];

static int freed(unsigned lin) { return lin < 0x110000 && (g_freed[lin >> 7] >> ((lin >> 4) & 7) & 1); }

void code_names_reset(void)
{
    for (unsigned k = 0; k < DS_CODE_N; k++) { g_code_base[k] = (DS_CODE_LO + k) << 4; g_code_old[k] = 0; }
    memset(g_freed, 0, sizeof g_freed);
}

unsigned code_key(unsigned seg, unsigned off)
{
    unsigned k = (seg & 0xFFFF) - DS_CODE_LO;
    if (k < DS_CODE_N && g_code_old[k]) return ((unsigned)g_code_old[k] << 4) + (off & 0xFFFF);
    unsigned lin = ((seg & 0xFFFF) << 4) + (off & 0xFFFF);
    return freed(lin) ? lin | CODE_FREED : lin;
}

uint16_t code_name_of(uint16_t seg)
{
    for (unsigned k = 0; k < DS_CODE_N; k++) if (g_code_old[k] && g_code_old[k] == seg) return (uint16_t)(DS_CODE_LO + k);
    return seg;
}

static uint32_t g_shadow_lo, g_shadow_hi;
void code_shadow_range(uint32_t *lo, uint32_t *hi) { *lo = g_shadow_lo; *hi = g_shadow_hi; }

void code_names_setup(CPU *cpu)
{
    code_names_reset();
    if (!g_game->ncode_names) return;
    uint32_t low = 0xA0000;                   /* the lowest module below the video memory */
    for (int i = 0; i < g_game->ncode_names; i++) {
        uint32_t name = g_game->code_names[i][0], old = g_game->code_names[i][1], size = g_game->code_names[i][2];
        uint32_t lin = old << 4;
        if (name - DS_CODE_LO >= DS_CODE_N || lin + size > MEM_SIZE) { trace("[code] module %u: name %04X out of range\n", i, name); continue; }
        memcpy(cpu->mem + DS_CODE_SHADOW + lin, cpu->mem + lin, size);
        memset(cpu->mem + lin, 0, size);
        for (uint32_t q = lin >> 4; q < (lin + size + 15) >> 4; q++) g_freed[q >> 3] |= (uint8_t)(1u << (q & 7));
        g_code_base[name - DS_CODE_LO] = DS_CODE_SHADOW + lin;
        g_code_old[name - DS_CODE_LO] = (uint16_t)old;
        if (!g_shadow_hi || DS_CODE_SHADOW + lin < g_shadow_lo) g_shadow_lo = DS_CODE_SHADOW + lin;
        if (DS_CODE_SHADOW + lin + size > g_shadow_hi) g_shadow_hi = DS_CODE_SHADOW + lin + size;
        if (lin < low) low = lin;
    }
    for (int i = 0; i < g_game->ncode_refs; i++) {     /* stubs' far jumps, the modules' descriptors */
        unsigned a = g_game->code_refs[i];
        uint16_t v = (uint16_t)(cpu->mem[a] | cpu->mem[a + 1] << 8), n = code_name_of(v);
        cpu->mem[a] = (uint8_t)n; cpu->mem[a + 1] = (uint8_t)(n >> 8);
    }
    /* the game's memory runs to the video memory again (the PSP's "first segment past ours") */
    uint32_t p = (uint32_t)g_game->psp << 4;
    uint16_t top = (uint16_t)(cpu->mem[p + 2] | cpu->mem[p + 3] << 8);
    if (low < 0xA0000 && top == low >> 4) { cpu->mem[p + 2] = 0x00; cpu->mem[p + 3] = 0xA0; }
    trace("[code] %d overlay modules under their own names; the game's memory ends at A000h\n", g_game->ncode_names);
}

/* ---- big far-heap blocks in upper memory ---- */
#define BIG_BLOCK 2048u                       /* bytes: a request this big or bigger goes up */
#define NBLOCKS 256
static struct { uint16_t seg, paras, used; } g_blk[NBLOCKS];   /* the region, in order, free and used */
static int g_nblk = -1;                       /* -1: not set up yet; 0: no region */
static uint16_t g_lo, g_hi;
static unsigned g_up_now, g_up_most;          /* paragraphs given out now, at most */

int dos_umb_rest(uint16_t *start, uint16_t *paras);   /* dos.c: what the helper left of upper memory */

static void heap_setup(void)
{
    uint16_t s = 0, n = 0;
    g_nblk = 0;
    const char *e = getenv("DS_FAR_HEAP");
    if ((e && *e == '0') || !g_game->ncode_names || !dos_umb_rest(&s, &n) || n < 0x100) return;
    g_lo = s; g_hi = (uint16_t)(s + n);
    g_blk[0].seg = s; g_blk[0].paras = n; g_blk[0].used = 0; g_nblk = 1;
    trace("[heap] the game's big blocks go to upper memory %04X-%04X (%u bytes)\n", g_lo, g_hi, (unsigned)n * 16);
}

static uint16_t up_alloc(uint16_t paras)
{
    for (int i = 0; i < g_nblk; i++) {
        if (g_blk[i].used || g_blk[i].paras < paras) continue;
        if (g_blk[i].paras > paras) {
            if (g_nblk == NBLOCKS) return 0;
            memmove(&g_blk[i + 2], &g_blk[i + 1], (size_t)(g_nblk - i - 1) * sizeof g_blk[0]);
            g_nblk++;
            g_blk[i + 1].seg = (uint16_t)(g_blk[i].seg + paras);
            g_blk[i + 1].paras = (uint16_t)(g_blk[i].paras - paras);
            g_blk[i + 1].used = 0;
            g_blk[i].paras = paras;
        }
        g_blk[i].used = 1;
        g_up_now += paras;
        if (g_up_now > g_up_most) g_up_most = g_up_now;
        return g_blk[i].seg;
    }
    return 0;
}

static int up_find(uint16_t seg)
{
    for (int i = 0; i < g_nblk; i++) if (g_blk[i].used && g_blk[i].seg == seg) return i;
    return -1;
}

static void up_free(int i)
{
    g_blk[i].used = 0;
    g_up_now -= g_blk[i].paras;
    if (i + 1 < g_nblk && !g_blk[i + 1].used) {           /* with the free one after it */
        g_blk[i].paras = (uint16_t)(g_blk[i].paras + g_blk[i + 1].paras);
        memmove(&g_blk[i + 1], &g_blk[i + 2], (size_t)(g_nblk - i - 2) * sizeof g_blk[0]);
        g_nblk--;
    }
    if (i > 0 && !g_blk[i - 1].used) {                    /* and the one before */
        g_blk[i - 1].paras = (uint16_t)(g_blk[i - 1].paras + g_blk[i].paras);
        memmove(&g_blk[i], &g_blk[i + 1], (size_t)(g_nblk - i - 1) * sizeof g_blk[0]);
        g_nblk--;
    }
}

static uint32_t stack32(CPU *cpu, unsigned at)
{
    return mem_read16(cpu, cpu->ss, (uint16_t)(cpu->sp + at)) | (uint32_t)mem_read16(cpu, cpu->ss, (uint16_t)(cpu->sp + at + 2)) << 16;
}

/* a block for N bytes, Borland's header written: its segment, or 0 */
static uint16_t big_block(CPU *cpu, uint32_t n)
{
    if (n < BIG_BLOCK || n > 0xFFF0u - 4u) return 0;
    uint16_t paras = (uint16_t)((n + 4 + 15) >> 4), seg = up_alloc(paras);
    if (!seg) return 0;
    mem_write16(cpu, seg, 0, paras);          /* Borland's header: the block's paragraphs, then its link */
    mem_write16(cpu, seg, 2, 0);
    if (getenv("DS_HEAP_TRACE")) trace("[heap] %u bytes at %04X:0004 (upper memory: %u bytes given out)\n", (unsigned)n, seg, g_up_now * 16);
    return seg;
}

/* farrealloc of upper block I to N bytes, more than it has, with no piece for it up here (a pass
 * takes none): left to Borland's own farrealloc (the answer 0, "not answered here"). Borland's never
 * grows a block where it is: it asks its farmalloc for the new size, copies the old block (as many
 * paragraphs as the word at seg:0 says) and farfrees it, and those are calls of the hooked routines,
 * so they come here again. The new block is one of Borland's own heap then, or none: no pointer, and
 * the old block as it was. The old block is freed from this list by that farfree (kept, in a pass).
 * The paragraphs are written again first, as this list has them, since Borland's code goes by that
 * word: it is how much it copies, and with one not smaller than the new size's it would keep the block
 * where it is or cut it in two, the links of its own heap written over the neighbours up here. So
 * only a block that grows is ever left to it. */
static int borland_moves(CPU *cpu, int i, uint32_t n)
{
    mem_write16(cpu, g_blk[i].seg, 0, g_blk[i].paras);
    if (getenv("DS_HEAP_TRACE")) trace("[heap] %04X:0004 grows to %u bytes: Borland's farrealloc moves it\n", g_blk[i].seg, (unsigned)n);
    return 0;
}

/* A wide pass (wide.c) runs the game's drawing in a copy of its memory, thrown away after; this block
 * list is the host's, the real game's. So a pass never changes it: its farmalloc goes to Borland's own heap
 * (in the copy), its farfree of an upper block keeps the block (the real game still owns it), and its
 * farrealloc of one answers in place, or, for more bytes than the block has, leaves it to Borland's
 * (borland_moves): the bytes go to a block of Borland's heap in the copy, and the upper block is kept. */
static int pass_far_heap(CPU *cpu, int kind)
{
    if (kind == 0) return 0;
    uint16_t off = mem_read16(cpu, cpu->ss, (uint16_t)(cpu->sp + 4)), seg = mem_read16(cpu, cpu->ss, (uint16_t)(cpu->sp + 6));
    int i = seg >= g_lo && seg < g_hi ? up_find(seg) : -1;
    if (i < 0) return 0;                      /* (one of Borland's, or NULL: Borland's own, in the copy) */
    if (kind == 2) {
        uint32_t n = stack32(cpu, 8);
        if (!n) cpu->dx = cpu->ax = 0;        /* (freed: no pointer, the block kept as farfree's) */
        else if (n <= 0xFFF0u - 4u && ((n + 4 + 15) >> 4) <= g_blk[i].paras) { cpu->dx = seg; cpu->ax = off; }
        else return borland_moves(cpu, i, n);
    }
    cpu->sp += 4;                             /* the far return the caller's call pushed (as recomp_far_heap's own answers) */
    return 1;
}

int recomp_far_heap(CPU *cpu, int kind)
{
    if (g_nblk < 0) heap_setup();
    if (!g_nblk) return 0;
    if (wide_drawing) return pass_far_heap(cpu, kind);
    if (kind == 0) {                          /* farmalloc(unsigned long n) */
        uint16_t seg = big_block(cpu, stack32(cpu, 4));
        if (!seg) return 0;
        cpu->dx = seg; cpu->ax = 4;
    } else if (kind == 1) {                   /* farfree(void far *p) */
        uint16_t seg = mem_read16(cpu, cpu->ss, (uint16_t)(cpu->sp + 6));
        int i = seg >= g_lo && seg < g_hi ? up_find(seg) : -1;
        if (i < 0) return 0;
        up_free(i);
    } else {                                  /* farrealloc(void far *p, unsigned long n) */
        uint16_t off = mem_read16(cpu, cpu->ss, (uint16_t)(cpu->sp + 4)), seg = mem_read16(cpu, cpu->ss, (uint16_t)(cpu->sp + 6));
        uint32_t n = stack32(cpu, 8);
        if (!seg && !off) {                   /* (NULL: a farmalloc) */
            uint16_t s = big_block(cpu, n);
            if (!s) return 0;
            cpu->dx = s; cpu->ax = 4;
        } else {
            int i = seg >= g_lo && seg < g_hi ? up_find(seg) : -1;
            if (i < 0) return 0;              /* (one of Borland's: its own) */
            uint16_t have = g_blk[i].paras;
            if (!n) { up_free(i); cpu->dx = cpu->ax = 0; }
            else if (n <= 0xFFF0u - 4u && ((n + 4 + 15) >> 4) <= have) {   /* it fits where it is */
                cpu->dx = seg; cpu->ax = 4;
            } else {
                uint16_t s = n >= BIG_BLOCK ? big_block(cpu, n) : 0;
                if (!s) return borland_moves(cpu, i, n);   /* (into Borland's heap, or no block and the old one stays) */
                else {
                    uint32_t keep = (uint32_t)have * 16 - 4;
                    if (keep > n) keep = n;
                    memmove(cpu->mem + ((uint32_t)s << 4) + 4, cpu->mem + ((uint32_t)seg << 4) + 4, keep);
                    up_free(up_find(seg));
                    cpu->dx = s; cpu->ax = 4;
                }
            }
        }
    }
    cpu->sp += 4;                             /* the far return the caller's call pushed */
    return 1;
}

/* For the Loader and the logs: the upper memory the game's big blocks have now and at most. */
void far_heap_report(unsigned *now, unsigned *most, unsigned *size)
{
    *now = g_up_now * 16; *most = g_up_most * 16;
    *size = g_nblk > 0 ? (unsigned)(g_hi - g_lo) * 16 : 0;
}

/* At the end of a run (host.c): what the game's big blocks took of upper memory. */
void far_heap_log(void)
{
    if (g_nblk <= 0) return;
    unsigned largest = 0;
    for (int i = 0; i < g_nblk; i++) if (!g_blk[i].used && g_blk[i].paras > largest) largest = g_blk[i].paras;
    fprintf(stderr, "[heap] upper memory %04X-%04X: %u bytes given out now, %u at most, %u free (largest piece %u)\n",
            g_lo, g_hi, g_up_now * 16, g_up_most * 16, (unsigned)(g_hi - g_lo - g_up_now) * 16, largest * 16);
}
