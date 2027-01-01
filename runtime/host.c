/*
 * host.c - the window, the clock and input, through SDL2.
 *
 * The game runs on a thread of its own with a large stack (each guest call is
 * a C call, and the game nests deeply); the main thread owns the window,
 * turns SDL events into PC scancodes and BIOS key words, and shows the VGA's
 * picture 60 times a second.
 *
 * Headless (--headless, or no display): no window, and input can be scripted
 * with --input "2.5:key=ESC 4:click=160,100 6:key=RET" (seconds:action; rclick= for the right button, rdrag=x1,y1,x2,y2 holds it from one point to another), so a
 * run can be tested without anyone at the keyboard. --shots DIR saves the
 * screen once a second.
 */
#include "wide.h"
#include "wide_hd2d.h"
#include "wide_film.h"
#include "calendar.h"
#include "titlebar.h"
#include "wide_creation.h"
#include "build.h"
#include "pointer_test.h"
#include "frame_rate.h"
#include "pad.h"
#include <SDL.h>
#include <stdarg.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

static int g_headless;
static SDL_mutex *g_lock;
static SDL_Window *g_win;            /* (the window steps of --input: win*) */
static int g_full;                   /* full screen now (F11, or dsun.ini's fullscreen=1) */

int host_headless(void) { return g_headless; }

uint64_t host_us(void)
{
    static uint64_t base, freq;
    if (!freq) { freq = SDL_GetPerformanceFrequency(); base = SDL_GetPerformanceCounter(); }
    /* (whole seconds and the rest apart: the ticks times a million came round past 2^64 after 5 hours 7 minutes
     * at a nanosecond counter, and the clock went back to 0) */
    uint64_t ticks = SDL_GetPerformanceCounter() - base;
    return ticks / freq * 1000000ull + ticks % freq * 1000000ull / freq;
}

void host_sleep_us(unsigned us) { SDL_Delay(us >= 1000 ? us / 1000 : 1); }

/* Each trace site (its format string) gets at most TRACE_CAP lines a run:
 * one site in a loop (a handler's resume, a resize) wrote millions of lines
 * into the Loader's log and slowed the game to a crawl. */
#define TRACE_CAP 300
void trace(const char *fmt, ...)
{
    static int quiet = -1;
    if (quiet < 0) quiet = getenv("DS_QUIET") != NULL;
    if (quiet) return;
    static int full = -1;                    /* DS_LOG=full (or dsun.ini's log=full): every line, no cap */
    if (full < 0) { extern int g_log_full; full = g_log_full; }
    static const char *sites[512]; static unsigned counts[512];
    unsigned h = (unsigned)((uintptr_t)fmt >> 3) & 511;
    for (int probe = 0; probe < 8; probe++, h = (h + 1) & 511) {
        if (sites[h] == fmt) {
            if (++counts[h] > TRACE_CAP && !full) {
                if (counts[h] == TRACE_CAP + 1) fprintf(stderr, "%8.3f (more lines like the last from this place are left out)\n", host_us() / 1e6);
                return;
            }
            break;
        }
        if (!sites[h]) { sites[h] = fmt; counts[h] = 1; break; }
    }
    va_list ap; va_start(ap, fmt);
    fprintf(stderr, "%8.3f ", host_us() / 1e6);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
}

static volatile int g_fatal;             /* the program can't run the game on: said once its window is away (tell_fatal) */

void fatal(const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt);
    fprintf(stderr, "fatal: ");
    vfprintf(stderr, fmt, ap);
    fprintf(stderr, "\n");
    va_end(ap);
    g_fatal = 1;
    extern void host_exit(int);
    host_exit(99);
}

/* ---- keyboard --------------------------------------------------------------- */
typedef struct { uint8_t sc; uint16_t word; } KeyEv;
static KeyEv g_kq[64]; static int g_kq_r, g_kq_w;
static KeyEv g_kcur;
static uint16_t g_kbuf[32]; static int g_kb_r, g_kb_w;

/* Reserve both queue entries before sending an extended make or break. */
static void key_event(uint16_t scan, int down, uint16_t word)
{
    SDL_LockMutex(g_lock);
    int next = (g_kq_w + 1) % 64;
    int end = scan > 0xff ? (next + 1) % 64 : next;
    if (next != g_kq_r && end != g_kq_r) {
        if (scan > 0xff) {
            g_kq[g_kq_w] = (KeyEv){0xe0, 0};
            g_kq_w = next;
        }
        g_kq[g_kq_w] = (KeyEv){(uint8_t)(scan | (down ? 0 : 0x80)), down ? word : 0};
        g_kq_w = end;
        irq_raise(1);
    }
    SDL_UnlockMutex(g_lock);
}

uint8_t host_scancode(void)
{
    SDL_LockMutex(g_lock);
    if (g_kq_r != g_kq_w) { g_kcur = g_kq[g_kq_r]; g_kq_r = (g_kq_r + 1) % 64; }
    if (g_kq_r != g_kq_w) irq_raise(1);
    SDL_UnlockMutex(g_lock);
    return g_kcur.sc;
}

uint16_t host_key_commit(void)           /* the BIOS's INT 9: the key's word, 0 for none */
{
    uint16_t word = g_kcur.word;
    if (!word) return 0;
    int n = (g_kb_w + 1) % 32;
    if (n != g_kb_r) { g_kbuf[g_kb_w] = word; g_kb_w = n; }
    g_kcur.word = 0;
    return word;
}

int host_key_pop(uint16_t *word, int peek)
{
    if (g_kb_r == g_kb_w) return 0;
    *word = g_kbuf[g_kb_r];
    if (!peek) g_kb_r = (g_kb_r + 1) % 32;
    return 1;
}

