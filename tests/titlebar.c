/* SDL's dummy driver cannot do native hit testing. Call the callback with
 * window points, and exercise the very same conversion as the host loop. */
#include <assert.h>
#include "../runtime/picker.c"

static SDL_HitTestResult hit(TitleBar *bar, int x, int y)
{
    SDL_Point p = {x,y};
    return game_hit(bar->window,&p,NULL);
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

    /* Startup windows keep the outline of their stone and fire. */
    for (int sky = 0; sky <= 1; ++sky) {
        SDL_Surface *art = desert_surface(684,328,sky);
        assert(art);
        Uint32 *pixels = art->pixels;
        int stride = art->pitch / 4;
        assert(!pixels[0] && !pixels[683] && !pixels[327*stride]);
        assert(pixels[164*stride+342] >> 24 == 255);
        assert((pixels[27*stride+342] >> 24) == 255);
        if (sky) {
            assert(pixels[342] == 0);                       /* empty sky */
            assert(pixels[40*stride+342] == 0xff000000);    /* black sun */
            assert(pixels[45*stride+200] & 0x00ffffff);     /* fire */
        }
        SDL_FreeSurface(art);
    }
    DragFrame menu = { .lw = 684, .lh = 400, .n = 1, .hold = {{50,157,584,52}} };
    SDL_SetWindowSize(w,1368,800);
    SDL_Point stone = {50,400}, row = {400,360};
    assert(drag_frame(w,&stone,&menu) == SDL_HITTEST_DRAGGABLE);
    assert(drag_frame(w,&row,&menu) == SDL_HITTEST_NORMAL);
    menu.hold[menu.n++] = exit_button(400);
    SDL_Point exit_point = {2*(PICK_W-PAD-54), 2*(400-63)};
    assert(drag_frame(w,&exit_point,&menu) == SDL_HITTEST_NORMAL);
    assert(!SDL_SetWindowFullscreen(w,SDL_WINDOW_FULLSCREEN_DESKTOP));
    SDL_SetModState(KMOD_ALT);
    assert(hit(&bar,0,0) == SDL_HITTEST_NORMAL);
    assert(hit(&bar,400,20) == SDL_HITTEST_NORMAL);
    SDL_DestroyWindow(w);
    SDL_SetModState(KMOD_NONE);
    /* Even with all nine entries, Exit cancels without selecting a game. */
    PickEntry entries[9];
    for (int i=0; i<9; ++i) entries[i] = (PickEntry){"Game","Ready",0,PICK_LAUNCH};
    SDL_Rect rows[9];
    SDL_Rect quit = exit_button(layout(entries,9,rows));
    assert(quit.y > rows[8].y + rows[8].h);
    SDL_Event click = {.type = SDL_MOUSEBUTTONDOWN};
    click.button.button = SDL_BUTTON_LEFT;
    click.button.x = quit.x+10;
    click.button.y = quit.y+10;
    assert(SDL_PushEvent(&click) == 1);
    click.type = SDL_MOUSEBUTTONUP;
    assert(SDL_PushEvent(&click) == 1);
    SDL_Event fallback = {.type = SDL_KEYDOWN};
    fallback.key.keysym.sym = SDLK_RETURN;
    assert(SDL_PushEvent(&fallback) == 1);
    int rebuild = 1;
    assert(picker_choose(entries,9,0,&rebuild) == -1 && !rebuild);
    SDL_Quit();
    puts("title bar hit tests and picture coordinates passed");
}
