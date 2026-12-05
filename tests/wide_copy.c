/* The wide passes' memory copy (runtime/wide_copy.h): everything copied but the Loader's marks. */
#include "../runtime/wide_copy.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

enum { SIZE = 1024 * 1024 + 65536 };   /* MEM_SIZE */

static int has(const unsigned char *m, unsigned at, const char *mark)
{
    return !memcmp(m + at, mark, strlen(mark));
}

int main(void)
{
    unsigned char *game = malloc(SIZE), *copy = calloc(SIZE, 1);
    for (unsigned i = 0; i < SIZE; i++) game[i] = (unsigned char)(i * 7 + (i >> 9));
    memcpy(game + 0xFFFC0, "DARKSUN-RECOMPILED", 19);   /* (runtime/bios.c's, found by dsloader/guestmem.py) */
    memcpy(game + 0xFFFF5, "01/01/92", 8);
    wide_copy_unmarked(copy, game, SIZE);
    assert(!has(copy, 0xFFFC0, "DARKSUN") && !has(copy, 0xFFFF5, "01/01/92"));
    for (unsigned i = 0; i < SIZE; i++) {
        int marked = (i >= 0xFFFC0 && i < 0xFFFC0 + 19) || (i >= 0xFFFF5 && i < 0xFFFF5 + 8);
        assert(marked ? copy[i] == 0 : copy[i] == game[i]);
    }
    /* A later pass copies over a copy the game's own writes went into: still no mark. */
    wide_copy_unmarked(copy, game, SIZE);
    assert(!has(copy, 0xFFFC0, "DARKSUN") && !has(copy, 0xFFFF5, "01/01/92"));
    free(game); free(copy);
    printf("wide copy: ok\n");
    return 0;
}
