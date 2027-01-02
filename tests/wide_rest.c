/* A map pass that takes too long, and the map after it (wide_pass_tick, map_when_rested in runtime/wide.c; #377).
 * On a busy computer a sound pass took over half a second by the clock, and the wide map gave way to the small
 * plain picture; on a still map (a fight that waits for the player's move) no flip came to bring it back. Now the
 * pass's own processor time decides, with a longer limit by the clock, and after the rest a tick draws the map
 * the last flip asked for. Both games; the real wide_flip, wide_sample_windows and redraw, on a clock of the test's,
 * the games' drawing replaced by one that takes as long as the test says. */
#define main ravager_wide_main
#define host_us fixture_clock
#include "ravager_wide.c"
#undef main
#undef host_us
uint64_t host_us(void);
uint64_t host_thread_us(void);
#include "../runtime/wide.c"

int g_recomp_tick_budget, g_in_int;
uint16_t recomp_enter_ip;
static uint64_t clock_us = 1000000, own_us;
uint64_t host_us(void) { return clock_us; }
uint64_t host_thread_us(void) { return own_us; }
int bios_game_level(void) { return 1; }
void wide_dos_reset(void) {}
void wide_xms_reset(void) {}
void wide_returns_save(void) {}
void wide_returns_restore(void) {}
void panel_hide_in_pass(CPU *copy) { (void)copy; }
void wide_vga_begin(void) {}
void wide_vga_end(void) {}
void wide_vga_mark(int on) { (void)on; }
void wide_vga_own(int page, DotMark *out) { (void)page; memset(out, 0, 64000 * sizeof *out); }
DotMark wide_own_mark;
SoftPairs wide_soft_pairs;
void wide_vga_soft(unsigned far_seg, unsigned light, unsigned ghosts) { (void)far_seg; (void)light; (void)ghosts; }
void wide_vga_soften(CPU *c, int page, int (*shade)(DotMark *, const uint8_t *)) { (void)c; (void)page; (void)shade; }
static uint8_t live_page[64000];
void wide_vga_ink(int on) { (void)on; }
void wide_vga_page_inks(int page, uint16_t *out) { (void)page; memset(out, 0, 64000 * sizeof *out); }
int wide_vga_film(void) { return 0; }
void wide_vga_live_inks(uint16_t *out) { memset(out, 0, 64000 * sizeof *out); }
void wide_vga_live_paints(uint32_t *out) { memset(out, 0, 64000 * sizeof *out); }
void wide_vga_mask(int page, uint8_t *out) { (void)page; memset(out, 0, 64000); }
void wide_vga_page(int page, uint8_t *out) { (void)page; memset(out, 7, 64000); }
static int panned, steadied, shaken_x, shaken_y;
void wide_vga_pan(int on) { panned = on; }
void wide_vga_steady(int on) { steadied = on; }
void wide_vga_shaken(int *dx, int *dy) { *dx = shaken_x; *dy = shaken_y; }
void wide_vga_live(uint8_t *out, uint8_t *tags) { memcpy(out, live_page, 64000); memset(tags, 0, 64000); }
static uint8_t live_burst[64000];
void wide_vga_live_burst(uint8_t *out) { memcpy(out, live_burst, 64000); }
void wide_vga_palette(uint32_t *out) { memset(out, 0, 256 * sizeof *out); }

unsigned ravager_native_tiles;
void vga_render(uint32_t *out, int *w, int *h) { (void)out; *w = *h = 0; }
int recomp_mem_write8(CPU *c, uint32_t at, uint8_t v) { (void)c; (void)at; (void)v; return 0; }

static int passes, slow, slow_own;       /* (how long the next pass takes, by the clock and of its own; 0: 3 ms) */
static void drawing(CPU *c)
{
    passes++;
    clock_us += 3000; own_us += 3000;
    for (int t = 0; t < slow; t += 10000) {
        clock_us += 10000;
        own_us += slow_own ? 10000 : 100;
        wide_pass_tick(c);
    }
}
static void nothing(CPU *c) { (void)c; }
static void word(unsigned at, int v) { cpu.mem[ds*16 + at] = (uint8_t)v; cpu.mem[ds*16 + at + 1] = (uint8_t)(v >> 8); }

/* The game's ticks for MS, a millisecond apart, with no flip; whether the map was ready after them. */
static int stood_still(int ms)
{
    for (int i = 0; i < ms; i++) { clock_us += 1000; wide_sample_windows(&cpu); }
    return map.ready;
}

/* A blow's splash over the status box (#382): grey (20) with words (21, 22) in a box of 40 by 10 at the top left, and
 * the mark's red (90). */
