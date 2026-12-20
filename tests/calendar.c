/* A paused game thread, an SDL renderer in memory and twelve distinct
 * solid-colour months. No window or game files needed. */
#include <assert.h>
#include "../runtime/calendar.c"

static int wide;
void bios_status(void) { assert(calendar_active()); }
static SDL_atomic_t ticks, stop;
int wide_enabled(void) { return wide; }
uint64_t host_us(void) { return (uint64_t)SDL_GetTicks() * 1000; }

static int game(void *arg)
{
    while (!SDL_AtomicGet(&stop)) {
        calendar_wait();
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

static Uint32 keys(Uint32 interval, void *arg)
{
    if (SDL_AtomicGet(&pause_state) != PAUSED) return 5;
    SDL_Event e = { .type = SDL_KEYDOWN };
    e.key.keysym.sym = SDLK_LEFT;
    SDL_PushEvent(&e);
    e.key.keysym.sym = SDLK_ESCAPE;
    SDL_PushEvent(&e);
    return 0;
}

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
        f = fopen(argv[1], "rb");
        assert(fgetc(f) == (wide ? 'W' : 'C'));
        fclose(f);
        /* The name as Windows' SDL_getenv leaves it once another setting is read: its one buffer
         * overwritten. The mailbox is still the one calendar_init was given. */
        char *env = getenv("DS_CALENDAR"), first = env[0];
        env[0] = '?';
        Uint8 header[HEADER] = "TYR1";
        header[4] = wide;
        f = fopen(argv[1], "wb");
        fwrite(header, 1, HEADER, f);
        Uint8 *pixels = malloc(w*h*3);
        for (int i = 0; i < MONTHS; ++i) {
            memset(pixels, i, w*h*3);
            fwrite(pixels, 1, w*h*3, f);
        }
        free(pixels);
        fclose(f);
        SDL_Delay(60);
        assert(SDL_AddTimer(10, keys, NULL));
        calendar_poll(ren,NULL);
        assert(SDL_AtomicGet(&pause_state) == RUNNING);
        env[0] = first;
        /* Left from Dominary wraps to the last page. */
        assert((*(Uint32 *)surface->pixels & 0xffffff) == 0x0b0b0b);
        int before = SDL_AtomicGet(&ticks);
        SDL_Delay(20);
        assert(SDL_AtomicGet(&ticks) > before);
        SDL_DestroyRenderer(ren);
        SDL_FreeSurface(surface);
    }
    SDL_AtomicSet(&stop, 1);
    SDL_WaitThread(thread, NULL);
    SDL_Quit();
    puts("Calendar pause and navigation passed");
}
