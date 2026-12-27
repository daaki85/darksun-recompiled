/* SDL's dummy driver cannot do native hit testing. Call the callback with
 * window points, and exercise the very same conversion as the host loop. */
#include <assert.h>
#include "../runtime/picker.c"

static SDL_HitTestResult hit(TitleBar *bar, int x, int y)
{
    SDL_Point p = {x,y};
    return game_hit(bar->window,&p,bar);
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

/* Compare with events rewritten by SDL on an undecorated reference window. */
static void grid(TitleBar *bar, int w, int h, int lw, int lh)
{
    SDL_SetWindowSize(bar->window,w+2*GRIP,h+BAR_H+GRIP);
    SDL_Window *ref = SDL_CreateWindow("Reference",0,0,w,h,SDL_WINDOW_HIDDEN);
    assert(ref);
    SDL_Renderer *renderer = SDL_CreateRenderer(ref,-1,SDL_RENDERER_SOFTWARE);
    assert(renderer && !SDL_RenderSetLogicalSize(renderer,lw,lh));
    SDL_FlushEvents(SDL_FIRSTEVENT,SDL_LASTEVENT);
    for (int y=0; y<h; y+=17) for (int x=0; x<w; x+=19) {
        SDL_Event expected = {.type = SDL_MOUSEMOTION};
        expected.motion.windowID = SDL_GetWindowID(ref);
        expected.motion.x = x;
        expected.motion.y = y;
        assert(SDL_PushEvent(&expected) == 1);
        assert(SDL_PeepEvents(&expected,1,SDL_GETEVENT,SDL_MOUSEMOTION,SDL_MOUSEMOTION) == 1);
        SDL_Event motion = {.type = SDL_MOUSEMOTION}, click = {.type = SDL_MOUSEBUTTONDOWN};
        click.button.button = SDL_BUTTON_LEFT;
        motion.motion.x = click.button.x = x+GRIP;
        motion.motion.y = click.button.y = y+BAR_H;
        assert(!game_event(bar,&motion,lw,lh,0));
        assert(!game_event(bar,&click,lw,lh,0));
        assert(motion.motion.x == expected.motion.x && motion.motion.y == expected.motion.y);
        assert(click.button.x == expected.motion.x && click.button.y == expected.motion.y);
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(ref);
}

int main(void)
{
    assert(SDL_Init(SDL_INIT_VIDEO) == 0);
    SDL_Window *w = SDL_CreateWindow("Bar",0,0,970,573,SDL_WINDOW_BORDERLESS | SDL_WINDOW_RESIZABLE);
    assert(w);
    TitleBar bar = {.window = w};
    assert(hit(&bar,200,20) == SDL_HITTEST_DRAGGABLE);
    assert(hit(&bar,904,20) == SDL_HITTEST_NORMAL);
    assert(hit(&bar,944,20) == SDL_HITTEST_NORMAL);
    assert(hit(&bar,0,0) == SDL_HITTEST_RESIZE_TOPLEFT);
    assert(hit(&bar,969,572) == SDL_HITTEST_RESIZE_BOTTOMRIGHT);
    assert(hit(&bar,4,200) == SDL_HITTEST_RESIZE_LEFT);
    assert(hit(&bar,5,200) == SDL_HITTEST_NORMAL);
    assert(hit(&bar,964,567) == SDL_HITTEST_NORMAL);
    SDL_SetModState(KMOD_ALT);
    assert(hit(&bar,5,200) == SDL_HITTEST_DRAGGABLE);
    assert(hit(&bar,944,20) == SDL_HITTEST_NORMAL);
    bar.alt_plays = 1; /* with the mod Alt and a click are the game's; the title bar still moves the window */
    assert(hit(&bar,5,200) == SDL_HITTEST_NORMAL);
    assert(hit(&bar,200,20) == SDL_HITTEST_DRAGGABLE);
    bar.alt_plays = 0;
    SDL_SetModState(KMOD_NONE);

    SDL_Rect p = game_picture(&bar,320,240,NULL);
    assert(p.x == 125 && p.y == BAR_H && p.w == 720 && p.h == 540);
    SDL_Event e = button(&bar,SDL_MOUSEBUTTONDOWN,485,BAR_H+270,0);
    assert(e.button.x == 160 && e.button.y == 120);
    e = button(&bar,SDL_MOUSEBUTTONUP,844,567,0);
    assert(e.button.x == 319 && e.button.y == 239);
    e = button(&bar,SDL_MOUSEBUTTONDOWN,125,BAR_H,0);
    assert(e.button.x == 0 && e.button.y == 0);
    button(&bar,SDL_MOUSEBUTTONUP,944,20,0); /* release over close */
    assert(!bar.pressed);

    p = game_picture(&bar,1920,1080,NULL);
    assert(p.x == 5 && p.y == BAR_H && p.w == 960 && p.h == 540);
    e.type = SDL_MOUSEMOTION;
    e.motion.x = 580;
    e.motion.y = BAR_H+270;
    assert(!game_event(&bar,&e,1920,1080,0));
    assert(e.motion.x == 1150 && e.motion.y == 540);
    button(&bar,SDL_MOUSEBUTTONDOWN,944,20,1);
    button(&bar,SDL_MOUSEBUTTONUP,485,BAR_H+270,1); /* cancel */
    assert(!bar.pressed);
    button(&bar,SDL_MOUSEBUTTONDOWN,944,20,1);
    e = button(&bar,SDL_MOUSEBUTTONUP,944,20,0);
    assert(e.type == SDL_QUIT);

    assert(BAR_H == 28 && control(970,CLOSE).h >= 20 && control(970,MINIMISE).h >= 20);
    const int sizes[][2] = {{1280,720},{1920,1080},{1000,700},{997,563}};
    for (unsigned i=0; i<SDL_arraysize(sizes); ++i) {
        grid(&bar,sizes[i][0],sizes[i][1],320,240);
        grid(&bar,sizes[i][0],sizes[i][1],1920,1080);
    }

    /* The Loader's 1920x1080 on such a screen (its taskbar 40 high), and a size kept from a bigger one: the
     * whole window on the screen, the picture in its shape. */
    const int asked[][2] = {{1920,1080},{2560,1440},{960,720},{960,540}};
    const SDL_Rect rooms[] = {{0,0,1920,1040},{0,25,1366,700},{-1280,0,1280,1024}};
    for (unsigned i=0; i<SDL_arraysize(asked); ++i) for (unsigned j=0; j<SDL_arraysize(rooms); ++j) {
        int ww = asked[i][0], wh = asked[i][1];
        SDL_Rect room = rooms[j], at = window_in(room,&ww,&wh), both;
        assert(at.w == ww+2*GRIP && at.h == wh+BAR_H+GRIP);
        assert(SDL_IntersectRect(&at,&room,&both) && both.w == at.w && both.h == at.h);
        assert(SDL_abs(ww*asked[i][1] - wh*asked[i][0]) <= asked[i][0]);
        if (asked[i][0]+2*GRIP <= room.w && asked[i][1]+BAR_H+GRIP <= room.h) assert(ww == asked[i][0] && wh == asked[i][1]);
        else assert(at.w >= room.w-2 || at.h >= room.h-2);
    }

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