/* SDL scancode -> PC set 1 scancode, and the ASCII the BIOS would add */
static const struct { SDL_Scancode s; uint16_t pc; uint8_t lo, hi; } KEYS[] = {
    {SDL_SCANCODE_ESCAPE, 0x01, 27, 27}, {SDL_SCANCODE_1, 0x02, '1', '!'}, {SDL_SCANCODE_2, 0x03, '2', '@'},
    {SDL_SCANCODE_3, 0x04, '3', '#'}, {SDL_SCANCODE_4, 0x05, '4', '$'}, {SDL_SCANCODE_5, 0x06, '5', '%'},
    {SDL_SCANCODE_6, 0x07, '6', '^'}, {SDL_SCANCODE_7, 0x08, '7', '&'}, {SDL_SCANCODE_8, 0x09, '8', '*'},
    {SDL_SCANCODE_9, 0x0A, '9', '('}, {SDL_SCANCODE_0, 0x0B, '0', ')'}, {SDL_SCANCODE_MINUS, 0x0C, '-', '_'},
    {SDL_SCANCODE_EQUALS, 0x0D, '=', '+'}, {SDL_SCANCODE_BACKSPACE, 0x0E, 8, 8}, {SDL_SCANCODE_TAB, 0x0F, 9, 0},
    {SDL_SCANCODE_Q, 0x10, 'q', 'Q'}, {SDL_SCANCODE_W, 0x11, 'w', 'W'}, {SDL_SCANCODE_E, 0x12, 'e', 'E'},
    {SDL_SCANCODE_R, 0x13, 'r', 'R'}, {SDL_SCANCODE_T, 0x14, 't', 'T'}, {SDL_SCANCODE_Y, 0x15, 'y', 'Y'},
    {SDL_SCANCODE_U, 0x16, 'u', 'U'}, {SDL_SCANCODE_I, 0x17, 'i', 'I'}, {SDL_SCANCODE_O, 0x18, 'o', 'O'},
    {SDL_SCANCODE_P, 0x19, 'p', 'P'}, {SDL_SCANCODE_LEFTBRACKET, 0x1A, '[', '{'}, {SDL_SCANCODE_RIGHTBRACKET, 0x1B, ']', '}'},
    {SDL_SCANCODE_RETURN, 0x1C, 13, 13}, {SDL_SCANCODE_LCTRL, 0x1D, 0, 0}, {SDL_SCANCODE_A, 0x1E, 'a', 'A'},
    {SDL_SCANCODE_S, 0x1F, 's', 'S'}, {SDL_SCANCODE_D, 0x20, 'd', 'D'}, {SDL_SCANCODE_F, 0x21, 'f', 'F'},
    {SDL_SCANCODE_G, 0x22, 'g', 'G'}, {SDL_SCANCODE_H, 0x23, 'h', 'H'}, {SDL_SCANCODE_J, 0x24, 'j', 'J'},
    {SDL_SCANCODE_K, 0x25, 'k', 'K'}, {SDL_SCANCODE_L, 0x26, 'l', 'L'}, {SDL_SCANCODE_SEMICOLON, 0x27, ';', ':'},
    {SDL_SCANCODE_APOSTROPHE, 0x28, '\'', '"'}, {SDL_SCANCODE_GRAVE, 0x29, '`', '~'}, {SDL_SCANCODE_LSHIFT, 0x2A, 0, 0},
    {SDL_SCANCODE_BACKSLASH, 0x2B, '\\', '|'}, {SDL_SCANCODE_Z, 0x2C, 'z', 'Z'}, {SDL_SCANCODE_X, 0x2D, 'x', 'X'},
    {SDL_SCANCODE_C, 0x2E, 'c', 'C'}, {SDL_SCANCODE_V, 0x2F, 'v', 'V'}, {SDL_SCANCODE_B, 0x30, 'b', 'B'},
    {SDL_SCANCODE_N, 0x31, 'n', 'N'}, {SDL_SCANCODE_M, 0x32, 'm', 'M'}, {SDL_SCANCODE_COMMA, 0x33, ',', '<'},
    {SDL_SCANCODE_PERIOD, 0x34, '.', '>'}, {SDL_SCANCODE_SLASH, 0x35, '/', '?'}, {SDL_SCANCODE_RSHIFT, 0x36, 0, 0},
    {SDL_SCANCODE_LALT, 0x38, 0, 0}, {SDL_SCANCODE_SPACE, 0x39, ' ', ' '},
    {SDL_SCANCODE_F1, 0x3B, 0, 0}, {SDL_SCANCODE_F2, 0x3C, 0, 0}, {SDL_SCANCODE_F3, 0x3D, 0, 0},
    {SDL_SCANCODE_F4, 0x3E, 0, 0}, {SDL_SCANCODE_F5, 0x3F, 0, 0}, {SDL_SCANCODE_F6, 0x40, 0, 0},
    {SDL_SCANCODE_F7, 0x41, 0, 0}, {SDL_SCANCODE_F8, 0x42, 0, 0}, {SDL_SCANCODE_F9, 0x43, 0, 0},
    {SDL_SCANCODE_F10, 0x44, 0, 0}, {SDL_SCANCODE_HOME, 0x47, 0, 0}, {SDL_SCANCODE_UP, 0x48, 0, 0},
    {SDL_SCANCODE_PAGEUP, 0x49, 0, 0}, {SDL_SCANCODE_LEFT, 0x4B, 0, 0}, {SDL_SCANCODE_RIGHT, 0x4D, 0, 0},
    {SDL_SCANCODE_END, 0x4F, 0, 0}, {SDL_SCANCODE_DOWN, 0x50, 0, 0}, {SDL_SCANCODE_PAGEDOWN, 0x51, 0, 0},
    {SDL_SCANCODE_INSERT, 0x52, 0, 0}, {SDL_SCANCODE_DELETE, 0x53, 0, 0},
    {SDL_SCANCODE_KP_ENTER, 0xe01c, 13, 13}, {SDL_SCANCODE_KP_DIVIDE, 0xe035, '/', '/'},
    {SDL_SCANCODE_RCTRL, 0xe01d, 0, 0}, {SDL_SCANCODE_RALT, 0xe038, 0, 0},
    {SDL_SCANCODE_KP_MULTIPLY, 0x37, '*', '*'}, {SDL_SCANCODE_KP_MINUS, 0x4a, '-', '-'},
    {SDL_SCANCODE_KP_PLUS, 0x4e, '+', '+'}, {SDL_SCANCODE_CAPSLOCK, 0x3a, 0, 0},
    {SDL_SCANCODE_NUMLOCKCLEAR, 0x45, 0, 0}, {SDL_SCANCODE_F11, 0x57, 0, 0},
    {SDL_SCANCODE_F12, 0x58, 0, 0},
    {SDL_SCANCODE_KP_0, 0x52, 0, '0'}, {SDL_SCANCODE_KP_1, 0x4f, 0, '1'},
    {SDL_SCANCODE_KP_2, 0x50, 0, '2'}, {SDL_SCANCODE_KP_3, 0x51, 0, '3'},
    {SDL_SCANCODE_KP_4, 0x4b, 0, '4'}, {SDL_SCANCODE_KP_5, 0x4c, 0, '5'},
    {SDL_SCANCODE_KP_6, 0x4d, 0, '6'}, {SDL_SCANCODE_KP_7, 0x47, 0, '7'},
    {SDL_SCANCODE_KP_8, 0x48, 0, '8'}, {SDL_SCANCODE_KP_9, 0x49, 0, '9'},
    {SDL_SCANCODE_KP_PERIOD, 0x53, 0, '.'},
};

static void key(SDL_Scancode s, int down, SDL_Keymod mods)
{
    for (size_t i = 0; i < sizeof KEYS / sizeof *KEYS; i++) {
        if (KEYS[i].s != s) continue;
        if (s == SDL_SCANCODE_H && down) wide_centre_key();
        int shifted = !!(mods & KMOD_SHIFT);
        if (s >= SDL_SCANCODE_KP_1 && s <= SDL_SCANCODE_KP_PERIOD)
            shifted ^= !!(mods & KMOD_NUM);
        else if (KEYS[i].lo >= 'a' && KEYS[i].lo <= 'z')
            shifted ^= !!(mods & KMOD_CAPS);
        uint8_t ascii = shifted ? KEYS[i].hi : KEYS[i].lo;
        uint16_t word = (uint16_t)((KEYS[i].pc << 8) | ascii);
        if (s == SDL_SCANCODE_NUMLOCKCLEAR || s == SDL_SCANCODE_CAPSLOCK ||
            s == SDL_SCANCODE_RALT || s == SDL_SCANCODE_RCTRL) word = 0;
        key_event(KEYS[i].pc, down, word);
        return;
    }
}

/* The keys of a talk's pages: 1 when the key was only that */
static int talk_key(SDL_Scancode s)
{
    switch (s) {
    case SDL_SCANCODE_UP: case SDL_SCANCODE_PAGEUP: return wide_talk_page(-1);
    case SDL_SCANCODE_DOWN: case SDL_SCANCODE_PAGEDOWN: return wide_talk_page(1);
    case SDL_SCANCODE_SPACE: case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: return wide_talk_page(0);
    default: return 0;
    }
}

/* ---- mouse ---------------------------------------------------------------------- */
int g_window_w, g_window_h, g_fullscreen, g_scale_linear, g_zoom, g_fps;   /* display settings (dsun.ini), set by main.c */
static volatile int g_mx = 160, g_my = 100, g_mb;
/* Button changes are queued with the position they happened at, one per
 * poll of the guest's mouse driver, so a press and release between two
 * polls (a quick click) are both seen; motion alone is not queued. */
typedef struct { int x, y, b, quick, place; } MouseEv;   /* quick: shown only until the driver's handler has had it */
static volatile int g_place;       /* what the point (g_mx,g_my) is (wide_view.h, wide_place) */
/* A point the wide view gave (wide.h). */
static void wide_point(int x, int y) { g_mx = x; g_my = y; g_place = wide_place(x, y); }
static MouseEv g_mq[64]; static volatile int g_mq_r, g_mq_w;
static uint64_t g_mq_last;           /* when the last change was handed out */
#define MOUSE_HOLD_US 60000          /* a change shows for this long at least: the games' pop-up menus poll the button */
static void queue_button(int b, int quick)
{
    g_mb = b;
    int n = (g_mq_w + 1) % 64;
    if (n != g_mq_r) { g_mq[g_mq_w] = (MouseEv){ g_mx, g_my, b, quick, g_place }; g_mq_w = n; }
}
static void mouse_button(int b) { queue_button(b, 0); }
void host_mouse(int *x, int *y, int *b, int *place)
{
    static MouseEv cur = { 160, 100, 0, 0, 0 };
    /* (a quick change is held until the handler is told of it, each on its own: the mod
     * takes a press and a release told together for no drag) */
    if (cur.quick && !mouse_events_pending()) cur.quick = 0;
    if (g_mq_r != g_mq_w || cur.quick) {
        if (g_mq_r != g_mq_w && !cur.quick && host_us() - g_mq_last >= MOUSE_HOLD_US) {
            cur = g_mq[g_mq_r]; g_mq_r = (g_mq_r + 1) % 64; g_mq_last = host_us();
        }
        *x = cur.x; *y = cur.y; *b = cur.b; *place = cur.place;   /* the last change, held a moment */
        return;
    }
    *x = g_mx; *y = g_my; *b = g_mb; *place = g_place;
}
/* The game's point follows the hand: the mouse is a pointer on the desktop, never moved by the program. So
 * once the hand has been seen over the window, a place the game sets (INT 33h function 04: a screen's start
 * centring it, the inventory sheet among them) is taken back from the hand at the next pass, else a click
 * with no move landed in the middle of the screen, away from the arrow drawn at the hand (the pointer tests
 * on main, both games, 20 December 2026). Scripted game points (--input move= and the like) leave it to the
 * script. */
