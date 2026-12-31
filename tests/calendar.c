/* A paused game thread, an SDL renderer in memory and solid-colour pages: the older Loader's twelve months
 * (TYR1), then a packet with an ask and its answer (PAG1). No window or game files needed. */
#include <assert.h>
#include "../runtime/calendar.c"

static int wide;
void bios_status(void) { assert(calendar_active()); }
static SDL_atomic_t ticks, stop;
int wide_enabled(void) { return wide; }
static uint64_t later = 1000000;             /* (the clock put on; it is never nought) */
uint64_t host_us(void) { return (uint64_t)SDL_GetTicks() * 1000 + later; }
volatile unsigned g_game_pictures;
static int word, map_up;
int wide_page_clicked(void) { return word; }
int wide_map_up(void) { return map_up; }
/* A pointer of one white dot a dot right of and below its tip. */
void wide_page_pointer(uint32_t *dots, int *dx, int *dy)
{
    SDL_memset(dots, 0, POINTER_DOTS*POINTER_DOTS*4);
    dots[0] = 0xFFFFFFFF;
    *dx = *dy = 1;
}

/* The game's thread at one of its polls, with the button's number in its word or not. */
static void button_word(int is)
{
    word = is;
    calendar_hold(0);
}

/* From a click in the game menu to its page: the picture is kept, the game stands still once the map's pictures are
 * there, and nobody waits for a Loader that doesn't answer. */
static void awaits(void)
{
    assert(!calendar_awaited());
    button_word(1); map_up = 0;
    assert(calendar_awaited() && pause_state.value == RUNNING);
    button_word(0);                          /* (the Loader has seen it) */
    g_game_pictures += 5;
    assert(calendar_awaited() && pause_state.value == RUNNING);
    map_up = 1;
    assert(calendar_awaited() && pause_state.value == RUNNING);
    g_game_pictures += SETTLED;
    assert(calendar_awaited() && pause_state.value != RUNNING);
    later += PAGE_US + 1000;
    assert(!calendar_awaited() && pause_state.value == RUNNING);
    assert(!calendar_awaited());
    button_word(1);                          /* (no Loader: the word stays) */
    assert(calendar_awaited());
    later += SEEN_US + 1000;
    assert(!calendar_awaited() && !calendar_awaited());
    button_word(0);
    assert(!calendar_awaited());
    button_word(1);
    assert(calendar_awaited());
    calendar_not_awaited();                  /* (Escape) */
    assert(!calendar_awaited() && pause_state.value == RUNNING);
    button_word(0); map_up = 0;
    assert(!calendar_awaited());
    button_word(1); button_word(0);          /* (seen and wiped between two looks) */
    assert(calendar_awaited());
    calendar_not_awaited();
    assert(!calendar_awaited());
}

static int game(void *arg)
{
    while (!SDL_AtomicGet(&stop)) {
        while (calendar_hold(1)) SDL_Delay(2);
        SDL_AtomicIncRef(&ticks);
        SDL_Delay(1);
    }
    return 0;
}

static int event_watch(void *arg, SDL_Event *event)
{
    if (event->type == SDL_KEYDOWN) {
        assert(SDL_AtomicGet(&pause_state) == PAUSED);
        int before = SDL_AtomicGet(&ticks);
        SDL_Delay(10);
        assert(SDL_AtomicGet(&ticks) == before);
    }
    return 1;
}

static void push(SDL_Keycode sym)
{
    SDL_Event e = { .type = SDL_KEYDOWN };
    e.key.keysym.sym = sym;
    SDL_PushEvent(&e);
}

static Uint32 keys(Uint32 interval, void *arg)
{
    if (SDL_AtomicGet(&pause_state) != PAUSED) return 5;
    push(SDLK_LEFT);
    push(SDLK_ESCAPE);
    return 0;
}

static void le16(FILE *f, int v) { fputc(v & 255, f); fputc(v >> 8, f); }

static void solid(FILE *f, int colour)
{
    int n = (wide ? 480*270 : 320*200) * 3;
    while (n--) fputc(colour, f);
}

