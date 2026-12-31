/* A long message in the wide inventory's shorter bar (runtime/message_bar.h). */
#include "message_bar.h"
#include <assert.h>
#include <stdio.h>

static uint8_t live[64000], pointer[64000], from[BAR_RIGHT-BAR_CUT-BAR_LEFT];
enum { PLAIN = 7, INK = 200, N = BAR_RIGHT-BAR_CUT-BAR_LEFT };

/* Words of the lengths in WORDS from column X on, GAP dots apart; returns the column after the last. */
static int words(int x, const int *lengths, int count, int gap)
{
    memset(live, PLAIN, sizeof live);
    for (int i = 0; i < count; i++) {
        for (int k = 0; k < lengths[i]; k++) for (int y = 167; y < 173; y++) live[y*320+x+k] = (uint8_t)(INK+i);
        x += lengths[i] + (i < count-1 ? gap : 0);
    }
    return x;
}
static int inked(void)
{
    int n = 0;
    for (int x = 0; x < N; x++) n += live[170*320+from[x]] != PLAIN;
    return n;
}

int main(void)
{
    static const int heavy[5] = {33, 16, 16, 28, 45}, one[1] = {30};
    /* a short one: every column where it was */
    words(120, one, 1, 0);
    message_columns(live, pointer, from);
    for (int x = 0; x < N; x++) assert(from[x] == BAR_LEFT+x);
    /* one that reaches the dots left out is whole, in order, its words still apart */
    assert(words(59, heavy, 5, 5) > BAR_RIGHT-BAR_CUT);
    message_columns(live, pointer, from);
    assert(inked() == 33+16+16+28+45);
    for (int x = 1; x < N; x++) {
        assert(from[x] > from[x-1]);
        int a = live[170*320+from[x-1]], b = live[170*320+from[x]];
        assert(a == b || a == PLAIN || b == PLAIN);
    }
    /* the pointer over the end of the bar moves nothing */
    words(120, one, 1, 0);
    for (int y = 165; y < 175; y++) for (int x = 214; x < 222; x++) { live[y*320+x] = 15; pointer[y*320+x] = 1; }
    message_columns(live, pointer, from);
    for (int x = 0; x < N; x++) assert(from[x] == BAR_LEFT+x);
    puts("the message bar: ok");
    return 0;
}
