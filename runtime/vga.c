/*
 * vga.c - a VGA, at the level of its registers and planes.
 *
 * Dark Sun draws in Mode X: mode 13h with chain-4 turned off, so video memory
 * is four 64 KB planes, a byte address names four pixels, and the Map Mask,
 * the write modes and the latches decide what a write does. Copies between
 * two places in video memory go through the latches (write mode 1), and the
 * page shown is the CRTC's start address. All of that is modelled; text modes
 * are not drawn.
 */
#include "wide.h"
#include "paints.h"
#include <stdlib.h>
#include <string.h>

/* The redraw pass can access only the sequencer and graphics banks and the aperture.
 * Select their private copy on the game thread. The display thread (vga_render, vga_pointer_at) names
 * the live VGA itself and never looks here. Not _Thread_local: MinGW's GCC emulates that with a call into
 * the system, and the lifted code comes through here for every byte of the picture it reads or writes. */
typedef struct {
    uint8_t plane[4][65536], tag[4][65536], latch[4], latch_tag[4];
    uint8_t seq[8], seq_i, gc[16], gc_i;
    int tag_on;
} Planes;
static Planes live, work;
static Planes *planes = &live;
#define g_plane (planes->plane)
#define g_tag (planes->tag)
#define g_latch (planes->latch)
#define g_latch_tag (planes->latch_tag)
#define g_seq (planes->seq)
#define g_seq_i (planes->seq_i)
#define g_gc (planes->gc)
#define g_gc_i (planes->gc_i)
#define g_tag_on (planes->tag_on)
/* The passes' marks beside their planes (own_colors.h): what is being drawn, and each dot's. */
DotMark wide_own_mark;
static DotMark own[4][65536];
SoftPairs wide_soft_pairs;
static struct { unsigned far_seg, light, ghosts, ghost_plane; int read_at; } soft;
/* The same for the windows, which the game draws by itself: the number a dot was given and what it is shown as (own_ink; 0: itself), for as long as the
 * dot isn't drawn anew. A copy inside video memory takes them along. In a pass only while it is asked for (wide_vga_ink). A dot is marked just before
 * the game draws it, with the frame's turn (1 to 255) until the write comes: any other write, or one of another frame's, wipes a shine.
 * (The number alone let an item's shine come back on an empty slot, a cloak or the stone wherever a dot of theirs had it: Daaki's recording,
 * 30 December 2026. An own color stays with its number: Wake of the Ravager wipes the words off its bar with a plain fill of the bar's stone.) */
static uint32_t live_ink[4][65536], work_ink[4][65536], latched_ink[4];     /* (the turn, the number, then 16 bits of what it is shown as) */
/* A missile is drawn on the page not shown and goes to the other a plane at a time, a word read and then written: the last reads' inks,
 * for the writes that come next with the same plane and number. */
static struct { uint32_t ink[2]; uint8_t plane[2], reads, writes; } moved;
static uint32_t ink_turn = 1;
static inline int is_shine(uint16_t ink) { return ink >= SHINE_FIRST && ink < PAINT_FIRST; }
static int work_inked, work_shines;
/* The dots of a blow's burst on the game's own pages (PORT_DAMAGE_BURST), until they are drawn over. A copy inside video memory takes them along. */
static uint8_t live_burst[4][65536], latched_burst[4];
static int burst_on;
void vga_burst(int on) { burst_on = on != 0; }
static unsigned g_row_at[240];
void vga_tag(int on)
{
    if (on == g_tag_on) return;
    g_tag_on = on;
    if (planes == &live) wide_pointer_tag(on);
}
static uint8_t g_crtc[32], g_crtc_i;
static uint8_t g_attr[32], g_attr_i, g_attr_flip;
static uint8_t g_dac[256][3];
static uint8_t g_dac_w, g_dac_r, g_dac_c, g_dac_rc;
static uint8_t g_misc = 0x63;
static int g_mode = 3;
volatile unsigned long g_vga_frames;

void mem_watch_init(void);

void vga_init(void)
{
    mem_watch_init();
    memset(g_plane, 0, sizeof g_plane);
    g_seq[2] = 0x0F; g_seq[4] = 0x0E;
    g_gc[5] = 0x40; g_gc[6] = 0x05; g_gc[8] = 0xFF;
    g_crtc[0x13] = 40; g_crtc[0x09] = 0x41; g_crtc[0x14] = 0x40; g_crtc[0x17] = 0xA3;
    g_crtc[0x12] = 0x8F; g_crtc[0x07] = 0x1F;
    for (int i = 0; i < 256; i++) g_dac[i][0] = g_dac[i][1] = g_dac[i][2] = (uint8_t)(i >> 2);
}

