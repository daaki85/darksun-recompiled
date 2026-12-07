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
    MOD = { 0x8C, 0x2E, 0x1E, 255 }, HOVER = { 0x7A, 0x5C, 0x38, 255 };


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

/* A button under the mouse (Daaki, 2026-12-07: nothing showed which one the mouse was on): a brighter
 * fill, a second gold line inside its edge, gold text, and the hand pointer. Lit (the one Return
 * takes, moved by the keys or the mouse) keeps its own look, so the two can be told apart. */
static void button_box(SDL_Renderer *r, SDL_Rect b, int lit, int hover)
{
    box(r, b, hover ? HOVER : lit ? LIT : PANEL, hover || lit ? EDGE_LIT : EDGE, 2);
    if (hover) {
        SDL_Rect in = { b.x + 4, b.y + 4, b.w - 8, b.h - 8 };
        SDL_SetRenderDrawColor(r, GOLD.r, GOLD.g, GOLD.b, 255);
        SDL_RenderDrawRect(r, &in);
    }
}

static void hand_pointer(int on)              /* the hand over a button, the arrow elsewhere */
{
    static SDL_Cursor *hand, *arrow;
    static int was = -1;
    if (on == was) return;
    if (!hand) hand = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_HAND);
    if (!arrow) arrow = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_ARROW);
    if (on ? hand : arrow) SDL_SetCursor(on ? hand : arrow);
    was = on;
}

static SDL_Rect button(int i) { SDL_Rect b = { PAD, HEAD_H + i * ROW_H, PICK_W - 2 * PAD, ROW_H - 10 }; return b; }

