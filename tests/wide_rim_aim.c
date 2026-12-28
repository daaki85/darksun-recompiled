/* A click on the outer map that has to land on its very spot (wide_rim_click, wide_rim_follow, runtime/wide.c): a
 * spell, an attack or a look with their pointers, and in a fight any click. The game's point is held at its
 * screen's edge till the map has scrolled the spot in and stands still, then clicked there once; a walk out of
 * a fight clicks a point at the edge at once, which the game's walk routine finds exchanged for the spot itself. A spell aimed at the outer map went off at the view's edge, and the
 * click's next tries walked the next member (Shattered Lands' fountain fight, 21 December 2026). A turn that
 * passes, another pointer or a map at its end drop the click; another pointer drops a walk's too. Both games' mod builds. */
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

enum { DATA = 0x5000 };
static void pointer(int mode) { mem_write16(&cpu, DATA, ravager ? 0x1440 : 0x11B8, mode); }
static void turn(int who) { mem_write16(&cpu, DATA, ravager ? 0x426D : 0x4979, who); }
static void fight(int on) { mem_write16(&cpu, DATA - (ravager ? 0x47E0 - 0x3C10 : 0x4356 - 0x377E), 0x19, on); }
static int follow(int *x, int *y, int ms) { clock_us += ms*1000; return wide_rim_follow(x, y); }

/* The game's finder (asked about its view's corner) and its count of squares, as pointer_beyond calls them. */
static int guest_squares, guest_nobody;
static void finder_or_count(CPU *c)
{
    int corner = !mem_read16(c, c->ss, c->sp+8) && !mem_read16(c, c->ss, c->sp+10);
    if (corner && mem_read16(c, c->ss, c->sp+4)) { mem_write16(c, DATA, ravager ? 0x656F : 0x57C8, 5); c->ax = guest_nobody ? 0xFFFF : 7; }
    else c->ax = guest_squares;
}

/* A click at window point 1800,400, right of the view: 1 when the game's edge is clicked at once. */
static int click(void)
{
    int x = -1, y = -1;
    rim.pending = 0;
    map.camera_x = inset_x + 400; map.camera_y = inset_y;
    world_left = map.camera_x - inset_x; world_top = 0;
    int edge = wide_rim_click(1800, 400, &x, &y);
    assert(rim.pending && (!edge || x > 160));
    return edge;
}

static void scrolled_to(void)
{
    int x, y;
    assert(!click());                                         /* (no click at the edge) */
    assert(follow(&x, &y, 16) == 2 && x == 319);              /* held at the edge the spot lies past */
    int spot_x = rim.x, spot_y = rim.y;
    for (int step = 0; step < 3; step++) {
        map.camera_x += 16;
        if (spot_x - map.camera_x < 320-RIM_IN) break;
        assert(follow(&x, &y, 300) == 2 && x == 319);
    }
    map.camera_x = spot_x - 300;                              /* in the view now, the map still moving */
    assert(follow(&x, &y, 16) == 2);
    assert(follow(&x, &y, 250) == 1);                         /* still: the spot itself */
    assert(x == 300 && y == spot_y - map.camera_y);
    assert(!rim.pending && !follow(&x, &y, 1500));            /* once */
}

/* The game's walk routine about to read the point it was clicked at (its far call's frame): *X, *Y after it. */
static void walk_called(int *x, int *y)
{
    cpu.ss = 0x7000; cpu.sp = 0x100;
    mem_write16(&cpu, cpu.ss, 0x106, *x); mem_write16(&cpu, cpu.ss, 0x108, *y);
    walk_beyond(&cpu);
    *x = (int16_t)mem_read16(&cpu, cpu.ss, 0x106); *y = (int16_t)mem_read16(&cpu, cpu.ss, 0x108);
}

