/* A click on the outer map that has to land on its very spot (wide_rim_click, wide_rim_follow, runtime/wide.c): a
 * spell, an attack or a look with their pointers, and in a fight any click. The game's point is held at its
 * screen's edge till the map has scrolled the spot in and stands still, then clicked there once; a walk out of
 * a fight still clicks the edge first. A spell aimed at the outer map went off at the view's edge, and the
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