static void draw(SDL_Renderer *r, const PickEntry *e, int n, int lit, int hover)
{
    SDL_SetRenderDrawColor(r, BG.r, BG.g, BG.b, 255);
    SDL_RenderClear(r);
    text(r, PAD, 16, "DARK SUN RECOMPILED", 2, GOLD);
    text(r, PAD, 56, "Choose what to start (click, or a number and Return):", 1, DIM);
    for (int i = 0; i < n; i++) {
        SDL_Rect b = button(i);
        button_box(r, b, i == lit, i == hover);
        char num[4] = { (char)('1' + i), '\0' };
        text(r, b.x + 12, b.y + 9, num, 2, i == lit || i == hover ? GOLD : DIM);
        text(r, b.x + 44, b.y + 7, e[i].label, 1, i == hover ? GOLD : TEXT);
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
    int lit = first, hover = -1, chosen = -2;
    draw(r, e, n, lit, hover);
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
            if (ev.window.event == SDL_WINDOWEVENT_LEAVE) hover = -1;
            break;
        case SDL_MOUSEMOTION: case SDL_MOUSEBUTTONUP: {
            int x = ev.type == SDL_MOUSEMOTION ? ev.motion.x : ev.button.x;
            int y = ev.type == SDL_MOUSEMOTION ? ev.motion.y : ev.button.y;
            hover = -1;
            for (int i = 0; i < n; i++) {
                SDL_Rect b = button(i); SDL_Point p = { x, y };
                if (SDL_PointInRect(&p, &b)) {
                    lit = hover = i;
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
        hand_pointer(hover >= 0);
        if (chosen == -2) draw(r, e, n, lit, hover);
    }
    hand_pointer(0);
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(w);
    SDL_PumpEvents();
    if (chosen >= 0) fprintf(stderr, "[picker] chose %d: %s (%s)\n", chosen + 1, e[chosen].label, e[chosen].note);
    return chosen;
}

/* A question in the picker's look (build.c's ask: build a game now?), which replaces Windows' plain
 * message box (2026-12-05): the program's name, the game and its Obsidian Edition mark, the text, and
 * two buttons. BODY is paragraphs, one a line; one that starts "* " is a point with a gold mark.
 * Returns 1 for YES (clicked, or Return with it lit), 0 for NO (clicked, Escape, the window closed),
 * 2 for BOTH (a third button between them, when BOTH is not NULL: build.c's Build both), -1 when no
 * window could be made (the caller asks in SDL's box). */
#define ASK_W 600
#define ASK_BTN_W 150
#define ASK_BTN_H 36
#define ASK_LINE 20
#define ASK_MAX_LINES 40

typedef struct { const char *s; int len, mark, indent, gap; } AskLine;   /* GAP: room above it */

static int ask_lines(const char *body, AskLine *out)   /* the body broken into lines that fit */
{
    int n = 0, first = 1, was_point = 0;
    for (const char *p = body; *p && n < ASK_MAX_LINES; ) {
        const char *end = strchr(p, '\n');
        if (!end) end = p + strlen(p);
        int point = p[0] == '*' && p[1] == ' ';
        if (point) p += 2;
        int width = (ASK_W - 2 * PAD - (point ? 22 : 0)) / 8, start = 1;
        while (p < end && n < ASK_MAX_LINES) {
            int len = (int)(end - p);
            if (len > width) {                          /* the last space that fits */
                len = width;
                while (len > 0 && p[len] != ' ') len--;
                if (len == 0) len = width;
            }
            out[n++] = (AskLine){ p, len, point && start, point ? 22 : 0, !start || first ? 0 : point && was_point ? 4 : 10 };
            p += len;
            while (p < end && *p == ' ') p++;
            start = 0;
        }
        first = 0; was_point = point;
        p = *end ? end + 1 : end;
    }
    return n;
}

static int ask_head_h(const char *game, int mod) { return !game ? 66 : mod ? 104 : 80; }

static SDL_Rect ask_button(int i, int h, int k)       /* K buttons: 1 YES at the right, 2 BOTH left of it, 0 NO at the left */
{
    int from_right = i == 1 ? 0 : i == 2 ? 1 : k - 1;
    SDL_Rect b = { ASK_W - PAD - ASK_BTN_W - from_right * (ASK_BTN_W + 12), h - PAD - ASK_BTN_H, ASK_BTN_W, ASK_BTN_H };
    return b;
}

static void ask_draw(SDL_Renderer *r, const char *game, int mod, const AskLine *l, int n, int h,
                     const char *yes, const char *no, const char *both, int lit, int hover)
{
    SDL_SetRenderDrawColor(r, BG.r, BG.g, BG.b, 255);
    SDL_RenderClear(r);
    SDL_Rect frame = { 0, 0, ASK_W, h };                /* a gold edge round the window */
    SDL_SetRenderDrawColor(r, EDGE.r, EDGE.g, EDGE.b, 255);
    SDL_RenderDrawRect(r, &frame);
    int y;
    if (game) {
        text(r, PAD, 16, "DARK SUN RECOMPILED", 1, DIM);
        text(r, PAD, 38, game, 2, GOLD);
        if (mod) {
            static const char TAG[] = "OBSIDIAN EDITION";
            SDL_Rect t = { PAD, 76, 8 * (int)(sizeof TAG - 1) + 12, 20 };
            box(r, t, MOD, EDGE_LIT, 1);
            text(r, t.x + 6, t.y + 2, TAG, 1, GOLD);
        }
    } else text(r, PAD, 16, "DARK SUN RECOMPILED", 2, GOLD);
    y = ask_head_h(game, mod);
    SDL_SetRenderDrawColor(r, EDGE.r, EDGE.g, EDGE.b, 255);
    SDL_RenderDrawLine(r, PAD, y, ASK_W - PAD, y);
    y += 16;
    char buf[128];
    for (int i = 0; i < n; i++) {
        y += l[i].gap;
        int x = PAD + l[i].indent;
        if (l[i].mark) {
            SDL_SetRenderDrawColor(r, GOLD.r, GOLD.g, GOLD.b, 255);
            for (int d = 0; d < 4; d++) {               /* a small diamond */
                SDL_Rect row = { PAD + 7 - d, y + 5 + d, 2 * d + 2, 1 };
                SDL_Rect row2 = { PAD + 7 - d, y + 12 - d, 2 * d + 2, 1 };
                SDL_RenderFillRect(r, &row); SDL_RenderFillRect(r, &row2);
            }
        }
        int len = l[i].len < (int)sizeof buf - 1 ? l[i].len : (int)sizeof buf - 1;
        memcpy(buf, l[i].s, len); buf[len] = '\0';
        text(r, x, y, buf, 1, TEXT);
        y += ASK_LINE;
    }
    int k = both ? 3 : 2;
    for (int i = 0; i < k; i++) {
        const char *label = i == 2 ? both : i ? yes : no;
        SDL_Rect b = ask_button(i, h, k);
        button_box(r, b, i == lit, i == hover);
        text(r, b.x + (b.w - 8 * (int)strlen(label)) / 2, b.y + (b.h - 16) / 2, label, 1, i == lit || i == hover ? GOLD : TEXT);
    }
    SDL_RenderPresent(r);
}

int picker_ask(const char *game, int mod, const char *body, const char *yes, const char *no, const char *both)
{
    static const int LEFT_OF[3] = { 1, 2, 0 }, RIGHT_OF[3] = { 2, 0, 1 };   /* (three buttons: no, both, yes from the left) */
    int k = both ? 3 : 2;
    AskLine l[ASK_MAX_LINES];
    int n = ask_lines(body, l), gaps = 0;
    for (int i = 0; i < n; i++) gaps += l[i].gap;
    int h = ask_head_h(game, mod) + 16 + n * ASK_LINE + gaps + 14 + ASK_BTN_H + PAD;
    if (SDL_Init(SDL_INIT_VIDEO) != 0) fprintf(stderr, "[ask] SDL's video: %s\n", SDL_GetError());
    /* Above every other window, and given the keyboard: started by the Obsidian Edition's Loader, it
     * opened behind the Loader's window, which Windows keeps in front of a newcomer (2026-12-05). The
     * hint (SDL 2.24 on, by name for older headers) has SDL take the foreground from the Loader. */
    SDL_SetHint("SDL_HINT_FORCE_RAISEWINDOW", "1");
    SDL_Window *w = SDL_CreateWindow("Dark Sun Recompiled", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                     ASK_W, h, SDL_WINDOW_ALLOW_HIGHDPI | SDL_WINDOW_ALWAYS_ON_TOP);
    if (!w) { fprintf(stderr, "[ask] no window (%s)\n", SDL_GetError()); return -1; }
    SDL_Renderer *r = SDL_CreateRenderer(w, -1, SDL_RENDERER_SOFTWARE);
    if (!r) { fprintf(stderr, "[ask] no renderer (%s)\n", SDL_GetError()); SDL_DestroyWindow(w); return -1; }
    SDL_RenderSetLogicalSize(r, ASK_W, h);
    SDL_RaiseWindow(w);
    SDL_SetWindowInputFocus(w);
    int lit = 1, hover = -1, chosen = -2;
    ask_draw(r, game, mod, l, n, h, yes, no, both, lit, hover);
    while (chosen == -2) {
        SDL_Event ev;
        if (!SDL_WaitEventTimeout(&ev, 250)) continue;  /* (an empty wait: issue #49, as the picker) */
        switch (ev.type) {
        case SDL_QUIT: chosen = 0; break;
        case SDL_WINDOWEVENT:
            if (ev.window.event == SDL_WINDOWEVENT_CLOSE) chosen = 0;
            if (ev.window.event == SDL_WINDOWEVENT_LEAVE) hover = -1;
            break;
        case SDL_MOUSEMOTION: case SDL_MOUSEBUTTONUP: {
            SDL_Point p = { ev.type == SDL_MOUSEMOTION ? ev.motion.x : ev.button.x,
                            ev.type == SDL_MOUSEMOTION ? ev.motion.y : ev.button.y };
            hover = -1;
            for (int i = 0; i < k; i++) {
                SDL_Rect b = ask_button(i, h, k);
                if (SDL_PointInRect(&p, &b)) {
                    lit = hover = i;
                    if (ev.type == SDL_MOUSEBUTTONUP && ev.button.button == SDL_BUTTON_LEFT) chosen = i;
                }
            }
            break; }
        case SDL_KEYDOWN: {
            SDL_Keycode key = ev.key.keysym.sym;
            if (key == SDLK_ESCAPE) chosen = 0;
            else if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE) chosen = lit;
            else if (k == 2 && (key == SDLK_LEFT || key == SDLK_RIGHT || key == SDLK_TAB)) lit = 1 - lit;
            else if (key == SDLK_LEFT) lit = LEFT_OF[lit];
            else if (key == SDLK_RIGHT || key == SDLK_TAB) lit = RIGHT_OF[lit];
            break; }
        }
        hand_pointer(hover >= 0);
        if (chosen == -2) ask_draw(r, game, mod, l, n, h, yes, no, both, lit, hover);
    }
    hand_pointer(0);
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(w);
    SDL_PumpEvents();
    fprintf(stderr, "[ask] %s\n", chosen == 2 ? both : chosen ? yes : no);
    return chosen;
}
