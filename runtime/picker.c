/* The start-up picker: a window of its own, one wide button for each thing this program can start
 * (each game, each game with the Obsidian Edition, the party transfer), drawn with the text-mode font
 * so every label is whole. It replaces SDL's message box, whose buttons Windows cut short and
 * squeezed past the window's edge (2026-11-29), and which said nothing of the mod being on or off.
 *
 * picker_choose(entries, n, first): the entry clicked (or chosen with the arrow keys or its number
 * and Return), or -1 when the window is closed or Escape is pressed. FIRST is the one lit at the start. */
#include <SDL.h>
#include <string.h>
#include <stdio.h>
#include "runtime.h"
#include "font8x16.h"

#define PICK_W 600
#define PAD 20
#define ROW_H 62
#define HEAD_H 92

/* The mod's colours: Shattered Lands' stone greys and its gold. */
static const SDL_Color BG = { 0x1E, 0x1A, 0x17, 255 }, PANEL = { 0x3A, 0x31, 0x2A, 255 },
    LIT = { 0x5C, 0x45, 0x2C, 255 }, EDGE = { 0x8A, 0x6A, 0x3E, 255 }, EDGE_LIT = { 0xE8, 0xB8, 0x5A, 255 },
    GOLD = { 0xF0, 0xC8, 0x68, 255 }, TEXT = { 0xEE, 0xE6, 0xD8, 255 }, DIM = { 0xB4, 0xA8, 0x98, 255 },
    MOD = { 0x8C, 0x2E, 0x1E, 255 };

static void text(SDL_Renderer *r, int x, int y, const char *s, int scale, SDL_Color c)
{
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, 255);
    for (; *s; s++, x += 8 * scale) {
        const unsigned char *g = FONT8X16[(unsigned char)*s];
        for (int row = 0; row < 16; row++)
            for (int col = 0; col < 8; col++)
                if (g[row] & (0x80 >> col)) {
                    SDL_Rect px = { x + col * scale, y + row * scale, scale, scale };
                    SDL_RenderFillRect(r, &px);
                }
    }
}

static void box(SDL_Renderer *r, SDL_Rect b, SDL_Color fill, SDL_Color edge, int thick)
{
    SDL_SetRenderDrawColor(r, edge.r, edge.g, edge.b, 255);
    SDL_RenderFillRect(r, &b);
    SDL_Rect in = { b.x + thick, b.y + thick, b.w - 2 * thick, b.h - 2 * thick };
    SDL_SetRenderDrawColor(r, fill.r, fill.g, fill.b, 255);
    SDL_RenderFillRect(r, &in);
}

static SDL_Rect button(int i) { SDL_Rect b = { PAD, HEAD_H + i * ROW_H, PICK_W - 2 * PAD, ROW_H - 10 }; return b; }

static void draw(SDL_Renderer *r, const PickEntry *e, int n, int lit)
{
    SDL_SetRenderDrawColor(r, BG.r, BG.g, BG.b, 255);
    SDL_RenderClear(r);
    text(r, PAD, 16, "DARK SUN RECOMPILED", 2, GOLD);
    text(r, PAD, 56, "Choose what to start (click, or a number and Return):", 1, DIM);
    for (int i = 0; i < n; i++) {
        SDL_Rect b = button(i);
        box(r, b, i == lit ? LIT : PANEL, i == lit ? EDGE_LIT : EDGE, 2);
        char num[4] = { (char)('1' + i), '\0' };
        text(r, b.x + 12, b.y + 9, num, 2, i == lit ? GOLD : DIM);
        text(r, b.x + 44, b.y + 7, e[i].label, 1, TEXT);
        text(r, b.x + 44, b.y + 26, e[i].note, 1, DIM);
        if (e[i].mod) {                              /* the Obsidian Edition's mark, at the right */
            static const char TAG[] = "OBSIDIAN EDITION";
            SDL_Rect t = { b.x + b.w - 12 - 8 * (int)(sizeof TAG - 1) - 12, b.y + 8, 8 * (int)(sizeof TAG - 1) + 12, 20 };
            box(r, t, MOD, EDGE_LIT, 1);
            text(r, t.x + 6, t.y + 2, TAG, 1, GOLD);
        }
    }
    SDL_RenderPresent(r);
}

