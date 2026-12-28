/* A press of the expanded combat log's minus button while the game's thread draws the map: the view's hit test
 * gave up on the map's lock, the lock came free before the map around the view was asked, and the click walked the
 * party right, as one on the ground beside the panel (Codex, #245; after #242's kept clicks). A click whose any
 * step missed the map is kept whole and tried again from the first step: it reaches the panel's button, and never
 * starts a walk. Both games' mod builds; the real host.c scripted clicks and wide.c's handlers, the panel's guest
 * rectangle as the expanded log's (130 rows at 2x), a second thread holding the lock for 105 ms. Needs SDL2. */
#define main ravager_wide_main
#define host_us fixture_clock
#define trace fixture_trace
#define panel_picture stub_panel
#define host_hand_again own_host_hand_again
#include "ravager_wide.c"
#undef host_hand_again
#undef panel_picture
int panel_picture(int h, const uint8_t **pic, int *x, int *y, int *w, int *rows)
{
    (void)h; (void)pic;
    *x = 136; *y = 68; *w = 180; *rows = 130; return 1;
}
#undef main
#undef trace
#undef host_us
#include "../runtime/host.c"
#include "../runtime/wide.c"
int dos_host_path(const char *dos, char *out, size_t n, int must_exist) { (void)dos; (void)out; (void)n; (void)must_exist; return 0; }
static SDL_sem *held;
static int hold(void *unused)
{
    (void)unused;
    SDL_LockMutex(lock);
    SDL_SemPost(held);
    SDL_Delay(105);
    SDL_UnlockMutex(lock);
    return 0;
}
void irq_raise(int irq) { (void)irq; }

static void run(const char *tag)
{
    game.tag = tag; ravager = !strcmp(tag, "ds2o");
    if (!lock) { lock = SDL_CreateMutex(); held = SDL_CreateSemaphore(0); }
    assert(lock && held);
    map.ready = 1; memset(map.visible, 1, sizeof map.visible);
    zoom = 8; crop_w = 960; crop_h = 540; inset_x = 320; inset_y = 170;
    map.camera_x = inset_x; map.camera_y = inset_y;
    rim.pending = 0; click_later.on = 0;
    g_nacts = g_next_act = 0;
    parse_input("1:wideclick=1820,460 2:wideclick=1820,460");
    run_actions(1, 0);                                   /* the map free: the panel's minus, at 296,74 */
    assert(g_mx == 296 && g_my == 74 && !rim.pending);
    g_mx = g_my = 0;
    SDL_Thread *t = SDL_CreateThread(hold, "redraw", NULL);
    assert(t); SDL_SemWait(held);
    run_actions(2, 0);                                   /* the map busy a moment */
    SDL_WaitThread(t, NULL);
    int x = g_mx, y = g_my;
    if (!x && !y) assert(wide_rim_follow(&x, &y));       /* (kept, and given once the map is free) */
    fprintf(stderr, "%s: click %d,%d, walk %d\n", tag, x, y, rim.pending);
    assert(!rim.pending);                                /* never a walk */
    assert(x == 296 && y == 74);                         /* the panel's button */
}

int main(void)
{
    run("ds1o");
    run("ds2o");
    puts("wide panel press on a busy map tests passed");
    return 0;
}
