/* The figures' shadows in the wide map's passes. The Obsidian Edition's helpers cast a figure's shadow while the floor is
 * drawn, before the figures are: from the figure's picture if the game has it in memory, else from that frame's shadow as
 * last kept, or another frame's. The game loads no picture of a figure that is far from its own view, so out there in the wide map
 * a figure had no shadow at all, or for a moment another step's (#412). A pass does load them, for the figures it draws after the floor,
 * in its own copy of the memory, which is then thrown away. So what the helper keeps in the copy is noted here, and each pass begins
 * with the shadows of the figures round its view. Only a pass's copy is ever written.
 *
 * The helpers' tables stand in their far block: Shattered Lands' 80 slots of 208 bytes right before the text buffer (SC_SLOT),
 * filled as the floor is drawn; Wake of the Ravager's 64 of 152 right after the rings' 520 bytes, filled as a figure is drawn. A slot: the
 * picture (4 bytes), the frame, its width and bottom row, how many runs (0: not in use), the runs. */
#ifndef WIDE_SHADOWS_H
#define WIDE_SHADOWS_H
#include "wide_sun.h"
#include "wide_things.h"
#include <stdlib.h>
#include <string.h>

enum { SHADOW_SIZE = 208, SHADOWS_KNOWN = 512, SHADOWS_WANTED = 64, SHADOW_TRIES = 3,
       SHADOW_LEFT = 256+72, SHADOW_UP = 256+44 };  /* (a figure this far left of a view or above it: its shadow can't reach in) */
typedef struct { uint8_t *at; int slots, size; unsigned helper; } ShadowTable;
static struct {
    uint64_t key[SHADOWS_KNOWN];            /* (the picture, and above it the frame) */
    uint8_t slot[SHADOWS_KNOWN][SHADOW_SIZE], tries[SHADOWS_KNOWN];     /* (no runs yet: looked for so often in vain) */
    Cut *cut[SHADOWS_KNOWN];                /* (the slot's outline, once it is asked for) */
    int count, next;                        /* (full: the oldest is given up) */
    uint64_t wanted[SHADOWS_WANTED];        /* (the last pass's figures with none) */
    int wanted_count;
} shadows;

/* The helper's table in the pass's memory (AT NULL: no helper, its shadows off, or no such table there). */
static ShadowTable shadow_table(Things g, unsigned helper)
{
    enum { TEXT = 128, PANEL = 140, FAR_BLOCK = 142, RINGS = 246, RINGS_SIZE = 520, AFTER = 1988, ON = 220, ON_RAVAGER = 1960 };
    ShadowTable t = { NULL, g.ravager ? 64 : 80, g.ravager ? 152 : 208, helper }, none = {0};
    if (!helper || helper*16u + 2000 > MEM_SIZE || memcmp(g.cpu->mem + helper*16u, g.ravager ? "DSCLOGR1" : "DSCLOGvf", 8) ||
        !mem_read16(g.cpu, helper, g.ravager ? ON_RAVAGER : ON)) return none;
    unsigned seg = mem_read16(g.cpu, helper, FAR_BLOCK), all = t.slots*t.size;
    unsigned begins = mem_read16(g.cpu, helper, g.ravager ? RINGS : PANEL), ends = mem_read16(g.cpu, helper, g.ravager ? AFTER : TEXT);
    unsigned off = g.ravager ? begins + RINGS_SIZE : ends - all;
    if (!seg || ends < begins + all || off + all > ends || seg*16u + ends > MEM_SIZE) return none;
    t.at = g.cpu->mem + seg*16u + off;
    for (int i = 0; i < t.slots; i++) if (t.at[i*t.size + 7] > (t.size-8)/3) return none;
    return t;
}

static uint64_t shadow_key(const uint8_t *slot)
{
    return slot[0] | slot[1] << 8 | slot[2] << 16 | (uint64_t)slot[3] << 24 | (uint64_t)slot[4] << 32;
}

static int known_shadow(uint64_t key)
{
    for (int i = 0; i < shadows.count; i++) if (shadows.key[i] == key) return i;
    return -1;
}

/* The other frame of KEY's picture with a shadow known that is most like it, which the helper casts instead; -1 none. A frame near it in number
 * can show the creature from another side (a horror as long as it is low), so its size, W by H, counts for more: three frames a dot. */
static int like_shadow(uint64_t key, int w, int h)
{
    int like = -1, nearest = 1 << 16;
    for (int i = 0; i < shadows.count; i++) {
        const uint8_t *slot = shadows.slot[i];
        int apart = abs((int)(shadows.key[i] >> 32) - (int)(key >> 32)) + 3*(abs(slot[5] - w) + abs(slot[6]+1 - h));
        if ((uint32_t)shadows.key[i] != (uint32_t)key || !slot[7] || apart >= nearest) continue;
        like = i;
        nearest = apart;
    }
    return like;
}

