/* A pretend controller through SDL, the real runtime/pad.c, and what a window gets of it: the pointer's way, the
 * clicks and the keys, each let go as it was pressed. SDL's dummy driver, no game. */
#include <assert.h>
#include <string.h>
#include "../runtime/pad.c"

static SDL_Window *win;
static PadLook look;
static char got[4096];
static int px, py;

static void run(int ms)
{
    SDL_Event e;
    got[0] = 0;
    for (Uint64 end = SDL_GetTicks64() + ms; SDL_GetTicks64() < end; SDL_Delay(2)) while (pad_poll(win, &look, &e)) {
        char one[64] = "";
        assert(e.type < SDL_JOYAXISMOTION || e.type >= SDL_FINGERDOWN);           /* the controller's own events are kept back */
        if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP)
            snprintf(one, sizeof one, "%s%s%s ", e.type == SDL_KEYDOWN ? "+" : "-", e.key.keysym.mod & KMOD_SHIFT ? "^" : "",
                     SDL_GetScancodeName(e.key.keysym.scancode));
        if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) {
            snprintf(one, sizeof one, "%sclick%d ", e.type == SDL_MOUSEBUTTONDOWN ? "+" : "-", e.button.button);
            assert(e.button.x == px && e.button.y == py);                         /* where the last move left it */
        }
        if (e.type == SDL_MOUSEWHEEL) snprintf(one, sizeof one, "wheel%d ", e.wheel.y);
        if (e.type == SDL_MOUSEMOTION) { px = e.motion.x; py = e.motion.y; }
        strcat(got, one);
    }
}

/* A hand on the keyboard or the mouse. */
static void hand_key(SDL_Scancode k, int down)
{
    SDL_Event e = { .type = down ? SDL_KEYDOWN : SDL_KEYUP };
    e.key.keysym.scancode = k;
    SDL_PushEvent(&e);
}
static void hand_button(int b, int down)
{
    SDL_Event e = { .type = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP };
    e.button.button = (Uint8)b;
    e.button.x = px; e.button.y = py;
    SDL_PushEvent(&e);
}

/* A button's event as SDL queues it: several can wait for one look. */
static void raw(int b, int down)
{
    SDL_Event e = { .type = down ? SDL_CONTROLLERBUTTONDOWN : SDL_CONTROLLERBUTTONUP };
    e.cbutton.button = (Uint8)b;
    e.cbutton.state = (Uint8)down;
    e.cbutton.which = SDL_JoystickInstanceID(pretend());
    SDL_PushEvent(&e);
}

static void press(const char *name, const char *want)
{
    pad_pretend_button(name, 1); run(80);
    char first[2048]; strcpy(first, got);
    pad_pretend_button(name, 0); run(40);
    strcat(first, got);
    if (strcmp(first, want)) { fprintf(stderr, "%s: got \"%s\", not \"%s\"\n", name, first, want); assert(0); }
}

static int count(const char *what) { int n = 0; for (const char *p = got; (p = strstr(p, what)); p++) n++; return n; }

static int only_mouse(void) { return 1; }

