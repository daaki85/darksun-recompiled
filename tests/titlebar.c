/* SDL's dummy driver cannot do native hit testing. Call the callback with
 * window points, and exercise the very same conversion as the host loop. */
#include <assert.h>
#include "../runtime/picker.c"

static SDL_HitTestResult hit(TitleBar *bar, int x, int y)
{
    SDL_Point p = {x,y};
    return drag_frame(bar->window,&p,bar);
}

static SDL_Event button(TitleBar *bar, Uint32 type, int x, int y, int swallowed)
{
    SDL_Event e = {.type = type};
    e.button.button = SDL_BUTTON_LEFT;
    e.button.x = x;
    e.button.y = y;
    assert(game_event(bar,&e,320,240,0) == swallowed);
    return e;
}

int main(void)
{
    assert(SDL_Init(SDL_INIT_VIDEO) == 0);
    SDL_Window *w = SDL_CreateWindow("Bar",0,0,970,585,SDL_WINDOW_BORDERLESS | SDL_WINDOW_RESIZABLE);
    assert(w);
    TitleBar bar = {.window = w};
    assert(hit(&bar,200,20) == SDL_HITTEST_DRAGGABLE);
    assert(hit(&bar,904,20) == SDL_HITTEST_NORMAL);
    assert(hit(&bar,944,20) == SDL_HITTEST_NORMAL);
    assert(hit(&bar,0,0) == SDL_HITTEST_RESIZE_TOPLEFT);
    assert(hit(&bar,969,584) == SDL_HITTEST_RESIZE_BOTTOMRIGHT);
    assert(hit(&bar,4,200) == SDL_HITTEST_RESIZE_LEFT);
    assert(hit(&bar,5,200) == SDL_HITTEST_NORMAL);
    assert(hit(&bar,964,579) == SDL_HITTEST_NORMAL);
    SDL_SetModState(KMOD_ALT);
    assert(hit(&bar,5,200) == SDL_HITTEST_DRAGGABLE);
    assert(hit(&bar,944,20) == SDL_HITTEST_NORMAL);
    SDL_SetModState(KMOD_NONE);

    SDL_Rect p = game_picture(&bar,320,240);
    assert(p.x == 125 && p.y == 40 && p.w == 720 && p.h == 540);
    SDL_Event e = button(&bar,SDL_MOUSEBUTTONDOWN,485,310,0);
    assert(e.button.x == 160 && e.button.y == 120);
    e = button(&bar,SDL_MOUSEBUTTONUP,844,579,0);
    assert(e.button.x == 319 && e.button.y == 239);
    e = button(&bar,SDL_MOUSEBUTTONDOWN,125,40,0);
    assert(e.button.x == 0 && e.button.y == 0);
    button(&bar,SDL_MOUSEBUTTONUP,944,20,0); /* release over close */
    assert(!bar.pressed);

    p = game_picture(&bar,1920,1080);
    assert(p.x == 5 && p.y == 40 && p.w == 960 && p.h == 540);
    e.type = SDL_MOUSEMOTION;
    e.motion.x = 580;
    e.motion.y = 310;
    assert(!game_event(&bar,&e,1920,1080,0));
    assert(e.motion.x == 1150 && e.motion.y == 540);
    button(&bar,SDL_MOUSEBUTTONDOWN,944,20,1);
    button(&bar,SDL_MOUSEBUTTONUP,485,310,1); /* cancel */
    assert(!bar.pressed);
    button(&bar,SDL_MOUSEBUTTONDOWN,944,20,1);
    e = button(&bar,SDL_MOUSEBUTTONUP,944,20,0);
    assert(e.type == SDL_QUIT);

    SDL_SetWindowSize(w,1368,800);
    bar.width = 684;
    bar.height = 400;
    assert(hit(&bar,400,40) == SDL_HITTEST_DRAGGABLE);
    assert(hit(&bar,1314,40) == SDL_HITTEST_NORMAL);
    assert(hit(&bar,400,80) == SDL_HITTEST_NORMAL);
    assert(!SDL_SetWindowFullscreen(w,SDL_WINDOW_FULLSCREEN_DESKTOP));
    bar.width = bar.height = 0;
    SDL_SetModState(KMOD_ALT);
    assert(hit(&bar,0,0) == SDL_HITTEST_NORMAL);
    assert(hit(&bar,400,20) == SDL_HITTEST_NORMAL);
    SDL_DestroyWindow(w);
    SDL_Quit();
    puts("title bar hit tests and picture coordinates passed");
}
