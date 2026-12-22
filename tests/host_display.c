/* What dsun.ini keeps of the window (remember_display, runtime/host.c): nothing from a headless run stopped from
 * outside (Ctrl+C, a script's timeout: SDL's quit event), which has none. It wrote "fullscreen=0" there and a
 * window size out of nowhere, over the player's. Needs SDL2. */
#define main ravager_wide_main
#define host_us fixture_clock
#define trace fixture_trace
#include "ravager_wide.c"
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
    puts("host display settings tests passed");
    return 0;
}
