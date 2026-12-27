/* A test's film of the wide picture (TRIAL): DS_WIDE_FILM=FILE with DS_WIDE_FILM_FROM and _TO (seconds of the run) writes the
 * picture as the window would show it at each sixtieth of a second, 1920x1080 BGRA one after another, with no window. A
 * picture that isn't ready in time is the one before it, as on a screen. */
#ifndef DS_WIDE_FILM_H
#define DS_WIDE_FILM_H
#include <stdio.h>
#include <stdlib.h>
#include "wide.h"

static int wide_film(double now, uint32_t *picture)
{
    static FILE *to;
    static double from, until, began;
    static long shown;
    static int on = -1;
    if (on < 0) {
        const char *name = getenv("DS_WIDE_FILM"), *a = getenv("DS_WIDE_FILM_FROM"), *b = getenv("DS_WIDE_FILM_TO");
        on = name && a && b && (to = fopen(name, "wb")) != NULL;
        if (on) { from = atof(a); until = atof(b); }
    }
    if (!on || now < from || now >= until) {
        if (on && to && now >= until) { fclose(to); to = NULL; on = 0; }
        return 0;
    }
    if (!shown) began = now;
    long due = (long)((now - began)*60) + 1;
    if (shown >= due) return 1;
    if (shown + 1 < due) fprintf(stderr, "[film] %ld late\n", due - shown - 1);
    wide_present(picture);
    while (shown < due) { fwrite(picture, 4, WIDE_OUTPUT_W*WIDE_OUTPUT_H, to); shown++; }
    return 1;
}
#endif