enum { BOX_GREY = 20, BOX_WORD, BOX_SHADOW, SPLASH = 90 };
static void words(uint8_t *page, int at) { for (int i = 0; i < 12; i++) { page[2*320 + at + i] = BOX_WORD; page[3*320 + at + i] = BOX_SHADOW; } }
static void empty_box(uint8_t *page) { for (int y = 0; y < 10; y++) memset(page + y*320, BOX_GREY, 40); }
static int box_marks(void) { int n = 0; for (int i = 0; i < 64000; i++) n += box_mark(i, live_page[i]); return n; }
static void status_box(void)
{
    memset(box, 0, sizeof box); memset(map.ui, 0, sizeof map.ui);
    for (int y = 0; y < 10; y++) { memset(box + y*320, 1, 40); memset(map.ui + y*320, 1, 40); }
    empty_box(live_page); empty_box(map.ui_colour);
    words(live_page, 2); words(map.ui_colour, 2);
    take_status();
    assert(!box_marks());

    empty_box(map.ui_colour); words(map.ui_colour, 20);       /* (the hit points changed, the box not painted yet) */
    take_status();
    assert(!box_marks() && box_under[2*320 + 2] == BOX_WORD);

    for (int y = 0; y < 5; y++) memset(live_page + y*320, SPLASH, 8);     /* (and the splash on it, over a word) */
    take_status();
    assert(box_marks() == 40 && box_under[2*320 + 2] == BOX_WORD && box_under[2*320 + 20] == BOX_GREY);

    empty_box(live_page); words(live_page, 20);               /* (painted anew: the splash is gone, the new words are in) */
    take_status();
    assert(!box_marks() && box_under[2*320 + 20] == BOX_WORD && box_under[2*320 + 2] == BOX_GREY);

    empty_box(live_page); words(live_page, 28);               /* (words the game never drew for us aren't a mark) */
    take_status();
    assert(!box_marks() && box_under[2*320 + 28] == BOX_WORD);
    memset(box, 0, sizeof box); memset(map.ui, 0, sizeof map.ui); memset(live_page, 7, sizeof live_page);
    box_known = 0;
}

/* A blow's burst by night, over a figure: a mark whole. A number that is just what stands there, or that passes for its shade
 * or its light by night, left a hole in the burst and in its damage. What the burst doesn't cover is compared as before. */
static void burst_by_night(void)
{
    enum { X = 200, Y = 100, SKIN = 7, DARK = 57, RED = 90, SAME = 57, AS_SHADE = 58, I = Y*320 + X };
    memset(live_page, DARK, sizeof live_page);
    memset(map.ui, 0, sizeof map.ui);
    for (int r = 0; r < crop_h; r++) for (int c = 0; c < crop_w; c++) { map.visible[r][c] = 1; map.world[r][c] = SKIN; lit[r][c] = DARK; marks[r][c] = 0; }
    night = 1; soft_on = 1;
    for (int b = 0; b < NIGHT_BANDS; b++) for (int i = 0; i < 256; i++) night_bands[b][i] = (uint8_t)(i + 50 + b);
    live_page[I] = RED; live_page[I+1] = SAME; live_page[I+2] = AS_SHADE; live_page[I+3] = AS_SHADE;
    memset(live_burst + I, 1, 3);
    take_overlay();
    assert(overlay_valid);
    assert(overlay[I] && overlay_colour[I] == RED);
    assert(overlay[I+1] && overlay_colour[I+1] == SAME);
    assert(overlay[I+2] && overlay_colour[I+2] == AS_SHADE);
    assert(!overlay[I+3] && !overlay[I+4]);
    memset(live_burst, 0, sizeof live_burst);
    memset(live_page, DARK, sizeof live_page);
    take_overlay();
    for (int i = 0; i < 5; i++) assert(!overlay[I+i]);
    night = 0; soft_on = 0;
}

/* A blow's burst (a mark, BURST) over a figure that breathes: there at once and gone at once, though the figure's own
 * dots glide from step to step (wide_ease.h). Eased with them it lost half of its 0.4 seconds to coming and going. */
