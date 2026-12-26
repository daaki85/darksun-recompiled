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
static uint8_t live_page[64000];
void wide_vga_mask(int page, uint8_t *out) { (void)page; memset(out, 0, 64000); }
void wide_vga_page(int page, uint8_t *out) { (void)page; memset(out, 7, 64000); }
void wide_vga_live(uint8_t *out, uint8_t *tags) { memcpy(out, live_page, 64000); memset(tags, 0, 64000); }
void wide_vga_palette(uint32_t *out) { memset(out, 0, 256 * sizeof *out); }

unsigned ravager_native_tiles;
void vga_render(uint32_t *out, int *w, int *h) { (void)out; *w = *h = 0; }
int recomp_mem_write8(CPU *c, uint32_t at, uint8_t v) { (void)c; (void)at; (void)v; return 0; }
int dos_host_path(const char *name, char *out, size_t size) { (void)name; (void)out; (void)size; return 0; }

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
static int still(int ms)
{
    for (int i = 0; i < ms; i++) { clock_us += 1000; wide_sample_windows(&cpu); }
    return map.ready;
}

/* A blow's splash over the status box (#382): grey (20) with words (21, 22) in a box of 40 by 10 at the top left, and
 * the mark's red (90). */
enum { BOX_GREY = 20, BOX_WORD, BOX_SHADOW, SPLASH = 90 };
static void words(uint8_t *page, int at) { for (int i = 0; i < 12; i++) { page[2*320 + at + i] = BOX_WORD; page[3*320 + at + i] = BOX_SHADOW; } }
static void empty_box(uint8_t *page) { for (int y = 0; y < 10; y++) memset(page + y*320, BOX_GREY, 40); }
static int marks(void) { int n = 0; for (int i = 0; i < 64000; i++) n += box_mark(i, live_page[i]); return n; }
static void status_box(void)
{
    memset(box, 0, sizeof box); memset(map.ui, 0, sizeof map.ui);
    for (int y = 0; y < 10; y++) { memset(box + y*320, 1, 40); memset(map.ui + y*320, 1, 40); }
    empty_box(live_page); empty_box(map.ui_colour);
    words(live_page, 2); words(map.ui_colour, 2);
    take_status();
    assert(!marks());

    empty_box(map.ui_colour); words(map.ui_colour, 20);       /* (the hit points changed, the box not painted yet) */
    take_status();
    assert(!marks() && box_under[2*320 + 2] == BOX_WORD);

    for (int y = 0; y < 5; y++) memset(live_page + y*320, SPLASH, 8);     /* (and the splash on it, over a word) */
    take_status();
    assert(marks() == 40 && box_under[2*320 + 2] == BOX_WORD && box_under[2*320 + 20] == BOX_GREY);

    empty_box(live_page); words(live_page, 20);               /* (painted anew: the splash is gone, the new words are in) */
    take_status();
    assert(!marks() && box_under[2*320 + 20] == BOX_WORD && box_under[2*320 + 2] == BOX_GREY);

    empty_box(live_page); words(live_page, 28);               /* (words the game never drew for us aren't a mark) */
    take_status();
    assert(!marks() && box_under[2*320 + 28] == BOX_WORD);
    memset(box, 0, sizeof box); memset(map.ui, 0, sizeof map.ui); memset(live_page, 7, sizeof live_page);
    box_known = 0;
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
        assert(!still(2900));                       /* (it rests) */
        assert(still(300));                         /* (and is back, with no flip) */
        assert(map.region == 5 && map.camera_x == 640 && map.var_y == 480 && !owed.on);
        int settled = passes;
        still(1000);
        assert(map.ready);

        slow_own = 0; slow = 100000000;             /* (one that waits for ever: the clock's limit) */
        map.ready = 0; began = clock_us;
        wide_flip(&cpu);
        assert(!map.ready && pass_runaways == 2 && clock_us - began < 2100000);
        slow = 0;
        word(camera, 656); clock_us += 100000;      /* (flips while it rests: the last one's view is drawn) */
        wide_flip(&cpu);
        assert(!map.ready);
        assert(still(3200) && map.camera_x == 656);

        slow_own = 1; slow = 100000000; map.ready = 0;    /* (a cause that stays: tried at 3, 6, 12 s ...) */
        wide_flip(&cpu);
        int runs = pass_runaways;
        assert(!still(40000));
        assert(pass_runaways > runs + 1 && pass_runaways <= runs + 4);
        word(screen_offset, 2);                     /* (a window over the map: not drawn, till its flip) */
        slow = 0;
        settled = passes;
        assert(!still(70000) && passes == settled);
        word(screen_offset, 1);
        assert(still(200));

        slow_own = 1; slow = 100000000;             /* (a figures tick that gives up: the map stays, and they move again) */
        centre_seen = 0;
        next_figure_redraw = 0;
        still(200);
        assert(map.ready && map.partial && map.region == 5 && owed.on);
        assert(retained);                           /* (the map is there to dim behind a talk box: it stood on black) */
        slow = 0;
        assert(still(3200) && map.region == 5 && !owed.on);

        slow = 100000000;                           /* (one that gives up, and then a flip: the map is drawn, not rested) */
        centre_seen = 0;
        next_figure_redraw = 0;
        still(200);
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
        still(300);
        wide_store_scope(0);
        still(300);
        assert(map.ready && !map.partial && passes == settled && pass_runaways == runs);
        slow = 0;
        wide_store_scope(0);                        /* (done: the next tick draws the new zoom and the centre) */
        assert(still(50) && passes > settled && zoom == 12);
        SDL_AtomicSet(&zoom_wanted, 20);
        assert(still(200) && zoom == 20);
        wide_store_scope(1);                        /* (a count left behind by an error's way out: a flip ends it) */
        wide_flip(&cpu);
        centre_seen = 0;
        next_figure_redraw = 0;
        settled = passes;
        assert(still(200) && passes > settled);

        slow = 100000000;                           /* (a flip that gives up: the last map stays to dim behind a window) */
        wide_flip(&cpu);
        assert(!map.ready && retained && map.region == 5);
        slow = 0;
        assert(still(200000));

        SDL_AtomicSet(&zoom_wanted, 8);             /* (a new zoom that gives up: the old one stays, then the new) */
        slow = 100000000;
        still(200);
        assert(map.ready && zoom == 20 && zoom_tick_failed == 8);
        slow = 0;
        assert(still(3300) && zoom == 8);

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
        assert(still(200000) && zoom == 12);
        SDL_AtomicSet(&zoom_wanted, 8);
        assert(still(200) && zoom == 8);
        word(camera, 640);
        map.ready = 0;
        SDL_AtomicSet(&zoom_wanted, 12);
        settles();
        page_turns();
        close_view_edge();
        SDL_AtomicSet(&zoom_wanted, 12);
    }
    puts("wide map rest tests passed");
    return 0;
}
