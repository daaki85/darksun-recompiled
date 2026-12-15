/* host.c's clock (host_us), which the sound output, the DOS time and the game's timers run on: SDL's counter divided
 * by its rate. With a nanosecond counter (Linux's) the ticks times a million came round past 2^64 after 18,446
 * seconds (5 hours 7 minutes), and the clock went back to 0 in the middle of a play. The counter is the test's own;
 * the rate is SDL's. Shared by both games. */
#include "runtime.h"
#include <SDL.h>
#include <assert.h>
#include <inttypes.h>

static Uint64 ticks;
Uint64 SDLCALL SDL_GetPerformanceCounter(void) { return ticks; }

int main(void)
{
    Uint64 hz = SDL_GetPerformanceFrequency();
    assert(host_us() == 0);
    for (uint64_t s = 1; s < 200000; s = s * 3 + 1) {    /* (past 5 hours, and on to more than two days) */
        ticks = s * hz;
        uint64_t a = host_us();
        ticks += hz + hz / 2;                            /* (a second and a half on) */
        uint64_t b = host_us();
        if (a != s * 1000000ull || b != a + 1500000ull) {
            fprintf(stderr, "the clock at %" PRIu64 " s: %" PRIu64 " us, and 1.5 s on %" PRIu64 " us (%" PRIu64 " ticks a second)\n", s, a, b, (uint64_t)hz);
            return 1;
        }
    }
    puts("host clock tests passed");
    return 0;
}