static void burst_over_breathing(void)
{
    enum { X = 200, Y = 100, SKIN = 7, BREATH = 9, BURST = 90, I = Y*320 + X };
    static uint32_t pal[512];
    static uint8_t nowhere[64000];
    for (int i = 0; i < 256; i++) pal[i] = 0xFF000000 | i * 0x010101u;
    int x = inset_x + X, y = inset_y + Y;
    map.visible[y][x] = 1; map.world[y][x] = SKIN; map.ui[I] = 0;
    night = 0; one_picture = 1; live_fallback = 0; ease_on = 1;
    memset(overlay, 0, sizeof overlay);
    overlay_valid = 1; overlay_x = inset_x; overlay_y = inset_y;
    picture.eased_count = 1;
    picture.eased[0].box = (Box){ world_left+x-8, world_top+y-8, world_left+x+8, world_top+y+8 };
    picture.eased[0].ms = 200;
    #define SHOWN_IN(ms) (clock_us += (ms)*1000, ease_figures(), world_pixel(x, y, pal, live_page, nowhere, 1, 0))
    SHOWN_IN(16); SHOWN_IN(300);
    assert(SHOWN_IN(16) == pal[SKIN]);
    overlay[I] = 1; overlay_colour[I] = BURST;
    for (int i = 0; i < 24; i++) assert(SHOWN_IN(16) == pal[BURST]);
    overlay[I] = 0;
    assert(SHOWN_IN(16) == pal[SKIN]);
    SHOWN_IN(16);
    map.world[y][x] = BREATH;                                   /* (and the figure still glides) */
    SHOWN_IN(16);
    assert(SHOWN_IN(100) == pal[(SKIN+BREATH)/2]);
    assert(SHOWN_IN(200) == pal[BREATH]);
    #undef SHOWN_IN
    map.world[y][x] = SKIN;
    picture.eased_count = 0;
}

/* A lasting spell's area (the draw list's copies of one thing, flag 20h) changes at once, over a breathing figure too:
 * publish_areas puts one box of 0 ms round its copies, none round a list's other entries. */
static void area_over_breathing(void)
{
    enum { LIST = 0x4000, STORM = 9, FIGURE = 3 };
    static const int entries[4][3] = { {300, 200, STORM}, {340, 260, STORM}, {500, 400, FIGURE}, {310, 190, STORM} };
    Things g = things(&cpu);
    unsigned head = ravager ? 0x67B7 : 0x6690, count = ravager ? 0x264E : 0x1F72, size = thing_at(g, STORM) + (ravager ? 0x13 : 0x12);
    word(head, 0); word(head+2, LIST); word(count, 4);
    cpu.mem[ds*16 + size] = 10; cpu.mem[ds*16 + size+1] = 20;
    for (int i = 0; i < 4; i++) {
        uint8_t *e = cpu.mem + LIST*16 + 8*i;
        for (int k = 0; k < 2; k++) { e[2*k] = (uint8_t)entries[i][k]; e[2*k+1] = (uint8_t)(entries[i][k] >> 8); }
        e[5] = entries[i][2] == STORM ? 0x20 : 0; e[6] = (uint8_t)entries[i][2]; e[7] = 0;
    }
    picture.eased_count = 0;
    publish_areas(&cpu);
    Box b = picture.eased[0].box;
    assert(picture.eased_count == 1 && picture.eased[0].ms == 0);
    assert(b.x0 == 290 && b.y0 == 170 && b.x1 == 350 && b.y1 == 280);
    word(head+2, 0); word(count, 0);
    picture.eased_count = 0;
}

/* A figure that walks off beside a standing one leaves nothing that fades: the way it came, its shadow's room too, changes at
 * once (0 ms) for TURN_US at least and twice that at most. */
static Box walker_box(void)
{
    for (int i = 0; i < picture.eased_count; i++)
        if (!picture.eased[i].ms && picture.eased[i].box.y0 == 200) return picture.eased[i].box;
    assert(!"the walker's box");
    return (Box){0};
}
static void way_a_walker_came(void)
{
    enum { WALKER = 5 };
    Things g = things(&cpu);
    unsigned at = thing_at(g, WALKER), size = at + (ravager ? 0x13 : 0x12);
    uint8_t *flags = cpu.mem + ds*16 + at, was = *flags;
    int screen = picture.screen;
    picture.screen = 1; ease_on = 1;
    clock_us += 3*TURN_US;
    *flags = 0x11;                                              /* (shown, on its way) */
    cpu.mem[ds*16 + size] = 10; cpu.mem[ds*16 + size+1] = 20;
    word(at+3, 100); word(at+5, 200);
    #define WAY (publish_eased(&cpu), walker_box())
    Box b = WAY;
    assert(b.x0 == 100 && b.y0 == 200 && b.x1 == 130 && b.y1 == 230);
    clock_us += 100000; word(at+3, 140);
    b = WAY;
    assert(b.x0 == 100 && b.x1 == 170);
    clock_us += TURN_US - 50000; word(at+3, 180);               /* (the first place is half its time gone, and still counts) */
    b = WAY;
    assert(b.x0 == 100 && b.x1 == 210);
    clock_us += TURN_US;
    b = WAY;
    assert(b.x0 == 180 && b.x1 == 210);
    #undef WAY
    *flags = was; word(at+3, 0); word(at+5, 0); word(size, 0);
    picture.screen = screen; picture.eased_count = 0;
}