/* A walk's click beyond the view sends the party to the very spot, whatever stands at the view's edge before it. */
static void walked_there(void)
{
    enum { GRID = 0x6000 };
    unsigned person = thing_at(things(&cpu), 7);
    int x, y, cam_x = inset_x + 400, cam_y = inset_y;
    camera = ravager ? 0x1408 : 0x1178;
    for (unsigned n = 0; n < (unsigned)(ravager ? RAV_THINGS_MAX : SL_THINGS_MAX); n++) mem_write8(&cpu, DATA, thing_at(things(&cpu), n), 0xFF);
    mem_write16(&cpu, DATA, camera, cam_x); mem_write16(&cpu, DATA, camera+2, cam_y);
    mem_write16(&cpu, DATA, ravager ? 0x538 : 0x556, 0); mem_write16(&cpu, DATA, ravager ? 0x53A : 0x558, GRID);
    for (int i = 0; i < SQUARES_ACROSS*SQUARES_DOWN; i++) mem_write8(&cpu, GRID, i, 0);

    assert(click()); x = rim.edge_x; y = rim.edge_y;                    /* bare ground: there, and all done */
    int spot_x = rim.x, spot_y = rim.y, at = (spot_y >> 4)*SQUARES_ACROSS + (spot_x >> 4);
    walk_called(&x, &y);
    assert(x == spot_x - cam_x && x > 319 && y == spot_y - cam_y && !rim.pending);

    assert(click()); x = 40; y = 60;                                    /* some other walk of the game's own */
    walk_called(&x, &y);
    assert(x == 40 && y == 60 && rim.pending && !rim.sent);

    mem_write8(&cpu, GRID, at, 0xC0); mem_write8(&cpu, GRID, at+1, 0x60); mem_write8(&cpu, GRID, at-SQUARES_ACROSS, 0x41);
    assert(click()); x = rim.edge_x; y = rim.edge_y;                    /* a wall's face: the open square beside it */
    walk_called(&x, &y);
    x += cam_x; y += cam_y;
    assert(!rim.pending && abs((x >> 4) - (spot_x >> 4)) + abs((y >> 4) - (spot_y >> 4)) == 1);
    assert(!(mem_read8(&cpu, GRID, (y >> 4)*SQUARES_ACROSS + (x >> 4)) & 0x40));

    mem_write8(&cpu, DATA, person, 0x10);                               /* somebody there: clicked too, once in the view */
    mem_write16(&cpu, DATA, person+3, spot_x-8); mem_write16(&cpu, DATA, person+5, spot_y-10);
    mem_write8(&cpu, DATA, person+(ravager ? 0x13 : 0x12), 16); mem_write8(&cpu, DATA, person+(ravager ? 0x14 : 0x13), 30);
    assert(click()); x = rim.edge_x; y = rim.edge_y;
    walk_called(&x, &y);
    assert(rim.pending && rim.sent);
    for (int step = 1; step < 4; step++) {                              /* the camera stands, the walker doesn't */
        mem_write16(&cpu, DATA, thing_at(things(&cpu), whose_turn() & 0xFFFF)+3, 16*step);
        assert(!follow(&x, &y, 700) && rim.pending);
    }
    mem_write16(&cpu, DATA, person+3, spot_x+2);                        /* they walked 10 dots on: the click goes along */
    map.camera_x = spot_x - 290;
    assert(follow(&x, &y, 16) == 1 && x == 300 && !rim.pending);
    mem_write16(&cpu, DATA, person+3, spot_x-8);
    assert(click()); x = rim.edge_x; y = rim.edge_y;
    walk_called(&x, &y);
    assert(!follow(&x, &y, 16));
    assert(!follow(&x, &y, 1100) && !rim.pending);                      /* the walker stands: no second try */

    /* A name Alt shows, beyond the view: the click is its thing's, wherever that goes meanwhile. */
    text_place[1] = (TextBox){1780, 380, 1820, 420};
    picture.texts.slot[1] = (FightText){.number = 9, .thing = 7, .w = 40, .h = 11};
    for (int alt = 0; alt < 2; alt++) {
        mem_write8(&cpu, 0x40, 0x17, alt ? 8 : 0);
        assert(click());
        assert(rim.named == alt && rim.x == spot_x && rim.y == spot_y + (alt ? 5 : 0));   /* (the middle of its picture) */
    }
    mem_write16(&cpu, DATA, person+3, spot_x+8);                        /* they walk on */
    assert(!follow(&x, &y, 16) && rim.x == spot_x+16);
    map.camera_x = spot_x - 200;
    picture.texts.slot[1].put = 1;                                      /* in the view: its name, whoever stands before it */
    picture.texts.slot[1].put_x = spot_x - 30; picture.texts.slot[1].put_y = map.camera_y + 50;
    assert(follow(&x, &y, 16) == 1 && x == 190 && y == 55);
    assert(click());
    map.camera_x = spot_x - 200;
    mem_write8(&cpu, 0x40, 0x17, 0);                                    /* Alt let go: the thing itself */
    assert(follow(&x, &y, 16) == 1 && x == 216 && y == spot_y + 5 - map.camera_y);
    picture.texts.slot[1].number = 0;
    assert(!point_hand(0, 0) == 0 && point_hand(820, 372) == (POINT_HAND | 205 << 16 | 93 << 24));

    /* What the pointer looks like out there is asked about the spot under the hand, not its stand-in at the edge, and
     * the finder it asks answers with who is there: nobody when they are too far to be looked at. */
    map.camera_x = cam_x; mouse_known = 1; mouse_wx = 1800; mouse_wy = 400;
    CPU before = cpu;
    cpu.ds = DATA; guest_routine = finder_or_count;
    for (int look = 0; look < 2; look++) for (int stands_in = 0; stands_in < 2; stands_in++) for (guest_squares = 20; guest_squares < 22; guest_squares++) {
        pointer(look ? 2 : 4);
        given = stands_in ? GIVEN_STAND_IN : 0;
        mem_write16(&cpu, cpu.ss, 0x104, 300); mem_write16(&cpu, cpu.ss, 0x106, 70);
        mem_write16(&cpu, DATA, ravager ? 0x656F : 0x57C8, 77);
        uint16_t sp = cpu.sp;
        pointer_beyond(&cpu);
        assert(cpu.sp == sp && mem_read16(&cpu, DATA, ravager ? 0x656F : 0x57C8) == 77);
        x = (int16_t)mem_read16(&cpu, cpu.ss, 0x104); y = (int16_t)mem_read16(&cpu, cpu.ss, 0x106);
        if (stands_in) assert(x == spot_x - cam_x && y == spot_y - cam_y);
        else assert(x == 300 && y == 70);
        for (int other = 1; other >= 0; other--) {                      /* (some other point first: the finder's own) */
            uint16_t ask[6] = { 0, 0, 0, 0, (uint16_t)(x + other), (uint16_t)y };
            for (int i = 6; i--; ) push16(&cpu, ask[i]);
            cpu.ax = 1234;
            assert(wide_far_thing(&cpu) == (stands_in && !other));
            assert(cpu.ax == (!stands_in || other ? 1234 : look && guest_squares > 20 ? 0xFFFF : 7));
            assert(!wide_far_thing(&cpu) || other);                     /* (once) */
            cpu.sp = sp;
        }
    }
    /* The finder passes over a thing whose picture isn't loaded yet: the one whose box is there, then. */
    guest_nobody = 1; guest_squares = 9; pointer(2); given = GIVEN_STAND_IN;
    mem_write16(&cpu, DATA, person+3, spot_x-8);
    for (int loaded = 0; loaded < 2; loaded++) {
        mem_write16(&cpu, DATA, person+(ravager ? 0x10 : 0x0F), loaded ? 5 : 0xFFFF);
        pointer_beyond(&cpu);
        assert(far_thing.asked && far_thing.thing == (loaded ? 0xFFFF : 7));
    }
    guest_nobody = 0;
    /* A look clicked out there, the map on its way: the pointer stays the clicked thing's, wherever the hand is by now. */
    guest_squares = 9; pointer(2); given = 0;
    rim.pending = rim.scroll = 1; rim.thing = 3; rim.x = cam_x + 250; rim.y = cam_y + 60;
    pointer_beyond(&cpu);
    assert(far_thing.asked && far_thing.thing == 3 && far_thing.x == 250 && far_thing.y == 60);
    rim.pending = 0; pointer_beyond(&cpu);
    assert(!far_thing.asked);
    cpu = before; pointer(1);
    given = 0; mouse_known = 0;
    mem_write8(&cpu, DATA, person, 0xFF);
}