void vga_set_mode(CPU *cpu, int mode)
{
    (void)cpu;
    g_mode = mode;
    trace("[vga] mode %02Xh\n", mode);
    vga_init();
    /* (The BIOS shows a new mode from the start of video memory. Wake of the Ravager's films are drawn there, and
     * with the map's second page still on show at that moment the whole film was black.) */
    g_crtc[0x0C] = g_crtc[0x0D] = 0;
    if (mode == 0x13) {
        g_seq[4] = 0x0E;            /* chain-4 */
        g_crtc[0x14] = 0x40;        /* doubleword */
        g_crtc[0x17] = 0xA3;
    }
}

int vga_mode(void) { return g_mode; }

static int chain4(void) { return (g_seq[4] & 0x08) != 0; }
static int live_chain4(void) { return (live.seq[4] & 0x08) != 0; }

/* ---- memory ------------------------------------------------------------------ */
static uint8_t alu(uint8_t v, uint8_t latch)
{
    switch ((g_gc[3] >> 3) & 3) {
    case 1: return v & latch;
    case 2: return v | latch;
    case 3: return v ^ latch;
    }
    return v;
}

/* Both VGA latch copies and reads into a saved rectangle must see the
 * background. Keep the pointer out of both pages from the first write. */
static inline void put_pixel(int p, uint16_t a, uint8_t colour, uint8_t tag)
{
    if (g_tag_on && planes == &live && wide_pointer_pixel(a, p, colour)) return;
    g_plane[p][a] = colour;
    g_tag[p][a] = tag;
    if (planes == &work) own[p][a] = wide_own_mark;
    else live_burst[p][a] = (uint8_t)burst_on;
    if (planes == &live && g_tag_on) return;           /* (the pointer: what is under it comes back) */
    uint32_t *ink = planes == &live ? &live_ink[p][a] : &work_ink[p][a];
    if (*ink >> 24 && *ink >> 16 == (ink_turn << 8 | colour)) *ink &= 0xFFFFFF;
    else if (*ink >> 24 || is_shine((uint16_t)*ink)) *ink = 0;
    if (planes == &live && moved.writes < moved.reads) {
        int k = moved.writes++;
        if (moved.plane[k] == p && moved.ink[k] >> 16 == colour) *ink = moved.ink[k];
    }
}

static void planar_write(uint16_t a, uint8_t val)
{
    uint8_t mask = g_seq[2] & 0x0F;
    int wm = g_gc[5] & 3;
    if (wm == 1) {                                     /* latch copy */
        for (int p = 0; p < 4; p++) if (mask & (1 << p)) {
            put_pixel(p, a, g_latch[p], g_tag_on ? g_tag_on : g_latch_tag[p]);
            if (planes == &live && !g_tag_on) {
                live_ink[p][a] = latched_ink[p] >> 24 ? 0 : latched_ink[p];
                live_burst[p][a] |= latched_burst[p];
            }
        }
        return;
    }
    uint8_t bitmask = g_gc[8];
    int rot = g_gc[3] & 7;
    if (rot) val = (uint8_t)((val >> rot) | (val << (8 - rot)));
    for (int p = 0; p < 4; p++) {
        if (!(mask & (1 << p))) continue;
        uint8_t v;
        if (wm == 0) {
            v = (g_gc[1] & (1 << p)) ? ((g_gc[0] & (1 << p)) ? 0xFF : 0x00) : val;
            v = alu(v, g_latch[p]);
            v = (uint8_t)((v & bitmask) | (g_latch[p] & ~bitmask));
        } else if (wm == 2) {
            v = (val & (1 << p)) ? 0xFF : 0x00;
            v = alu(v, g_latch[p]);
            v = (uint8_t)((v & bitmask) | (g_latch[p] & ~bitmask));
        } else {
            uint8_t bm = (uint8_t)(val & bitmask);
            v = (g_gc[0] & (1 << p)) ? 0xFF : 0x00;
            v = (uint8_t)((v & bm) | (g_latch[p] & ~bm));
        }
        put_pixel(p, a, v, g_tag_on);
    }
}

static uint8_t planar_read(uint16_t a)
{
    if (planes == &work) soft.read_at = a;
    for (int p = 0; p < 4; p++) { g_latch[p] = g_plane[p][a]; g_latch_tag[p] = g_tag[p][a]; }
    if (planes == &live) for (int p = 0; p < 4; p++) { latched_ink[p] = live_ink[p][a]; latched_burst[p] = live_burst[p][a]; }
    if (g_gc[5] & 0x08) {                              /* colour compare */
        uint8_t r = 0;
        for (int bit = 0; bit < 8; bit++) {
            int match = 1;
            for (int p = 0; p < 4; p++) {
                if (!(g_gc[7] & (1 << p))) continue;
                if (((g_plane[p][a] >> bit) & 1) != ((g_gc[2] >> p) & 1)) match = 0;
            }
            if (match) r |= (uint8_t)(1 << bit);
        }
        return r;
    }
    int plane = g_gc[4] & 3;
    if (planes == &live) {
        if (moved.writes || moved.reads == 2) moved.reads = moved.writes = 0;
        moved.plane[moved.reads] = (uint8_t)plane;
        moved.ink[moved.reads++] = live_ink[plane][a];
    }
    return g_plane[plane][a];
}