/* COUNT pages of the colours COLOUR, COLOUR + 1...; each has one button on KEY, to TARGET, its looks 100 more and 200 more. */
static void pages(const char *name, int answer, int count, int key, int target, int colour)
{
    FILE *f = fopen(name, "wb");
    assert(f);
    fwrite("PAG1", 1, 4, f);
    fputc(wide, f); fputc(answer, f); fputc(0, f); fputc(count, f);
    for (int i = 0; i < count; ++i) {
        fputc(1, f);
        le16(f, 10); le16(f, 10); le16(f, 20); le16(f, 20);
        le16(f, target); fputc(key, f);
    }
    for (int i = 0; i < count; ++i) solid(f, colour + i);
    for (int i = 0; i < count; ++i)
        for (int look = 1; look <= 2; ++look)
            for (int n = 0; n < 11*11*3; ++n) fputc(colour + i + look*100, f);
    fclose(f);
}

/* The key at the place CODE with the letter SYM, REPEAT: held since before. */
static void press_at(SDL_Scancode code, SDL_Keycode sym, int repeat)
{
    SDL_Event e = { .type = SDL_KEYDOWN };
    e.key.keysym.scancode = code;
    e.key.keysym.sym = sym;
    e.key.repeat = (Uint8)repeat;
    SDL_PushEvent(&e);
}

/* The key CODE held since it opened the page, another page's key, the page turned, then CODE pressed anew. On a Dvorak layout,
 * where the letters are elsewhere: the letter j from another key shuts nothing. */
static Uint32 own_keys(Uint32 interval, void *arg)
{
    const SDL_Scancode code = *(const SDL_Scancode *)arg;
    if (SDL_AtomicGet(&pause_state) != PAUSED) return 5;
    press_at(code, SDLK_h, 1);
    press_at(code == SDL_SCANCODE_J ? SDL_SCANCODE_K : SDL_SCANCODE_J, SDLK_j, 0);
    push(SDLK_RIGHT);
    press_at(code, SDLK_h, 0);
    return 0;
}

/* The older Loader's calendar: its four buttons at 10, 10 to 20, 20, the pages 0 to 11 in their own colours. */
static void months(const char *path)
{
    FILE *f = fopen(path, "wb");
    fwrite("TYR1", 1, 4, f);
    fputc(wide, f); fputc(0, f);
    for (int i = 0; i < MONTH_BUTTONS; ++i) { le16(f, 10); le16(f, 10); le16(f, 20); le16(f, 20); }
    for (int i = 0; i < MONTHS; ++i) solid(f, i);
    fclose(f);
}

/* The pointer to X, Y, then the left button pressed there (PRESS), then Escape. */
typedef struct { int x, y, press; } Hand;

static int hand(void *arg)
{
    const Hand *to = arg;
    while (SDL_AtomicGet(&pause_state) != PAUSED) SDL_Delay(2);
    SDL_Event e = { .type = SDL_MOUSEMOTION };
    e.motion.x = 15; e.motion.y = 15;
    SDL_PushEvent(&e);
    SDL_Delay(30);
    if (to->press) {
        SDL_Event b = { .type = SDL_MOUSEBUTTONDOWN };
        b.button.button = SDL_BUTTON_LEFT; b.button.x = 15; b.button.y = 15;
        SDL_PushEvent(&b);
        SDL_Delay(30);
    }
    e.motion.x = to->x; e.motion.y = to->y;
    SDL_PushEvent(&e);
    SDL_Delay(120);
    push(SDLK_ESCAPE);
    return 0;
}

/* The Loader's part: the mouse wheel, turned down, asks for number 5 as Down does, its answer has two pages, Right turns to the second. */
static int loader(void *arg)
{
    const char *name = arg;
    char part[600];
    SDL_snprintf(part, sizeof part, "%s.part", name);
    while (SDL_AtomicGet(&pause_state) != PAUSED) SDL_Delay(2);
    SDL_Event wheel = { .type = SDL_MOUSEWHEEL };
    wheel.wheel.y = wide ? 1 : -1;           /* (the second time on a mouse that reports its wheel flipped) */
    wheel.wheel.direction = wide ? SDL_MOUSEWHEEL_FLIPPED : SDL_MOUSEWHEEL_NORMAL;
    SDL_PushEvent(&wheel);
    for (;;) {
        FILE *f = fopen(name, "rb");
        Uint8 got[4];
        size_t n = f ? fread(got, 1, 4, f) : 0;
        if (f) fclose(f);
        if (n == 3 && got[0] == 'R') { assert(got[1] == 5 && got[2] == 0); break; }
        SDL_Delay(2);
    }
    pages(part, 1, 2, KEY_RIGHT, 1, 40);
    remove(name);                            /* (Windows won't rename over a file) */
    assert(rename(part, name) == 0);
    SDL_Delay(120);
    push(SDLK_RIGHT);
    push(SDLK_ESCAPE);
    return 0;
}