/* The player's scrolling stops where the picture meets the map's edge, and a drag comes back with the hand's first move. */
static void scroll_kept_in(void)
{
    int x, y;
    still_on = 0;                                                    /* (the picture where the game's view is: apart, below) */
    min_x = min_y = 0; end_x = 2048; end_y = 1568;
    rim.pending = 0; held_map.on = 0; mouse_known = 1;
    CameraRange r = camera_range();
    int at_right = 2048 - crop_w + (crop_w-320)/2, at_bottom = 1568 - crop_h + (crop_h-200)/2;
    assert(r.x0 <= (crop_w-320)/2 && r.x0 > (crop_w-320)/2 - 8 && r.x1 >= at_right && r.x1 < at_right + 8);   /* (all of the map shown) */
    assert(r.y0 <= (crop_h-200)/2 && r.y0 > (crop_h-200)/2 - 8 && r.y1 >= at_bottom && r.y1 < at_bottom + 8);
    for (int side = 0; side < 4; side++) {
        int across = side < 2, out = side & 1;                       /* left, right, top, bottom */
        mouse_wx = across ? (out ? WIDE_OUTPUT_W-1 : 0) : 900; mouse_wy = across ? 500 : (out ? WIDE_OUTPUT_H-1 : 0);
        int edge = across ? (out ? r.x1 : r.x0) : (out ? r.y1 : r.y0), given_x = across ? (out ? 319 : 0) : 100, given_y = across ? 100 : (out ? 199 : 0);
        for (int beyond = -16; beyond <= 16; beyond += 16) {        /* (short of it, there, past it) */
            int at = edge + (out ? beyond : -beyond);
            mem_write16(&cpu, DATA, camera, across ? at : 600); mem_write16(&cpu, DATA, camera+2, across ? 500 : at);
            x = given_x; y = given_y;
            wide_scroll_stop(&x, &y);
            assert((x == given_x && y == given_y) == (beyond < 0));
            assert(beyond < 0 || (x > 0 && x < 318 && y > 0 && y < 199));
        }
        /* from far past it, the hand at the other edge: at once to where the picture is */
        int back_x = across ? (out ? -1 : 1) : 0, back_y = across ? 0 : (out ? -1 : 1);
        x = across ? (out ? 1728 : 0) : 600; y = across ? 504 : (out ? 1368 : 0);
        assert(scroll_kept(&x, &y, back_x, back_y));
        assert(across ? x == edge && y == 504 : y == edge && x == 600);
        assert(!scroll_kept(&x, &y, back_x, back_y));                                 /* once */
    }
    mouse_wx = 900; mouse_wy = 500; x = 1728; y = 1368;
    assert(!scroll_kept(&x, &y, 0, 0));                              /* no scrolling: the party stands out there */

    /* low on the right edge the games go down too: with the picture at the right, down alone; at the bottom too, nothing */
    mouse_wx = WIDE_OUTPUT_W-1; mouse_wy = 900;
    for (int bottom = 0; bottom < 2; bottom++) {
        mem_write16(&cpu, DATA, camera, r.x1); mem_write16(&cpu, DATA, camera+2, bottom ? r.y1 : 500);
        x = 319; y = 170; wide_scroll_stop(&x, &y);
        int way_x, way_y;
        assert(game_way(x, y, &way_x, &way_y) == !bottom && way_x == 0 && way_y == !bottom);
    }

    /* the hand inside the window, the game's point left on its screen's edge by a window that closed: no scrolling */
    mouse_wx = 1870; mouse_wy = 160;
    mem_write16(&cpu, DATA, camera, 600); mem_write16(&cpu, DATA, camera+2, 500);
    x = 319; y = 24; wide_scroll_stop(&x, &y);
    assert(x == 316 && y == 24 && !loop_way_x && !loop_way_y);
    x = 100; y = 0; wide_scroll_stop(&x, &y); assert(x == 100 && y == 2);
    rim.pending = rim.scroll = 1; x = 319; y = 24; wide_scroll_stop(&x, &y); assert(x == 319);   /* (a far look's own scroll) */
    rim.pending = rim.scroll = 0;

    /* the foot of the picture in its middle goes down alone, though the game's own view stands to the right of it */
    mouse_wx = WIDE_OUTPUT_W/2; mouse_wy = WIDE_OUTPUT_H-1;
    mem_write16(&cpu, DATA, camera, r.x1 + 88); mem_write16(&cpu, DATA, camera+2, 500);
    x = 72; y = 199; wide_scroll_stop(&x, &y);
    assert(x == 160 && y == 199);
    mouse_wx = WIDE_OUTPUT_W-1; mouse_wy = 900;

    /* a drag: 40 dots to the right edge, 100 past it, back */
    map.camera_x = r.x1 - 40; map.camera_y = 500;
    drag_moved(500, 100); assert(held_map.out_x == 500);
    drag_moved(460, 100); assert(held_map.out_x == 460);
    drag_moved(360, 100); assert(held_map.out_x == 460 && held_map.out_y == 100);
    drag_moved(370, 90); assert(held_map.out_x == 470 && held_map.out_y == 90);
    held_map.on = 0; mouse_known = 0;

    end_x = 700; r = camera_range();                                  /* an area narrower than the picture: it never moves that way */
    assert(r.x0 == r.x1); mouse_known = 1; mouse_wx = 0; mouse_wy = 500;
    mem_write16(&cpu, DATA, camera, 200); x = 0; y = 100; wide_scroll_stop(&x, &y);
    assert(x > 0); x = 200; y = 500; assert(!scroll_kept(&x, &y, -1, 0));
    end_x = 2048; mouse_known = 0;
}