/* DS_WATCH=<linear hex>: report writes to one address, with who made them */
uint32_t g_watch = 0xFFFFFFFFu;               /* (a game module reads it too: dsmodule.h) */
void mem_watch_init(void)
{
    const char *e = getenv("DS_WATCH");
    if (e) g_watch = (uint32_t)strtoul(e, NULL, 16);
}
extern void dispatch_backtrace(void);

/* Every ordinary RAM access goes through these two hooks too. Keep the
 * VGA paths out of line so their register saves only run for VGA addresses. */
unsigned ravager_video_writes;   /* (ravager_object: an object the game drew without a native blit) */
/* The helper changes dots where they lie: a plane at a time it reads one, looks its number up in a table and writes what it finds
 * at the same place. The registers say which table: DS:BX a shadow's, FS the far block's and BP the dot for dust, BH the
 * see-through figure's dot. (Rings and marked squares are drawn through the same tables, but not with these.) The mark the dot at A of plane P
 * then has, or its plain one. */
static uint16_t ink_of(uint32_t ink, uint8_t number) { return ink >> 16 == number ? (uint16_t)ink : 0; }
/* The mark of a dot painted over NUMBER. */
static inline DotMark paint_mark(uint16_t ink, uint8_t number) { return OWN_AREA | number | (DotMark)ink << MARK_PAINT; }
static DotMark soft_mark(CPU *cpu, uint32_t addr, unsigned p, uint8_t val)
{
    uint16_t a = (uint16_t)(addr - 0xA0000);
    uint8_t was = work.plane[p][a];
    DotMark mark = own[p][a];
    /* (a painted dot the game drew by itself: wide_vga_own would come too late) */
    if (work_shines && !work_inked && !(mark & (OWN_NUMBER | OWN_AREA | MARK_SHINE))) {
        uint16_t ink = ink_of(work_ink[p][a], was);
        if (ink >= PAINT_FIRST) mark |= paint_mark(ink, was);
    }
#define FAR_BYTE(seg, off) (cpu->mem[seg_off(seg, (uint16_t)(off))])
    if (cpu->fs == soft.far_seg && addr == cpu->es*16u + cpu->bp) {
        uint8_t once = FAR_BYTE(soft.far_seg, soft.light + was);
        if (once && val == once) { soft_learn(&wide_soft_pairs, was, val); return soft_dusted(mark, was, 1); }
        if (once && val == FAR_BYTE(soft.far_seg, soft.light + once)) { soft_learn(&wide_soft_pairs, was, val); return soft_dusted(mark, was, 2); }
    }
    if (cpu->ds == soft.far_seg && val == FAR_BYTE(cpu->ds, cpu->bx + was)) { soft_learn(&wide_soft_pairs, was, val); return soft_shaded(mark, was); }
    if (soft.ghosts && (cpu->fs == soft.ghosts || cpu->gs == soft.ghosts) && (cpu->bx & 255) == was) {
        unsigned at = a - (cpu->es - 0xA000u)*16u;
        uint32_t ghost = see_through_dot(cpu, (int)(at % 80*4 + p), (int)(at / 80), soft.ghost_plane == p);
        soft.ghost_plane = p;
        if (ghost) return soft_ghosted(mark, was, ghost);
    }
#undef FAR_BYTE
    return wide_own_mark;
}

static __attribute__((noinline)) int video_write(CPU *cpu, uint32_t addr, uint8_t val)
{
    ravager_video_writes++;
    uint16_t a = (uint16_t)(addr - 0xA0000);
    /* A film uses chained mode 13h. Its pointer still belongs to the layer. */
    if (chain4()) { put_pixel(a & 3, a >> 2, val, 0); return 1; }
    if (planes == &work && soft.far_seg && a == soft.read_at && !(g_gc[5] & 3)) {
        unsigned p = g_gc[4] & 3;
        DotMark mark = g_seq[2] == 1u << p ? soft_mark(cpu, addr, p, val) : wide_own_mark;
        planar_write(a, val);
        own[p][a] = mark;
        return 1;
    }
    planar_write(a, val);
    return 1;
}

int recomp_mem_write8(CPU *cpu, uint32_t addr, uint8_t val)
{
    if ((addr & ~1u) == (g_watch & ~1u)) {
        trace("[watch] %05X <- %02X\n", addr, val);
        dispatch_backtrace();
    }
    if (addr < 0xA0000 || addr >= 0xB0000) return 0;
    return video_write(cpu, addr, val);
}

static __attribute__((noinline)) int video_read(uint32_t addr, uint8_t *out)
{
    uint16_t a = (uint16_t)(addr - 0xA0000);
    if (chain4()) { *out = g_plane[a & 3][a >> 2]; return 1; }
    *out = planar_read(a);
    return 1;
}

