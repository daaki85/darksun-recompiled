/* The wide view's edges (runtime/wide.c), both games' mod builds: a way out in the map's hidden first row or column taken with
 * a click (look_for_way_out, wide_way_out), the window's edge at rest after the view jumped (rest_edge), the menu button moved
 * off a doorway (place_button), and the last picture kept till a new area's wide map is there (between_maps). */
#define main ravager_wide_main
#define host_us real_host_us
#include "ravager_wide.c"
#undef host_us
#undef main
static uint64_t clock_us = 1000000;
uint64_t host_us(void) { return clock_us; }
#include "../runtime/wide.c"
int dos_host_path(const char *dos, char *out, size_t n, int must_exist) { (void)dos; (void)out; (void)n; (void)must_exist; return 0; }
int recomp_mem_write8(CPU *c, uint32_t addr, uint8_t val) { (void)c; (void)addr; (void)val; return 0; }

enum { DATA = 0x5000, STEPS = 0x3000, AREA = 0x23 };
static unsigned heads(void) { return DATA - (ravager ? 0x47E0 - 0x3C10 : 0x4356 - 0x377E); }

/* Record N of the squares that run something, NEXT the one after it. */
static void record(int n, int col, int row, int w, int h, int next)
{
    unsigned at = 0x20 + n*13;
    mem_write16(&cpu, STEPS, at+4, col); mem_write16(&cpu, STEPS, at+6, row);
    cpu.mem[STEPS*16 + at + 8] = w; cpu.mem[STEPS*16 + at + 9] = h;
    mem_write16(&cpu, STEPS, at+0x0B, next);
}
static void lists(int singles, int boxes)
{
    mem_write16(&cpu, DATA, ravager ? 0x40C0 : 0x42CC, 0x20);
    mem_write16(&cpu, DATA, ravager ? 0x40C2 : 0x42CE, STEPS);
    mem_write16(&cpu, heads(), 0x05, singles);
    mem_write16(&cpu, heads(), 0x09, boxes);
}
static void leader(int who, int col, int row)
{
    unsigned feet = ravager ? 0x67C5 + who*0x25 : 0x669D + who*32;
    mem_write16(&cpu, DATA, ravager ? 0x426D : 0x4979, who);
    mem_write16(&cpu, DATA, feet, col*16+8); mem_write16(&cpu, DATA, feet+2, row*16+8);
}
static void view(int x, int y)
{
    map.camera_x = x; map.camera_y = y;
    world_left = x - inset_x; world_top = y - inset_y;
}
static int waits_ms(int ms) { clock_us += ms*1000; return wide_way_out(); }

static void ways_out(void)
{
    int first, last;
    record(0, 30, 40, 9, 9, 1);         /* (a one-square record: its size is not read) */
    record(1, 0, 20, 9, 9, 0xFFFF);
    record(2, 60, 50, 3, 3, 3);
    record(3, 55, 0, 12, 1, 4);
    record(4, 70, 0, 2, 3, 0xFFFF);     /* (three rows deep: two of them are in the view) */
    lists(0, 2);
    assert(step_beyond(0, 55, &first, &last) && first == 55 && last == 66);
    assert(step_beyond(0, 66, &first, &last) && !step_beyond(0, 67, &first, &last) && !step_beyond(0, 70, &first, &last));
    assert(step_beyond(1, 20, &first, &last) && first == 20 && last == 20 && !step_beyond(1, 21, &first, &last));

    leader(2, 60, 5);
    view(50*16, 16);
    int wx = display_x(58*16 - map.camera_x), top = display_y(8);
    look_for_way_out(wx, top);
    assert(way_out.on && !waits_ms(16) && !waits_ms(1000));     /* (still on the way) */
    leader(2, 58, 1);
    assert(!waits_ms(16) && !waits_ms(100) && waits_ms(200) == 1 && !waits_ms(500));      /* one step up */
    look_for_way_out(wx, display_y(24)); assert(!way_out.on);   /* a row further in: a walk and no more */
    look_for_way_out(display_x(45*16 - map.camera_x), top); assert(!way_out.on);
    look_for_way_out(wx, top); leader(1, 58, 1); assert(!waits_ms(16) && !way_out.on);    /* another leads now */
    look_for_way_out(wx, top); mem_write16(&cpu, DATA, region_offset, AREA+1);
    assert(!waits_ms(16) && !way_out.on);
    mem_write16(&cpu, DATA, region_offset, AREA);
    mem_write16(&cpu, DATA, ravager ? 0x1440 : 0x11B8, 2); look_for_way_out(wx, top); assert(!way_out.on);     /* no walk's click */
    mem_write16(&cpu, DATA, ravager ? 0x1440 : 0x11B8, 1);

    view(16, 15*16);
    look_for_way_out(display_x(8), display_y(20*16+8 - map.camera_y));
    assert(way_out.on && way_out.left);
    leader(0, 1, 20); way_out.turn = 0;
    assert(!waits_ms(16) && waits_ms(300) == 2);
}

