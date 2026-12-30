/* The game's page painted by a step of the hour gone by is no mark (runtime/wide_hours.h). */
#include "../runtime/wide_hours.h"
#include <assert.h>
#include <stdio.h>

static Hours h;
static SoftPairs pairs;
static uint8_t dusk[HOURS_BANDS][256], night[HOURS_BANDS][256];

/* The page looked at with DOTS dots of the map's NUMBER shown as SHOWN: whether they are a step's gone by. */
static int look(uint8_t number, uint8_t shown, int dots)
{
    int is = 0;
    for (int i = 0; i < dots; i++) is = hours_gone(&h, 0, number, shown);
    hours_looked(&h);
    return is;
}

int main(void)
{
    for (int b = 0; b < HOURS_BANDS; b++) for (int n = 0; n < 256; n++) {
        dusk[b][n] = (uint8_t)(n/2 + b);
        night[b][n] = (uint8_t)(n/4 + b);
    }
    soft_learn(&pairs, 200, 90);                    /* (200 in a shadow is 90) */

    /* Nothing has gone by yet, and the same tables again are no step. */
    hours_turn(&h, NULL, &pairs); hours_turn(&h, NULL, &pairs);
    assert(!h.count && !look(200, 200, 64));
    /* Dusk comes: the page still has daylight's number, plain or in a shadow; a burst's is a mark. */
    hours_turn(&h, dusk[0], &pairs);
    assert(h.count == 1 && look(200, 200, 64) && look(200, 90, 64) && !hours_gone(&h, 0, 200, 14));
    /* Where shade changed the map's dot, the number before it counts. */
    assert(hours_gone(&h, OWN_AREA | 200, 90, 200) && !hours_gone(&h, 0, 90, 200));
    /* Night: dusk's own table and its lights' are gone by, and daylight is still on the page somewhere. */
    look(200, 200, 64);
    hours_turn(&h, night[0], &pairs);
    assert(h.count == 2 && hours_gone(&h, 0, 200, 100) && hours_gone(&h, 0, 200, 103) && hours_gone(&h, 0, 200, 200) && !hours_gone(&h, 0, 200, 14));
    /* Only what the page no longer shows is forgotten; a few dots that are alike by chance don't keep a step. */
    look(200, 100, 64);
    assert(h.count == 1 && hours_gone(&h, 0, 200, 100) && !hours_gone(&h, 0, 200, 200));
    hours_looked(&h);
    look(200, 100, HOURS_FEW - 1);
    assert(!h.count && !hours_gone(&h, 0, 200, 100));
    /* Many steps at once: the last ones are kept. */
    for (int i = 0; i < 9; i++) { night[0][7] = (uint8_t)(100+i); hours_turn(&h, night[0], NULL); }
    assert(h.count == HOURS_KEPT && hours_gone(&h, 0, 7, 107) && hours_gone(&h, 0, 7, 104) && !hours_gone(&h, 0, 7, 103) && !hours_gone(&h, 0, 7, 108));
    printf("wide hours: ok\n");
    return 0;
}