/* The game's view elsewhere in a picture that stands still: the player's scrolling and dragging go on from the picture. */
static void scrolled_apart(void)
{
    enum { STACK = 0x7000, HELPER = 0x1234 };
    int x, y;
    still_on = 1; mouse_known = 1; rim.pending = 0; held_map.on = 0;
    CameraRange r = camera_range();
    still = (StillView){.x = 800, .y = 600, .game_x = 1000, .game_y = 640};
    map.camera_x = 1000; map.camera_y = 640;
    mem_write16(&cpu, DATA, camera, 1000); mem_write16(&cpu, DATA, camera+2, 640);
    assert(picture_camera(&cpu, &x, &y) && x == 800 && y == 600);

    /* H by the map's foot leaves the picture's camera beyond where the picture goes: scrolling starts from its real place */
    still.x = r.x1 + 80; still.y = r.y1 + 80; still_within(); assert(still.x == r.x1 && still.y == r.y1);
    still.x = 800; still.y = 600; still_within(); assert(still.x == 800 && still.y == 600);

    /* the right edge: it is the picture that must not have met the map's edge, not the game's view */
    mouse_wx = WIDE_OUTPUT_W-1; mouse_wy = 500;
    mem_write16(&cpu, DATA, camera, r.x1);
    x = 319; y = 100; wide_scroll_stop(&x, &y); assert(x == 319);
    still.x = r.x1; mem_write16(&cpu, DATA, camera, 1000);
    x = 319; y = 100; wide_scroll_stop(&x, &y); assert(x < 318);
    still.x = 800;

    /* the helper's step in a foe's turn: from the picture; its way back to the player's view, as it is */
    CPU before = cpu;
    game.tsr_cs = game.tsr_code = HELPER;
    cpu.ss = STACK; cpu.sp = 0x100;
    mem_write16(&cpu, STACK, 0x102, HELPER);
    mem_write16(&cpu, STACK, 0x104, 1000+16+160); mem_write16(&cpu, STACK, 0x106, 640+100);
    scroll_centre(&cpu);
    assert(mem_read16(&cpu, STACK, 0x104) == 800+16+160 && mem_read16(&cpu, STACK, 0x106) == 600+100);
    mem_write16(&cpu, STACK, 0x104, 500+160); mem_write16(&cpu, STACK, 0x106, 640+100);
    scroll_centre(&cpu);
    assert(mem_read16(&cpu, STACK, 0x104) == 500+160);

    /* a drag: the point given makes up for the way between the two, once */
    mouse_wx = 900;
    drag_moved(500, 100); assert(held_map.x == 800 && held_map.out_x == 500);
    drag_moved(490, 110); assert(held_map.x == 810 && held_map.y == 590 && held_map.out_x == 490 + 200 && held_map.out_y == 110 + 40);
    /* (the helper asks for its view at the start, less the point's way: 1000 - 190) */
    mem_write16(&cpu, STACK, 0x104, 810+160); mem_write16(&cpu, STACK, 0x106, 590+100);
    scroll_centre(&cpu);
    assert(mem_read16(&cpu, STACK, 0x104) == 810+160 && mem_read16(&cpu, STACK, 0x106) == 590+100);
    drag_moved(480, 110); assert(held_map.x == 820 && held_map.out_x == 480 + 200);
    held_map.on = 0; mouse_known = 0; still_on = 0;
    game.tsr_cs = game.tsr_code = 0;
    cpu = before;

    /* what the game shows, seen or not: well inside the picture, and not under its interface */
    memset(map.ui, 0, sizeof map.ui);
    still = (StillView){.x = 800, .y = 600};
    int left = 800 - (crop_w-320)/2, top = 600 - (crop_h-200)/2;
    assert(spot_seen(800, 600, left+50, top+50) == 2 && spot_seen(800, 600, left+30, top+50) == 1 && spot_seen(800, 600, left+50, top+30) == 1);
    assert(spot_seen(800, 600, left+crop_w-50, top+crop_h-50) == 2 && spot_seen(800, 600, left+crop_w-30, top+100) == 1);
    assert(!spot_seen(800, 600, left-1, top+100) && !spot_seen(800, 600, left+100, top+crop_h));
    int mid_x = left+crop_w/2, mid_y = top+crop_h/2;
    map.ui[(zoom_to_canvas(crop_h/2, zoom)-UI_TOP)/5*320 + (zoom_to_canvas(crop_w/2, zoom)-UI_LEFT)/5] = 1;
    assert(spot_seen(800, 600, mid_x, mid_y) == 1);
    memset(map.ui, 0, sizeof map.ui);
    int to_x, to_y;
    /* to somebody out of the picture, or at its edge: they in the middle of it; nowhere for one well in it */
    assert(!place_for(left+100, top+100, &to_x, &to_y));
    assert(place_for(left-30, top+100, &to_x, &to_y) && to_x == ((left-30-160) & ~3) && to_y == (top & ~3));    /* (a whole scroll step) */
    assert(place_for(left+20, top+100, &to_x, &to_y) && spot_seen(to_x, to_y, left+20, top+100) == 2);
    /* something over the middle's right side: they to the left of it, with room to walk on */
    for (int r = 0; r < 200; r++) memset(map.ui + r*320 + 170, 1, 150);
    assert(place_for(left-30, top+100, &to_x, &to_y) && to_x == ((left-30) & ~3));
    memset(map.ui, 0, sizeof map.ui);
    /* somebody at the map's own edge: the picture can show them no better */
    assert(spot_seen(800, 0, left+100, 10) == 2 && spot_seen(800, 1368, left+100, 1560) == 2);
    memset(map.ui, 0, sizeof map.ui);

    /* the leader over the picture's top, a step above the game's own view as well: the picture goes to them; not to one who is
     * far from that view, which the game shows for something else */
    unsigned who = thing_at(things(&cpu), whose_turn() & 0xFFFF);
    mem_write8(&cpu, DATA, who, 0x10);
    mem_write8(&cpu, DATA, who+(ravager ? 0x13 : 0x12), 16); mem_write8(&cpu, DATA, who+(ravager ? 0x14 : 0x13), 34);
    mem_write16(&cpu, DATA, who+3, left+300); mem_write16(&cpu, DATA, who+5, top-60);
    assert(go_there(&cpu, left+200, top-60+17+8, 0, &to_x, &to_y) && spot_seen(to_x, to_y, left+308, top-43) == 2);
    assert(!go_there(&cpu, left+200, top+100, 0, &to_x, &to_y));
}

