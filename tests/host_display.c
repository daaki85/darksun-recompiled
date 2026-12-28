/* What dsun.ini keeps of the window (remember_display, runtime/host.c): nothing from a headless run stopped from
 * outside (Ctrl+C, a script's timeout: SDL's quit event), which has none. It wrote "fullscreen=0" there and a
 * window size out of nowhere, over the player's. And the word a player gets when the program can't run the game
 * on (fatal, on the game's thread): the window only vanished. Needs SDL2. */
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
void irq_raise(int irq) { (void)irq; }
static int written, wide_was, high_was;
void host_remember_window(int w, int h) { written++; wide_was = w; high_was = h; }
void host_remember_fullscreen(int on) { written++; assert(!on); }
void host_remember_zoom(int quarters) { (void)quarters; written++; }
void host_remember_fps(int on) { (void)on; written++; }

void audio_close(void) {}
int vga_text_mode(void) { return 0; }
void opl_report(void) {}
void ail_report(void) {}
void mpu_report(void) {}
void gus_report(void) {}
void dispatch_dump_misses(const char *path) { (void)path; }
const char *g_build_dir = "/nonexistent";
const char *log_path(void) { return "the log"; }
static const char *told, *told_log;
void tell_player(int headless, const GameDesc *g, const char *title, const char *body, const char *log)
{
    (void)headless; assert(g == g_game && body);
    told = title; told_log = log;
}
static int stopping(void *arg) { (void)arg; fatal("nested %d deep", 2001); return 0; }

int main(void)
{
    remember_display(NULL, wide_zoom_get());
    assert(!written);
    SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
    assert(!SDL_Init(SDL_INIT_VIDEO));
    SDL_Window *win = SDL_CreateWindow("test", 0, 0, 960+2*GRIP, 540+BAR_H+GRIP, 0);
    assert(win);
    remember_display(win, wide_zoom_get());
    assert(written == 2 && wide_was == 960 && high_was == 540);
    tell_fatal(NULL, 1);
    assert(!told);                                           /* (a game that ended by itself: nothing said) */
    g_game_thread = SDL_CreateThread(stopping, "game", NULL);
    assert(g_game_thread);
    for (int i = 0; i < 200 && g_exit_code < 0; i++) SDL_Delay(10);
    assert(g_exit_code == 99);                               /* (the window's loop ends) */
    tell_fatal(win, 0);
    assert(told && !strcmp(told, "The game stopped") && told_log);
    puts("host display settings tests passed");
    fflush(stdout);
    _Exit(0);                                                /* (the game's thread waits for the end) */
}
