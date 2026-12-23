/* The Loader publishes a snapshot of the current year when the date is
 * clicked. The SDL thread owns the modal screen and all navigation. The
 * game thread parks before its next timer poll and needs no Loader to exit. */
#include "wide.h"
#include "calendar.h"
#include "titlebar.h"
#include "host_names.h"
#include <SDL.h>
#include <stdlib.h>
#include <string.h>

/* The mailbox's name, in a copy of our own: on Windows SDL_getenv answers every name in one buffer,
 * so the name kept from it became the next setting read (an SDL hint's) and the Loader's calendar
 * was never seen there (Daaki, 2026-12-19; wide_env's story, 2026-12-08). */
static char *path;
static SDL_atomic_t pause_state;
enum { RUNNING, REQUESTED, PAUSED };

int calendar_active(void)
{
    return SDL_AtomicGet(&pause_state) == PAUSED;
}

void calendar_wait(void)
{
    if (!SDL_AtomicGet(&pause_state)) return;
    SDL_AtomicCAS(&pause_state, REQUESTED, PAUSED);
    while (SDL_AtomicGet(&pause_state) == PAUSED) SDL_Delay(2);
}

static void ready(void)
{
    SDL_RWops *f = SDL_RWFromFile(path, "wb");
    if (f) {
        SDL_WriteU8(f, wide_enabled() ? 'W' : 'C');
        SDL_RWclose(f);
    }
}

void calendar_init(void)
{
    const char *given = SDL_getenv("DS_CALENDAR");
    if (!given || !*given) return;
    char *name = host_to_utf8(given);            /* (SDL reads a file's name as UTF-8: host_names.h) */
    SDL_RWops *f = SDL_RWFromFile(name, "rb");
    if (!f) { SDL_free(name); return; }
    int fresh = SDL_RWsize(f) == 1 && SDL_ReadU8(f) == '?';
    SDL_RWclose(f);
    if (fresh) {
        SDL_free(path);
        path = name;
        ready();
    } else SDL_free(name);
}

enum { MONTHS = 12, BUTTONS = 4, HEADER = 6 + BUTTONS * 8 };

static int button(const Uint8 *header, int x, int y)
{
    for (int i = 0; i < BUTTONS; ++i) {
        const Uint8 *p = header + 6 + 8*i;
        int l = p[0] + 256*p[1], t = p[2] + 256*p[3];
        int r = p[4] + 256*p[5], b = p[6] + 256*p[7];
        if (x >= l && x <= r && y >= t && y <= b) return i;
    }
    return -1;
}

static void display(TitleBar *bar, SDL_Renderer *ren, SDL_Texture *tex, const Uint8 *header,
                    const Uint8 *pages, int w, int h)
{
    int today = header[5], page = today, drawn = -1;
    int cursor = SDL_ShowCursor(SDL_QUERY);
    SDL_ShowCursor(SDL_ENABLE);
    int down = -1, done = 0;
    while (!done) {
        if (page != drawn) {
            if (SDL_UpdateTexture(tex, NULL, pages + page*w*h*3, w*3)) break;
            drawn = page;
        }
        game_present(bar,ren,tex,NULL,w,h);
        bios_status();
        SDL_Event e;
        if (!SDL_WaitEventTimeout(&e, 50)) continue;
        if (game_event(bar,&e,w,h,1)) continue;
        int action = -1;
        if (e.type == SDL_QUIT) {
            SDL_PushEvent(&e);
            break;
        }
        if (e.type == SDL_KEYDOWN) {
            switch (e.key.keysym.sym) {
                case SDLK_LEFT: action = 0; break;
                case SDLK_HOME: action = 1; break;
                case SDLK_RIGHT: action = 2; break;
                case SDLK_ESCAPE: action = 3; break;
            }
        }
        if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT)
            down = button(header, e.button.x, e.button.y);
        if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT) {
            if (down == button(header, e.button.x, e.button.y)) action = down;
            down = -1;
        }
        switch (action) {
            case 0: page = (page + MONTHS - 1) % MONTHS; break;
            case 1: page = today; break;
            case 2: page = (page + 1) % MONTHS; break;
            case 3: done = 1; break;
        }
    }
    SDL_ShowCursor(cursor);
}

void calendar_poll(SDL_Renderer *ren, TitleBar *bar)
{
    static uint64_t next;
    if (!path || host_us() < next) return;
    next = host_us() + 50000;
    SDL_RWops *f = SDL_RWFromFile(path, "rb");
    if (!f) return;
    if (SDL_RWsize(f) <= 1) { SDL_RWclose(f); return; }
    /* TYR1, layout, today, four inclusive rectangles and 12 RGB24 pages. */
    Uint8 header[HEADER], *pages = NULL;
    int wide = !!wide_enabled(), w = wide ? 480 : 320, h = wide ? 270 : 200;
    size_t bytes = MONTHS*w*h*3;
    if (SDL_RWsize(f) == (Sint64)(HEADER + bytes) &&
        SDL_RWread(f, header, HEADER, 1) == 1 && !memcmp(header, "TYR1", 4) &&
        header[4] == wide && header[5] < MONTHS) {
        pages = malloc(bytes);
        if (pages && SDL_RWread(f, pages, bytes, 1) != 1) { free(pages); pages = NULL; }
    }
    SDL_RWclose(f);
    if (pages) {
        SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STATIC, w, h);
        if (tex) {
            SDL_AtomicSet(&pause_state, REQUESTED);
            uint64_t until = host_us() + 500000;
            while (SDL_AtomicGet(&pause_state) == REQUESTED && host_us() < until) SDL_Delay(1);
            if (SDL_AtomicGet(&pause_state) == PAUSED) display(bar, ren, tex, header, pages, w, h);
            SDL_AtomicSet(&pause_state, RUNNING);
            SDL_DestroyTexture(tex);
        }
        free(pages);
    }
    ready();
}