int main(void)
{
    lock = SDL_CreateMutex(); assert(lock);
    map.ready = 1; memset(map.visible, 1, sizeof map.visible);
    cpu.mem = calloc(1, MEM_SIZE); assert(cpu.mem);
    g_cpu = &cpu; ds = DATA;
    zoom = 8; crop_w = zoom_crop_w(zoom); crop_h = zoom_crop_h(zoom);
    inset_x = (crop_w - 320) / 2; inset_y = (crop_h - 200) / 2;
    for (int k = 0; k < 2; k++) {
        int x, y;
        ravager = k; game.tag = k ? "ds2o" : "ds1o";
        /* (a hand beyond the view in a fight: the game's point keeps off the figure that stands where the line meets
         *  the view's edge, whose chance to hit was shown for the one under the hand) */
        assert(rim_edge_within(400, 100, 16, 16, 34, 34, &x, &y) && x == 285 && y == 100);
        rim_box[0] = (TextBox){270, 80, 300, 120}; rim_boxes = 1;
        assert(rim_edge_within(400, 100, 16, 16, 34, 34, &x, &y) && x < 270 && x > 250 && y == 100);
        rim_boxes = 0;
        turn(0); fight(0); pointer(1);
        assert(click());                                      /* a walk out of a fight: the edge, as before */
        int spot_x = rim.x;
        pointer(0);                                           /* (the sequel's own while it moves its map: no pointer of the player's) */
        assert(!follow(&x, &y, 16) && rim.pending);
        map.camera_x = spot_x - 300;
        pointer(4);                                           /* the sword taken up on the way (a right click) */
        assert(!follow(&x, &y, 16) && !rim.pending);          /* the walk's spot is not attacked */
        pointer(1);
        assert(click());
        map.camera_x = rim.x - 300;
        assert(follow(&x, &y, 16) == 1 && x == 300);          /* a walk left alone: its spot */
        walked_there();
        scroll_kept_in();
        scrolled_apart();
        static const int aims[] = { 2, 4, 5 };                /* look, attack, a spell */
        for (unsigned i = 0; i < 3; i++) { pointer(aims[i]); scrolled_to(); }
        fight(1); pointer(1);
        scrolled_to();                                        /* a walk in a fight */

        assert(!click() && follow(&x, &y, 16) == 2);
        turn(1);
        assert(!follow(&x, &y, 16) && !rim.pending);          /* the next member's turn */
        pointer(5);
        assert(!click() && follow(&x, &y, 16) == 2);
        pointer(1);
        assert(!follow(&x, &y, 16) && !rim.pending);          /* the spell put away */
        assert(!click() && follow(&x, &y, 16) == 2);
        assert(!follow(&x, &y, 1100) && !rim.pending);        /* the map goes no further */
    }
    puts("wide rim aim tests passed");
    return 0;
}
