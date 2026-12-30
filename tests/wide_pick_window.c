/* wide_pick_window.c: a pick window on the wide creation board is shown whole or not at all (runtime/wide_creation.c
 * show_window). The game draws a window, takes it down and puts back what was under it in several steps; each was a picture
 * on the wide screen, the board in pieces inside the window and, once it was closed, the board at the window's size (Daaki's
 * recording, 30 December 2026). Synthetic pictures, a clock of the test's own; the real show_window. */
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../runtime/wide_creation.c"

static uint8_t board[64000], window[64000], screen[64000], tags[64000];
static uint64_t now = 100000;

static void part(const uint8_t *from, int y0, int y1)          /* the screen's rows Y0 to Y1 of the box, from FROM */
{
    for (int y = y0; y < y1; y++) memcpy(screen + y*320 + pick_box.x, from + y*320 + pick_box.x, (size_t)pick_box.w);
}
static void pictures(int n, int listed)                        /* N pictures of the screen as it is, a sixtieth of a second apart */
{
    for (int i = 0; i < n; i++) { show_window(screen, tags, board, listed, now); now += 16; }
}
static int whole(const uint8_t *picture)                       /* is PICTURE the one shown? */
{
    for (int y = pick_box.y; y < pick_box.y + pick_box.h; y++)
        if (memcmp(window_shown + y*320 + pick_box.x, picture + y*320 + pick_box.x, (size_t)pick_box.w)) return 0;
    return 1;
}

static void one_window(unsigned id, PanelRect box)
{
    static uint8_t question[64000], lit[64000];
    pick_id = id; pick_box = box; have_shown = 0;
    int foot = box.y + box.h;
    for (int i = 0; i < 64000; i++) { board[i] = (uint8_t)(1 + i % 7); window[i] = (uint8_t)(20 + i % 11); }
    memcpy(screen, board, sizeof screen); memset(tags, 0, sizeof tags);
    /* in the list, not drawn yet; then drawn in steps: nothing to show, till it is whole and still */
    pictures(20, 1); assert(!have_shown);
    for (int y = box.y; y < foot; y += 20) { part(window, y, y + 20 < foot ? y + 20 : foot); pictures(1, 1); assert(!have_shown); }
    pictures(8, 1); assert(have_shown && whole(window));
    /* a lit button: at once */
    memcpy(lit, window, sizeof lit);
    for (int y = foot - 14; y < foot - 4; y++) memset(lit + y*320 + box.x + 10, 60, 40);
    part(lit, box.y, foot); pictures(1, 1); assert(whole(lit));
    /* the game's question over it, and away again with the board coming through for some pictures */
    memcpy(question, lit, sizeof question);
    for (int y = box.y + 20; y < box.y + 80; y++) memset(question + y*320 + box.x + 8, 90, (size_t)box.w - 8);
    part(question, box.y, foot); pictures(1, 1); assert(whole(lit));
    pictures(8, 1); assert(whole(question));
    part(board, box.y + 20, box.y + 80); pictures(2, 1); assert(whole(question));
    part(window, box.y + 20, box.y + 50); pictures(1, 1); assert(whole(question));
    part(window, box.y, foot); pictures(8, 1); assert(whole(window));
    /* a few rows of the board alone, under a twentieth of the box: held too */
    part(board, box.y + 4, box.y + 8); pictures(2, 1); assert(whole(window));
    part(window, box.y, foot); pictures(8, 1); assert(whole(window));
    /* closing, still in the list: a piece of the board over it stands still for a while (KITS over WEAPONS) */
    for (int y = box.y + 40; y < box.y + 80; y++) memcpy(screen + y*320 + box.x + 90, board + y*320 + box.x + 90, (size_t)box.w - 90);
    pictures(30, 1); assert(whole(window));
    part(window, box.y, foot); pictures(8, 1); assert(whole(window));
    /* the same as the game's question over the window goes with it (YOU HAVE MORE, answered EXIT) */
    memcpy(question, window, sizeof question);
    for (int y = box.y + 30; y < box.y + 90; y++) memset(question + y*320 + box.x + 8, 90, (size_t)box.w - 40);
    part(question, box.y, foot); pictures(8, 1); assert(whole(question));
    part(window, box.y, foot);
    for (int y = box.y + 60; y < box.y + 90; y++) memcpy(screen + y*320 + box.x + box.w - 40, board + y*320 + box.x + box.w - 40, 40);
    pictures(30, 1); assert(whole(question));
    pictures(200, 0); assert(whole(question));               /* (off the list, for as long as a slow computer takes) */
    part(window, box.y, foot); pictures(8, 1); assert(whole(window));
    /* out of the list for a moment between two picks, half drawn */
    part(board, box.y, box.y + box.h/2); pictures(10, 0); assert(whole(window));
    part(window, box.y, foot); pictures(8, 1); assert(whole(window));
    /* closed: the board back on the game's screen, for as long as it takes; never shown in the window's place */
    for (int y = box.y; y < foot; y += 40) { part(board, y, y + 40 < foot ? y + 40 : foot); pictures(1, 0); assert(whole(window)); }
    pictures(200, 0); assert(whole(window));
    pictures(200, 1); assert(whole(window));
    /* one that is never still (a light under the pointer over half of it) isn't waited for for ever */
    for (int i = 0; i < 80; i++) {
        for (int y = box.y; y < foot; y++) memset(screen + y*320 + box.x, 100 + i % 2, (size_t)box.w);
        pictures(1, 1);
    }
    assert(!whole(window) && window_shown[box.y*320 + box.x] >= 100);
    now += 5000;
}

