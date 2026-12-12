/* The game's data where the runtime reads it: below the video memory and in upper memory, where
 * the game's big blocks are since #172 (0.2.3's wide inventory, its window at EEEA:0004). */
#include "../runtime/guest_data.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    assert(guest_data(0x1000, 0xf2));
    assert(guest_data(0xA0000 - 0xf2, 0xf2));
    assert(!guest_data(0xA0000 - 0xf1, 0xf2));          /* into the video memory */
    assert(!guest_data(0xA0000, 1) && !guest_data(0xB8000, 2));
    assert(guest_data(0xEEEA0 + 4, 0xf2));               /* Shattered Lands' inventory window, 0.2.3 */
    assert(guest_data(0xE5F60 + 4, 0xf2));               /* the sequel's */
    assert(guest_data(0xD1F50, 0x47 * 4));               /* the first big block */
    assert(!guest_data(0xFFFF0, 0x20));                  /* past 1 MB */
    puts("guest data tests passed");
    return 0;
}