/* The word left for the Loader: 'W' or 'C', then PAD, what it says of a controller (EOF: nothing). */
static int mode_with(const char *name, int pad)
{
    FILE *f = fopen(name, "rb");
    int c = fgetc(f), p = fgetc(f);
    assert(p == 'P' && fgetc(f) == pad);
    assert(pad == EOF || fgetc(f) == EOF);
    fclose(f);
    return c;
}
static int mode(const char *name) { return mode_with(name, EOF); }

static void look(SDL_Renderer *ren) { SDL_Delay(60); calendar_poll(ren, NULL); }

int main(int argc, char **argv)
{
    assert(argc == 2);
    assert(SDL_Init(SDL_INIT_EVENTS | SDL_INIT_TIMER) == 0);
    SDL_setenv("DS_CALENDAR", argv[1], 1);
    SDL_Thread *thread = SDL_CreateThread(game, "game", NULL);
    assert(thread);
    SDL_AddEventWatch(event_watch, NULL);
    for (wide = 0; wide <= 1; ++wide) {
        int w = wide ? 480 : 320, h = wide ? 270 : 200;
        SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_Renderer *ren = SDL_CreateSoftwareRenderer(surface);
        assert(ren);
        FILE *f = fopen(argv[1], "wb");
        assert(f);
        fputc('?', f);
        fclose(f);
        calendar_init();
        assert(mode(argv[1]) == (wide ? 'W' : 'C'));
        awaits();
        /* The name as Windows' SDL_getenv leaves it once another setting is read: its one buffer
         * overwritten. The mailbox is still the one calendar_init was given. */
        char *env = getenv("DS_CALENDAR"), first = env[0];
        env[0] = '?';
        months(argv[1]);
        SDL_Delay(60);
        assert(SDL_AddTimer(10, keys, NULL));
        calendar_poll(ren,NULL);
        assert(SDL_AtomicGet(&pause_state) == RUNNING);
        env[0] = first;
        /* Left from Dominary wraps to the last page. */
        assert((*(Uint32 *)surface->pixels & 0xffffff) == 0x0b0b0b);
        /* Those buttons came without looks: the pointer over one, and a press, leave the page as it is. */
        static const Hand over = { 20, 10, 1 };
        months(argv[1]);
        SDL_Delay(60);
        SDL_Thread *pointer = SDL_CreateThread(hand, "hand", (void *)&over);
        assert(pointer);
        calendar_poll(ren, NULL);
        SDL_WaitThread(pointer, NULL);
        for (int y = 10; y <= 20; ++y)
            for (int x = 10; x <= 20; ++x)
                assert((((Uint32 *)((Uint8 *)surface->pixels + y*surface->pitch))[x] & 0xffffff) == 0);
        pages(argv[1], 0, 1, KEY_DOWN, ASK + 5, 30);
        SDL_Delay(60);
        SDL_Thread *other = SDL_CreateThread(loader, "loader", argv[1]);
        assert(other);
        calendar_poll(ren, NULL);
        SDL_WaitThread(other, NULL);
        assert((*(Uint32 *)surface->pixels & 0xffffff) == 0x292929);
        assert(mode(argv[1]) == (wide ? 'W' : 'C'));
        /* An answer after its screen was closed, a target past the last page and a packet too long show nothing. */
        for (int bad = 0; bad < 3; ++bad) {
            pages(argv[1], bad == 0, 1, KEY_RIGHT, bad == 1 ? 1 : 0, 50);
            if (bad == 2) { f = fopen(argv[1], "ab"); fputc(0, f); fclose(f); }
            SDL_Delay(60);
            calendar_poll(ren, NULL);
            assert((*(Uint32 *)surface->pixels & 0xffffff) == 0x292929);
            assert(mode(argv[1]) == (wide ? 'W' : 'C'));
        }
        /* The Loader has no page to show after all: its answer ends the wait. */
        button_word(1);
        assert(calendar_awaited());
        button_word(0);
        f = fopen(argv[1], "wb");
        fwrite("PAG1", 1, 4, f); fputc(wide, f); fputc(1, f); fputc(0, f); fputc(0, f);
        fclose(f);
        SDL_Delay(60);
        assert(calendar_awaited() && !calendar_poll(ren, NULL) && !calendar_awaited());
        assert(mode(argv[1]) == (wide ? 'W' : 'C'));
        /* A button lights up under the pointer, sinks while pressed, and is itself again once the pointer is off it. */
        static const struct { Hand hand; int colour; } looks[] = {
            { { 15, 15, 0 }, 120 }, { { 20, 10, 1 }, 220 }, { { 21, 15, 0 }, 20 }, { { 40, 40, 1 }, 20 } };
        for (int i = 0; i < 4; ++i) {
            pages(argv[1], 0, 1, KEY_RIGHT, 0, 20);
            SDL_Delay(60);
            SDL_Thread *mouse = SDL_CreateThread(hand, "hand", (void *)&looks[i].hand);
            assert(mouse);
            button_word(1);
            assert(calendar_awaited());
            button_word(0);
            assert(calendar_poll(ren, NULL) == 1 && !calendar_awaited());
            SDL_WaitThread(mouse, NULL);
            const Uint8 *row = (Uint8 *)surface->pixels + 15*surface->pitch;
            assert((((Uint32 *)row)[15] & 0xff) == (Uint32)looks[i].colour);
            assert((((Uint32 *)row)[21] & 0xff) == 20);
        }
        /* The key that opens a page shuts it: by the button's number, the calendar's with none (the date over the log). */
        static const struct { int number; SDL_Scancode code; } own[] = {
            { 0x8001, SDL_SCANCODE_J }, { 0x8002, SDL_SCANCODE_C }, { 0x8004, SDL_SCANCODE_O }, { 0x8005, SDL_SCANCODE_K },
            { 0, SDL_SCANCODE_C } };
        for (int i = 0; i < 5; ++i) {
            pages(argv[1], 0, 2, KEY_RIGHT, 1, 60);
            SDL_Delay(60);
            button_word(own[i].number);
            button_word(0);
            assert(SDL_AddTimer(10, own_keys, (void *)&own[i].code));
            assert(calendar_poll(ren, NULL) == 1);
            assert((*(Uint32 *)surface->pixels & 0xff) == 61);
        }
        /* A controller plugged in, its A and B changed over, and taken away: the word says so while no page is up. */
        if (!wide) {
            pad_pretend_button("a", 0);      /* (any use of it plugs it in) */
            look(ren);
            assert(mode_with(argv[1], 'G') == 'C');
            months(argv[1]);                 /* (a packet that waits is shown, never written over) */
            SDL_Delay(60);
            assert(waiting() && SDL_AddTimer(10, keys, NULL));
            g_pad_swap = 1;
            calendar_poll(ren, NULL);
            assert((*(Uint32 *)surface->pixels & 0xffffff) == 0x0b0b0b);
            assert(mode_with(argv[1], 'S') == 'C');
            g_pad_swap = 0;
            const PadLook none = { 0 };
            SDL_Event e;
            assert(!SDL_JoystickDetachVirtual(0));
            for (int i = 0; i < 100 && pad_connected(); i++, SDL_Delay(5)) while (pad_poll(NULL, &none, &e)) {}
            look(ren);
            assert(mode(argv[1]) == 'C');
        }
        int before = SDL_AtomicGet(&ticks);
        SDL_Delay(20);
        assert(SDL_AtomicGet(&ticks) > before);
        SDL_DestroyRenderer(ren);
        SDL_FreeSurface(surface);
    }
    SDL_AtomicSet(&stop, 1);
    SDL_WaitThread(thread, NULL);
    SDL_Quit();
    puts("Pages: pause, navigation, asks and bad packets passed");
}