int main(void)
{
    SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
    assert(!SDL_Init(SDL_INIT_VIDEO));
    win = SDL_CreateWindow("pad", 0, 0, 800, 600, SDL_WINDOW_SHOWN);
    look = (PadLook){ .place = PAD_GAME, .mod = 1, .map = 1, .area = { 5, 28, 790, 567 } };
    SDL_WarpMouseInWindow(win, 400, 300);
    pad_pretend_axis("leftx", 0);
    run(50);

    /* the Ally's Desktop mode: a mouse in use and a controller that sends nothing brings the tip; a finger on the
     * screen, a nudge and another computer do not, and the controller's first press ends it */
    SDL_Event finger = { .type = SDL_MOUSEBUTTONDOWN }, moves = { .type = SDL_MOUSEMOTION };
    finger.button.which = SDL_TOUCH_MOUSEID; finger.button.button = 1;
    SDL_PushEvent(&finger); finger.type = SDL_MOUSEBUTTONUP; SDL_PushEvent(&finger);
    moves.motion.xrel = 2;
    g_pad_ally_mouse = only_mouse;
    for (int i = 0; i < 5; i++) SDL_PushEvent(&moves);
    { SDL_Event t; while (pad_poll(win, &look, &t)) ; }
    assert(!pad_tip());
    for (int i = 0; i < MOUSE_SIGNS; i++) SDL_PushEvent(&moves);
    { SDL_Event t; while (pad_poll(win, &look, &t)) ; }
    g_pad_ally_mouse = NULL; assert(!pad_tip());
    g_pad_ally_mouse = only_mouse; assert(pad_tip() && pad_tip());
    raw(SDL_CONTROLLER_BUTTON_LEFTSTICK, 1); raw(SDL_CONTROLLER_BUTTON_LEFTSTICK, 0); run(30);
    assert(!pad_tip());
    SDL_WarpMouseInWindow(win, 400, 300); run(30);

    /* the stick: right, no further than the picture; a light push is slower; at rest the pointer stands */
    pad_pretend_axis("leftx", 100); run(300);
    int far = px - 400;
    assert(far > 60 && far < 400 && py == 300);
    pad_pretend_axis("leftx", 0); run(50);
    int at = px;
    run(150); assert(px == at);
    pad_pretend_axis("leftx", 45); run(300);
    assert(px > at && px - at < far / 3);
    pad_pretend_axis("leftx", 10); run(40);                    /* (inside the dead middle) */
    at = px; run(150); assert(px == at);
    pad_pretend_axis("leftx", 100); pad_pretend_axis("lefty", -100); run(1600);
    assert(px == 794 && py == 28);
    pad_pretend_axis("leftx", 0); pad_pretend_axis("lefty", 0); run(40);
    /* a hand on the mouse, and the stick carries on from there */
    SDL_WarpMouseInWindow(win, 200, 200); run(40);
    pad_pretend_axis("leftx", 40); run(60);
    assert(px >= 200 && px < 260 && py == 200);
    pad_pretend_axis("leftx", 0); run(40);

    press("a", "+click1 -click1 "); press("x", "+click3 -click3 "); press("b", "+Escape -Escape ");
    press("y", "+I -I "); press("back", "+M -M "); press("rightstick", "wheel1 ");
    look.leader = 3;
    press("rightshoulder", "+1 -1 ");                          /* past the last member: the first */
    press("rightshoulder", "+2 -2 ");                          /* the first can't lead (the word stayed 3): the one after */
    look.fight = 1;
    press("rightshoulder", "+Tab -Tab "); press("leftshoulder", "+^Left Shift +^Tab -^Tab -Left Shift "); press("y", "+Return -Return ");
    look.mod = 0;
    press("rightshoulder", "+N -N "); press("start", "+Tab -Tab "); press("y", "+I -I ");
    look.mod = 1; look.fight = 0;

    /* the right trigger's second meanings, and a button let go after it ends what it began */
    pad_pretend_axis("righttrigger", 100); run(40);
    press("a", "+Y -Y "); press("b", "+N -N "); press("x", "+T -T "); press("dpup", "+C -C ");
    press("leftstick", "+F12 -F12 "); press("rightstick", "wheel1 ");     /* (and no zoom out with it) */
    pad_pretend_button("y", 1); run(40); assert(!strcmp(got, "+S "));
    pad_pretend_axis("righttrigger", 0); run(40);
    pad_pretend_button("y", 0); run(40); assert(!strcmp(got, "-S "));
    pad_pretend_axis("lefttrigger", 100); run(40); assert(!strcmp(got, "+Left Alt "));
    pad_pretend_axis("lefttrigger", 0); run(40); assert(!strcmp(got, "-Left Alt "));

    /* the D-pad: a tap is one step, held it walks on, two make a diagonal */
    press("dpup", "+Up -Up ");
    pad_pretend_button("dpright", 1); run(20); pad_pretend_button("dpright", 0); run(80);
    assert(!strcmp(got, "+Right -Right "));
    pad_pretend_button("dpleft", 1); run(5); pad_pretend_button("dpdown", 1); run(700);
    assert(count("+End") >= 3 && count("+End") <= 4 && !strstr(got, "Left") && !strstr(got, "Down"));
    pad_pretend_button("dpleft", 0); pad_pretend_button("dpdown", 0); run(100);
    assert(!got[0]);
    /* a diagonal's two buttons are let go one after the other: one step, the diagonal's (#380) */
    for (int hold = 20; hold <= 100; hold += 80) {
        pad_pretend_button("dpleft", 1); pad_pretend_button("dpdown", 1); run(hold);
        char first[2048]; strcpy(first, got);
        pad_pretend_button("dpleft", 0); run(hold - 10); strcat(first, got);
        pad_pretend_button("dpdown", 0); run(100); strcat(first, got);
        if (strcmp(first, "+End -End ")) { fprintf(stderr, "a diagonal held %d ms: %s\n", hold, first); assert(0); }
    }
    /* one button of the two kept: the walk goes on that way */
    pad_pretend_button("dpleft", 1); pad_pretend_button("dpdown", 1); run(80);
    pad_pretend_button("dpleft", 0); run(300); assert(!strcmp(got, "+Down -Down "));
    pad_pretend_button("dpdown", 0); run(60);
    /* a tap pressed and let go while a slow picture was drawn (#381) */
    raw(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 1); raw(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 0);
    run(300); assert(!strcmp(got, "+Right -Right "));
    /* two such taps are two steps, each its own way; a third press goes on as a hold */
    raw(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 1); raw(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 0);
    raw(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 1); raw(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 0);
    run(300); assert(!strcmp(got, "+Right -Right +Right -Right "));
    raw(SDL_CONTROLLER_BUTTON_DPAD_LEFT, 1); raw(SDL_CONTROLLER_BUTTON_DPAD_LEFT, 0);
    raw(SDL_CONTROLLER_BUTTON_DPAD_DOWN, 1); raw(SDL_CONTROLLER_BUTTON_DPAD_DOWN, 0);
    raw(SDL_CONTROLLER_BUTTON_DPAD_UP, 1);
    run(150); assert(!strcmp(got, "+Left -Left +Down -Down +Up -Up "));
    raw(SDL_CONTROLLER_BUTTON_DPAD_UP, 0);
    run(300); assert(!got[0]);
    /* a quick diagonal looked at only after its first button, whatever is let go first */
    for (int late = 0; late < 2; late++) {
        const PadLook *l = &look;
        SDL_Rect all = look.area;
        Uint64 now = SDL_GetTicks64() + 1000;
        run(20);
        button(win, l, SDL_CONTROLLER_BUTTON_DPAD_UP, 1); dpad_steps(win, l, all, now);
        button(win, l, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 1);
        if (late) dpad_steps(win, l, all, now + 10);
        button(win, l, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 0); button(win, l, SDL_CONTROLLER_BUTTON_DPAD_UP, 0);
        dpad_steps(win, l, all, now + 20); dpad_steps(win, l, all, now + 100);
        run(20);
        if (strcmp(got, "+PageUp -PageUp ")) { fprintf(stderr, "a quick northeast tap: %s\n", got); assert(0); }
    }
    look.fight = 1; at = px;
    pad_pretend_button("dpright", 1); run(60); pad_pretend_button("dpright", 0); run(60);
    assert(!got[0] && px > at && px < at + 12);
    look.fight = 0;

    /* the right stick: the picture's edge while it is held, and back */
    int bx = px, by = py;
    pad_pretend_axis("rightx", 100); run(100); assert(px == 794 && !got[0]);
    pad_pretend_axis("rightx", 0); run(60); assert(px == bx && py == by);

    /* one of the program's own windows: A is the lit button's Return until the stick points at one */
    look = (PadLook){ .place = PAD_MENU };
    press("dpdown", "+Down -Down "); press("a", "+Return -Return ");
    pad_pretend_axis("leftx", 100); run(40); pad_pretend_axis("leftx", 0); run(40);
    press("a", "+click1 -click1 ");
    g_pad_swap = 1;
    press("a", "+Escape -Escape ");
    g_pad_swap = 0;

    /* a page over the game: what the game was given ends in the game, not on the page (#384) */
    PadLook page = look, game = look;
    game.place = PAD_GAME; game.mod = game.map = 1;
    look = game;
    pad_pretend_axis("lefttrigger", 100); pad_pretend_button("y", 1); run(60);
    assert(count("+Left Alt") == 1 && count("+I") == 1);
    look = page;
    run(40); assert(!got[0]);
    pad_pretend_axis("lefttrigger", 0); pad_pretend_button("y", 0); run(60); assert(!got[0]);
    look = game;
    run(40); assert(count("-Left Alt") == 1 && count("-I") == 1);

    /* let go in the game's last look before the page: the game has the release within that look */
    SDL_Event e;
    look.fight = 1;
    for (int lost = 0; lost < 2; lost++) {
        pad_pretend_button("leftshoulder", 1); run(60); assert(count("+^Tab") == 1);
        if (lost) { SDL_Event gone = { .type = SDL_WINDOWEVENT }; gone.window.event = SDL_WINDOWEVENT_FOCUS_LOST; SDL_PushEvent(&gone); }
        else raw(SDL_CONTROLLER_BUTTON_LEFTSHOULDER, 0);
        int ups = 0;
        while (pad_poll(win, &look, &e)) ups += e.type == SDL_KEYUP;
        assert(ups == 2);                                                         /* Tab and Shift */
        look = page;
        while (pad_wait(win, &look, &e, 40)) assert(e.type != SDL_KEYUP);
        look = game; look.fight = 1;
        pad_pretend_button("leftshoulder", 0); run(40); assert(!strstr(got, "+"));
    }
    look = game;
    /* a way still waiting for its step when a page opens is gone after it */
    pad_pretend_button("dpup", 1); run(15); assert(!got[0]);
    look = page; run(20); pad_pretend_button("dpup", 0); run(40);
    look = game; run(300); assert(!strstr(got, "+"));
    raw(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 1); raw(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 0);
    run(300); assert(!strcmp(got, "+Right -Right "));

    /* a key or a mouse button held by the controller and a hand: let go with the last of them, whoever began
     * (#402, #403), for each of the buttons */
    static const struct { const char *pad; int fight, rt; SDL_Scancode key; int click; const char *name; } both[] = {
        { "a", 0, 0, 0, 1, "click1" }, { "x", 0, 0, 0, 3, "click3" }, { "b", 0, 0, SDL_SCANCODE_ESCAPE, 0, "Escape" },
        { "y", 0, 0, SDL_SCANCODE_I, 0, "I" }, { "start", 0, 0, SDL_SCANCODE_ESCAPE, 0, "Escape" }, { "back", 0, 0, SDL_SCANCODE_M, 0, "M" },
        { "y", 1, 0, SDL_SCANCODE_RETURN, 0, "Return" }, { "rightshoulder", 1, 0, SDL_SCANCODE_TAB, 0, "Tab" },
        { "a", 0, 1, SDL_SCANCODE_Y, 0, "Y" }, { "b", 0, 1, SDL_SCANCODE_N, 0, "N" }, { "x", 0, 1, SDL_SCANCODE_T, 0, "T" },
        { "y", 0, 1, SDL_SCANCODE_S, 0, "S" }, { "x", 1, 1, SDL_SCANCODE_G, 0, "G" }, { "y", 1, 1, SDL_SCANCODE_W, 0, "W" },
        { "leftshoulder", 0, 1, SDL_SCANCODE_F5, 0, "F5" }, { "rightshoulder", 0, 1, SDL_SCANCODE_F2, 0, "F2" },
        { "leftshoulder", 1, 1, SDL_SCANCODE_F10, 0, "F10" }, { "rightshoulder", 1, 1, SDL_SCANCODE_Q, 0, "Q" },
        { "dpup", 0, 1, SDL_SCANCODE_C, 0, "C" }, { "dpright", 0, 1, SDL_SCANCODE_U, 0, "U" },
        { "dpdown", 0, 1, SDL_SCANCODE_L, 0, "L" }, { "dpleft", 0, 1, SDL_SCANCODE_V, 0, "V" },
        { "start", 0, 1, SDL_SCANCODE_RETURN, 0, "Return" }, { "back", 0, 1, SDL_SCANCODE_SPACE, 0, "Space" },
        { NULL, 0, 0, SDL_SCANCODE_LALT, 0, "Left Alt" },
    };
    for (unsigned i = 0; i < SDL_arraysize(both); i++) for (int order = 0; order < 4; order++) {
        look = game; look.fight = both[i].fight;
        pad_pretend_axis("righttrigger", both[i].rt * 100); run(30);
        char all[4096] = "", want[64];
        for (int n = 0; n < 4; n++) {
            int down = n < 2, pad = down ? (n ^ order) & 1 : (n ^ order >> 1) & 1;    /* who presses first, who lets go first */
            if (pad && both[i].pad) pad_pretend_button(both[i].pad, down);
            else if (pad) pad_pretend_axis("lefttrigger", down * 100);
            else if (both[i].click) hand_button(both[i].click, down);
            else hand_key(both[i].key, down);
            run(30); strcat(all, got);
            if (n == 2) strcat(all, "| ");
        }
        snprintf(want, sizeof want, "+%s | -%s ", both[i].name, both[i].name);
        if (strcmp(all, want)) { fprintf(stderr, "%s and a hand, order %d: %s\n", both[i].name, order, all); assert(0); }
    }
    pad_pretend_axis("righttrigger", 0); run(30);
    look = game;
    /* the keyboard's other Alt is the same to the games; two of the controller's buttons with one key are too */
    hand_key(SDL_SCANCODE_RALT, 1); pad_pretend_axis("lefttrigger", 100); run(30);
    pad_pretend_axis("lefttrigger", 0); run(30); assert(!got[0]);
    hand_key(SDL_SCANCODE_RALT, 0); run(30); assert(!strcmp(got, "-Right Alt "));
    pad_pretend_button("b", 1); run(30); pad_pretend_button("start", 1); run(30); assert(!got[0]);
    pad_pretend_button("b", 0); run(30); assert(!got[0]);
    /* held in the game as a page opens: the page still has its own Escape, and the game its release after */
    look = page; press("b", "+Escape -Escape ");
    pad_pretend_button("start", 0); run(30); assert(!got[0]);
    look = game; run(30); assert(!strcmp(got, "-Escape "));
    press("b", "+Escape -Escape ");
    /* a hand's release lost with the window: the controller's click is whole again */
    hand_button(1, 1); run(30);
    SDL_Event away = { .type = SDL_WINDOWEVENT }; away.window.event = SDL_WINDOWEVENT_FOCUS_LOST; SDL_PushEvent(&away); run(30);
    press("a", "+click1 -click1 ");

    /* a second controller taken away lets go of what is held on it alone (#385) */
    int second = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, SDL_CONTROLLER_AXIS_MAX, SDL_CONTROLLER_BUTTON_MAX, 0);
    SDL_Joystick *j2 = SDL_JoystickOpen(second);
    assert(j2);
    run(40);
    pad_pretend_button("a", 1);
    SDL_JoystickSetVirtualButton(j2, SDL_CONTROLLER_BUTTON_B, SDL_PRESSED);
    run(60); assert(count("+click1") == 1 && count("+Escape") == 1);
    SDL_JoystickDetachVirtual(second);
    run(60); assert(!strcmp(got, "-Escape "));
    pad_pretend_button("a", 0); run(40); assert(!strcmp(got, "-click1 "));
    SDL_JoystickClose(j2);
    look = page;

    /* the wait: nothing for as long as asked, a press at once, and the pointer moves while it waits */
    Uint64 t = SDL_GetTicks64();
    while (pad_wait(win, &look, &e, 100)) ;
    assert(SDL_GetTicks64() - t >= 90);
    pad_pretend_button("b", 1);
    assert(pad_wait(win, &look, &e, 1000) && e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE);
    /* the window left with a button down: it is let go */
    SDL_Event lost = { .type = SDL_WINDOWEVENT };
    lost.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
    SDL_PushEvent(&lost);
    run(40); assert(strstr(got, "-Escape"));
    puts("pad: a pretend controller's pointer, clicks, keys, walk and scroll");
    return 0;
}