int recomp_mem_read8(CPU *cpu, uint32_t addr, uint8_t *out)
{
    (void)cpu;
    if (addr < 0xA0000 || addr >= 0xB0000) return 0;
    return video_read(addr, out);
}

/* ---- ports --------------------------------------------------------------------- */
/* The vertical retrace, 70 times a second: the last RETRACE_US of each frame. The games wait for one by reading port 3DAh
 * over and over (1980:2A74 in Shattered Lands, its twin in Wake of the Ravager). Between two of those reads the program
 * does work of its own (tick_poll, bios.c), which can take longer than a retrace lasts: the retrace came and went unseen,
 * and the game waited for the next one, or the one after. The 15 retraces a bag stands shut before it opens took up to
 * three times as long. So the retraces that passed during that work are shown at the next reads, one after another, each
 * with a read between that shows none: the wait is as long as on a PC, whatever the program did meanwhile.
 * Only for a game that was reading the port: one that was drawing meanwhile waits for the next retrace, as on a PC. */
#define FRAME_US 14286
#define RETRACE_US 1400
#define READING_US 200                                   /* (a loop on the port reads it far more often than this) */
static uint64_t g_status_read;                           /* when port 3DAh was last read, or the work after that read ended */
static unsigned g_retraces_hidden;                       /* those that passed meanwhile, not shown yet */
static int g_in_retrace;                                 /* what the last read showed */
static uint64_t retraces_begun(uint64_t t) { return (t + RETRACE_US) / FRAME_US; }

void vga_was_away(uint64_t from, uint64_t to)
{
    if (!g_status_read || from - g_status_read > READING_US) return;
    g_retraces_hidden += (unsigned)(retraces_begun(to) - retraces_begun(g_status_read));
    g_status_read = to;
}

uint8_t vga_port_in(uint16_t port)
{
    switch (port) {
    case 0x3C4: return g_seq_i;
    case 0x3C5: return g_seq[g_seq_i & 7];
    case 0x3CE: return g_gc_i;
    case 0x3CF: return g_gc[g_gc_i & 15];
    case 0x3D4: return g_crtc_i;
    case 0x3D5: return g_crtc[g_crtc_i & 31];
    case 0x3C0: return g_attr_i;
    case 0x3C1: return g_attr[g_attr_i & 31];
    case 0x3CC: return g_misc;
    case 0x3C7: return 0;
    case 0x3C8: return g_dac_w;
    case 0x3C9: {
        uint8_t v = g_dac[g_dac_r][g_dac_rc];
        if (++g_dac_rc == 3) { g_dac_rc = 0; g_dac_r++; }
        return v; }
    case 0x3DA: case 0x3BA: {
        uint64_t now = host_us(), t = now % FRAME_US;
        uint8_t v = 0;
        int retrace = t >= FRAME_US - RETRACE_US;
        if (now - g_status_read > READING_US) g_retraces_hidden = 0;
        g_status_read = now;
        if (g_retraces_hidden) {
            retrace = !g_in_retrace;
            g_retraces_hidden -= (unsigned)retrace;
        }
        g_in_retrace = retrace;
        if (retrace) { v |= 0x09; }
        else if ((t % 32) < 6) v |= 0x01;          /* horizontal blanking */
        g_attr_flip = 0;
        static int was;
        if ((v & 8) && !was) g_vga_frames++;
        was = v & 8;
        return v; }
    }
    return 0xFF;
}

void vga_port_out(uint16_t port, uint8_t val)
{
    switch (port) {
    case 0x3C4: g_seq_i = val; break;
    case 0x3C5: g_seq[g_seq_i & 7] = val; break;
    case 0x3CE: g_gc_i = val; break;
    case 0x3CF: g_gc[g_gc_i & 15] = val; break;
    case 0x3D4: case 0x3B4: g_crtc_i = val; break;
    case 0x3D5: case 0x3B5: g_crtc[g_crtc_i & 31] = val; break;
    case 0x3C0:
        if (!g_attr_flip) g_attr_i = val; else g_attr[g_attr_i & 31] = val;
        g_attr_flip ^= 1; break;
    case 0x3C2: g_misc = val; break;
    case 0x3C7: g_dac_r = val; g_dac_rc = 0; break;
    case 0x3C8: g_dac_w = val; g_dac_c = 0; break;
    case 0x3C9:
        g_dac[g_dac_w][g_dac_c] = val & 0x3F;
        if (++g_dac_c == 3) { g_dac_c = 0; g_dac_w++; }
        break;
    }
}

/* ---- the picture ----------------------------------------------------------------- */
#include "font8x16.h"

/* Text mode (the character transfer utility runs in mode 3): 80x25 cells of
 * character and attribute at B800:0000, drawn 8x16 into 640x400 with the
 * CGA's sixteen colours; the cursor from the BIOS data area (0040:0050, its
 * shape at 0040:0060, bit 5 of the start line hiding it). */