/* A place for KEY's shadow, empty. */
static int new_shadow(uint64_t key)
{
    int i = shadows.next;
    shadows.next = (i + 1) % SHADOWS_KNOWN;
    if (shadows.count < SHADOWS_KNOWN) shadows.count++;
    shadows.key[i] = key;
    free(shadows.cut[i]); shadows.cut[i] = NULL;
    shadows.slot[i][7] = shadows.tries[i] = 0;
    return i;
}

/* The shadows the helper keeps in T, noted. */
static void learn_shadows(const ShadowTable *t)
{
    for (int i = 0; i < t->slots; i++) {
        const uint8_t *slot = t->at + i*t->size;
        if (!slot[7]) continue;
        uint64_t key = shadow_key(slot);
        int known = known_shadow(key);
        if (known >= 0 && shadows.slot[known][7]) continue;
        memcpy(shadows.slot[known < 0 ? new_shadow(key) : known], slot, t->size);
    }
}

/* Whether the helper casts thing N's shadow: Shattered Lands' by its table of them, which the Loader fills, Wake's a creature's. */
static int casts_shadow(Things g, unsigned helper, unsigned n)
{
    if (g.ravager) return mem_read8(g.cpu, g.ds - (0x47E0-0x3F49), 0x0C33 + 3*n) == 2;
    return mem_read8(g.cpu, helper, mem_read16(g.cpu, helper, 222) + n/8) >> n%8 & 1;
}

/* Whether the helper can cast it from the picture itself: in memory, and not one of Wake's planar ones (its biggest creatures'). */
static int shadow_from_picture(Things g, unsigned seg, unsigned slot, unsigned frame)
{
    if (!(mem_read8(g.cpu, seg, slot + 0x0E) & 2)) return 0;
    if (!g.ravager) return 1;
    unsigned at = mem_read16(g.cpu, seg, slot + 0x0C)*16u + mem_read16(g.cpu, seg, slot + 0x0A);
    if (at + 10 + frame*4 > MEM_SIZE) return 0;
    const uint8_t *of = g.cpu->mem + at + 6 + frame*4;
    uint32_t shape = at + (of[0] | of[1] << 8 | of[2] << 16 | (uint32_t)of[3] << 24);
    return shape + 4 < MEM_SIZE && g.cpu->mem[shape + 4] != 0xFF;
}

static void want_shadow(uint64_t key)
{
    for (int i = 0; i < shadows.wanted_count; i++) if (shadows.wanted[i] == key) return;
    if (shadows.wanted_count < SHADOWS_WANTED) shadows.wanted[shadows.wanted_count++] = key;
}

/* A shadow that falls another way than the helper's (wide_sun.h): LEAN to the right for each dot up. OUT takes the view's. */
typedef struct { float lean; uint8_t *out; } ShadowFall;

/* Where figure N stands by its next entry in the draw list from E on: the corner of its picture, and whether it looks the other way. Returns the entry
 * after it, or 0. */
static unsigned figure_stands(Things g, DrawList list, unsigned n, unsigned e, int *fx, int *fy, int *mirrored)
{
    unsigned at = thing_at(g, n);
    for (; e < list.count; e++) {
        uint16_t entry = (uint16_t)(list.off + e*8);
        if (mem_read16(g.cpu, list.seg, entry+6) != n) continue;
        unsigned flags = mem_read8(g.cpu, list.seg, entry+5);
        if (flags & 0x10) continue;
        *fx = (int16_t)mem_read16(g.cpu, g.ds, at+3); *fy = (int16_t)mem_read16(g.cpu, g.ds, at+5);
        if (flags & 0x20) {
            *fx = (int16_t)mem_read16(g.cpu, list.seg, entry) - mem_read8(g.cpu, g.ds, at+7);
            *fy = (int16_t)mem_read16(g.cpu, list.seg, entry+2) - (g.ravager ? (int16_t)mem_read16(g.cpu, g.ds, at+8) : mem_read8(g.cpu, g.ds, at+8));
        }
        *mirrored = (flags & 0x80) != 0;
        return e+1;
    }
    return 0;
}

/* The outline of the shadow kept at KNOWN, ready to be drawn from; NULL: none. */
static const Cut *shadow_cut(int known)
{
    if (known < 0 || !shadows.slot[known][7]) return NULL;
    if (!shadows.cut[known]) shadows.cut[known] = cut_of_outline(shadows.slot[known]);
    return shadows.cut[known];
}