int picker_choose(const PickEntry *e, int n, int first)
{
    if (n <= 0) return -1;
    if (n > 9) n = 9;
    if (SDL_Init(SDL_INIT_VIDEO) != 0) fprintf(stderr, "[picker] SDL's video: %s\n", SDL_GetError());
    int h = HEAD_H + n * ROW_H + PAD - 10;
    SDL_Window *w = SDL_CreateWindow("Dark Sun Recompiled", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                     PICK_W, h, SDL_WINDOW_ALLOW_HIGHDPI);
    if (!w) { fprintf(stderr, "[picker] no window (%s): the first entry\n", SDL_GetError()); return first; }
    SDL_Renderer *r = SDL_CreateRenderer(w, -1, SDL_RENDERER_SOFTWARE);
    if (!r) { fprintf(stderr, "[picker] no renderer (%s): the first entry\n", SDL_GetError()); SDL_DestroyWindow(w); return first; }
    fprintf(stderr, "[picker] up, %d entries (video driver %s)\n", n, SDL_GetCurrentVideoDriver());
    SDL_RenderSetLogicalSize(r, PICK_W, h);
    int lit = first, chosen = -2;
    draw(r, e, n, lit);
    while (chosen == -2) {
        SDL_Event ev;
        /* SDL_WaitEvent can come back with no event and no error at once (on a player's Windows,
         * SDL 2.30, issue #49): that closed the picker as it opened. A wait with a timeout, again
         * after an empty one; the window's close and Escape still end it. */
        if (!SDL_WaitEventTimeout(&ev, 250)) {
            static int said;
            if (!said++) fprintf(stderr, "[picker] a wait with no event (%s): waiting again\n", SDL_GetError());
            continue;
        }
        switch (ev.type) {
        case SDL_QUIT: fprintf(stderr, "[picker] closed (a quit event)\n"); chosen = -1; break;
        case SDL_WINDOWEVENT:
            if (ev.window.event == SDL_WINDOWEVENT_CLOSE) { fprintf(stderr, "[picker] its window closed\n"); chosen = -1; }
            break;
        case SDL_MOUSEMOTION: case SDL_MOUSEBUTTONUP: {
            int x = ev.type == SDL_MOUSEMOTION ? ev.motion.x : ev.button.x;
            int y = ev.type == SDL_MOUSEMOTION ? ev.motion.y : ev.button.y;
            for (int i = 0; i < n; i++) {
                SDL_Rect b = button(i); SDL_Point p = { x, y };
                if (SDL_PointInRect(&p, &b)) {
                    lit = i;
                    if (ev.type == SDL_MOUSEBUTTONUP && ev.button.button == SDL_BUTTON_LEFT) chosen = i;
                }
            }
            break; }
        case SDL_KEYDOWN: {
            SDL_Keycode k = ev.key.keysym.sym;
            if (k == SDLK_ESCAPE) { fprintf(stderr, "[picker] Escape\n"); chosen = -1; }
            else if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE) chosen = lit;
            else if (k == SDLK_UP) lit = (lit + n - 1) % n;
            else if (k == SDLK_DOWN || k == SDLK_TAB) lit = (lit + 1) % n;
            else if (k >= SDLK_1 && k < SDLK_1 + n) lit = (int)(k - SDLK_1);
            else if (k >= SDLK_KP_1 && k < SDLK_KP_1 + n) lit = (int)(k - SDLK_KP_1);
            break; }
        }
        if (chosen == -2) draw(r, e, n, lit);
    }
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(w);
    SDL_PumpEvents();
    if (chosen >= 0) fprintf(stderr, "[picker] chose %d: %s (%s)\n", chosen + 1, e[chosen].label, e[chosen].note);
    return chosen;
}