static volatile int hand_in_charge, hand_again;
void host_hand_again(void) { hand_again = 1; }
void host_mouse_set(int x, int y) { g_mx = x; g_my = y; if (hand_in_charge) hand_again = 1; }

/* The hand's place in the window from the system, posted as a move (game_event maps it as any other): after
 * a resize, and after the game set its point. Nothing when the hand is outside the window. */
static void hand_move(SDL_Window *win)
{
    /* (the window's own pixels, which a resize from the right or bottom edge leaves where they were; the
     * desktop place less the window's was off by the frame and a stale window place under X: the
     * pointer tests, 20 December 2026) */
    int x, y, ww, wh;
    if (!win) return;
    SDL_Window *focus = SDL_GetMouseFocus();
    if (focus && focus != win) return;
    Uint32 buttons = SDL_GetMouseState(&x, &y);
    SDL_GetWindowSize(win, &ww, &wh);
    if (x < 0 || y < 0 || x >= ww || y >= wh) return;
    SDL_Event m;
    memset(&m, 0, sizeof m);
    m.type = SDL_MOUSEMOTION;
    m.motion.windowID = SDL_GetWindowID(win);
    m.motion.x = x; m.motion.y = y;
    m.motion.state = buttons;
    SDL_PushEvent(&m);
}

/* A drag of the wide map with the wheel held (the mod's SCROLLING moves the view by how far
 * the game's pointer has gone since the press). The game's pointer can only go to its own
 * screen's edges, a small square of a wide map zoomed out, and the drag stopped there. The
 * mouse is followed past them: near an edge the drag is let go and taken again from the far
 * side of the game's screen, each told to the mod on its own, so the map goes on following
 * the hand anywhere in the window. */
static struct { int on, ox, oy; } map_drag;   /* the game's pointer = the mouse's point less (ox, oy) */
enum { DRAG_LOW = 24, DRAG_RIGHT = 295, DRAG_BOTTOM = 175 };   /* (let go well in: at an edge with no drag the games scroll by themselves) */
static int drag_clamp(int v, int high) { return v < DRAG_LOW ? DRAG_LOW : v > high ? high : v; }
/* (heading out past an edge: taken again from the far side; across, kept where it is but inside) */
static int drag_axis(int v, int was, int high, int *out)
{
    int leaving = (v < DRAG_LOW && v < was) || (v > high && v > was);
    *out |= leaving;
    return leaving ? (v < was ? high : DRAG_LOW) : drag_clamp(v, high);
}
static void drag_to(int vx, int vy)
{
    int x = vx - map_drag.ox, y = vy - map_drag.oy, out = 0;
    int ax = drag_axis(x, g_mx, DRAG_RIGHT, &out), ay = drag_axis(y, g_my, DRAG_BOTTOM, &out);
    if (!out) { g_mx = x; g_my = y; return; }
    /* (let go inside the edges: at an edge with no drag the game scrolls by itself) */
    g_mx = drag_clamp(x, DRAG_RIGHT); g_my = drag_clamp(y, DRAG_BOTTOM);
    queue_button(g_mb & ~4, 1);
    g_mx = ax; g_my = ay;
    map_drag.ox = vx - g_mx; map_drag.oy = vy - g_my;
    queue_button(g_mb | 4, 1);
}

/* ---- scripted input ---------------------------------------------------------------- */
typedef struct { double t; char what[64]; int a, b, c, d; } Act;
static Act g_acts[2048]; static int g_nacts, g_next_act;

static void parse_input(const char *s)
{
    while (s && *s && (size_t)g_nacts < sizeof g_acts / sizeof *g_acts) {
        while (*s == ' ') s++;
        Act *a = &g_acts[g_nacts];
        char what[64], state[50];
        if (sscanf(s, "%lf:%63[^ ]", &a->t, what) != 2) break;
        if (!strncmp(what, "key=", 4)) { snprintf(a->what, sizeof a->what, "%s", what + 4); a->a = -1; }
        else if (sscanf(what, "wideclick=%d,%d", &a->a, &a->b) == 2) strcpy(a->what, "@wideclick");
        else if (sscanf(what, "widerclick=%d,%d", &a->a, &a->b) == 2) strcpy(a->what, "@widerclick");
        else if (sscanf(what, "widemove=%d,%d", &a->a, &a->b) == 2) strcpy(a->what, "@widemove");
        else if (sscanf(what, "click=%d,%d", &a->a, &a->b) == 2) strcpy(a->what, "@click");
        else if (sscanf(what, "rclick=%d,%d", &a->a, &a->b) == 2) strcpy(a->what, "@rclick");
        else if (sscanf(what, "rdrag=%d,%d,%d,%d", &a->a, &a->b, &a->c, &a->d) == 4) strcpy(a->what, "@rdrag");
        else if (sscanf(what, "mdrag=%d,%d,%d,%d", &a->a, &a->b, &a->c, &a->d) == 4) strcpy(a->what, "@mdrag");
        else if (sscanf(what, "move=%d,%d", &a->a, &a->b) == 2) strcpy(a->what, "@move");
        /* wait=picks/N, board, window/ID: the script's clock stands until the creation board is there
         * (wide_creation_reached), so a slow computer gets its next click when a player would give it */
        else if (sscanf(what, "wait=%49[a-z]/%d", state, &a->a) >= 1) snprintf(a->what, sizeof a->what, "@wait:%s", state);
        /* The window steps (pointer_test.h): window pixels, through the window system and SDL as a hand's
         * input comes. -1 for a coordinate is the window's far edge. */
        else if (sscanf(what, "winmove=%d,%d", &a->a, &a->b) == 2) strcpy(a->what, "@winmove");
        else if (sscanf(what, "winclick=%d,%d", &a->a, &a->b) == 2) strcpy(a->what, "@winclick");
        else if (sscanf(what, "winrclick=%d,%d", &a->a, &a->b) == 2) strcpy(a->what, "@winrclick");
        else if (sscanf(what, "winmclick=%d,%d", &a->a, &a->b) == 2) strcpy(a->what, "@winmclick");
        else if (sscanf(what, "windouble=%d,%d", &a->a, &a->b) == 2) strcpy(a->what, "@windouble");
        else if (sscanf(what, "winpress=%d,%d,%d", &a->a, &a->b, &a->c) == 3) strcpy(a->what, "@winpress");   /* button 1 2 3 held */
        else if (sscanf(what, "winrelease=%d,%d,%d", &a->a, &a->b, &a->c) == 3) strcpy(a->what, "@winrelease");
        else if (sscanf(what, "winmdrag=%d,%d,%d,%d", &a->a, &a->b, &a->c, &a->d) == 4) strcpy(a->what, "@winmdrag");
        else if (sscanf(what, "winsweep=%d,%d,%d,%d", &a->a, &a->b, &a->c, &a->d) == 4) strcpy(a->what, "@winsweep");
        else if (sscanf(what, "winwheel=%d", &a->a) == 1) strcpy(a->what, "@winwheel");
        else if (sscanf(what, "winresize=%d,%d", &a->a, &a->b) == 2) strcpy(a->what, "@winresize");
        else if (sscanf(what, "winfull=%d", &a->a) == 1) strcpy(a->what, "@winfull");
        else if (!strncmp(what, "winshot=", 8)) snprintf(a->what, sizeof a->what, "@winshot:%.50s", what + 8);
        else if (sscanf(what, "wheel=%d@%d,%d", &a->a, &a->b, &a->c) == 3) strcpy(a->what, "@wheel"); /* the wheel turned with the pointer at a canvas point */
        else if (sscanf(what, "wheel=%d", &a->a) == 1) { strcpy(a->what, "@wheel"); a->b = a->c = -1; }   /* +1 zooms the wide map in, -1 out */
        g_nacts++;
        s = strchr(s, ' ');
    }
}