/* The pixels of the map that no page has drawn anew (they draw 7). */
static int stale(void)
{
    int n = 0;
    for (int y = 0; y < crop_h; y++) for (int x = 0; x < crop_w; x++) n += map.world[y][x] != 7;
    return n;
}
/* The camera and all figures still (#411): the whole map is drawn anew, page after page, whatever the rate of the
 * flips. Every page has its turn in as many turns as there are pages; a turn waits for the first flip after it is due. */
static void page_turns(void)
{
    clock_us += SETTLE_US;
    static const int zooms[] = { 12, 8 }, flips_a_second[] = { 5, 9, 10, 12, 20, 40, 60 };
    for (unsigned z = 0; z < sizeof zooms / sizeof *zooms; z++) {
        SDL_AtomicSet(&zoom_wanted, zooms[z]);
        wide_flip(&cpu);
        int count = zoom_pages(crop_w, 320) * zoom_pages(crop_h, 200);
        assert(map.ready && zoom == zooms[z] && count == (z ? 9 : 4));
        for (unsigned f = 0; f < sizeof flips_a_second / sizeof *flips_a_second; f++) {
            uint64_t between = 1000000 / flips_a_second[f], began = clock_us, now = began;
            memset(map.world, 6, sizeof map.world);     /* (what stood there before: a flip draws 7) */
            while (now - began <= count * (PAGE_TURN_US + between)) {
                now += between;
                clock_us = now;
                wide_flip(&cpu);
            }
            assert(!stale());
        }
    }
}
/* After a load, a new area or a closed window the game still loads pictures (#412): the whole map with every flip for a
 * second, and its pages in turn after it. */
static void settles(void)
{
    map.ready = 0;
    wide_flip(&cpu);
    for (int i = 0; i < 2; i++) {
        memset(map.world, 6, sizeof map.world);
        clock_us += i ? SETTLE_US : SETTLE_US/2;
        wide_flip(&cpu);
        assert(!stale() == !i);
    }
}
/* What changed is drawn whole, and the first columns of its view, where the game leaves out part of a wall (#412), are
 * not shown but at the map's own edge. */
static void close_view_edge(void)
{
    memset(map.world, 6, sizeof map.world);
    Box b = { world_left+200, world_top+20, world_left+312, world_top+148 };
    int from = b.x0 & ~15;
    redraw_boxes[0] = b; redraw_count = 1;
    assert(draw_close_views(&cpu, 0xA000, 0, 0, 0));
    for (int y = 20; y < 148; y++) {
        assert(map.world[y][from-world_left-1] == 6);
        for (int x = from-world_left; x < 312; x++) assert(map.world[y][x] == 7);
    }
    int was = world_left;
    world_left = min_x;
    redraw_boxes[0] = (Box){ min_x, b.y0, min_x+64, b.y1 }; redraw_count = 1;
    memset(map.world, 6, sizeof map.world);
    assert(draw_close_views(&cpu, 0xA000, 0, 0, 0) && map.world[20][0] == 7);
    world_left = was;
    redraw_count = 0;
}
/* A far figure whose shadow no pass has seen (#412; wide_shadows.h, whose own test is tests/wide_shadows.c): the view is drawn
 * once more with it, and from then on once. The helper keeps Wake's shadows as the figures are drawn, Shattered Lands' as the
 * floor is, their pictures in memory by then: so its floor is drawn once in between. */