static const uint32_t CGA[16] = {
    0xFF000000, 0xFF0000AA, 0xFF00AA00, 0xFF00AAAA, 0xFFAA0000, 0xFFAA00AA, 0xFFAA5500, 0xFFAAAAAA,
    0xFF555555, 0xFF5555FF, 0xFF55FF55, 0xFF55FFFF, 0xFFFF5555, 0xFFFF55FF, 0xFFFFFF55, 0xFFFFFFFF,
};

int vga_text_mode(void) { return g_mode <= 3 || g_mode == 7; }

static void render_text(uint32_t *rgba)
{
    const uint8_t *m = g_cpu->mem;
    extern uint8_t *bios_text_mem(CPU *);
    const uint8_t *cell = bios_text_mem(g_cpu);
    int cx = m[0x450], cy = m[0x451];
    int cur_start = m[0x461] & 0x1F, cur_end = m[0x460] & 0x1F, cur_on = !(m[0x461] & 0x20);
    for (int row = 0; row < 25; row++)
        for (int col = 0; col < 80; col++) {
            uint8_t ch = cell[(row * 80 + col) * 2], at = cell[(row * 80 + col) * 2 + 1];
            uint32_t fg = CGA[at & 15], bg = CGA[(at >> 4) & 7];
            const unsigned char *gl = FONT8X16[ch];
            for (int y = 0; y < 16; y++) {
                unsigned bits = gl[y];
                if (cur_on && row == cy && col == cx && y >= cur_start && y <= cur_end) bits = 0xFF;
                uint32_t *o = rgba + (row * 16 + y) * 640 + col * 8;
                for (int x = 0; x < 8; x++) o[x] = (bits & (0x80 >> x)) ? fg : bg;
            }
        }
}

/* (A pass may read the palette, Ravager's at a whole redraw: its read
 * position is put back with the planes.) */
static uint8_t saved_dac_r, saved_dac_rc;
void wide_vga_begin(void)
{
    if (planes == &live) { saved_dac_r = g_dac_r; saved_dac_rc = g_dac_rc; }
    work = live; planes = &work;
    if (work_shines) memset(work_ink, 0, sizeof work_ink);
    work_shines = 0;
}
void wide_vga_end(void) { planes = &live; g_dac_r = saved_dac_r; g_dac_rc = saved_dac_rc; }
void wide_vga_mark(int tag) { memset(work.tag, 0, sizeof work.tag); work.tag_on = tag; }

/* Copy a complete 16x16 atlas tile in VGA write mode one, four pixels per
 * plane byte. Let the guest handle clipped tiles and other VGA modes. */
unsigned ravager_native_tiles;
int ravager_tile(CPU *cpu)
{
    if (!wide_world_terrain || chain4() || (g_gc[5] & 3)) return 0;
    uint16_t off = mem_read16(cpu,cpu->ss,cpu->sp+4);
    uint16_t seg = mem_read16(cpu,cpu->ss,cpu->sp+6);
    unsigned a[10];
    for (int i=0; i<10; i++) a[i] = mem_read16(cpu,seg,off+2*i);
    if (a[0]<0xA000 || a[0]>=0xB000 || (a[2]!=0xA000 && a[2]!=0xA400) ||
        a[1]!=320 || a[3]!=320 || a[8]!=16 || a[9]!=16 || ((a[4]|a[6]) & 3)) return 0;
    unsigned src=(a[0]-0xA000)*16 + a[5]*80 + a[4]/4;
    unsigned dst=(a[2]-0xA000)*16 + a[7]*80 + a[6]/4;
    if (src+1204>65536 || dst+1204>65536 || (src<dst+1204 && dst<src+1204)) return 0;
    for (unsigned p=0; p<4; p++) {
        for (unsigned r=0; r<16; r++) {
            memcpy(g_plane[p]+dst+80*r, g_plane[p]+src+80*r, 4);
            memcpy(g_tag[p]+dst+80*r, g_tag[p]+src+80*r, 4);
            memset(own[p]+dst+80*r, 0, 4*sizeof **own);
            memset(work_ink[p]+dst+80*r, 0, 4*sizeof **work_ink);
        }
        g_latch[p] = g_plane[p][src+1203];
        g_latch_tag[p] = g_tag[p][src+1203];
    }
    g_seq_i=2; g_seq[2]=15; g_gc_i=5;
    cpu->flags &= ~FLAG_DF;
    ravager_native_tiles++;
    return 1;
}