/* ---- the window steps (pointer_test.h) ---- */
static int win_x(int v) { int w, h; SDL_GetWindowSize(g_win, &w, &h); return v < 0 ? w + v : v; }
static int win_y(int v) { int w, h; SDL_GetWindowSize(g_win, &w, &h); return v < 0 ? h + v : v; }
/* The system pointer to window pixel (X, Y); the motion comes back as a hand's (waited for a moment, so a
 * button posted next comes after it). */
static void win_warp(int x, int y)
{
    SDL_WarpMouseInWindow(g_win, x, y);
    for (int k = 0; k < 20; k++) {
        int mx, my;
        SDL_PumpEvents();
        SDL_GetMouseState(&mx, &my);
        if (mx == x && my == y) break;
        SDL_Delay(5);
    }
}
static void win_button(int button, int down, int x, int y, int clicks)
{
    SDL_Event e;
    memset(&e, 0, sizeof e);
    e.type = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
    e.button.timestamp = SDL_GetTicks();
    e.button.windowID = SDL_GetWindowID(g_win);
    e.button.button = (Uint8)button;
    e.button.state = down ? SDL_PRESSED : SDL_RELEASED;
    e.button.clicks = (Uint8)clicks;
    e.button.x = x; e.button.y = y;
    SDL_PushEvent(&e);
}
/* (a button let go later: a click's release, at the turn of the window's loop it is due) */
static struct { double at; int button, x, y, clicks; } win_up[8];
static void win_release_later(double at, int button, int x, int y, int clicks)
{
    for (int k = 0; k < 8; k++) if (!win_up[k].at) { win_up[k].at = at; win_up[k].button = button; win_up[k].x = x; win_up[k].y = y; win_up[k].clicks = clicks; return; }
}
static void win_releases(double now)
{
    for (int k = 0; k < 8; k++) if (win_up[k].at && now >= win_up[k].at) {
        win_button(win_up[k].button, 0, win_up[k].x, win_up[k].y, win_up[k].clicks);
        win_up[k].at = 0;
    }
}
static int win_step(Act *a, double now)
{
    if (strncmp(a->what, "@win", 4)) return 0;
    if (!g_win) return 1;                       /* (headless: no window to post to) */
    int x = win_x(a->a), y = win_y(a->b);
    if (!strcmp(a->what, "@winmove")) win_warp(x, y);
    else if (!strcmp(a->what, "@winclick") || !strcmp(a->what, "@winrclick") || !strcmp(a->what, "@winmclick")) {
        int b = a->what[4] == 'r' ? SDL_BUTTON_RIGHT : a->what[4] == 'm' ? SDL_BUTTON_MIDDLE : SDL_BUTTON_LEFT;
        win_warp(x, y); win_button(b, 1, x, y, 1); win_release_later(now + 0.12, b, x, y, 1);
    } else if (!strcmp(a->what, "@windouble")) {
        win_warp(x, y); win_button(SDL_BUTTON_LEFT, 1, x, y, 1); win_button(SDL_BUTTON_LEFT, 0, x, y, 1);
        win_button(SDL_BUTTON_LEFT, 1, x, y, 2); win_release_later(now + 0.08, SDL_BUTTON_LEFT, x, y, 2);
    } else if (!strcmp(a->what, "@winpress") || !strcmp(a->what, "@winrelease")) {
        int b = a->c == 2 ? SDL_BUTTON_RIGHT : a->c == 3 ? SDL_BUTTON_MIDDLE : SDL_BUTTON_LEFT;
        win_warp(x, y); win_button(b, a->what[4] == 'p', x, y, 1);
    } else if (!strcmp(a->what, "@winmdrag") || !strcmp(a->what, "@winsweep")) {
        /* the middle button held from one point to another in steps (winmdrag), or the pointer swept across
         * fast with no button (winsweep: 16 steps, no wait) */
        int drag = a->what[4] == 'm', x2 = win_x(a->c), y2 = win_y(a->d);
        win_warp(x, y);
        if (drag) { win_button(SDL_BUTTON_MIDDLE, 1, x, y, 1); SDL_Delay(100); }
        for (int k = 1; k <= 16; k++) { SDL_WarpMouseInWindow(g_win, x + (x2 - x)*k/16, y + (y2 - y)*k/16); if (drag) SDL_Delay(30); }
        win_warp(x2, y2);
        if (drag) win_release_later(now + 0.15, SDL_BUTTON_MIDDLE, x2, y2, 1);
    } else if (!strcmp(a->what, "@winwheel")) {
        SDL_Event e; memset(&e, 0, sizeof e);
        e.type = SDL_MOUSEWHEEL; e.wheel.timestamp = SDL_GetTicks(); e.wheel.windowID = SDL_GetWindowID(g_win);
        e.wheel.y = a->a; e.wheel.direction = SDL_MOUSEWHEEL_NORMAL;
        SDL_PushEvent(&e);
    } else if (!strcmp(a->what, "@winresize")) {
        if (g_full) { SDL_SetWindowFullscreen(g_win, 0); g_full = 0; }
        SDL_SetWindowSize(g_win, a->a, a->b);
    } else if (!strcmp(a->what, "@winfull")) {
        g_full = a->a != 0;
        SDL_SetWindowFullscreen(g_win, g_full ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
    }
    /* (winshot: only the shot) */
    char step[96];
    snprintf(step, sizeof step, "%s=%d,%d,%d,%d", a->what + 1, a->a, a->b, a->c, a->d);
    if (!strncmp(a->what, "@winshot:", 9)) snprintf(step, sizeof step, "shot %s", a->what + 9);
    ptest_want_shot(step, now);
    return 1;
}

/* A click the script holds a moment, through the queue as a hand's is: a game kept from reading its mouse
 * by a busy computer still finds the press there (one set on the button alone was gone in 120 ms). */
static void script_click(int x, int y, int button)
{
    g_mx = x; g_my = y; mouse_button(button);
}

static double g_script_late;     /* (how long the script has stood at its wait steps in all) */
static int g_script_waiting;     /* (it stands at one now) */
enum { SCRIPT_WAIT_MAX = 150 };   /* (seconds one wait stands at most: past it the script goes on, and the case's checks tell) */

static void run_actions(double now, int realtime)
{
    static double wait_since;
    static double release_mouse, release_key;
    static SDL_Scancode held_key;
    if (release_mouse && now >= release_mouse) { mouse_button(0); release_mouse = 0; }
    if (release_key && now >= release_key) { key(held_key, 0, SDL_GetModState()); release_key = 0; }
    win_releases(now);
    while (g_next_act < g_nacts && g_acts[g_next_act].t <= now - g_script_late) {
        Act *a = &g_acts[g_next_act];
        if (!strncmp(a->what, "@wait:", 6)) {
            if (!wait_since) wait_since = now;
            int there = wide_creation_reached(a->what + 6, a->a);
            g_script_late = now - a->t;                   /* (the clock at this step's own time) */
            g_script_waiting = !there && now - wait_since < SCRIPT_WAIT_MAX;
            if (g_script_waiting) return;
            fprintf(stderr, "[input] %.1fs %s %d: %s after %.1f s\n", a->t, a->what, a->a, there ? "there" : "NOT there", now - wait_since);
            wait_since = 0; g_next_act++;
            continue;
        }
        g_next_act++;
        fprintf(stderr, "[input] %.1fs %s\n", now - g_script_late, a->what);
        if (win_step(a, now)) continue;
        if (strstr(a->what, "click") || strstr(a->what, "move") || strstr(a->what, "drag"))
            hand_in_charge = 0;                 /* (a scripted game point: the script has the mouse now) */
        if (!strcmp(a->what,"@wideclick") || !strcmp(a->what,"@widerclick")) {
            int x,y,button=!strcmp(a->what,"@wideclick")?1:2;
            /* (the left button's shelf press is wide_left_click's first step: kept with it when the map is busy) */
            if (!wide_enabled() || (button != 1 && wide_shop_press(a->a,a->b,button))) continue;
            int hit;
            if (button == 1) hit = wide_left_click(a->a,a->b,&x,&y);   /* (the view, else the map around it) */
            else if ((hit = wide_mouse(a->a,a->b,&x,&y))) wide_rim_cancel();
            else hit = wide_rim_point(a->a,a->b,&x,&y);
            if (getenv("DS_TRACE_MOUSE")) fprintf(stderr, "[mouse] wide %d,%d -> %d %d,%d\n", a->a, a->b, hit, x, y);
            if (hit) {
                wide_point(x, y); mouse_button(button); mouse_button(0);
            }
        } else if (!strcmp(a->what, "@widemove")) {  /* the pointer to a point of the wide picture */
            int x, y;
            if (wide_enabled() && (wide_mouse(a->a, a->b, &x, &y) || wide_rim_point(a->a, a->b, &x, &y))) wide_point(x, y);
        } else if (!strcmp(a->what, "@click")) {
            script_click(a->a, a->b, 1);
            if (realtime) release_mouse = now + 0.120;
            else { SDL_Delay(120); mouse_button(0); }
        } else if (!strcmp(a->what, "@rclick")) {
            script_click(a->a, a->b, 2); SDL_Delay(120); mouse_button(0);
        } else if (!strcmp(a->what, "@rdrag")) {         /* the right button held from one point to another: the game's pop-up menus */
            g_mx = a->a; g_my = a->b; g_mb = 2; SDL_Delay(300); g_mx = a->c; g_my = a->d; SDL_Delay(300); g_mb = 0;
        } else if (!strcmp(a->what, "@mdrag")) {         /* the middle button held from one point to another: the mod drags the map with it */
            /* (in steps, as a hand drags: the mod follows the pointer's moves while the button is held) */
            g_mx = a->a; g_my = a->b; SDL_Delay(100); g_mb = 4; SDL_Delay(200);
            for (int k = 1; k <= 8; k++) { g_mx = a->a + (a->c - a->a) * k / 8; g_my = a->b + (a->d - a->b) * k / 8; SDL_Delay(60); }
            SDL_Delay(200); g_mb = 0;
        } else if (!strcmp(a->what, "@move")) { g_mx = a->a; g_my = a->b; }
        else if (!strcmp(a->what, "@wheel")) wide_zoom_wheel(a->a, a->b, a->c);
        else {
            /* key=NAME[/HOLD_MS]: SDL's key names, and a few short ones */
            char nm[32]; int hold = 60;
            snprintf(nm, sizeof nm, "%s", a->what);
            char *sl = strchr(nm, '/');
            if (sl) { *sl = 0; hold = atoi(sl + 1); }
            SDL_Scancode s = SDL_GetScancodeFromName(nm);
            if (!strcmp(nm, "ESC")) s = SDL_SCANCODE_ESCAPE;
            if (!strcmp(nm, "RET")) s = SDL_SCANCODE_RETURN;
            if (!strcmp(nm, "SPC")) s = SDL_SCANCODE_SPACE;
            if (!strcmp(nm, "LSHIFT")) s = SDL_SCANCODE_LSHIFT;
            if (!strcmp(nm, "RSHIFT")) s = SDL_SCANCODE_RSHIFT;
            if (!strcmp(nm, "CTRL")) s = SDL_SCANCODE_LCTRL;
            if (!strcmp(nm, "ALT")) s = SDL_SCANCODE_LALT;
            key(s, 1, SDL_GetModState());
            if (realtime) { held_key = s; release_key = now + hold/1000.0; }
            else { SDL_Delay(hold); key(s, 0, SDL_GetModState()); }
        }
    }
}

/* ---- the run --------------------------------------------------------------------- */
static volatile int g_exit_code = -1;
static SDL_Thread *g_game_thread;
extern int game_main(void *arg);

static volatile int g_hold;      /* the game ended with an error on its text screen: keep it up until a key */

void host_exit(int code)
{
    /* A game that ends by itself with an error (its own words on the text
     * screen, as with a missing file) stays on screen until a key or the
     * window's close, so the player can read it; not when scripted. */
    if (code != 0 && !g_headless && vga_text_mode() && SDL_ThreadID() == SDL_GetThreadID(g_game_thread)) {
        fprintf(stderr, "[host] the game ended with code %d; its screen stays until a key is pressed\n", code);
        g_hold = 1;
        extern void audio_close(void); audio_close();
        for (;;) SDL_Delay(1000);
    }
    g_exit_code = code;
    fprintf(stderr, "[host] the game ended (code %d)\n", code);
    { extern void audio_close(void); audio_close(); }
    { extern void opl_report(void); opl_report(); }
    { extern void ail_report(void); ail_report(); }
    { extern void mpu_report(void); mpu_report(); }
    { extern void gus_report(void); gus_report(); }
    extern void dispatch_dump_misses(const char *);
    extern const char *g_build_dir;
    char p[1024];
    snprintf(p, sizeof p, "%s/misses.txt", g_build_dir);
    dispatch_dump_misses(p);
    if (SDL_ThreadID() == SDL_GetThreadID(g_game_thread)) {
        for (;;) SDL_Delay(1000);              /* the main thread ends the process */
    }
    exit(code);
}

/* The window as it is, for next time (dsun.ini: window=, fullscreen=, and zoom= when the wheel's last
 * turn is not written yet), whichever way the player leaves: the window's close or the game's own menu. */
static void remember_display(SDL_Window *win, int zoom_saved)
{
    if (!win) return;                          /* (a headless run stopped from outside: no window to remember) */
    int w, h; SDL_GetWindowSize(win, &w, &h);
    if (!g_full && w > 2*GRIP && h > BAR_H+GRIP) host_remember_window(w-2*GRIP, h-BAR_H-GRIP);
    host_remember_fullscreen(g_full);
    if (wide_zoom_get() != zoom_saved) host_remember_zoom(wide_zoom_get());
}

/* The game stopped by fatal(), on its own thread: the window only vanished, with no word but the log's. */
static void tell_fatal(SDL_Window *win, int headless)
{
    if (!g_fatal) return;
    if (win) { SDL_HideWindow(win); SDL_ShowCursor(SDL_ENABLE); }
    tell_player(headless, g_game, "The game stopped", "Something went wrong inside the game, and it can't go on.\n"
                "* Start it again and load your last save.", log_path());
}

/* A save that the drive refuses (own_saves.h): the game's thread waits here while the main one asks the player, who may make
 * room and lose nothing. */
extern int (*g_save_refused)(const char *at);
extern int g_save_unreadable;                    /* (or one that the game wrote and could not load again: "save it all the same?") */
extern int dos_ends(const char **at);
static struct { const char *at; int again; } g_refused;
static SDL_sem *g_refused_asked, *g_refused_answered;
static int save_refused(const char *at)
{
    if (SDL_ThreadID() != SDL_GetThreadID(g_game_thread)) return -1;
    g_refused.at = at;
    SDL_SemPost(g_refused_asked);
    SDL_SemWait(g_refused_answered);
    return g_refused.again;
}
static int refused_box(SDL_Window *win, const char *at)      /* 1: try again */
{
    const char *name = strrchr(at, '/');
    int folder = name ? (int)(name - at) : 1;
    char title[120], body[2000], shown[128];
    snprintf(shown, sizeof shown, "%.127s", g_game->title);
    char *mark = strstr(shown, " (Obsidian Edition)");
    if (mark) *mark = '\0';                          /* (the mark says it) */
    snprintf(title, sizeof title, "%.60s can't be saved", name ? name + 1 : at);
    snprintf(body, sizeof body, "The disk may be full, the file may be read-only, or another program is using it.\n"
             "* Try again: free some room, unlock the file or close that program first. Nothing is lost.\n"
             "* Give up: this save isn't made. The older one stays as it is.\n* The folder is %.*s.", folder < 1000 ? folder : 1000, name ? at : ".");
    const char *yes_word = "Try again", *no_word = "Give up";
    if (g_save_unreadable) {
        snprintf(title, sizeof title, "%.60s came out damaged", name ? name + 1 : at);
        snprintf(body, sizeof body, "The game wrote this save, but it can't be loaded again. This can happen after a save that failed.\n"
                 "* Keep older: your older save stays and this one is dropped. The game says it saved, but it didn't.\n"
                 "* Then save once more. If it comes out damaged again, restart the game and load your last save.\n"
                 "* Save anyway: the damaged one takes the older one's place.");
        yes_word = "Save anyway"; no_word = "Keep older";
    }
    fprintf(stderr, "[say] %s: %s\n", title, body);
    /* what is held down now is let go of: its release goes to the box */
    const Uint8 *down = SDL_GetKeyboardState(NULL);
    for (int s = 0; s < SDL_NUM_SCANCODES; s++) if (down[s]) key((SDL_Scancode)s, 0, 0);
    mouse_button(0);
    SDL_HideWindow(win); SDL_ShowCursor(SDL_ENABLE);
    int mod = g_game->variant[0] != 0;
    int yes = g_save_unreadable ? picker_keep(shown, mod, title, body, no_word, yes_word) : picker_ask(shown, mod, title, body, yes_word, no_word, NULL);
    if (yes < 0) {                                   /* no window of ours: SDL's box */
        const SDL_MessageBoxButtonData buttons[] = { { g_save_unreadable ? 0 : SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, yes_word },
                                                     { SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT | (g_save_unreadable ? SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT : 0), 0, no_word } };
        SDL_MessageBoxData box = { SDL_MESSAGEBOX_WARNING, NULL, title, body, 2, buttons, NULL };
        yes = SDL_ShowMessageBox(&box, &yes) == 0 && yes == 1;
    }
    SDL_ShowWindow(win); SDL_RaiseWindow(win);
    return yes;
}
static int answer_refused(SDL_Window *win)                   /* 1: the player was asked */
{
    if (!g_refused_asked || SDL_SemTryWait(g_refused_asked)) return 0;
    g_refused.again = refused_box(win, g_refused.at);
    SDL_SemPost(g_refused_answered);
    return 1;
}

/* The program is about to end, by the window's close: a save that is on its way to the disk gets there first, and if the drive
 * refuses it, or says nothing for half a minute, the player is asked as ever: the save was gone, and nobody said so. */
static void saves_first(SDL_Window *win)
{
    const char *at;
    for (int left = 3000; dos_ends(&at); left--) {
        if (answer_refused(win)) left = 3000;
        else if (!left && !(win && at && refused_box(win, at))) return;
        else if (!left) left = 3000;
        SDL_Delay(10);
    }
}

/* What the game shows, for a controller's buttons (pad.c): the games' own words, read as the wide view and the
 * mod's Loader read them (wide.c's screen_offset and whose_turn). */
static PadLook pad_look(TitleBar *bar, int w, int h)
{
    PadLook look = { .place = PAD_GAME, .area = game_picture(bar, w, h, NULL) };
    int sequel = !strncmp(g_game->tag, "ds2", 3);
    if (!g_cpu || (!sequel && strncmp(g_game->tag, "ds1", 3))) return look;   /* (the party transfer is neither) */
    uint16_t ds = (uint16_t)(g_game->entry_cs + (sequel ? 0x47E0 : 0x4356));
    look.mod = g_game->tsr_cs != 0;
    look.map = mem_read16(g_cpu, ds, sequel ? 0x0DAB : 0x0BC9) == 1;
    look.fight = look.map && mem_read16(g_cpu, (uint16_t)(g_game->entry_cs + (sequel ? 0x3C10 : 0x377E)), 0x19) != 0;
    look.leader = mem_read16(g_cpu, ds, sequel ? 0x426D : 0x4979) & 3;
    return look;
}

/* A walk key held on the map outside a fight walks on, a step every WALK_MS, as DOS repeats it: the arrows, their four
 * diagonals and, with the mod, W, A, S and D (its helper's MAP_KEYS). Every other held key is one press: the games take a
 * repeated one as pressed again. */
enum { WALK_MS = 220 };                      /* (the controller's: pad.c, STEP_MS) */
static int walks_on(const SDL_KeyboardEvent *k, const PadLook *look)
{
    static Uint32 stepped;
    Uint32 now = SDL_GetTicks();
    if (k->repeat) {
        if (now - stepped < WALK_MS || !look->map || look->fight) return 0;
        switch (k->keysym.scancode) {
        case SDL_SCANCODE_UP: case SDL_SCANCODE_DOWN: case SDL_SCANCODE_LEFT: case SDL_SCANCODE_RIGHT:
        case SDL_SCANCODE_HOME: case SDL_SCANCODE_END: case SDL_SCANCODE_PAGEUP: case SDL_SCANCODE_PAGEDOWN: break;
        case SDL_SCANCODE_W: case SDL_SCANCODE_A: case SDL_SCANCODE_S: case SDL_SCANCODE_D: if (look->mod) break;   /* fall through */
        default: return 0;
        }
    }
    stepped = now;
    return 1;
}

int host_run(int headless, double seconds, const char *shots, const char *input)
{
    g_headless = headless;
    if (headless) SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    g_lock = SDL_CreateMutex();
    wide_init();
    if (!headless) calendar_init();
    if (g_zoom && !getenv("DS_WIDE_ZOOM")) wide_zoom_set(g_zoom);
    int zoom_saved = wide_zoom_get(), last_wx = -1, last_wy = -1;
    double zoom_changed = 0;
    int pending_remap = 0;
    double rim_release = 0;
    int rim_held = 0;
    int measure_display = !headless && getenv("DS_RAV_DISPLAY_STATS") &&
        (!strcmp(g_game->tag, "ds2") || !strcmp(g_game->tag, "ds2o"));
    uint64_t previous_present = 0;
    int bench = headless && getenv("DS_WIDE_STATS") != NULL;
    parse_input(input);
    TitleBar bar = {0};
    SDL_Window *win = NULL; SDL_Renderer *ren = NULL; SDL_Texture *tex = NULL, *wide_tex = NULL;
    if (!headless) {
        /* dsun.ini's display lines (runtime/main.c reads them): window=WxH, fullscreen=0|1,
         * scale=nearest|linear; the window's size and full screen are written back at exit */
        int ww = g_window_w > 0 ? g_window_w : 960, wh = g_window_h > 0 ? g_window_h : (wide_enabled() ? 540 : 720);
        if (measure_display) { ww = WIDE_OUTPUT_W; wh = WIDE_OUTPUT_H; }
        /* (a picture as big as the screen, a choice the mod's Loader offers, or a size kept from a bigger
         *  screen: the title bar and its buttons were above the screen's top) */
        SDL_Rect at = {SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, ww+2*GRIP, wh+BAR_H+GRIP}, room;
        if (!measure_display && !SDL_GetDisplayUsableBounds(0,&room)) at = window_in(room,&ww,&wh);
        g_full = g_fullscreen;
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, g_scale_linear ? "linear" : "nearest");
        char title[200];                             /* (the game's title: "... (Obsidian Edition)" with the mod) */
        snprintf(title, sizeof title, "Dark Sun Recompiled - %s", g_game ? g_game->title : "");
        /* SDL 2.30 otherwise omits WS_THICKFRAME on borderless windows.
         * Windows then ignores even a successful corner hit test. */
        SDL_SetHint("SDL_BORDERLESS_RESIZABLE_STYLE", "1");
        win = SDL_CreateWindow(title, at.x, at.y, at.w, at.h, SDL_WINDOW_RESIZABLE | SDL_WINDOW_BORDERLESS |
                               (g_full ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
        if (!win) {                              /* (said, not a window that comes and goes: issue #49) */
            char m[600]; snprintf(m, sizeof m, "Your computer said: %s", SDL_GetError());
            tell_player(0, g_game, "The game's window couldn't open", m, NULL);
            return 1;
        }
        SDL_SetWindowMinimumSize(win,320+2*GRIP,200+BAR_H+GRIP);
        bar_open(&bar,win,g_game && g_game->variant[0]);
        g_win = win;
        ptest_init(win);
        ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_PRESENTVSYNC);
        if (!ren) {                              /* no graphics driver for it (a virtual machine, a remote desktop) */
            fprintf(stderr, "[host] no accelerated renderer (%s): the software one\n", SDL_GetError());
            ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
        }
        ptest_renderer(ren);
        if (ren) {
            SDL_RendererInfo ri;
            if (SDL_GetRendererInfo(ren, &ri) == 0) fprintf(stderr, "[host] renderer %s, video driver %s\n", ri.name, SDL_GetCurrentVideoDriver());
            tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 640, 400);
        }
        if (!ren || !tex) {
            char m[600]; snprintf(m, sizeof m, "Your computer said: %s", SDL_GetError());
            tell_player(0, g_game, "The game's picture can't be drawn", m, NULL);
            return 1;
        }
        SDL_ShowCursor(SDL_DISABLE);
    }
    if (headless) ptest_init(NULL);
    parse_input(ptest_selftest_steps(win));
    if (win && (g_refused_asked = SDL_CreateSemaphore(0)) && (g_refused_answered = SDL_CreateSemaphore(0))) g_save_refused = save_refused;
    g_game_thread = SDL_CreateThreadWithStackSize(game_main, "game", 256u << 20, NULL);
    if (!g_game_thread) {
        char m[600]; snprintf(m, sizeof m, "Your computer said: %s", SDL_GetError());
        tell_player(headless, g_game, "The game couldn't start", m, NULL);
        return 1;
    }
    static uint32_t px[640 * 400];       /* mode 13h's 320x200 (or 240), or text mode's 640x400 */
    static int pw = 320, ph = 200;       /* the picture as last drawn, shown in a 4:3 logical area pw x pw*3/4 */
    static uint32_t wide_pixels[WIDE_OUTPUT_W * WIDE_OUTPUT_H];
    int showing_wide = 0;
    FrameRate rate = {0};
    unsigned pictures = 0;               /* shown in the window so far */
    const char *fight_input = measure_display ? getenv("DS_RAV_BATTLE_INPUT") : NULL;
    double next_shot = 1.0;
    int shot = 0;
    while (g_exit_code < 0) {
        if (win) answer_refused(win);
        int awaited = !headless && calendar_awaited();
        if (!headless && !g_mb && calendar_poll(ren,&bar)) { hand_again = hand_in_charge; awaited = 0; }
        double now = host_us() / 1e6;
        SDL_Event e;
        PadLook pad = {0};
        if (win) pad = pad_look(&bar, showing_wide ? WIDE_OUTPUT_W : pw, showing_wide ? WIDE_OUTPUT_H : pw*3/4);
        while (pad_poll(win, &pad, &e)) {
            ptest_raw(&e, showing_wide ? WIDE_OUTPUT_W : pw, showing_wide ? WIDE_OUTPUT_H : pw*3/4);
            if (win && game_event(&bar,&e,showing_wide ? WIDE_OUTPUT_W : pw,
                                  showing_wide ? WIDE_OUTPUT_H : pw*3/4,0)) {
                /* The hand on the title bar or the frame's grip is off the picture, as over the black bars:
                 * the game lets go of its last point there, so no hover light stays on under the bar (a drag
                 * of the window, or a button held from the game, keeps it) */
                int x, y;
                if (e.type == SDL_MOUSEMOTION && showing_wide && !bar.pressed && !g_mb &&
                    wide_aside_point(-1, -1, &x, &y)) {
                    g_mx = x; g_my = y;
                    ptest_mouse_event(&e, g_mx, g_my, NULL);
                }
                continue;
            }
            if (e.type == SDL_QUIT) {
                remember_display(win, zoom_saved);
                saves_first(win);
                host_exit(0);
            }
            if (awaited && ((e.type == SDL_KEYDOWN && e.key.keysym.scancode != SDL_SCANCODE_F11) || e.type == SDL_MOUSEMOTION ||
                            e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEWHEEL)) {
                if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE) { calendar_not_awaited(); awaited = 0; }
                hand_again = hand_in_charge;     /* (the game's again once it goes on) */
                continue;
            }
            /* F11, or Alt+Enter, switches between the window and full screen (the game's 4:3
             * picture scaled to fit); F11 also reaches the game */
            int fs_key = e.type == SDL_KEYDOWN && !e.key.repeat &&
                         (e.key.keysym.scancode == SDL_SCANCODE_F11 ||
                          (e.key.keysym.scancode == SDL_SCANCODE_RETURN && (e.key.keysym.mod & KMOD_ALT)));
            if (win && e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.scancode == SDL_SCANCODE_F12) {
                g_fps = !g_fps;                  /* (F12 reaches the game too, which has no use for it) */
                host_remember_fps(g_fps);
            }
            if (e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.scancode == SDL_SCANCODE_F7 && hd2d_offered()) { hd2d_camera(1); continue; }
            if (e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.scancode == SDL_SCANCODE_F8 && hd2d_offered() && getenv("DS_HD2D_STATS")) { hd2d_night(); continue; }
            if (fs_key) {
                if (!SDL_SetWindowFullscreen(win, g_full ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP)) {
                    g_full = !g_full;
                    fprintf(stderr, "[host] full screen %s\n", g_full ? "on" : "off");
                    bar.hover = bar.pressed = 0;
                    SDL_ShowCursor(SDL_DISABLE);
                }
            }
            if (e.type == SDL_KEYDOWN && walks_on(&e.key, &pad) &&
                (!fs_key || e.key.keysym.scancode == SDL_SCANCODE_F11)) {
                if (g_hold) { g_exit_code = 1; break; }
                if (!wide_creation_window() && !(showing_wide && talk_key(e.key.keysym.scancode))) key(e.key.keysym.scancode, 1, e.key.keysym.mod);
            }
            if (e.type == SDL_KEYUP) key(e.key.keysym.scancode, 0, e.key.keysym.mod);
            /* The window resized with the hand still: the picture is laid out anew under it, so the hand is
             * over another spot of it. Its place is taken again (else a click before a move went to the spot
             * it was over before: the pointer tests on main, both games, 20 December 2026) */
            if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED && hand_in_charge)
                hand_again = 1;
            if (e.type == SDL_MOUSEMOTION) {
                hand_in_charge = 1;
                /* game_event has already mapped window pixels into the picture.
                 * In 4:3 the 200 game lines fill a 240-line area. */
                int wx = e.motion.x, wy = e.motion.y;
                last_wx = wx; last_wy = wy;
                if (showing_wide && !(g_mb & 4)) wide_untilt(&wx, &wy);
                int x = wx, y = wy * ph / (pw * 3 / 4);
                if (showing_wide && map_drag.on && (g_mb & 4) && wide_drag_point(wx, wy, &x, &y)) {
                    drag_to(x, y);
                    ptest_answer("drag");
                    ptest_mouse_event(&e, g_mx, g_my, NULL);
                    continue;
                }
                if (showing_wide && !wide_shop_hover(wx, wy, &x, &y) && !wide_mouse(wx, wy, &x, &y) && !wide_rim_point(wx, wy, &x, &y) &&
                    !wide_aside_point(wx, wy, &x, &y)) {
                    ptest_mouse_event(&e, g_mx, g_my, "dropped");
                    continue;
                }
                if (!showing_wide) ptest_answer("43");
                g_mx = x < 0 ? 0 : x >= pw ? pw - 1 : x;
                g_my = y < 0 ? 0 : y >= ph ? ph - 1 : y;
                g_place = showing_wide ? wide_place(g_mx, g_my) : 0;
                ptest_mouse_event(&e, g_mx, g_my, NULL);
                static int dbg = -1; if (dbg < 0) dbg = getenv("DS_TRACE_MOUSE") != NULL;
                if (dbg) { int ww, wh; SDL_GetWindowSize(win, &ww, &wh);
                           fprintf(stderr, "[mouse] event %d,%d (window %dx%d) -> picture %d,%d of %dx%d\n", wx, wy, ww, wh, g_mx, g_my, pw, ph); }
            }
            /* the driver's bits: 1 left, 2 right, 4 middle (the mod scrolls the map with the middle one held) */
            int bit = e.button.button == SDL_BUTTON_LEFT ? 1 : e.button.button == SDL_BUTTON_RIGHT ? 2 : e.button.button == SDL_BUTTON_MIDDLE ? 4 : 0;
            if (e.type == SDL_MOUSEBUTTONDOWN) {
                int x, y;
                if (showing_wide) {
                    if (bit != 4) wide_untilt(&e.button.x, &e.button.y);
                    if (bit != 1 && wide_shop_press(e.button.x,e.button.y,bit)) { ptest_answer("shop"); ptest_mouse_event(&e, g_mx, g_my, NULL); continue; }   /* (the left: wide_left_click's) */
                    int vx, vy;
                    if (bit == 4 && wide_drag_point(e.button.x, e.button.y, &vx, &vy)) {
                        /* a drag from anywhere on the map: from the game's middle when outside it */
                        if (!wide_mouse(e.button.x, e.button.y, &x, &y)) { x = 160; y = 100; }
                        map_drag.on = 1; map_drag.ox = vx - x; map_drag.oy = vy - y;
                        g_mx = x; g_my = y;
                        mouse_button(g_mb | bit);
                        ptest_answer("drag-start"); ptest_mouse_event(&e, g_mx, g_my, NULL);
                        continue;
                    }
                    /* (a left click on the map around the view walks the party there; one the busy map could not
                     * take is tried again a moment later, wide_rim_follow) */
                    if (bit == 1) { if (!wide_left_click(e.button.x, e.button.y, &x, &y)) { ptest_mouse_event(&e, g_mx, g_my, "dropped"); continue; } }
                    else if (wide_mouse(e.button.x, e.button.y, &x, &y)) wide_rim_cancel();
                    else if (bit != 2 || !wide_rim_point(e.button.x, e.button.y, &x, &y)) { ptest_mouse_event(&e, g_mx, g_my, "dropped"); continue; }
                    wide_point(x, y);
                } else ptest_answer("43");
                mouse_button(g_mb | bit);
                ptest_mouse_event(&e, g_mx, g_my, NULL);
            }
            if (e.type == SDL_MOUSEBUTTONUP) {
                if (bit == 4) { map_drag.on = 0; wide_drag_end(); }
                mouse_button(g_mb & ~bit);
                ptest_mouse_event(&e, g_mx, g_my, NULL);
            }
            /* The wheel zooms the wide map (2x to 5x, 3x at first): away from you
             * in, towards you out. The game itself has no use for it. The pointer
             * then points at another map spot, so map it again from where it is. */
            if (e.type == SDL_MOUSEWHEEL) ptest_mouse_event(&e, g_mx, g_my, NULL);
            if (e.type == SDL_MOUSEWHEEL && showing_wide) {
                int steps = e.wheel.y > 0 ? 1 : e.wheel.y < 0 ? -1 : 0;
                if (e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) steps = -steps;
                if (wide_zoom_wheel(steps, last_wx, last_wy)) {
                    zoom_changed = now;
                    pending_remap = 1;
                }
            }
        }
        if (fight_input && wide_benchmark_in_fight()) {
            /* Stop the opening dialogue script as soon as combat starts. */
            g_nacts = g_next_act = 0;
            parse_input(fight_input);
            for (int i=0; i<g_nacts; i++) g_acts[i].t += now;
            fight_input = NULL;
        }
        /* After a zoom the next map flip redraws at it: then the pointer's spot. */
        if (pending_remap && showing_wide && wide_zoom_settled() && last_wx >= 0) {
            int x, y;
            if (wide_mouse(last_wx, last_wy, &x, &y)) wide_point(x, y);
            pending_remap = 0;
        }
        /* A spot clicked on the map around the view: once the camera brings it
         * into the view, click it (a press, released a moment later). */
        if (rim_release && now >= rim_release) { mouse_button(g_mb & ~1); rim_release = 0; }
        if (wide_enabled() && !rim_release && !(g_mb & 1)) {
            int x, y, follow = wide_rim_follow(&x, &y);
            if (follow) wide_point(x, y);
            if (follow == 1) { mouse_button(g_mb | 1); rim_release = now + 0.12; }
            /* (the map scrolled to a spot, and that spot clicked: the hand's own place again) */
            if (rim_held && !follow) hand_again = 1;
            rim_held = follow == 2 || (rim_held && follow);
        }
        if (wide_enabled()) {
            static SDL_Scancode stepping;
            static double step_until;
            int step = stepping ? 0 : wide_way_out();
            if (step) {
                stepping = step == 1 ? SDL_SCANCODE_UP : SDL_SCANCODE_LEFT;
                step_until = now + 0.08;
                key(stepping, 1, KMOD_NONE);
            } else if (stepping && now >= step_until) { key(stepping, 0, KMOD_NONE); stepping = 0; }
        }
        /* dsun.ini keeps the zoom once the wheel has been still a second. */
        if (zoom_changed && now - zoom_changed > 1.0) {
            int z = wide_zoom_get();
            if (z != zoom_saved && !headless) host_remember_zoom(z);
            zoom_saved = z;
            zoom_changed = 0;
        }
        {   /* a window of the game's closed over the wide map: the hand is over the map again, not where the window had it */
            static int window_was;
            int window = showing_wide && wide_screen_open();
            if (window_was && !window) hand_again = hand_in_charge;
            window_was = window;
        }
        if (hand_again && !headless && !awaited) { hand_again = 0; hand_move(win); }
        run_actions(now, measure_display && now >= 25.0);
        {   /* the picks made on the wide creation board, clicked into the game's own windows after DONE */
            int ax, ay, press;
            if (wide_enabled() && wide_creation_autoclick(&ax, &ay, &press)) {
                g_mx = ax; g_my = ay;
                if (press) { mouse_button(1); mouse_button(0); }
            }
        }
        { extern void audio_pump(void); audio_pump(); }
        bios_status();
        if (!headless) {
            int w, h;
            ptest_frame_begin();
            pictures++;
            bar.note = g_fps ? frame_rate(&rate, now, pictures, g_game_pictures) : NULL;
            if (!awaited) showing_wide = wide_window_background(wide_pixels);
            unsigned sequence = measure_display ? wide_presented_sequence(showing_wide) : 0;
            if (showing_wide && !wide_tex)
                wide_tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                             WIDE_OUTPUT_W, WIDE_OUTPUT_H);
            if (showing_wide && wide_tex) {
                /* A resize can move the picture under a stationary hand. Use
                 * the same rectangle as game_present, even between game frames. */
                SDL_Rect dst = game_picture(&bar,WIDE_OUTPUT_W,WIDE_OUTPUT_H,NULL);
                SDL_Point hand;
                SDL_GetMouseState(&hand.x,&hand.y);
                int inside = SDL_PointInRect(&hand,&dst);
                int cursor = inside ? SDL_DISABLE : SDL_ENABLE;
                if (SDL_ShowCursor(SDL_QUERY) != cursor) SDL_ShowCursor(cursor);
                wide_window_overlays(wide_pixels, inside,
                                     inside ? (hand.x-dst.x)*WIDE_OUTPUT_W/dst.w : 0,
                                     inside ? (hand.y-dst.y)*WIDE_OUTPUT_H/dst.h : 0);
                SDL_UpdateTexture(wide_tex, NULL, wide_pixels, WIDE_OUTPUT_W * 4);
                ptest_picture(&bar, 1, wide_pixels, WIDE_OUTPUT_W, WIDE_OUTPUT_H, g_mx, g_my, now);
                game_present(&bar,ren,wide_tex,NULL,WIDE_OUTPUT_W,WIDE_OUTPUT_H);
                wide_window_restore(wide_pixels);
            } else {
                showing_wide = 0;
                if (awaited) { w = pw; h = ph; } else vga_render(px, &w, &h);
                pw = w; ph = h;
                SDL_Rect src = {0, 0, w, h};
                SDL_UpdateTexture(tex, &src, px, w * 4);
                ptest_picture(&bar, 0, px, w, h, g_mx, g_my, now);
                game_present(&bar,ren,tex,&src,w,w*3/4);
            }
            bar.note = NULL;                     /* (the calendar's page has the window next, with none) */
            if (measure_display) {
                uint64_t end = host_us();
                fprintf(stderr, "[rav-present] at=%llu dt=%llu wide=%d seq=%u\n",
                        (unsigned long long)end, (unsigned long long)(end-previous_present), showing_wide, sequence);
                previous_present = end;
            }
        } else {
            /* (a script that waits takes no shots, and nothing else draws here: the creation board's window
             * looks at its page only when drawn) */
            static double next_look;
            if (g_script_waiting && !bench && now >= next_look) { wide_present(wide_pixels); next_look = now + 0.1; }
            if (wide_film(now, wide_pixels)) SDL_Delay(1);
            else if (bench) {
                uint64_t begin = host_us();
                if (wide_present(wide_pixels))
                    fprintf(stderr, "[wide-present] us=%llu\n", (unsigned long long)(host_us()-begin));
            }
            if (!wide_film(now, wide_pixels)) SDL_Delay(16);
        }
        double script = now - g_script_late;      /* (the shots and the run's end keep the script's time) */
        if (shots && script >= next_shot) {
            char p[1024];
            snprintf(p, sizeof p, "%s/shot_%03d.bmp", shots, shot++);
            vga_save_bmp(p);
            next_shot += 1.0;
        }
        if (seconds > 0 && script >= seconds) {
            fprintf(stderr, "[host] %.0f s are up; %lu retraces waited on\n", seconds, g_vga_frames);
            { extern void far_heap_log(void); far_heap_log(); }
            { extern void recomp_trace_dump(const char *); recomp_trace_dump("timeout"); }
            { extern volatile int g_want_backtrace; g_want_backtrace = 1; SDL_Delay(300); }
            if (shots) { char p[1024]; snprintf(p, sizeof p, "%s/final.bmp", shots); vga_save_bmp(p); }
            host_exit(0);
        }
    }
    if (shots) { char p[1024]; snprintf(p, sizeof p, "%s/final.bmp", shots); vga_save_bmp(p); }   /* the screen the program ended on */
    remember_display(win, zoom_saved);      /* (the game ended by itself: its own menu's way out) */
    tell_fatal(win, headless);
    return g_exit_code;
}