static void edge(void)
{
    int x, y;
    view(400, 400);
    rest_edge(1, 400, 400); edge_rests = 0;
    rest_edge(1, 400, 384); assert(!edge_rests);                /* (a scroll) */
    assert(at_window_edge(900, 3) && edge_point(3, WIDE_OUTPUT_H, 199, 50, 3, 196) == 0);
    rest_edge(1, 400, 1200); assert(edge_rests);                /* another place of the same map */
    assert(!at_window_edge(900, 3) && edge_point(3, WIDE_OUTPUT_H, 199, 0, 3, 196) == 3);
    wide_mouse(900, 3, &x, &y); assert(edge_rests);
    wide_mouse(900, 500, &x, &y); assert(!edge_rests);
    rest_edge(2, 400, 1200); assert(edge_rests);
    edge_rests = 0;
}

static void menu_button(void)
{
    memset(map.ui, 0, sizeof map.ui);
    for (int r = 10; r < 26; r++) memset(map.ui + r*320 + 10, 1, 28);
    min_x = 1472; min_y = 1136;
    view(1472, 1136);
    int col = (world_left + zoom_to_crop(UI_LEFT + 5*20, zoom)) / 16, row = (world_top + zoom_to_crop(UI_TOP + 5*18, zoom)) / 16;
    record(5, col, row, 1, 1, 0xFFFF);
    lists(5, 0xFFFF);
    place_button(&cpu, 1472, 1136);
    assert(button.on && on_button(10, 10) && on_button(37, 25) && !on_button(38, 25));
    int x, y;
    assert(wide_mouse(20, 20, &x, &y) && x == 11 && y == 11);                       /* its new place */
    assert(!wide_mouse(UI_LEFT + 5*20, UI_TOP + 5*18, &x, &y) || x > 38 || y > 26); /* its old one: the map */
    place_button(&cpu, 1700, 1300); assert(!button.on);         /* (the view can go on: scroll there) */
    lists(0xFFFF, 0xFFFF);
    place_button(&cpu, 1472, 1136); assert(!button.on);
    memset(map.ui, 0, sizeof map.ui);
    min_x = min_y = 0;
}

static void arrivals(void)
{
    map.ready = 1; shade_waits = 0;
    assert(!between_maps(1, 0));
    map.ready = 0;
    assert(between_maps(4, 0) == ravager);                      /* (the page left as it was; SL's PLEASE WAIT is shown) */
    clock_us += 600000; assert(!between_maps(4, 0));
    assert(between_maps(1, 0));
    clock_us += 3000000; assert(between_maps(1, 0));
    map.ready = 1; assert(!between_maps(1, 0));
    map.ready = 0; assert(!between_maps(2, 1));                 /* (a window on the way) */
    assert(between_maps(1, 0));
    clock_us += 4100000; assert(!between_maps(1, 0));           /* no wide map comes: the game's own picture */
    map.ready = 1; between_maps(1, 0);
}

int main(void)
{
    lock = SDL_CreateMutex(); assert(lock);
    memset(map.visible, 1, sizeof map.visible);
    cpu.mem = calloc(1, MEM_SIZE); assert(cpu.mem);
    g_cpu = &cpu; ds = DATA;
    zoom = 12; crop_w = zoom_crop_w(zoom); crop_h = zoom_crop_h(zoom);
    inset_x = (crop_w - 320) / 2; inset_y = (crop_h - 200) / 2;
    for (int k = 0; k < 2; k++) {
        ravager = k; game.tag = k ? "ds2o" : "ds1o";
        screen_offset = 0x100; region_offset = 0x102;
        mem_write16(&cpu, DATA, screen_offset, 1); mem_write16(&cpu, DATA, region_offset, AREA);
        mem_write16(&cpu, DATA, ravager ? 0x1440 : 0x11B8, 1);
        map.ready = 1; map.region = AREA; fallback = 0;
        ways_out();
        edge();
        menu_button();
        arrivals();
    }
    puts("wide edges: ways out in the hidden row and column, the edge at rest, the menu button, arrivals");
    return 0;
}
