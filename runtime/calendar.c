/* The Loader's pages over the paused game: the Merchants' Calendar, the world map and the like. The Loader
 * publishes them in one packet, and the SDL thread owns the modal screen and all navigation. The game
 * thread parks before its next timer poll and needs no Loader to exit. */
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

/* "W" or "C" (wide or 4:3), all an older Loader reads, then "P": PAG1 packets are taken too. */
static void ready(void)
{
    SDL_RWops *f = SDL_RWFromFile(path, "wb");
    if (f) {
        SDL_WriteU8(f, wide_enabled() ? 'W' : 'C');
        SDL_WriteU8(f, 'P');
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

/* A packet from the Loader (dsloader/pagescreen.py), all numbers little-endian:
 *   PAG1  u8 wide, u8 answer (1: to an ask of the packet before), u8 first page, u8 page count; for each page
 *         a u8 count and its buttons: u16 left, top, right, bottom (inclusive), u16 target, u8 key.
 *         An answer of no pages closes the screen (the ask has done something in the game).
 *   TYR1  the calendar of an older Loader: u8 wide, u8 first page, four rectangles, for twelve pages.
 * Each ends with its pages' RGB24 pixels. */
enum { MONTHS = 12, MONTH_BUTTONS = 4, MAX_PAGES = 64, MAX_BUTTONS = 64 };
enum { CLOSE = 0xffff, ASK = 0x8000 };       /* targets: a page, CLOSE, or ASK + a number for the Loader */
enum { KEY_NONE, KEY_LEFT, KEY_RIGHT, KEY_HOME, KEY_UP, KEY_DOWN, KEYS };

typedef struct { int l, t, r, b, target, key; } Button;
typedef struct {
    int first, count, answer;
    int buttons[MAX_PAGES];
    Button button[MAX_PAGES][MAX_BUTTONS];
    Uint8 *pixels;
} Book;

static void read_rect(SDL_RWops *f, Button *b)
{
    b->l = SDL_ReadLE16(f); b->t = SDL_ReadLE16(f);
    b->r = SDL_ReadLE16(f); b->b = SDL_ReadLE16(f);
}

static int read_months(SDL_RWops *f, Book *book)
{
    static const int keys[MONTH_BUTTONS] = { KEY_LEFT, KEY_HOME, KEY_RIGHT, KEY_NONE };
    Button b[MONTH_BUTTONS];
    book->count = MONTHS;
    book->first = SDL_ReadU8(f);
    for (int i = 0; i < MONTH_BUTTONS; ++i) { read_rect(f, &b[i]); b[i].key = keys[i]; }
    for (int page = 0; page < MONTHS; ++page) {
        b[0].target = (page + MONTHS - 1) % MONTHS;
        b[1].target = book->first;
        b[2].target = (page + 1) % MONTHS;
        b[3].target = CLOSE;
        book->buttons[page] = MONTH_BUTTONS;
        memcpy(book->button[page], b, sizeof b);
    }
    return book->first < MONTHS;
}

static int read_pages(SDL_RWops *f, Book *book)
{
    book->answer = SDL_ReadU8(f);
    book->first = SDL_ReadU8(f);
    book->count = SDL_ReadU8(f);
    if (book->answer && !book->count) return 1;
    if (book->count > MAX_PAGES || book->first >= book->count) return 0;
    for (int page = 0; page < book->count; ++page) {
        int n = book->buttons[page] = SDL_ReadU8(f);
        if (n > MAX_BUTTONS) return 0;
        for (Button *b = book->button[page]; n--; ++b) {
            read_rect(f, b);
            b->target = SDL_ReadLE16(f);
            b->key = SDL_ReadU8(f);
            if ((b->target < ASK && b->target >= book->count) || b->key >= KEYS) return 0;
        }
    }
    return 1;
}

static void free_book(Book *book)
{
    if (book) free(book->pixels);
    free(book);
}

/* The mailbox's packet, or NULL: none there, or not one for this view. */
static Book *read_book(int wide, int w, int h)
{
    SDL_RWops *f = SDL_RWFromFile(path, "rb");
    if (!f) return NULL;
    char magic[4];
    Book *book = calloc(1, sizeof *book);
    int ok = book && SDL_RWread(f, magic, 4, 1) == 1;
    if (ok) {
        int months = !memcmp(magic, "TYR1", 4);
        ok = (months || !memcmp(magic, "PAG1", 4)) && SDL_ReadU8(f) == wide
             && (months ? read_months(f, book) : read_pages(f, book));
    }
    if (ok) {
        size_t bytes = (size_t)book->count*w*h*3;
        ok = SDL_RWsize(f) - SDL_RWtell(f) == (Sint64)bytes
             && (!bytes || ((book->pixels = malloc(bytes)) && SDL_RWread(f, book->pixels, bytes, 1) == 1));
    }
    SDL_RWclose(f);
    if (ok) return book;
    free_book(book);
    return NULL;
}

/* A packet waits: more than our own word there (ready's two bytes, ask's three). */
static int waiting(void)
{
    SDL_RWops *f = SDL_RWFromFile(path, "rb");
    if (!f) return 0;
    Sint64 size = SDL_RWsize(f);
    SDL_RWclose(f);
    return size > 3;
}

/* "R" and the number: the Loader answers with a packet of its own. */
static int ask(int number)
{
    SDL_RWops *f = SDL_RWFromFile(path, "wb");
    if (!f) return 0;
    SDL_WriteU8(f, 'R');
    SDL_WriteLE16(f, (Uint16)number);
    SDL_RWclose(f);
    return 1;
}

static const Button *button(const Book *book, int page, int x, int y)
{
    const Button *b = book->button[page];
    for (int i = 0; i < book->buttons[page]; ++i)
        if (x >= b[i].l && x <= b[i].r && y >= b[i].t && y <= b[i].b) return &b[i];
    return NULL;
}

static const Button *button_of_key(const Book *book, int page, SDL_Keycode sym)
{
    static const SDL_Keycode keys[KEYS] = {
        [KEY_LEFT] = SDLK_LEFT, [KEY_RIGHT] = SDLK_RIGHT, [KEY_HOME] = SDLK_HOME, [KEY_UP] = SDLK_UP, [KEY_DOWN] = SDLK_DOWN };
    const Button *b = book->button[page];
    for (int i = 0; i < book->buttons[page]; ++i)
        if (b[i].key && keys[b[i].key] == sym) return &b[i];
    return NULL;
}

static void display(TitleBar *bar, SDL_Renderer *ren, SDL_Texture *tex, Book *book, int wide, int w, int h)
{
    int page = book->first, drawn = -1, asked = 0;
    uint64_t look = 0;
    int cursor = SDL_ShowCursor(SDL_QUERY);
    SDL_ShowCursor(SDL_ENABLE);
    const Button *down = NULL;
    for (;;) {
        if (asked && host_us() >= look) {
            look = host_us() + 20000;
            Book *next = waiting() ? read_book(wide, w, h) : NULL;
            if (next && !next->count) {
                free_book(next);
                break;
            }
            if (next) {
                free(book->pixels);
                *book = *next;
                free(next);
                page = book->first;
                drawn = -1;
                asked = 0;
                down = NULL;
            }
        }
        if (page != drawn) {
            if (SDL_UpdateTexture(tex, NULL, book->pixels + (size_t)page*w*h*3, w*3)) break;
            drawn = page;
        }
        game_present(bar,ren,tex,NULL,w,h);
        bios_status();
        SDL_Event e;
        if (!SDL_WaitEventTimeout(&e, asked ? 10 : 50)) continue;
        if (game_event(bar,&e,w,h,1)) continue;
        const Button *hit = NULL;
        if (e.type == SDL_QUIT) {
            SDL_PushEvent(&e);
            break;
        }
        if (e.type == SDL_KEYDOWN) {
            if (e.key.keysym.sym == SDLK_ESCAPE) break;
            hit = button_of_key(book, page, e.key.keysym.sym);
        }
        if (e.type == SDL_MOUSEWHEEL && e.wheel.y) {    /* (the wheel is Up and Down, turned the way the map's zoom reads it) */
            int up = (e.wheel.y > 0) != (e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED);
            hit = button_of_key(book, page, up ? SDLK_UP : SDLK_DOWN);
        }
        if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT)
            down = button(book, page, e.button.x, e.button.y);
        if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT) {
            if (down == button(book, page, e.button.x, e.button.y)) hit = down;
            down = NULL;
        }
        if (!hit) continue;
        if (hit->target == CLOSE) break;
        if (asked) continue;                 /* (one ask at a time: its answer brings the next page) */
        if (hit->target >= ASK) asked = ask(hit->target - ASK);
        else page = hit->target;
    }
    SDL_ShowCursor(cursor);
}

void calendar_poll(SDL_Renderer *ren, TitleBar *bar)
{
    static uint64_t next;
    if (!path || host_us() < next) return;
    next = host_us() + 50000;
    if (!waiting()) return;
    int wide = !!wide_enabled(), w = wide ? 480 : 320, h = wide ? 270 : 200;
    Book *book = read_book(wide, w, h);
    if (book && !book->answer) {             /* (an answer that comes after its screen was closed is dropped) */
        SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STATIC, w, h);
        if (tex) {
            SDL_AtomicSet(&pause_state, REQUESTED);
            uint64_t until = host_us() + 500000;
            while (SDL_AtomicGet(&pause_state) == REQUESTED && host_us() < until) SDL_Delay(1);
            if (SDL_AtomicGet(&pause_state) == PAUSED) display(bar, ren, tex, book, wide, w, h);
            SDL_AtomicSet(&pause_state, RUNNING);
            SDL_DestroyTexture(tex);
        }
    }
    free_book(book);
    ready();
}
