/* wide_done_search.c: DONE's search for a pick (runtime/wide_creation.c pick_autoclick) starts afresh with each
 * board. A second character's first power is (PICK_POWERS, 0) as the first's was, and the search's clock kept
 * from the first gave it up at once, "not offered", when the first page did not show it (Codex on #243).
 * The board's own window turned to the turn's level too. Synthetic icons, a clock of the test's own; the real pick_autoclick and replay_set. Both games. */
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <SDL.h>
static uint64_t fake_now;
static uint64_t fake_ticks(void) { return fake_now; }
#define SDL_GetTicks64 fake_ticks
#include "../runtime/wide_creation.c"
#undef SDL_GetTicks64

/* each icon 4x4 in a colour of its own */
int creation_icon(int sequel_, int mod, unsigned id, uint8_t *pixels, unsigned max, unsigned *w, unsigned *h)
{
    (void)sequel_; (void)mod; (void)max;
    *w = *h = 4; memset(pixels, (int)(id % 200) + 20, 16); return 1;
}

static uint8_t live[320*200];
static void show(int power)          /* the window: one power's icon, or none (-1) */
{
    memset(live, 1, sizeof live);
    if (power >= 0) {
        unsigned id = pick_icon(PICK_POWERS, power);
        for (int y = 0; y < 4; y++) memset(live + (20 + y)*320 + 20, (int)(id % 200) + 20, 4);
    }
}
static int clicks;
static void settle(void)             /* the picture held still long enough to be acted on */
{
    int x, y, press;
    for (int i = 0; i < 4; i++) {
        pick_autoclick(live); fake_now += 400;
        if (wide_creation_autoclick(&x, &y, &press)) clicks++;
    }
}

static void run(int seq, uint64_t gap)
{
    sequel = seq; own_window = 0; board_psion = 1; pick_id = 17501;
    pick_box = (PanelRect){ 0, 0, 120, 80 };
    static int picks_[PICK_KINDS][PICK_MAX], n_[PICK_KINDS];
    memset(n_, 0, sizeof n_);
    picks_[PICK_POWERS][0] = 7; n_[PICK_POWERS] = 1;              /* the first character: one power */
    replay_set(picks_, n_);
    fake_now = 100000; clicks = 0;
    show(7); settle();                                           /* clicked */
    show(-1); settle();                                          /* taken: gone from the window */
    assert(auto_next[PICK_POWERS] == 1 && clicks >= 1);
    fake_now += gap;                                             /* another character made */
    picks_[PICK_POWERS][0] = 9; n_[PICK_POWERS] = 1;
    replay_set(picks_, n_);
    int before = clicks;
    show(-1); settle();                                          /* the first page: not there */
    assert(auto_next[PICK_POWERS] == 0);                         /* (still looked for) */
    assert(clicks > before);                                     /* (the discipline button asked for) */
    show(9); settle();
    assert(auto_next[PICK_POWERS] == 1);                         /* clicked, not given up */
}

/* each letter 6 texels wide, for the pick buttons' places */
int parchment_capitals(uint32_t *dst, int x, int y, const char *text, int scale, int gap, uint32_t ink)
{
    (void)dst; (void)x; (void)y; (void)scale; (void)gap; (void)ink;
    return 6*(int)strlen(text);
}

/* A pick button pressed twice (a double click): the second press comes while the game's window the first asked
 * for is opening, not in the list yet. It was kept, and once the picks were made the window opened again and
 * they were thrown away. */
static void pressed_twice(int seq)
{
    sequel = seq; active = 1; picking = own_window = 0; run_kind = 0;
    memset(pick_due, 0, sizeof pick_due); memset(due, 0, sizeof due);
    pick_due[PICK_SPELLS] = 1; due[PICK_SPELLS][0] = 2; npicks[PICK_SPELLS] = 0;
    lay_pick_buttons();
    int x = (pick_buttons[PICK_SPELLS].x + 3)*CREATION_SCALE, y = (PICK_BUTTON_Y + 3)*CREATION_SCALE;
    assert(wide_creation_press(x, y, 1) && run_kind == PICK_SPELLS + 1);
    run_kind = 0; own_window = 1;                                /* (the game's thread has taken it: the window opens) */
    npicks[PICK_SPELLS] = 1;
    assert(wide_creation_press(x, y, 1));                        /* (the board's own, not passed on) */
    assert(!run_kind && npicks[PICK_SPELLS] == 1);
    own_window = 0;
    assert(wide_creation_press(x, y, 1) && run_kind == PICK_SPELLS + 1);   /* later: anew */
    run_kind = 0; active = 0;
}

