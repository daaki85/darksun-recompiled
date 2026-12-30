/* The game's bare page is on show between the map and a window. A script with work to do there (Draj's crowd lays
 * down ten heaps of coins after its message) left it for a quarter of a second, in 4:3 at 5x. Now the last canvas
 * stays until the map or the next window is there: half a second at most, or ten seconds while the page is still the
 * closed window's picture (a slow computer: issue 500). A shop's page drawn again keeps the canvas too (issue 502). The real wide_background, a window and a clock of the test's
 * own. Needs SDL2. */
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
static uint64_t now_us = 1000000;
static uint64_t test_clock(void) { return now_us; }
static int window_up;
static int test_window(void) { return window_up; }
static int talk_up;
static int test_talk(void) { return talk_up; }
static void test_draw(uint32_t *dst, const uint32_t *palette, const uint8_t *live, const uint8_t *pointer,
                      const uint16_t *before, const uint16_t *under, const WindowSteps *steps) {}     /* (the window's own drawing: other tests') */
#define host_us test_clock
#define wide_screen_open test_window
#define wide_screen_draw test_draw
#define wide_screen_talk test_talk
#include "../runtime/wide.c"
#undef host_us
#undef wide_screen_open
#undef wide_screen_draw
#undef wide_screen_talk
void irq_raise(int irq) { (void)irq; }

static uint32_t canvas[WIDE_OUTPUT_W * WIDE_OUTPUT_H];
/* What a refresh shows: 'm' the map, 'w' a window, 's' the bare page, '-' the canvas as it was. */
static char refresh(int screen, int window, int ms)
{
    now_us += (uint64_t)ms * 1000;
    picture.screen = screen; window_up = window;
    canvas[0] = 0x12345678;
    int fresh = wide_background(canvas, 1);
    if (fresh < 0) { assert(canvas[0] == 0x12345678); return '-'; }
    return !strcmp(report_view, "map") ? 'm' : !strcmp(report_view, "window") ? 'w' : 's';
}

int main(void)
{
    static CPU cpu;
    lock = SDL_CreateMutex(); assert(lock);
    g_cpu = &cpu;
    map.ready = 1; memset(map.visible, 1, sizeof map.visible);
    zoom = 12; crop_w = 640; crop_h = 360; inset_x = 320; inset_y = 170;
    map.camera_x = inset_x; map.camera_y = inset_y;
    assert(refresh(2, 0, 16) == 's');       /* a page with nothing before it */
    assert(refresh(1, 0, 16) == 'm');
    text_mode = 1;                          /* the game has left for DOS (#506): its black screen, not the map in its colors */
    assert(!wide_background(canvas, 1));
    text_mode = 0;
    assert(refresh(1, 0, 16) == 'm');
    assert(refresh(2, 0, 16) == '-');       /* the window on its way */
    assert(refresh(2, 1, 16) == 'w');
    assert(refresh(2, 0, 16) == '-');       /* the window gone, the script at work */
    assert(refresh(2, 0, 230) == '-');
    assert(refresh(1, 0, 16) == 'm');       /* the map is back: no page in between */
    assert(refresh(2, 1, 16) == 'w');
    assert(refresh(2, 0, 16) == '-');
    assert(refresh(2, 1, 16) == 'w');       /* one window after another */
    assert(refresh(2, 0, 499) == '-');
    assert(refresh(2, 0, 2) == '-');        /* (a slow computer: the closed window's picture is still there) */
    assert(refresh(2, 0, 9490) == '-');
    assert(refresh(2, 0, 10) == 's');       /* the game stays there: its page after all */
    assert(refresh(2, 1, 16) == 'w');
    assert(refresh(2, 0, 499) == '-');
    memset(picture.pixels, 7, sizeof picture.pixels);
    assert(refresh(2, 0, 2) == 's');        /* another picture: shown after half a second */
    assert(refresh(1, 0, 16) == 'm');
    assert(refresh(2, 0, 499) == '-');
    assert(refresh(2, 0, 2) == 's');        /* and so is a page after the map */
    /* a shop's page drawn again: the canvas stays till its goods are read, a second at most */
    assert(refresh(2, 1, 16) == 'w');
    shop_painting = 1; shop_redrawn_at = now_us;
    assert(refresh(2, 1, 16) == '-' && refresh(2, 1, 980) == '-');
    assert(refresh(2, 1, 5) == 'w');
    shop_redrawn_at = now_us;
    assert(refresh(2, 1, 16) == '-');
    wide_shop_close();
    assert(refresh(2, 1, 16) == 'w');
    /* between two boxes of one talk (issue 512): the canvas stays till the map's main loop makes a pass, or the map changes,
     * two seconds at most; the pointer alone is no change */
    talk_up = 1;
    assert(refresh(2, 1, 16) == 'w' && refresh(2, 0, 16) == '-' && refresh(1, 0, 16) == 'm');   /* (no pass ever told of: no wait) */
    SDL_AtomicSet(&loop_passes, 5);
    assert(refresh(2, 1, 16) == 'w' && refresh(2, 0, 600) == '-');
    assert(refresh(1, 0, 16) == '-' && refresh(1, 0, 1200) == '-');
    memset(picture.tags, 1, 200); memset(picture.pixels, 9, 200);
    assert(refresh(1, 0, 16) == '-');
    assert(refresh(2, 1, 16) == 'w');       /* the next box, no map between */
    assert(refresh(1, 0, 16) == '-');
    SDL_AtomicAdd(&loop_passes, 1);         /* the talk is over */
    assert(refresh(1, 0, 16) == 'm');
    assert(refresh(2, 1, 16) == 'w' && refresh(1, 0, 16) == '-');
    memset(picture.pixels + 32000, 9, 200); /* somebody walks */
    assert(refresh(1, 0, 16) == 'm' && refresh(1, 0, 16) == 'm');
    assert(refresh(2, 1, 16) == 'w' && refresh(1, 0, 16) == '-' && refresh(1, 0, 1980) == '-' && refresh(1, 0, 10) == 'm');
    talk_up = 0;
    assert(refresh(2, 1, 16) == 'w' && refresh(1, 0, 16) == 'm');   /* another window: at once */
    puts("wide window closing tests passed");
    return 0;
}
