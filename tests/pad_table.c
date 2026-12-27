/* What runtime/pad.c sends for each button of a controller, a line each: where, whether the right trigger is held, the
 * button by SDL's name, and the key, click or wheel turn. Read by tests/unit/test_pad_words.py. */
#include "../runtime/pad.c"

int main(void)
{
    static const struct { const char *name; PadLook look; } at[] = {
        { "map", { .place = PAD_GAME, .mod = 1, .map = 1 } },
        { "fight", { .place = PAD_GAME, .mod = 1, .map = 1, .fight = 1 } },
        { "window", { .place = PAD_GAME, .mod = 1 } },
        { "page", { .place = PAD_MENU } } };
    for (unsigned i = 0; i < SDL_arraysize(at); i++) for (int rt = 0; rt < 2; rt++) for (int b = 0; b < NBUTTONS; b++) {
        P.axis[SDL_CONTROLLER_AXIS_TRIGGERRIGHT] = (float)rt;
        P.leader_at = 0;
        Send s = meaning(b, &at[i].look);
        printf("%s %d %s ", at[i].name, rt, SDL_GameControllerGetStringForButton((SDL_GameControllerButton)b));
        if (s.kind == KEY) printf("%s%s\n", s.shift ? "Shift+" : "", SDL_GetScancodeName((SDL_Scancode)s.code));
        else if (s.kind == CLICK) printf("click%d\n", s.code);
        else if (s.kind == WHEEL) printf("wheel%+d\n", s.code);
        else puts("-");
    }
    return 0;
}
