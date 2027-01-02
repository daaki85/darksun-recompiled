/* The sequel's packed pictures (runtime/picture_unpack.h): a last run past the picture's end is cut short. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include "../runtime/picture_unpack.h"

int main(void)
{
    /* 4 by 1, PLNR, two bits a code, colors 0 17 50 9; codes: 1, then 0 2 (4 more of the same: one too many) */
    static const uint8_t frame[] = {4, 0, 1, 0, 0xFF, 'P', 'L', 'N', 'R', 2, 0, 17, 50, 9, 1 << 6 | 0 << 4 | 2 << 2};
    uint8_t out[8];
    int zeros = 0;
    memset(out, 99, sizeof out);
    assert(unpack_codes(frame, frame + sizeof frame, 4, 1, out, &zeros) == sizeof frame);
    assert(out[0] == 17 && out[3] == 17 && out[4] == 99);           /* (and nothing written past it) */
    assert(!unpack_codes(frame, frame + sizeof frame - 1, 4, 1, out, &zeros));      /* (codes missing: still refused) */
    return 0;
}