/* Figure N's shadow, from the outline kept at KNOWN, on the view at X, Y: where the helper would cast it (SHADOW_OF, FIG_OF). */
static void fall_shadow(Things g, unsigned n, int known, int x, int y, const ShadowFall *fall)
{
    int fx, fy, mirrored;
    DrawList list = draw_list(g);
    const Cut *cut = shadow_cut(known);
    for (unsigned e = 0; cut && (e = figure_stands(g, list, n, e, &fx, &fy, &mirrored)) != 0; )
        sun_figure(fall->out, cut, fx, fy + shadows.slot[known][6], mirrored, fall->lean, x, y);
}

/* The figures there are: what of N's the helper casts a shadow of, by its picture and its frame (0: nobody, or no shadow of it). */
static uint64_t figure_key(Things g, unsigned helper, unsigned n, unsigned *slot, unsigned *step)
{
    unsigned seg = g.ds - (g.ravager ? 0x47E0-0x42A2 : 0x4356-0x3E60), slots = g.ravager ? 0x0CA8 : 0;    /* (the pictures' table) */
    unsigned at = thing_at(g, n), in = mem_read16(g.cpu, g.ds, at + (g.ravager ? 0x10 : 0x0F));
    *step = mem_read8(g.cpu, g.ds, at + (g.ravager ? 0x12 : 0x11));
    *slot = slots + in*16;
    if (mem_read8(g.cpu, g.ds, at) & 0x80 || in >= 512 || !casts_shadow(g, helper, n)) return 0;    /* (80h: not drawn) */
    if (mem_read8(g.cpu, seg, *slot + 9) & 0x80) return 0;      /* (no picture) */
    uint64_t key = g.ravager ? mem_read16(g.cpu, seg, *slot) | (uint32_t)mem_read16(g.cpu, seg, *slot+6) << 16
                             : mem_read16(g.cpu, seg, *slot+6) | (uint32_t)mem_read16(g.cpu, seg, *slot+8) << 16;
    return key | (uint64_t)*step << 32;
}
/* Where the outline of KEY's frame, W by H, is kept, or of the one most like it; -1: none. */
static inline int figure_outline(uint64_t key, int w, int h)
{
    int known = known_shadow(key);
    return known >= 0 && shadows.slot[known][7] ? known : like_shadow(key, w, h);
}

/* T filled with the known shadows of the figures round the view at X, Y, each frame once (or that of the frame most like it,
 * while its own isn't known); and with FALL, not NULL, each cast that way. Returns how many frames in the view itself aren't known, but could be from a pass that draws them. */
static int lend_shadows(Things g, const ShadowTable *t, int x, int y, const ShadowFall *fall)
{
    unsigned seg = g.ds - (g.ravager ? 0x47E0-0x42A2 : 0x4356-0x3E60), count = g.ravager ? RAV_THINGS_MAX : SL_THINGS_MAX;
    uint8_t given[SHADOWS_KNOWN] = {0};
    int lent = 0;
    shadows.wanted_count = 0;
    for (unsigned n = 0; n < count; n++) {
        unsigned slot, step;
        uint64_t key = figure_key(g, t->helper, n, &slot, &step);
        if (!key) continue;
        ThingPlace p = thing_place(g, n);
        int left = fall && fall->lean < 0 ? (int)(SUN_ROWS*-fall->lean) + 1 : 0, right = fall && fall->lean > 1 ? SUN_ROWS : 0;
        if (p.x >= x+320+left || p.x < x-SHADOW_LEFT-right || p.y >= y+200 || p.y < y-SHADOW_UP) continue;
        int known = known_shadow(key), like = figure_outline(key, p.w, p.h);
        if (like >= 0 && fall) fall_shadow(g, n, like, x, y, fall);
        if (like >= 0 && !given[like] && lent < t->slots) memcpy(t->at + lent++*t->size, shadows.slot[like], t->size);
        if (like >= 0) given[like] = 1;
        if ((like < 0 || like != known) && (known < 0 || shadows.tries[known] < SHADOW_TRIES) && p.x < x+320 && p.x + p.w > x && p.y + p.h > y &&
            !shadow_from_picture(g, seg, slot, step)) want_shadow(key);
    }
    while (lent < t->slots) t->at[lent++*t->size + 7] = 0;
    return shadows.wanted_count;
}

/* How many of the last pass's figures with no shadow of their frame have one now; the others are looked for a few times more.
 * (Shattered Lands lets go of a picture in the pass itself to make room for the next, so not each is learned.) */
static int found_shadows(void)
{
    int found = 0;
    for (int i = 0; i < shadows.wanted_count; i++) {
        int known = known_shadow(shadows.wanted[i]);
        if (known < 0) known = new_shadow(shadows.wanted[i]);
        if (shadows.slot[known][7]) found++;
        else shadows.tries[known]++;
    }
    return found;
}
#endif