/* COLORS: what each dot is shown as (own_ink; 0: itself), or NULL. MIRRORED: its left side to the right. */
void wide_vga_sprite(unsigned page, int x, int y, unsigned w, unsigned h, const uint8_t *pixels, const uint16_t *colors, int mirrored)
{
    int left = x < 0 ? -x : 0, top = y < 0 ? -y : 0;
    int right = x+(int)w > 320 ? 320-x : (int)w;
    int bottom = y+(int)h > 200 ? 200-y : (int)h;
    for (int row = top; row < bottom; row++) {
        unsigned base = (page-0xA000)*16 + (y+row)*80;
        for (int col = left; col < right; col++) {
            unsigned at = row*w + (mirrored ? w-1-col : (unsigned)col), sx = x+col;
            if (!pixels[at]) continue;
            work.plane[sx&3][base+(sx>>2)] = pixels[at];
            work_ink[sx&3][base+(sx>>2)] = 0;
            own[sx&3][base+(sx>>2)] = wide_own_mark | (!colors || !colors[at] ? 0 : colors[at] >= PAINT_FIRST ? paint_mark(colors[at], pixels[at]) : colors[at] >= SHINE_FIRST ? shine_mark(colors[at] - SHINE_FIRST) : (DotMark)(OWN_NUMBER | (colors[at] & 255u)));
        }
    }
}

/* The game is about to draw a frame, marked or not. */
void wide_vga_frame(void) { ink_turn = ink_turn % 255 + 1; }
int wide_vga_inked(void) { return wide_enabled() && (planes == &live || work_inked); }
void wide_vga_ink(int on) { work_inked = on; if (on) memset(work_ink, 0, sizeof work_ink); }

/* The game is about to draw this frame itself on the place whose dot 0, 0 is at ORIGIN and whose rows are PITCH bytes, inside CLIP
 * (left, top, right, bottom): its dots' marks. */
void wide_vga_inks(unsigned origin, int pitch, int x, int y, unsigned w, unsigned h, const uint8_t *pixels, const uint16_t *colors, int mirrored,
                   const int clip[4])
{
    int pointer = planes == &live && g_tag_on;          /* (an item on the pointer, say: it isn't drawn on this page) */
    uint32_t (*ink)[65536] = planes == &live ? live_ink : work_ink;
    if (ink == work_ink) work_shines = 1;
    for (int row = 0; row < (int)h; row++) {
        if (y+row < clip[1] || y+row > clip[3]) continue;
        unsigned base = origin + (unsigned)((y+row)*pitch);
        for (int col = 0; col < (int)w; col++) {
            int sx = x+col;
            unsigned at = (unsigned)row*w + (mirrored ? w-1-(unsigned)col : (unsigned)col);
            if (sx < clip[0] || sx > clip[2] || !pixels[at]) continue;
            if (pointer) wide_pointer_painted((base+((unsigned)sx>>2)) & 65535, sx&3, pixels[at], colors[at] >= PAINT_FIRST ? colors[at] : 0);
            else ink[sx&3][(base+((unsigned)sx>>2)) & 65535] = colors[at] ? ink_turn << 24 | (uint32_t)pixels[at] << 16 | colors[at] : 0;
        }
    }
}

/* What the dots of the pass's page are shown as. */
void wide_vga_page_inks(int seg, uint16_t *inks)
{
    unsigned base = (seg - 0xA000) * 16u;
    for (int i = 0; i < 64000; i++) inks[i] = ink_of(work_ink[i & 3][base + (i >> 2)], work.plane[i & 3][base + (i >> 2)]);
}

void wide_vga_page(int seg, uint8_t *pixels)
{
    unsigned base = (seg - 0xA000) * 16u;
    for (int i = 0; i < 64000; i++) pixels[i] = work.plane[i & 3][base + (i >> 2)];
}

void wide_vga_own(int seg, DotMark *marks)
{
    unsigned base = (seg - 0xA000) * 16u;
    for (int i = 0; i < 64000; i++) marks[i] = own[i & 3][base + (i >> 2)];
    /* (the magic items and the colors of their own of what the game drew by itself) */
    if (work_shines && !work_inked) for (int i = 0; i < 64000; i++) {
        uint16_t ink = ink_of(work_ink[i & 3][base + (i >> 2)], work.plane[i & 3][base + (i >> 2)]);
        if (!ink || marks[i] & (OWN_NUMBER | SOFT_ALL)) continue;
        if (ink >= PAINT_FIRST) marks[i] = (marks[i] & OWN_FIGURE) | paint_mark(ink, (uint8_t)(work_ink[i & 3][base + (i >> 2)] >> 16));
        else if (ink >= SHINE_FIRST) marks[i] = (marks[i] & OWN_FIGURE) | shine_mark(ink - SHINE_FIRST);
        else if (ink >= OWN_FIRST && ink < LIFT_FIRST) marks[i] = (marks[i] & OWN_FIGURE) | OWN_NUMBER | (ink & 255u);
    }
}

void wide_vga_soft(unsigned far_seg, unsigned light, unsigned ghosts)
{
    soft.far_seg = far_seg; soft.light = light; soft.ghosts = ghosts;
    soft.read_at = -1; soft.ghost_plane = 4;
}