enum { HELPER = 0x7000, FAR_BLOCK = 0x7400, FAR_FIGURE = 5, FAR_PICTURE = 1234 };
static int floors, figures_drawn, shadows_seen, picture_loaded, never_loaded;
static uint8_t *far_table(CPU *c) { return c->mem + FAR_BLOCK*16 + (ravager ? 0x200 + 520 : 0x5000 - 80*208); }
static void helper_keeps(CPU *c)
{
    uint8_t *slot = far_table(c);
    memset(slot, 0, 8);
    slot[ravager ? 2 : 0] = FAR_PICTURE & 0xFF; slot[ravager ? 3 : 1] = FAR_PICTURE >> 8;
    slot[4] = 2; slot[7] = 6;
}
static void far_floor(CPU *c)
{
    floors++;
    shadows_seen = far_table(c)[7] == 6;
    if (!ravager && picture_loaded) helper_keeps(c);
}
static void far_figures(CPU *c)
{
    figures_drawn++;
    picture_loaded = !never_loaded;
    if (ravager && picture_loaded) helper_keeps(c);
}
static int far_view(void)       /* (whether the view shown has the shadow) */
{
    static uint8_t pixels[64000];
    int shown = 0;
    floors = figures_drawn = 0;
    picture_loaded = 0;
    terrain = far_floor; objects = far_figures;
    render_world_page(&cpu, 640, 480, 0xA000, 0, pixels);
    shown = shadows_seen;
    terrain = drawing; objects = nothing;
    return shown;
}
static void helper_word(unsigned at, int v) { cpu.mem[HELPER*16 + at] = (uint8_t)v; cpu.mem[HELPER*16 + at + 1] = (uint8_t)(v >> 8); }
static void far_shadows(void)
{
    static uint8_t before[MEM_SIZE], after[MEM_SIZE];
    memcpy(before, cpu.mem, MEM_SIZE);
    memset(&shadows, 0, sizeof shadows);
    memcpy(cpu.mem + HELPER*16, ravager ? "DSCLOGR1" : "DSCLOGvf", 8);
    helper_word(142, FAR_BLOCK); helper_word(222, 0x700); helper_word(ravager ? 1960 : 220, 1);
    if (ravager) { helper_word(246, 0x200); helper_word(1988, 0x3800); } else { helper_word(140, 0x100); helper_word(128, 0x5000); }
    memset(far_table(&cpu), 0, 64*152);
    Things g = things(&cpu);
    for (unsigned n = 0; n < (ravager ? RAV_THINGS_MAX : SL_THINGS_MAX); n++) cpu.mem[ds*16 + thing_at(g, n)] = 0xFF;
    unsigned at = thing_at(g, FAR_FIGURE), size = ravager ? 0x13 : 0x12;
    unsigned slot = ravager ? (ds-0x53E)*16 + 0xCA8 + 16 : (ds-0x4F6)*16 + 16;
    cpu.mem[ds*16 + at] = 0x10;
    word(at+3, 700); word(at+5, 520); word(at+size-3, 1); word(at+size-1, 2 | 30 << 8); cpu.mem[ds*16 + at+size+1] = 40;
    memset(cpu.mem + slot, 0, 16);
    cpu.mem[slot+6] = FAR_PICTURE & 0xFF; cpu.mem[slot+7] = FAR_PICTURE >> 8; cpu.mem[slot+14] = 1;
    if (ravager) cpu.mem[(ds - (0x47E0-0x3F49))*16 + 0x0C33 + 3*FAR_FIGURE] = 2;
    else cpu.mem[HELPER*16 + 0x700] = 1 << FAR_FIGURE;
    game.tsr_code = HELPER;
    memcpy(after, cpu.mem, MEM_SIZE);

    never_loaded = 1;                               /* (its picture is let go of again: looked for a few times, no more) */
    for (int i = 0; i < SHADOW_TRIES; i++) assert(!far_view() && figures_drawn == 1);
    assert(!far_view() && floors == 1 && figures_drawn == 1);
    never_loaded = 0;
    memset(&shadows, 0, sizeof shadows);
    assert(far_view() && figures_drawn == 2 && floors == (ravager ? 2 : 3));
    assert(far_view() && figures_drawn == 1 && floors == 1);
    assert(!memcmp(after, cpu.mem, MEM_SIZE));      /* (the game's own memory is as it was) */
    game.tsr_code = 0;
    memcpy(cpu.mem, before, MEM_SIZE);
}
/* The sequel's scenes drawn over its map (the Tarrasque's death, the Elderbrain's tank): the wide map stays, with what each
 * picture changes laid over it, the shaking moves the whole window, and a picture that reaches round the page fills the
 * game's screen. */