/* DONE's window on the game's screen before it is in the list: the board stays, a tenth of a second at most; a class
 * taken (a smaller change) shows at once. */
static void coming(void)
{
    static uint8_t changed[64000];
    pick_box = (PanelRect){ 65, 41, 189, 117 };
    have_steady = 0;
    memcpy(screen, board, sizeof screen);
    assert(!window_coming(screen, tags, now) && !memcmp(steady, board, sizeof board));
    memcpy(changed, board, sizeof changed); memset(changed, 50, 320*20);
    now += 16; assert(!window_coming(changed, tags, now) && !memcmp(steady, changed, sizeof changed));
    part(window, 41, 158);
    for (int i = 0; i < 6; i++) { now += 16; assert(window_coming(screen, tags, now) && !memcmp(steady, changed, sizeof changed)); }
    now += 16; window_coming(screen, tags, now); now += 16;
    assert(!window_coming(screen, tags, now) && !memcmp(steady, screen, sizeof steady));
}

/* The board just closed: kept while it is still on the game's screen in the same colours, not for ever */
static void leaving(void)
{
    SDL_GetTicks64(); SDL_Delay(5);                             /* (its clock starts at 0) */
    static uint32_t pal[256], faded[256] = { 1 };
    memset(stone, 3, sizeof stone); memset(screen, 3, sizeof screen);
    for (int k = 0; k < 4; k++) {
        active = 1; assert(!wide_creation_leaving(pal, screen)); active = 0;
        if (k == 0) { assert(wide_creation_leaving(pal, screen)); SDL_Delay(LEAVING_MS + 20); assert(!wide_creation_leaving(pal, screen)); }
        if (k == 1) assert(!wide_creation_leaving(faded, screen));
        if (k == 2) assert(!wide_creation_leaving(pal, window) && !wide_creation_leaving(pal, screen));   /* (the next screen) */
    }
}

int main(void)
{
    one_window(17500, (PanelRect){ 65, 41, 189, 117 });          /* spells */
    one_window(17501, (PanelRect){ 65, 41, 189, 117 });          /* powers */
    one_window(3021, (PanelRect){ 53, 9, 214, 182 });            /* weapons */
    one_window(3090, (PanelRect){ 72, 26, 176, 148 });           /* a ranger's species enemy */
    coming();
    leaving();
    puts("wide pick window tests passed");
    return 0;
}