void wide_vga_soften(CPU *cpu, int seg, int (*shade)(DotMark *marks, const uint8_t *numbers))
{
    static DotMark marks[64000];
    static uint8_t pixels[64000];
    if (!soft.far_seg) return;
    unsigned base = (seg - 0xA000) * 16u;
    wide_vga_own(seg, marks);
    wide_vga_page(seg, pixels);
    int shaded = shade && shade(marks, pixels);
    if (!soft_floor(marks, pixels, cpu->mem + soft.far_seg*16u + soft.light) && !shaded) return;
    for (int i = 0; i < 64000; i++) own[i & 3][base + (i >> 2)] = marks[i];
}

/* The portrait rail underneath a name about to wrap on the drawing page. */
void wide_vga_portrait_rows(unsigned page,int y,uint8_t rows[7][48])
{
    unsigned base=(page-0xa000)*16+y*80;
    for (int j=0;j<7;j++) for (int x=0;x<48;x++)
        rows[j][x]=live.plane[x&3][base+j*80+(x>>2)];
}

void wide_vga_mask(int seg, uint8_t *mask)
{
    unsigned base = (seg - 0xA000) * 16u;
    for (int i = 0; i < 64000; i++) mask[i] = work.tag[i & 3][base + (i >> 2)];
}

/* CRTC line compare restarts addressing at zero below the split. Both the
 * native display and the live centre must follow the same scanlines. */
static int scanline_height(void)
{
    return (g_crtc[9] & 31) + 1 + ((g_crtc[9] >> 7) & 1);
}

static int split_row(void)
{
    unsigned compare = g_crtc[0x18] | ((g_crtc[7] & 16) << 4) | ((g_crtc[9] & 64) << 3);
    return (compare + 1) / scanline_height();
}

static unsigned row_address(int y, unsigned start, unsigned pitch, int split)
{
    return y >= split ? (unsigned)(y - split) * pitch : start + (unsigned)y * pitch;
}

/* Pel panning: the picture 0 to 3 dots to the left, beside the start address's steps of 4. Wake of the Ravager shakes the
 * screen with both (F253:0000 in its image), for one: the dying Tarrasque's roar. Of the wide screen it is for a picture
 * shown as the game's own screen, not for the map's. */
static int wide_pan;
void wide_vga_pan(int on) { wide_pan = on; }
static unsigned pel_pan(int on) { return on && !live_chain4() ? (g_attr[0x13] & 7u) >> 1 : 0; }

/* A scene drawn over the wide map: its page as it stands, and how far the shaking has moved it, for the whole window to move. */
static int wide_steady;
void wide_vga_steady(int on) { wide_steady = on; }
static unsigned shown_start(void) { return ((unsigned)g_crtc[12] << 8) | g_crtc[13]; }
static unsigned steady_start(void) { return wide_steady ? (shown_start() + 0x2000) & 0xC000 : shown_start(); }
void wide_vga_shaken(int *dx, int *dy)
{
    int off = (int16_t)(uint16_t)(shown_start() - ((shown_start() + 0x2000) & 0xC000)) * 4 + (int)pel_pan(1);
    *dy = -((off + 320*100 + 160) / 320 - 100);
    *dx = -(off + *dy*320);
}

void wide_vga_live(uint8_t *pixels, uint8_t *pointer)
{
    unsigned start = steady_start();
    unsigned pitch = g_crtc[0x13] * 2u;
    int split = split_row();
    unsigned pan = pel_pan(wide_pan);
    for (int y = 0; y < 200; y++) {
        unsigned row = row_address(y, start, pitch, split);
        for (int x = 0; x < 320; x++) {
            unsigned at = (row + (((unsigned)x + pan) >> 2)) & 65535;
            pixels[y*320 + x] = live.plane[(x + pan) & 3][at];
            pointer[y*320 + x] = live.tag[(x + pan) & 3][at];
        }
    }
}

/* Which dots of the game's picture are a blow's burst. */
void wide_vga_live_burst(uint8_t *burst)
{
    unsigned start = steady_start();
    unsigned pitch = g_crtc[0x13] * 2u;
    int split = split_row();
    unsigned pan = pel_pan(wide_pan);
    for (int y = 0; y < 200; y++) {
        unsigned row = row_address(y, start, pitch, split);
        for (int x = 0; x < 320; x++) burst[y*320 + x] = live_burst[(x + pan) & 3][(row + (((unsigned)x + pan) >> 2)) & 65535];
    }
}

int wide_vga_film(void) { return live_chain4(); }

void wide_vga_live_inks(uint16_t *inks)
{
    unsigned start = steady_start();
    unsigned pitch = g_crtc[0x13] * 2u;
    int split = split_row();
    unsigned pan = pel_pan(wide_pan);
    for (int y = 0; y < 200; y++) {
        unsigned row = row_address(y, start, pitch, split);
        for (int x = 0; x < 320; x++) {
            unsigned at = (row + (((unsigned)x + pan) >> 2)) & 65535;
            inks[y*320 + x] = ink_of(live_ink[(x + pan) & 3][at], live.plane[(x + pan) & 3][at]);
        }
    }
}