static void scene_on_the_map(void)
{
    static uint8_t no_pointer[64000], kept[64000];
    memcpy(kept, live_page, sizeof kept);
    zoom = 0; SDL_AtomicSet(&zoom_wanted, 20);
    word(screen_offset, 1); map.ready = 0;
    wide_flip(&cpu);
    assert(map.ready && one_picture);
    scene_event(&cpu, 21);
    assert(map_scene == SCENE_COMING);
    word(screen_offset, 2);                     /* (the game's own word for a screen that isn't the map) */
    wide_flip(&cpu);
    assert(map.ready && picture.screen == 1 && steadied && !panned);
    scene_event(&cpu, 22);
    assert(map_scene == SCENE_ON_MAP);
    int at = 100*320 + 160, before = passes;
    assert(mark_index(inset_x + 160, inset_y + 100, no_pointer) < 0);       /* (nothing drawn yet) */
    memset(live_page + at, 44, 8);
    shaken_x = -4; shaken_y = 2;
    wide_flip(&cpu);
    assert(map_scene == SCENE_ON_MAP && map.ready && passes == before && picture.screen == 1);
    assert(mark_index(inset_x + 160, inset_y + 100, no_pointer) == at && overlay_colour[at] == 44);
    assert(mark_index(inset_x + 159, inset_y + 100, no_pointer) < 0);
    assert(picture.shake_x == -4 && picture.shake_y == 2);
    memcpy(live_page, kept, sizeof kept);       /* (a picture's dots go with it) */
    wide_flip(&cpu);
    assert(mark_index(inset_x + 160, inset_y + 100, no_pointer) < 0);
    memset(live_page + at, 45, 8);              /* (drawn with no flip: seen by the next look at the page) */
    stood_still(20);
    assert(map_scene == SCENE_ON_MAP && mark_index(inset_x + 160, inset_y + 100, no_pointer) == at && overlay_colour[at] == 45);
    memset(live_page, 90, sizeof live_page);    /* (the burst, or the flash filled in with no flip) */
    stood_still(20);
    assert(map_scene == SCENE_WHOLE && picture.screen == 2 && !steadied && panned && !picture.shake_x && !picture.shake_y);
    assert(!bare_page(2, 0));                   /* (shown at once, not after half a second) */
    memcpy(live_page, kept, sizeof kept);
    scene_event(&cpu, 23);
    assert(!overlay_valid);
    word(screen_offset, 1); map.ready = 0;
    wide_flip(&cpu);
    assert(map_scene == SCENE_NONE && map.ready && picture.screen == 1);
    wide_flip(&cpu);                            /* (both pages can have the creature yet: no marks from either) */
    assert(!overlay_valid);
    assert(!scene_flips);
    static HdThing stood[3];                    /* (the tilted view: the half of the dead Tarrasque that the game keeps a while stands nowhere) */
    stood[0].picture = 5; stood[1].picture = TARRASQUE_FRONT; stood[2].picture = TARRASQUE_BACK;
    assert(whole_tarrasque(stood, 3) == 3);
    stood[2].picture = 7;
    assert(whole_tarrasque(stood, 3) == 2 && stood[0].picture == 5 && stood[1].picture == 7);

    hd2d_camera(1);                             /* (the tilted view: the map drawn once more for the tank that is gone, never for the Tarrasque) */
    assert(hd2d_wanted());
    scene_event(&cpu, 21);
    wide_flip(&cpu);
    before = passes;
    scene_event(&cpu, 22); scene_event(&cpu, 23);
    assert(passes == before);
    wide_flip(&cpu);
    before = passes;
    scene_event(&cpu, 21); scene_event(&cpu, 24);
    assert(map_scene == SCENE_ON_MAP && passes > before);
    scene_event(&cpu, 23);
    hd2d_camera(-1);

    map.ready = 0;                              /* (no wide map: the game's screen, as it was) */
    scene_event(&cpu, 21); scene_event(&cpu, 22);
    assert(map_scene == SCENE_NONE);
    scene_event(&cpu, 23);

    static uint32_t window[WIDE_OUTPUT_W*WIDE_OUTPUT_H];
    static uint8_t left[64000];                 /* (the tilted view: of what the game hid, the largest patch, not a few dots elsewhere) */
    for (int y = 40; y < 90; y++) memset(left + y*320 + 100, 1, 60);
    memset(left + 150*320 + 200, 1, 8); for (int y = 0; y < 8; y++) memset(left + (160+y)*320 + 240, 1, 8);
    largest_patch(left);
    assert(left[40*320 + 104] && left[87*320 + 155] && !left[150*320 + 200] && !left[160*320 + 240]);
    memset(left, 0, sizeof left); largest_patch(left);
    static uint32_t colours[256];
    for (int i = 0; i < 256; i++) colours[i] = (uint32_t)i;
    for (int i = 0; i < 64000; i++) live_page[i] = (uint8_t)(i % 320 / 2 + i / 320 % 7);
    set_fallback_scale(SCENE_SCALE);            /* (the whole window, rows 10 to 189) */
    draw_fallback(window, colours, live_page);
    assert(fallback_left == 0 && window[0] == live_page[10*320] && window[WIDE_OUTPUT_W*WIDE_OUTPUT_H - 1] == live_page[189*320 + 319]);
    set_fallback_scale(20);
    memcpy(live_page, kept, sizeof kept);
    for (int i = 0; i < WIDE_OUTPUT_W*WIDE_OUTPUT_H; i++) window[i] = (uint32_t)i;
    shake_canvas(window, 3, -2);
    assert(window[10*WIDE_OUTPUT_W + 10] == 12*WIDE_OUTPUT_W + 7 && window[10*WIDE_OUTPUT_W] == 12*WIDE_OUTPUT_W);
    shake_canvas(window, -3, 2);
    assert(window[10*WIDE_OUTPUT_W + 10] == 10*WIDE_OUTPUT_W + 10);
    puts("a scene on the wide map: ok");
}

