/* The frames-a-second display's numbers (runtime/frame_rate.h): the last second's, both kinds apart. */
#include <assert.h>
#include <stdlib.h>
#include "../runtime/frame_rate.h"

int main(void)
{
    FrameRate r = {0};
    double now = 100;
    unsigned shown = 5000, game = 900;
    assert(!*frame_rate(&r, now, shown, game));                /* nothing to say yet */
    for (int i = 1; i <= 240; i++) {                           /* two seconds at 120, the game at 40 */
        now += 1 / 120.0; shown++; game += i % 3 == 0;
        const char *said = frame_rate(&r, now, shown, game);
        assert(i > 20 || !*said);
        if (i >= 60) assert(!strcmp(said, "FPS 120  Game 40"));
    }
    for (int i = 0; i < 75; i++) { now += 1 / 60.0; shown++; frame_rate(&r, now, shown, game); }
    assert(!strcmp(r.text, "FPS 60  Game 0"));                 /* a slower second, and the old one is forgotten */
    assert(!*frame_rate(&r, now + 60, shown, game));           /* the program stood still: begun again */
    puts("frame rate tests passed");
    return 0;
}
