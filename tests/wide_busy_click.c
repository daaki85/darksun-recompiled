/* A left click made while the game's thread draws the map (it holds the map's lock; a pass at 2x took up to 274 ms
 * in Wake of the Ravager): the window's thread gives up on the lock after 40 ms. The click was dropped, and the
 * walk to an earlier click went on, in the other direction (Codex, #238). Now it is kept (wide_left_click) and
 * tried again by wide_rim_follow once the map is free; a newer click replaces it, and after a second and a half it
 * is dropped. Both games' mod builds; the real host.c scripted clicks, wide.c's handlers, a second thread holding
 * the lock for 240 ms. Needs SDL2. */
#define main ravager_wide_main
#define host_us fixture_clock
#define trace fixture_trace
#define host_hand_again own_host_hand_again
#include "ravager_wide.c"
#undef host_hand_again
#undef main
#undef trace
#undef host_us
#include "../runtime/host.c"
#include "../runtime/wide.c"
int dos_host_path(const char *dos, char *out, size_t n, int must_exist) { (void)dos; (void)out; (void)n; (void)must_exist; return 0; }
static SDL_sem *held;
static int hold(void *ms)
{
    SDL_LockMutex(lock);
    SDL_SemPost(held);
    SDL_Delay((Uint32)(intptr_t)ms);
    SDL_UnlockMutex(lock);
    return 0;
}
static void busy_for(int ms, void (*during)(void))
{
    SDL_Thread *t = SDL_CreateThread(hold, "redraw", (void *)(intptr_t)ms);
    assert(t); SDL_SemWait(held);
    during();
    SDL_WaitThread(t, NULL);
}
void irq_raise(int irq) { (void)irq; }
static double at;
static void click_now(void) { run_actions(at, 0); }

int main(void)
{
    lock = SDL_CreateMutex(); held = SDL_CreateSemaphore(0);
    static CPU game_cpu;                       /* (an empty map: nobody and nothing on it) */
    game_cpu.mem = calloc(1, MEM_SIZE); assert(game_cpu.mem);
    g_cpu = &game_cpu;
    assert(lock && held);
    map.ready = 1; memset(map.visible, 1, sizeof map.visible);
    zoom = 8; crop_w = 960; crop_h = 540; inset_x = 320; inset_y = 170;
    map.camera_x = inset_x; map.camera_y = inset_y;
    parse_input("1:wideclick=1500,540 2:wideclick=400,540 3:wideclick=1500,540 5:wideclick=400,540 6:wideclick=1500,540 "
                "7:wideclick=400,540");
    const char *tags[] = { "ds1o", "ds2o" };
    for (int k = 0; k < 2; k++) {
        game.tag = tags[k]; ravager = k;
        g_next_act = 0; rim.pending = 0; click_later.on = 0;
        int x, y;
        run_actions(1, 0); assert(rim.pending && rim.x == 750);    /* (the map free: right, then left) */
        run_actions(2, 0); assert(rim.pending && rim.x == 200);
        at = 3; busy_for(240, click_now);                           /* right again, the map busy: kept, the walk left dropped */
        assert(!rim.pending && click_later.on);
        assert(wide_rim_follow(&x, &y) && x > 160);                 /* (free again: clicked, towards the right) */
        assert(rim.pending && rim.x == 750 && !click_later.on);
        at = 5; busy_for(240, click_now);                           /* a kept click ... */
        at = 6; busy_for(240, click_now);                           /* ... replaced by a newer one */
        assert(wide_rim_follow(&x, &y) && x > 160 && rim.x == 750);
        at = 7; busy_for(240, click_now);                           /* one kept too long: dropped */
        SDL_Delay(1600);
        assert(!wide_rim_follow(&x, &y) && !click_later.on && !rim.pending);
    }
    puts("wide busy map click tests passed");
    return 0;
}