int main(void)
{
    memset(live_page, 7, sizeof live_page);
    status_box();
    cpu.mem = calloc(1, MEM_SIZE);
    lock = SDL_CreateMutex();
    assert(cpu.mem && lock);
    ds = 0x3000; gfx = cpu.cs = 0x5000; cpu.ss = 0x1000; cpu.sp = 0x8000;
    camera = 0x100; screen_offset = 0x104; region_offset = 0x106; pointer_pos = 0x200;
    terrain = drawing; objects = icons = status = draw_pointer = nothing;
    cpu.mem[gfx*16 + 6] = 0; cpu.mem[gfx*16 + 7] = 0xA0;
    for (ravager = 0; ravager < 2; ravager++) {
        game.tag = ravager ? "ds2o" : "ds1o";
        memset(&owed, 0, sizeof owed);
        pass_rest_until = 0; pass_runaways = 0; slow = 0;
        if (ravager) { word(0x14DB, 2048); word(0x14DD, 1568); }
        word(AREA_LOADED, 1); word(AREA_LOADED_WAKE, 1);
        word(screen_offset, 1); word(region_offset, 5); word(camera, 640); word(camera + 2, 480);
        wide_flip(&cpu);
        assert(map.ready && !owed.on);

        slow_own = 0;                               /* (a busy computer: long by the clock, little of its own) */
        map.ready = 0;                              /* (the whole map drawn) */
        int pages_before = passes;
        slow = 90000;                               /* (each page 90 ms, the redraw over half a second) */
        wide_flip(&cpu);
        assert(map.ready && !pass_runaways && passes > pages_before);
        slow = 600000;                              /* (each page over half a second: sound still) */
        zoom = 0; SDL_AtomicSet(&zoom_wanted, 20);  /* (the map in as few pages as it goes) */
        wide_flip(&cpu);
        assert(map.ready && !pass_runaways);

        slow_own = 1; slow = 100000000;             /* (a loop that never ends) */
        map.ready = 0;
        uint64_t began = clock_us;
        wide_flip(&cpu);
        assert(!map.ready && pass_runaways == 1 && clock_us - began < 600000);
        slow = 0;
        assert(!stood_still(2900));                       /* (it rests) */
        assert(stood_still(300));                         /* (and is back, with no flip) */
        assert(map.region == 5 && map.camera_x == 640 && map.var_y == 480 && !owed.on);
        int settled = passes;
        stood_still(1000);
        assert(map.ready);

        slow_own = 0; slow = 100000000;             /* (one that waits for ever: the clock's limit) */
        map.ready = 0; began = clock_us;
        wide_flip(&cpu);
        assert(!map.ready && pass_runaways == 2 && clock_us - began < 2100000);
        slow = 0;
        word(camera, 656); clock_us += 100000;      /* (flips while it rests: the last one's view is drawn) */
        wide_flip(&cpu);
        assert(!map.ready);
        assert(stood_still(3200) && map.camera_x == 656);

        slow_own = 1; slow = 100000000; map.ready = 0;    /* (a cause that stays: tried at 3, 6, 12 s ...) */
        wide_flip(&cpu);
        int runs = pass_runaways;
        assert(!stood_still(40000));
        assert(pass_runaways > runs + 1 && pass_runaways <= runs + 4);
        word(screen_offset, 2);                     /* (a window over the map: not drawn, till its flip) */
        slow = 0;
        settled = passes;
        assert(!stood_still(70000) && passes == settled);
        word(screen_offset, 1);
        assert(stood_still(200));

        slow_own = 1; slow = 100000000;             /* (a figures tick that gives up: the map stays, and they move again) */
        centre_seen = 0;
        next_figure_redraw = 0;
        stood_still(200);
        assert(map.ready && map.partial && map.region == 5 && owed.on);
        assert(retained);                           /* (the map is there to dim behind a talk box: it stood on black) */
        slow = 0;
        assert(stood_still(3200) && map.region == 5 && !owed.on);

        slow = 100000000;                           /* (one that gives up, and then a flip: the map is drawn, not rested) */
        centre_seen = 0;
        next_figure_redraw = 0;
        stood_still(200);
        assert(map.partial && pass_resting());
        slow = 0;
        for (int i = 0; i < 20; i++) {              /* (and so do the flips after it, all through the ticks' rest) */
            wide_flip(&cpu);
            assert(map.ready && !map.partial && !owed.on && pass_resting());
            clock_us += 100000;
        }
        word(screen_offset, 2);                     /* (a window opened and closed meanwhile: the map is back at once) */
        wide_flip(&cpu);
        assert(!map.ready && retained);
        word(screen_offset, 1);
        wide_flip(&cpu);
        assert(map.ready && pass_resting());
        clock_us += 3100000;

        /* The game moving its pictures in memory: a pass begun then never ends, so no tick begins one. */
        runs = pass_runaways;
        slow = 100000000;
        wide_store_scope(1);
        wide_store_scope(1);
        centre_seen = 0;
        next_figure_redraw = 0;
        settled = passes;
        SDL_AtomicSet(&zoom_wanted, 12);
        stood_still(300);
        wide_store_scope(0);
        stood_still(300);
        assert(map.ready && !map.partial && passes == settled && pass_runaways == runs);
        slow = 0;
        wide_store_scope(0);                        /* (done: the next tick draws the new zoom and the centre) */
        assert(stood_still(50) && passes > settled && zoom == 12);
        SDL_AtomicSet(&zoom_wanted, 20);
        assert(stood_still(200) && zoom == 20);
        wide_store_scope(1);                        /* (a count left behind by an error's way out: a flip ends it) */
        wide_flip(&cpu);
        centre_seen = 0;
        next_figure_redraw = 0;
        settled = passes;
        assert(stood_still(200) && passes > settled);

        /* QUIT (#506): the game has put its area away, and its floor routine draws nothing. The last map stays as it is. */
        word(ravager ? AREA_LOADED_WAKE : AREA_LOADED, 0);
        centre_seen = 0;
        next_figure_redraw = 0;
        settled = passes;
        SDL_AtomicSet(&zoom_wanted, 12);
        assert(stood_still(2000) && passes == settled && zoom == 20);
        SDL_AtomicSet(&zoom_wanted, 20);
        word(ravager ? AREA_LOADED_WAKE : AREA_LOADED, 1);
        assert(stood_still(200) && passes > settled);

        slow = 100000000;                           /* (a flip that gives up: the last map stays to dim behind a window) */
        wide_flip(&cpu);
        assert(!map.ready && retained && map.region == 5);
        slow = 0;
        assert(stood_still(200000));

        SDL_AtomicSet(&zoom_wanted, 8);             /* (a new zoom that gives up: the old one stays, then the new) */
        slow = 100000000;
        stood_still(200);
        assert(map.ready && zoom == 20 && zoom_tick_failed == 8);
        slow = 0;
        assert(stood_still(3300) && zoom == 8);

        SDL_AtomicSet(&zoom_wanted, 12);            /* (a new zoom that gives up at a flip, before any tick: the last map,
                                                     * at its own zoom and place, stays to dim behind a window) */
        int place[] = { zoom, crop_w, crop_h, world_left, world_top, inset_x, inset_y };
        static uint8_t whole[sizeof map.world];
        memset(map.world, 9, sizeof map.world);
        memcpy(whole, map.world, sizeof whole);
        word(camera, 672);
        slow = 100000000;
        wide_flip(&cpu);
        int kept_place[] = { zoom, crop_w, crop_h, world_left, world_top, inset_x, inset_y };
        assert(!map.ready && retained && map.region == 5);
        assert(!memcmp(place, kept_place, sizeof place) && !memcmp(whole, map.world, sizeof whole));
        slow = 0;
        assert(stood_still(200000) && zoom == 12);
        SDL_AtomicSet(&zoom_wanted, 8);
        assert(stood_still(200) && zoom == 8);
        word(camera, 640);
        map.ready = 0;
        SDL_AtomicSet(&zoom_wanted, 12);
        settles();
        page_turns();
        close_view_edge();
        far_shadows();
        burst_over_breathing();
        burst_by_night();
        area_over_breathing();
        way_a_walker_came();
        if (ravager) scene_on_the_map();
        SDL_AtomicSet(&zoom_wanted, 12);
    }
    puts("wide map rest tests passed");
    return 0;
}