/* A window left before its last pick: the new picks are given up; the ones made before stay if they were all there */
static void left_early(int kind)
{
    memset(due, 0, sizeof due);
    due[kind][0] = 3;
    npicks[kind] = 0;
    picks_begin(kind);
    picks[kind][npicks[kind]++] = 7;
    assert(!picks_end(kind) && npicks[kind] == 0);
    picks_begin(kind);
    for (int i = 0; i < 3; i++) picks[kind][npicks[kind]++] = 10 + i;
    assert(picks_end(kind) && npicks[kind] == 3);
    picks_begin(kind);
    assert(!npicks[kind]);
    picks[kind][npicks[kind]++] = 7;
    assert(!picks_end(kind) && npicks[kind] == 3 && picks[kind][0] == 10 && picks[kind][2] == 12);
    npicks[kind] = 0;
}

/* The board's own spells window opens at its highest level and the program clicks LEVEL down to the turn's. The game
 * lets the first DEAD clicks go by: they don't count among the nine (#366), but past 30 seconds the program stops, and
 * a script's wait=picks doesn't take the page for the right one. */
static void own_page(int seq, int dead, int right)
{
    sequel = seq; own_window = picking = 1; pick_id = 17500;
    pick_box = (PanelRect){ 0, 0, 120, 80 };
    int top = 4, x, y, press, asked = 0;
    memset(board_levels, 0, sizeof board_levels);
    for (int l = 1; l <= top; l++) board_levels[l] = (uint8_t)l;             /* (spell L is the only one of level L) */
    npicks[PICK_SPELLS] = 0;
    board_cap = 1; page_ready = 0; page_window++; page_check = 1;
    int page = top;
    fake_now += 60000;
    for (int i = 0; i < 1200 && page_check; i++) {                          /* (two minutes, a picture every 100 ms) */
        memset(live, 1 + seq*2 + page_window % 2, sizeof live);              /* (each window's picture its own) */
        for (int k = 0; k < 4; k++) memset(live + (20 + k)*320 + 20, (21000 + page) % 200 + 20, 4);
        pick_autoclick(live); fake_now += 100;
        if (wide_creation_autoclick(&x, &y, &press) && press && ++asked > dead) page = page > 1 ? page - 1 : top;
    }
    assert(!page_check);                                                    /* (never asked for ever) */
    assert((page == 1) == right);
    assert(wide_creation_reached("picks", 0) == right);
    own_window = picking = 0;
}

/* DONE's clicks on two powers, of which the game misses the first LOST (a computer that stood still): the same one is
 * clicked again, three presses for one power at most, then the rest are the player's. */
static void lost_clicks(int seq, int lost, int learned, int presses)
{
    sequel = seq; own_window = 0; board_psion = 1; pick_id = 17501;
    pick_box = (PanelRect){ 0, 0, 120, 80 };
    static int picks_[PICK_KINDS][PICK_MAX], n_[PICK_KINDS];
    memset(n_, 0, sizeof n_);
    picks_[PICK_POWERS][0] = 7; picks_[PICK_POWERS][1] = 9; n_[PICK_POWERS] = 2;
    fake_now += 60000;
    replay_set(picks_, n_);
    int x, y, press, asked = 0, taken = 0;
    for (int i = 0; i < 1200; i++) {                             /* (two minutes, a picture every 100 ms) */
        show(taken == 0 ? 7 : taken == 1 ? 9 : -1);
        pick_autoclick(live); fake_now += 100;
        if (wide_creation_autoclick(&x, &y, &press) && press && ++asked > lost) taken++;
    }
    assert(taken == learned && asked == presses);
    assert(clicked < 0 && auto_next[PICK_POWERS] == 2);          /* (over with, or given up) */
}

int main(void)
{
    for (int seq = 0; seq < 2; seq++) { run(seq, 1000); run(seq, 32000); left_early(PICK_POWERS);
    left_early(PICK_SPELLS);
    pressed_twice(seq);
        lost_clicks(seq, 0, 2, 2); lost_clicks(seq, 1, 2, 3); lost_clicks(seq, 2, 2, 4); lost_clicks(seq, 1000, 0, 3);
        own_page(seq, 0, 1); own_page(seq, 12, 1); own_page(seq, 1000, 0); own_page(seq, 0, 1); }
    puts("wide DONE search tests passed");
    return 0;
}