void wide_vga_live_paints(uint32_t *paints)
{
    unsigned start = steady_start();
    unsigned pitch = g_crtc[0x13] * 2u;
    int split = split_row();
    unsigned pan = pel_pan(wide_pan);
    for (int y = 0; y < 200; y++) {
        unsigned row = row_address(y, start, pitch, split);
        for (int x = 0; x < 320; x++) {
            uint32_t ink = live_ink[(x + pan) & 3][(row + (((unsigned)x + pan) >> 2)) & 65535];
            paints[y*320 + x] = !(ink >> 24) && (ink & 0xFFFF) >= PAINT_FIRST ? ink : 0;
        }
    }
}

void wide_vga_palette(uint32_t *pal)
{
    for (int i = 0; i < 256; i++) {
        /* 6-bit DAC to 8 bits as DOSBox does (v << 2 | v >> 4): a rounding of v * 255 / 63 puts
           many colours one shade below DOSBox's, so pictures could not be compared exactly. */
#define DAC8(v) ((((uint32_t)(v) & 63u) << 2) | (((uint32_t)(v) & 63u) >> 4))
        uint32_t r = DAC8(g_dac[i][0]), g = DAC8(g_dac[i][1]), b = DAC8(g_dac[i][2]);
#undef DAC8
        pal[i] = 0xFF000000u | (r << 16) | (g << 8) | b;
    }
}

void vga_render(uint32_t *rgba, int *w, int *h)
{
    int W = 320, H = 200;
    if (vga_text_mode()) { render_text(rgba); *w = 640; *h = 400; return; }
    unsigned start = ((unsigned)g_crtc[0x0C] << 8) | g_crtc[0x0D];
    unsigned pitch = g_crtc[0x13] * 2u;                 /* bytes per line, byte mode */
    unsigned vde = g_crtc[0x12] | ((g_crtc[0x07] & 0x02) << 7) | ((g_crtc[0x07] & 0x40) << 3);
    if (vde) H = (int)(vde + 1) / scanline_height();
    if (H > 240 || H < 100) H = 200;
    int lc_line = split_row();
    unsigned pan = pel_pan(1);
    uint32_t pal[256];
    wide_vga_palette(pal);
    for (int y = 0; y < H; y++) {
        unsigned row = row_address(y, start, pitch, lc_line);
        g_row_at[y] = row;
        for (int x = 0; x < W; x++) {
            uint8_t c;
            if (live_chain4()) {
                unsigned o = (start * 4 + (unsigned)y * 320 + (unsigned)x) & 0xFFFF;
                c = live.plane[o & 3][(o >> 2) & 0xFFFF];
            } else {
                c = live.plane[(x + pan) & 3][(row + (((unsigned)x + pan) >> 2)) & 0xFFFF];
            }
            rgba[y * W + x] = pal[c];
        }
    }
    *w = W; *h = H;
    if (!live_chain4()) {
        wide_texts_overlay(rgba, W, H, pal);
        panel_overlay(rgba, W, H, pal);
    }
}

/* For panel.c: whether the byte of the planes at screen pixel (x, y) of the picture vga_render
 * just made is the game's pointer's (vga_tag): the row's address as the render took it (the start
 * address, or 0 below the line compare's split) */
int vga_pointer_at(int x, int y)
{
    if (y < 0 || y >= 240) return 0;
    return live.tag[x & 3][(g_row_at[y] + (unsigned)(x >> 2)) & 0xFFFF];
}

void vga_save_bmp(const char *path)
{
    static uint32_t px[WIDE_OUTPUT_W * WIDE_OUTPUT_H];
    int w, h;
    if (wide_present(px)) { w = WIDE_OUTPUT_W; h = WIDE_OUTPUT_H; }
    else vga_render(px, &w, &h);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    uint32_t sz = 54 + (uint32_t)(w * h * 3);
    uint8_t hd[54] = {'B', 'M'};
    memcpy(hd + 2, &sz, 4); hd[10] = 54; hd[14] = 40;
    int32_t ww = w, hh = -h; memcpy(hd + 18, &ww, 4); memcpy(hd + 22, &hh, 4);
    hd[26] = 1; hd[28] = 24;
    fwrite(hd, 1, 54, f);
    for (int i = 0; i < w * h; i++) {
        uint8_t b[3] = {(uint8_t)px[i], (uint8_t)(px[i] >> 8), (uint8_t)(px[i] >> 16)};
        fwrite(b, 1, 3, f);
    }
    fclose(f);
}

/* The planes kept and put back (the creation board's pick buttons: the game's windows leave their
 * picture on the screen when they close, as the mod's helpers' SCR_KEEP has it) */
static uint8_t kept_plane[4][65536], kept_tag[4][65536];
void vga_keep(void) { memcpy(kept_plane, live.plane, sizeof kept_plane); memcpy(kept_tag, live.tag, sizeof kept_tag); }
void vga_back(void) { memcpy(live.plane, kept_plane, sizeof kept_plane); memcpy(live.tag, kept_tag, sizeof kept_tag); }
