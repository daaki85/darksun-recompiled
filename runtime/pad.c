/* A game controller played as the mouse and the keys.
 *
 * The games know a mouse and a keyboard and nothing else, so nothing of a controller reaches them: each move is
 * put into SDL's own queue as the event a hand's would be, and every window (the game, the mod's pages, the
 * picker, the questions) takes it by the rules it has already. The left stick moves the system's pointer itself
 * (SDL_WarpMouseInWindow), so a hand on the mouse and a thumb on the stick carry on from each other. */
#include <math.h>
#include <stdio.h>
#include "pad.h"

int g_pad_off, g_pad_speed = 100, g_pad_swap;
int (*g_pad_ally_mouse)(void);

enum { PADS = 4, NBUTTONS = SDL_CONTROLLER_BUTTON_MAX };
#define FULL 32767.0f
#define DEAD 0.18f                /* a stick's rest is never quite its middle */
#define SCROLL_AT 0.45f           /* the right stick pushed this far scrolls */
#define TRIGGER_AT 0.35f
#define WIDTHS_A_SECOND 0.75f     /* the pointer's way with the stick right out, in picture widths */
#define SETTLE_MS 45              /* a D-pad's diagonal is two buttons, never pressed at one instant */
#define STEP_MS 220               /* held: a step this often (host.c drops a held key's own repeats) */
#define NUDGE 0.004f              /* one D-pad press off the map, in picture widths */

/* What holds a key or a mouse button down: how many of the controller's buttons, and the keyboard or the mouse
 * itself. The marks tell the events pad.c makes from a hand's. */
typedef struct { Uint8 pad, hand; } Hold;
typedef struct { Hold key[SDL_NUM_SCANCODES], button[8]; } Holds;
enum { OURS = 0x64615021 };

/* What a button sends while it is down. */
typedef struct {
    enum { NOTHING, KEY, CLICK, WHEEL } kind;
    int code;                     /* KEY: a scancode; CLICK: SDL's button; WHEEL: +1 or -1 */
    int shift;
} Send;

static struct {
    int tried;                                /* the controllers were asked for */
    int playing;                              /* the tests' script has steps left (play) */
    SDL_GameController *pad[PADS];
    float axis_of[PADS][SDL_CONTROLLER_AXIS_MAX]; /* each controller's own sticks */
    Uint8 down_on[NBUTTONS];                  /* the controllers a button is held on, a bit each */
    float axis[SDL_CONTROLLER_AXIS_MAX];      /* of them all, the stick pushed furthest */
    Uint8 down[NBUTTONS];                     /* held on any */
    Send sent[NBUTTONS];                      /* what each held button sent: its release ends that, whatever it means by now */
    Uint8 in_game[NBUTTONS];                  /* sent to the game, not to a page over it */
    Send owed[NBUTTONS];                      /* let go over a page: the game's release, for when it reads its keys again */
    int alt;                                  /* the left trigger holds Alt */
    Uint64 last;                              /* the last look at the sticks */
    float x, y; int at_x, at_y;               /* the pointer, and the whole pixel it is on */
    SDL_Window *win;                          /* the window they are counted in */
    SDL_Point ours[16]; int nours;            /* where the stick put it lately: those moves come back as events */
    int pointing;                             /* the stick moved the pointer since the D-pad was last used */
    int scrolling, back_x, back_y;
    int walk; Uint64 walk_due; int walk_sent; /* the D-pad's way, and its next step */
    int pressed;                              /* the D-pad's buttons pressed since dpad_steps looked, let go again or not */
    int unsent;                               /* those of a way that waits for its second button, no step made yet */
    Uint8 taps[16]; int ntaps;                /* the D-pad let go with a step still to make: the buttons of each such tap */
    Holds holds[2];                           /* as the game has them, and as the page over it does */
    int over;                                 /* a page was the last to read */
    int queued;                               /* events of ours went into SDL's queue since it was last read to its end */
    int leader_want; Uint64 leader_at;
    Uint64 turn_due;                          /* the right stick's next turn of a page's list */
    int used;                                 /* a controller's button or stick was used in this run */
    int mouse;                                /* the mouse's signs while none was */
    Uint64 tip_until;                         /* the tip is up till then */
} P;

#define MOUSE_SIGNS 25            /* a click is all of them, a move one: a desk's nudge is no hand */
#define TIP_MS 15000

static void queue(SDL_Event *e) { SDL_PushEvent(e); P.queued = 1; }
static float axis(int a) { return P.axis[a]; }
static int trigger(int a) { return axis(a) >= TRIGGER_AT; }

/* The log's account of the controls, for a player's report: each button with each thing it sent, once; of the keyboard
 * only the keys a handheld's own mouse-and-keys mode sends, never what is typed. */
static void tell_sent(int b, Send s, const PadLook *look)
{
    static struct { Send s; Uint8 place; } told[NBUTTONS][8];
    static Uint8 n[NBUTTONS];
    for (int i = 0; i < n[b]; i++)
        if (told[b][i].s.kind == s.kind && told[b][i].s.code == s.code && told[b][i].place == look->place) return;
    if (n[b] == SDL_arraysize(told[b])) return;
    told[b][n[b]].s = s;
    told[b][n[b]++].place = (Uint8)look->place;
    char what[48] = "nothing";
    if (s.kind == KEY) snprintf(what, sizeof what, "%s%s", s.shift ? "Shift+" : "", SDL_GetScancodeName((SDL_Scancode)s.code));
    else if (s.kind == CLICK) snprintf(what, sizeof what, "%s click", s.code == SDL_BUTTON_LEFT ? "left" : "right");
    else if (s.kind == WHEEL) snprintf(what, sizeof what, "wheel %s", s.code > 0 ? "up" : "down");
    else if (b >= SDL_CONTROLLER_BUTTON_DPAD_UP && b <= SDL_CONTROLLER_BUTTON_DPAD_RIGHT) snprintf(what, sizeof what, "a step");
    fprintf(stderr, "[pad] %s -> %s (%s)\n", SDL_GameControllerGetStringForButton((SDL_GameControllerButton)b), what,
            look->place != PAD_GAME ? "a window" : look->fight ? "a fight" : look->map ? "the map" : "the game");
}

static void tell_axis(int a)
{
    static Uint8 told[SDL_CONTROLLER_AXIS_MAX];
    if (!told[a]++) fprintf(stderr, "[pad] %s used\n", SDL_GameControllerGetStringForAxis((SDL_GameControllerAxis)a));
}

static void tell_hand(const SDL_Event *e)
{
    static const SDL_Scancode keys[] = { SDL_SCANCODE_RETURN, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_TAB, SDL_SCANCODE_UP, SDL_SCANCODE_DOWN,
        SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_PAGEUP, SDL_SCANCODE_PAGEDOWN };
    static Uint8 told[SDL_arraysize(keys)], clicks[8], moved;
    if (e->type == SDL_KEYDOWN && e->key.keysym.unused != OURS) {
        for (unsigned i = 0; i < SDL_arraysize(keys); i++)
            if (keys[i] == e->key.keysym.scancode && !told[i]++) fprintf(stderr, "[pad] a keyboard's %s\n", SDL_GetScancodeName(keys[i]));
    } else if (e->type == SDL_MOUSEBUTTONDOWN && e->button.which != OURS && e->button.button < 8) {
        int touch = e->button.which == SDL_TOUCH_MOUSEID;
        if (!touch) P.mouse += MOUSE_SIGNS;
        if (!(clicks[e->button.button] & (1 << touch))) {
            clicks[e->button.button] |= 1 << touch;
            fprintf(stderr, "[pad] %s button %d\n", touch ? "the touch screen's" : "a mouse's", e->button.button);
        }
    } else if (e->type == SDL_MOUSEMOTION && e->motion.which != SDL_TOUCH_MOUSEID && (e->motion.xrel || e->motion.yrel) && !P.used) {
        P.mouse++;
        if (P.mouse >= MOUSE_SIGNS && !moved++) fprintf(stderr, "[pad] a mouse moves\n");
    }
}

int pad_tip(void)
{
    static int asked;
    Uint64 now = SDL_GetTicks64();
    int there = 0;
    for (int i = 0; i < PADS; i++) there |= P.pad[i] != NULL;
    if (P.used || !g_pad_ally_mouse || g_pad_off || !there) return 0;
    if (!asked && P.mouse >= MOUSE_SIGNS) {
        asked = 1;
        if (!g_pad_ally_mouse()) return 0;
        P.tip_until = now + TIP_MS;
        fprintf(stderr, "[pad] the controller sends nothing and its buttons are a mouse: the tip about Control Mode\n");
    }
    return now < P.tip_until;
}

static void push_key(SDL_Window *win, SDL_Scancode s, int down, int shift)
{
    SDL_Event e;
    SDL_zero(e);
    e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.timestamp = SDL_GetTicks();
    e.key.windowID = SDL_GetWindowID(win);
    e.key.state = down ? SDL_PRESSED : SDL_RELEASED;
    e.key.keysym.scancode = s;
    e.key.keysym.sym = SDL_GetKeyFromScancode(s);
    e.key.keysym.mod = shift ? KMOD_LSHIFT : KMOD_NONE;
    e.key.keysym.unused = OURS;
    queue(&e);
}

static void push_motion(SDL_Window *win)
{
    SDL_Event e;
    SDL_zero(e);
    e.type = SDL_MOUSEMOTION;
    e.motion.timestamp = SDL_GetTicks();
    e.motion.windowID = SDL_GetWindowID(win);
    e.motion.x = P.at_x; e.motion.y = P.at_y;
    queue(&e);
}

static void send(SDL_Window *win, Send s, int down)
{
    if (s.kind == KEY) {
        if (s.shift && down) push_key(win, SDL_SCANCODE_LSHIFT, 1, 1);
        push_key(win, (SDL_Scancode)s.code, down, s.shift);
        if (s.shift && !down) push_key(win, SDL_SCANCODE_LSHIFT, 0, 0);
    } else if (s.kind == CLICK) {
        /* (the move first: the 4:3 picture's clicks land where the last move did) */
        if (down) push_motion(win);
        SDL_Event e;
        SDL_zero(e);
        e.type = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
        e.button.timestamp = SDL_GetTicks();
        e.button.windowID = SDL_GetWindowID(win);
        e.button.button = (Uint8)s.code;
        e.button.state = down ? SDL_PRESSED : SDL_RELEASED;
        e.button.clicks = 1;
        e.button.which = OURS;
        e.button.x = P.at_x; e.button.y = P.at_y;
        queue(&e);
    } else if (s.kind == WHEEL && down) {
        SDL_Event e;
        SDL_zero(e);
        e.type = SDL_MOUSEWHEEL;
        e.wheel.timestamp = SDL_GetTicks();
        e.wheel.windowID = SDL_GetWindowID(win);
        e.wheel.y = s.code;
        e.wheel.direction = SDL_MOUSEWHEEL_NORMAL;
        queue(&e);
    }
}

#define K(name) (Send){ KEY, SDL_SCANCODE_##name, 0 }
#define SHIFT_K(name) (Send){ KEY, SDL_SCANCODE_##name, 1 }

/* The next leader after (or before) the one there is. One who can't lead leaves the word as it was: pressed again
 * soon, the count goes on from the one just asked for, past him. */
static Send next_leader(const PadLook *look, int way)
{
    Uint64 now = SDL_GetTicks64();
    int from = P.leader_at && now - P.leader_at < 1500 ? P.leader_want : look->leader;
    P.leader_want = ((from + way) % 4 + 4) % 4;
    P.leader_at = now;
    return (Send){ KEY, SDL_SCANCODE_1 + P.leader_want, 0 };
}

/* The keys are the games' own (the mod's HOW-THE-GAME-WORKS.md, "The game's keys") and the mod's. */
static Send meaning(int b, const PadLook *look)
{
    int more = trigger(SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
    if (g_pad_swap && b <= SDL_CONTROLLER_BUTTON_B) b = SDL_CONTROLLER_BUTTON_B - b;
    if (look->place == PAD_MENU) switch (b) {
    case SDL_CONTROLLER_BUTTON_A: return P.pointing ? (Send){ CLICK, SDL_BUTTON_LEFT, 0 } : K(RETURN);
    case SDL_CONTROLLER_BUTTON_B: return K(ESCAPE);
    case SDL_CONTROLLER_BUTTON_START: return K(RETURN);
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return K(UP);
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return K(DOWN);
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return K(LEFT);
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return K(RIGHT);
    default: return (Send){ NOTHING, 0, 0 };
    }
    if (more) switch (b) {
    case SDL_CONTROLLER_BUTTON_A: return K(Y);                              /* yes and no: a click answers neither */
    case SDL_CONTROLLER_BUTTON_B: return K(N);
    case SDL_CONTROLLER_BUTTON_X: return look->fight ? K(G) : K(T);         /* guard; take all */
    case SDL_CONTROLLER_BUTTON_Y: return look->fight ? K(W) : K(S);         /* wait; sell plain gear */
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return look->fight ? K(F10) : look->mod ? K(F5) : K(F1);   /* the move back; save */
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return look->fight ? K(Q) : K(F2);                        /* end the turn; load */
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return K(U);                        /* spells and psionics (the mod's C is the calendar) */
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return look->mod ? K(J) : K(C);  /* the Journal; the spells again */
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return look->mod ? K(L) : K(E);   /* the log; effects */
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return K(V);
    case SDL_CONTROLLER_BUTTON_LEFTSTICK: return K(F12);                    /* the frames a second (host.c) */
    case SDL_CONTROLLER_BUTTON_START: return K(RETURN);
    case SDL_CONTROLLER_BUTTON_BACK: return K(SPACE);                       /* computer control off */
    default: break;
    }
    switch (b) {
    case SDL_CONTROLLER_BUTTON_A: return (Send){ CLICK, SDL_BUTTON_LEFT, 0 };
    case SDL_CONTROLLER_BUTTON_X: return (Send){ CLICK, SDL_BUTTON_RIGHT, 0 };
    case SDL_CONTROLLER_BUTTON_B: return K(ESCAPE);
    case SDL_CONTROLLER_BUTTON_Y: return look->fight && look->mod ? K(RETURN) : K(I);
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
        return !look->fight ? next_leader(look, -1) : look->mod ? SHIFT_K(TAB) : K(P);
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
        return !look->fight ? next_leader(look, 1) : look->mod ? K(TAB) : K(N);
    case SDL_CONTROLLER_BUTTON_LEFTSTICK: return (Send){ WHEEL, -1, 0 };
    case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return (Send){ WHEEL, 1, 0 };
    case SDL_CONTROLLER_BUTTON_START: return look->mod ? K(ESCAPE) : K(TAB);
    case SDL_CONTROLLER_BUTTON_BACK: return look->mod ? K(M) : K(O);
    default: return (Send){ NOTHING, 0, 0 };
    }
}

#define DPAD(b) (1 << ((b) - SDL_CONTROLLER_BUTTON_DPAD_UP))
static int is_dpad(int b) { return b >= SDL_CONTROLLER_BUTTON_DPAD_UP && b <= SDL_CONTROLLER_BUTTON_DPAD_RIGHT; }

/* Where the pointer may go, never empty. */
static SDL_Rect room(SDL_Window *win, const PadLook *look)
{
    SDL_Rect r = look->area;
    if (r.w < 1 || r.h < 1) { r.x = r.y = 0; SDL_GetWindowSize(win, &r.w, &r.h); }
    return r;
}

static void put(SDL_Window *win, float x, float y)
{
    P.x = x; P.y = y;
    int ix = (int)x, iy = (int)y;
    if (ix == P.at_x && iy == P.at_y) return;
    P.at_x = ix; P.at_y = iy;
    P.ours[P.nours++ % SDL_arraysize(P.ours)] = (SDL_Point){ ix, iy };
    SDL_WarpMouseInWindow(win, ix, iy);
}

/* A move of the pointer that was not the stick's: a hand on the mouse has it, and the stick goes on from there.
 * (The system's pointer read back just after a move is still where it was, so the moves are told by their events.) */
static void hand_moved(void)
{
    int x, y;
    SDL_GetMouseState(&x, &y);               /* (window pixels: the event's own are the picture's in the picker) */
    for (unsigned i = 0; i < SDL_arraysize(P.ours); i++) if (P.ours[i].x == x && P.ours[i].y == y) return;
    P.x = (float)x; P.y = (float)y; P.at_x = x; P.at_y = y;
}

/* Another window than last time: the pointer as it is over this one. Then into the picture, if it was off it. */
static void take_pointer(SDL_Window *win, SDL_Rect r)
{
    if (P.win != win) {
        P.win = win;
        for (unsigned i = 0; i < SDL_arraysize(P.ours); i++) P.ours[i].x = -1;
        SDL_GetMouseState(&P.at_x, &P.at_y);
        P.x = (float)P.at_x; P.y = (float)P.at_y;
    }
    float cx = SDL_clamp(P.x, r.x, r.x + r.w - 1), cy = SDL_clamp(P.y, r.y, r.y + r.h - 1);
    if (cx != P.x || cy != P.y) put(win, cx, cy);
}

/* What button B sent ends. A key the game was given ends in the game: a page over it would keep the release for
 * itself, and the game would have the key held for good (#384). */
static void end(SDL_Window *win, const PadLook *look, int b)
{
    if (P.sent[b].kind == KEY && P.in_game[b] && look->place != PAD_GAME) P.owed[b] = P.sent[b];
    else send(win, P.sent[b], 0);
    P.sent[b].kind = NOTHING;
}

static int way_of(int buttons);

/* The D-pad's buttons held to walk or to nudge the pointer (those held with the right trigger sent a key). */
static int walking(void)
{
    int held = 0;
    for (int b = SDL_CONTROLLER_BUTTON_DPAD_UP; b <= SDL_CONTROLLER_BUTTON_DPAD_RIGHT; b++)
        if (P.down[b] && P.sent[b].kind == NOTHING) held |= DPAD(b);
    return held;
}

static void no_steps(void) { P.walk = P.pressed = P.unsent = P.ntaps = 0; }

/* The D-pad's last button let go: a step still to make is a tap of its own, whatever is pressed before the next
 * look at it, and the next press starts anew. */
static void tapped(void)
{
    int buttons = P.pressed | P.unsent;
    if (!way_of(buttons)) buttons = P.pressed;
    if (way_of(buttons) && P.ntaps < (int)SDL_arraysize(P.taps)) P.taps[P.ntaps++] = (Uint8)buttons;
    P.walk = P.pressed = P.unsent = 0;
}

static void button(SDL_Window *win, const PadLook *look, int b, int down)
{
    if (b < 0 || b >= NBUTTONS || P.down[b] == down) return;
    P.down[b] = (Uint8)down;
    if (!down) {
        int walked = is_dpad(b) && P.sent[b].kind == NOTHING;
        end(win, look, b);
        if (walked && !walking()) tapped();
        return;
    }
    if (is_dpad(b)) {
        P.pointing = 0;
        if (look->place == PAD_GAME && !trigger(SDL_CONTROLLER_AXIS_TRIGGERRIGHT)) { P.pressed |= DPAD(b); tell_sent(b, (Send){ NOTHING, 0, 0 }, look); return; }   /* (dpad_steps) */
    } else if (P.scrolling) return;                  /* (the pointer is at the edge, not where the player left it) */
    P.sent[b] = meaning(b, look);
    P.in_game[b] = look->place == PAD_GAME;
    tell_sent(b, P.sent[b], look);
    if (P.sent[b].kind == CLICK) take_pointer(win, room(win, look));
    send(win, P.sent[b], 1);
}

/* Every button and stick let go: the window lost the keyboard. */
static void let_go(SDL_Window *win, const PadLook *look)
{
    for (int b = 0; b < NBUTTONS; b++) if (P.down[b]) { P.down[b] = 0; end(win, look, b); }
    SDL_zeroa(P.axis);
    SDL_zeroa(P.axis_of);
    SDL_zeroa(P.down_on);
    no_steps();                              /* (Alt: tick, with the trigger back) */
}

/* The way some of the D-pad's buttons point, 1 to 9 as the rows of a number pad from the top; 0 none. */
static int way_of(int buttons)
{
#define ON(name) (!!(buttons & DPAD(SDL_CONTROLLER_BUTTON_DPAD_##name)))
    int dx = ON(RIGHT) - ON(LEFT), dy = ON(DOWN) - ON(UP);
#undef ON
    return dx || dy ? 1 + (dy + 1) * 3 + (dx + 1) : 0;
}

/* One step of the D-pad's, and when the next is due: on the map the game's own key; off it, and in a fight, where
 * the games' arrow keys do nothing, the pointer a little that way. */
static void step(SDL_Window *win, const PadLook *look, SDL_Rect r, int way, Uint64 now)
{
    static const SDL_Scancode keys[3][3] = {
        { SDL_SCANCODE_HOME, SDL_SCANCODE_UP, SDL_SCANCODE_PAGEUP },
        { SDL_SCANCODE_LEFT, SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_RIGHT },
        { SDL_SCANCODE_END, SDL_SCANCODE_DOWN, SDL_SCANCODE_PAGEDOWN },
    };
    int dx = (way - 1) % 3 - 1, dy = (way - 1) / 3 - 1;
    if (look->map && !look->fight) {
        SDL_Scancode s = keys[dy + 1][dx + 1];
        push_key(win, s, 1, 0);
        push_key(win, s, 0, 0);
        P.walk_due = now + STEP_MS;
    } else {
        float d = SDL_max(1.0f, r.w * NUDGE);
        take_pointer(win, r);
        put(win, SDL_clamp(P.x + dx * d, r.x, r.x + r.w - 1), SDL_clamp(P.y + dy * d, r.y, r.y + r.h - 1));
        P.walk_due = now + 40;
    }
}

/* The D-pad in the game: a step the way it points, the diagonals too, and another every STEP_MS while it is held. */
static void dpad_steps(SDL_Window *win, const PadLook *look, SDL_Rect r, Uint64 now)
{
    if (look->place != PAD_GAME) return;
    for (int i = 0; i < P.ntaps; i++) step(win, look, r, way_of(P.taps[i]), now);
    P.ntaps = 0;
    int held = walking(), pressed = P.pressed, way = way_of(held), was = P.walk, was_sent = P.walk_sent;
    P.pressed = 0;
    P.walk = way;
    if (pressed & ~held) {                       /* one pressed and let go beside another that is held (#381) */
        way = way_of(held | pressed | P.unsent);
        if (!way) way = way_of(held | pressed);
        P.unsent = 0;
        if (!way) return;
    } else if (way != was && pressed) {          /* a new way: a moment first, for a diagonal's second button */
        P.walk_sent = 0;
        P.unsent = held;
        P.walk_due = now + SETTLE_MS;
        return;
    } else if (way != was) {                     /* one of two let go: a diagonal too short for its step makes it now,
                                                  * and its end is no step of its own (#380) */
        P.walk_sent = 1;
        P.unsent = 0;
        P.walk_due = now + STEP_MS;
        if (was_sent || !was) return;
        way = was;
    } else if (!way || (now < P.walk_due && !(pressed && was_sent))) return;
    P.walk_sent = 1;
    P.unsent = 0;
    step(win, look, r, way, now);
}

/* The right stick: in the game the pointer is held at the picture's edge that way, which scrolls the map in every
 * view (the games' own rule), and put back after; in a page or a list it is the wheel. */
static void scroll(SDL_Window *win, const PadLook *look, SDL_Rect r, Uint64 now)
{
    float x = axis(SDL_CONTROLLER_AXIS_RIGHTX), y = axis(SDL_CONTROLLER_AXIS_RIGHTY);
    int dx = x > SCROLL_AT ? 1 : x < -SCROLL_AT ? -1 : 0, dy = y > SCROLL_AT ? 1 : y < -SCROLL_AT ? -1 : 0;
    if (look->place != PAD_GAME || !look->map) {
        if (P.scrolling) { P.scrolling = 0; put(win, (float)P.back_x, (float)P.back_y); }
        if (dy && look->place != PAD_GAME && now >= P.turn_due) { send(win, (Send){ WHEEL, -dy, 0 }, 1); P.turn_due = now + 160; }
        return;
    }
    if (dx || dy) {
        if (!P.scrolling) { take_pointer(win, r); P.back_x = P.at_x; P.back_y = P.at_y; P.scrolling = 1; }
        put(win, (float)(dx < 0 ? r.x : dx ? r.x + r.w - 1 : r.x + r.w / 2),
                 (float)(dy < 0 ? r.y : dy ? r.y + r.h - 1 : r.y + r.h / 2));
    } else if (P.scrolling) {
        P.scrolling = 0;
        put(win, (float)P.back_x, (float)P.back_y);
    }
}

/* Anything that goes on by itself while it is held. */
static int busy(void)
{
    for (int a = 0; a < 4; a++) if (fabsf(axis(a)) > DEAD) return 1;
    return P.walk || P.scrolling || P.playing;
}

static void play(void);
static void tick(SDL_Window *win, const PadLook *look)
{
    play();
    if (look->place == PAD_GAME) P.over = 0;
    if (look->place != PAD_GAME) no_steps();     /* (no way of the map's is left over for after a page) */
    Uint64 now = SDL_GetTicks64();
    if (!win || now - P.last < 8) return;
    float seconds = SDL_min(now - P.last, 50) / 1000.0f;
    P.last = now;
    if (look->place == PAD_GAME) {               /* (the game's keys, Alt's release too, only where the game reads them) */
        for (int b = 0; b < NBUTTONS; b++) if (P.owed[b].kind != NOTHING) { send(win, P.owed[b], 0); P.owed[b].kind = NOTHING; }
        int alt = trigger(SDL_CONTROLLER_AXIS_TRIGGERLEFT);
        if (alt != P.alt) { push_key(win, SDL_SCANCODE_LALT, alt, 0); P.alt = alt; }
    }
    if (!busy() && !P.pressed && !P.ntaps && !P.down[SDL_CONTROLLER_BUTTON_DPAD_UP] && !P.down[SDL_CONTROLLER_BUTTON_DPAD_DOWN] &&
        !P.down[SDL_CONTROLLER_BUTTON_DPAD_LEFT] && !P.down[SDL_CONTROLLER_BUTTON_DPAD_RIGHT]) return;
    SDL_Rect r = room(win, look);
    scroll(win, look, r, now);
    dpad_steps(win, look, r, now);
    if (P.scrolling) return;
    /* the dead middle is a circle, and the speed grows from its rim as the square: a light push is a slow pointer */
    float x = axis(SDL_CONTROLLER_AXIS_LEFTX), y = axis(SDL_CONTROLLER_AXIS_LEFTY), far = sqrtf(x * x + y * y);
    if (far <= DEAD) return;
    float push = SDL_min(1.0f, (far - DEAD) / (1.0f - DEAD));
    float step = push * push * WIDTHS_A_SECOND * r.w * seconds * g_pad_speed / 100.0f / far;
    take_pointer(win, r);
    P.pointing = 1;
    put(win, SDL_clamp(P.x + x * step, r.x, r.x + r.w - 1), SDL_clamp(P.y + y * step, r.y, r.y + r.h - 1));
}

static void start(void)
{
    if (P.tried) return;
    P.tried = 1;
    if (g_pad_off) { fprintf(stderr, "[pad] controllers are switched off\n"); return; }
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER)) fprintf(stderr, "[pad] no controllers: %s\n", SDL_GetError());
}

static void plugged(int index)
{
    SDL_GameController *c = SDL_GameControllerOpen(index);
    if (!c) { fprintf(stderr, "[pad] a controller could not be opened: %s\n", SDL_GetError()); return; }
    for (int i = 0; i < PADS; i++) if (P.pad[i] == c) { SDL_GameControllerClose(c); return; }   /* (open already: one count too many) */
    for (int i = 0; i < PADS; i++) if (!P.pad[i]) {
        P.pad[i] = c;
        fprintf(stderr, "[pad] %s\n", SDL_GameControllerName(c));
        return;
    }
    SDL_GameControllerClose(c);
}

static int slot(SDL_JoystickID id)
{
    SDL_GameController *c = SDL_GameControllerFromInstanceID(id);
    for (int i = 0; i < PADS; i++) if (c && P.pad[i] == c) return i;
    return -1;
}

int pad_connected(void)
{
    for (int i = 0; i < PADS; i++) if (P.pad[i]) return 1;
    return 0;
}

/* One controller's button or stick: held on two, a button ends with the last (#385). */
static void button_on(SDL_Window *win, const PadLook *look, int i, int b, int down)
{
    if (b < 0 || b >= NBUTTONS) return;
    if (down) P.down_on[b] |= 1 << i; else P.down_on[b] &= ~(1 << i);
    button(win, look, b, P.down_on[b] != 0);
}

static void axis_on(int i, int a, float v)
{
    P.axis_of[i][a] = v;
    P.axis[a] = 0;
    for (int k = 0; k < PADS; k++) if (fabsf(P.axis_of[k][a]) > fabsf(P.axis[a])) P.axis[a] = P.axis_of[k][a];
}

static void unplugged(SDL_Window *win, const PadLook *look, SDL_JoystickID id)
{
    int i = slot(id);
    if (i < 0) return;
    for (int b = 0; b < NBUTTONS; b++) button_on(win, look, i, b, 0);
    for (int a = 0; a < SDL_CONTROLLER_AXIS_MAX; a++) axis_on(i, a, 0);
    SDL_GameControllerClose(P.pad[i]);
    P.pad[i] = NULL;
    fprintf(stderr, "[pad] a controller was taken away\n");
}

/* The one name for keys the games can't tell apart: both Alts are one, and the number pad's are the arrows'. */
static SDL_Scancode same_key(SDL_Scancode s)
{
    switch (s) {
    case SDL_SCANCODE_RALT: return SDL_SCANCODE_LALT;
    case SDL_SCANCODE_KP_ENTER: return SDL_SCANCODE_RETURN;
    case SDL_SCANCODE_KP_1: return SDL_SCANCODE_END;
    case SDL_SCANCODE_KP_2: return SDL_SCANCODE_DOWN;
    case SDL_SCANCODE_KP_3: return SDL_SCANCODE_PAGEDOWN;
    case SDL_SCANCODE_KP_4: return SDL_SCANCODE_LEFT;
    case SDL_SCANCODE_KP_6: return SDL_SCANCODE_RIGHT;
    case SDL_SCANCODE_KP_7: return SDL_SCANCODE_HOME;
    case SDL_SCANCODE_KP_8: return SDL_SCANCODE_UP;
    case SDL_SCANCODE_KP_9: return SDL_SCANCODE_PAGEUP;
    default: return s;
    }
}

/* 1: this press or release changes nothing for the one who reads it. A key or a mouse button held by the
 * controller and by a hand too, or by two of the controller's buttons, is pressed with the first and let go with
 * the last (#402, #403). The game and a page over it each have their own: what the game has down when a page opens
 * must not keep the page from having the key. */
static int held_still(const PadLook *look, const SDL_Event *e)
{
    int page = look->place != PAD_GAME, key = e->type == SDL_KEYDOWN || e->type == SDL_KEYUP;
    if (page && !P.over) SDL_zero(P.holds[1]);
    P.over = page;
    if (e->type == SDL_WINDOWEVENT && e->window.event == SDL_WINDOWEVENT_FOCUS_LOST)
        for (int i = 0; i < 2; i++) {            /* (a hand's release may go to another window: not waited for) */
            for (int k = 0; k < SDL_NUM_SCANCODES; k++) P.holds[i].key[k].hand = 0;
            for (int b = 0; b < 8; b++) P.holds[i].button[b].hand = 0;
        }
    if (!key && e->type != SDL_MOUSEBUTTONDOWN && e->type != SDL_MOUSEBUTTONUP) return 0;
    int down = e->type == SDL_KEYDOWN || e->type == SDL_MOUSEBUTTONDOWN;
    int ours = key ? e->key.keysym.unused == OURS : e->button.which == OURS;
    int which = key ? (int)same_key(e->key.keysym.scancode) : e->button.button;
    if (which < 0 || which >= (key ? SDL_NUM_SCANCODES : 8)) return 0;
    Hold *h = key ? &P.holds[page].key[which] : &P.holds[page].button[which];
    if (down) {
        int drop = ours ? h->pad || h->hand : h->pad;
        if (ours) h->pad++; else h->hand = 1;
        return drop;
    }
    if (ours) h->pad -= h->pad > 0; else h->hand = 0;
    if (page && !(ours && key)) {                /* (the controller's key-ups for the game wait for it: end) */
        Hold *game = key ? &P.holds[0].key[which] : &P.holds[0].button[which];
        if (ours) game->pad -= game->pad > 0; else game->hand = 0;
    }
    return h->pad || h->hand;
}

/* 1: a controller's own event, or one that changes nothing: dealt with. */
static int taken(SDL_Window *win, const PadLook *look, const SDL_Event *e)
{
    if (e->type == SDL_MOUSEMOTION && win && win == P.win) hand_moved();
    if (e->type == SDL_WINDOWEVENT && e->window.event == SDL_WINDOWEVENT_FOCUS_LOST) let_go(win, look);
    tell_hand(e);
    if (held_still(look, e)) return 1;
    if (e->type < SDL_JOYAXISMOTION || e->type >= SDL_FINGERDOWN) return 0;
    if (e->type == SDL_CONTROLLERDEVICEADDED) plugged(e->cdevice.which);
    else if (e->type == SDL_CONTROLLERDEVICEREMOVED) unplugged(win, look, e->cdevice.which);
    else if (e->type == SDL_CONTROLLERAXISMOTION && e->caxis.axis < SDL_CONTROLLER_AXIS_MAX) {
        int i = slot(e->caxis.which);
        float v = SDL_max(-1.0f, e->caxis.value / FULL);
        if (i >= 0) axis_on(i, e->caxis.axis, v);
        if (i >= 0 && fabsf(v) > SCROLL_AT) { P.used = 1; tell_axis(e->caxis.axis); }
    } else if (win && (e->type == SDL_CONTROLLERBUTTONDOWN || e->type == SDL_CONTROLLERBUTTONUP)) {
        int i = slot(e->cbutton.which);
        if (i >= 0) P.used = 1;
        if (i >= 0) button_on(win, look, i, e->cbutton.button, e->type == SDL_CONTROLLERBUTTONDOWN);
    }
    return 1;
}

int pad_poll(SDL_Window *win, const PadLook *look, SDL_Event *e)
{
    if (win) { start(); tick(win, look); }
    /* (SDL ends a round of polling before what was put into its queue meanwhile. The caller may read for another
     * window next, a page over the game, so ours are handed out first: #384) */
    for (;;) {
        while (SDL_PollEvent(e)) if (!taken(win, look, e)) return 1;
        if (!P.queued) return 0;
        P.queued = 0;
    }
}

int pad_wait(SDL_Window *win, const PadLook *look, SDL_Event *e, int ms)
{
    Uint64 until = SDL_GetTicks64() + ms;
    start();
    for (;;) {
        tick(win, look);
        Uint64 now = SDL_GetTicks64();
        int left = now < until ? (int)(until - now) : 0;
        if (SDL_WaitEventTimeout(e, busy() ? SDL_min(left, 10) : left)) {
            if (!taken(win, look, e)) return 1;
        } else if (now >= until || !busy()) return 0;
    }
}

/* ---- the tests' pretend controller ---- */
static SDL_Joystick *pretend(void)
{
    static SDL_Joystick *j;
    if (j || g_pad_off) return j;
    start();
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");     /* (a test's window may not have the keyboard) */
    int i = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, SDL_CONTROLLER_AXIS_MAX, SDL_CONTROLLER_BUTTON_MAX, 0);
    if (i >= 0) j = SDL_JoystickOpen(i);
    if (!j) { fprintf(stderr, "[pad] no pretend controller: %s\n", SDL_GetError()); return NULL; }
    plugged(i);
    for (int a = SDL_CONTROLLER_AXIS_TRIGGERLEFT; a <= SDL_CONTROLLER_AXIS_TRIGGERRIGHT; a++)
        SDL_JoystickSetVirtualAxis(j, a, SDL_JOYSTICK_AXIS_MIN);
    return j;
}

void pad_pretend_button(const char *name, int down)
{
    SDL_Joystick *j = pretend();
    SDL_GameControllerButton b = SDL_GameControllerGetButtonFromString(name);
    if (j && b != SDL_CONTROLLER_BUTTON_INVALID) SDL_JoystickSetVirtualButton(j, b, down ? SDL_PRESSED : SDL_RELEASED);
    else fprintf(stderr, "[pad] no button %s\n", name);
}

void pad_pretend_axis(const char *name, int percent)
{
    SDL_Joystick *j = pretend();
    SDL_GameControllerAxis a = SDL_GameControllerGetAxisFromString(name);
    if (!j || a == SDL_CONTROLLER_AXIS_INVALID) { fprintf(stderr, "[pad] no axis %s\n", name); return; }
    int v = SDL_clamp(percent, -100, 100) * 32767 / 100;
    if (a >= SDL_CONTROLLER_AXIS_TRIGGERLEFT) v = v * 2 - 32767;     /* (a trigger's rest is its axis's far end) */
    SDL_JoystickSetVirtualAxis(j, a, (Sint16)v);
}

/* DS_PAD_PLAY="SECONDS:STEP ...", from the first window's opening, read in every window (--input's steps are the
 * game's own loop's, and stand still under the picker and the mod's pages). A step: NAME[/HOLD_MS] a button,
 * NAME=PERCENT an axis put there and left, go=X,Y the left stick steering the pointer to a point of the window. */
static void play(void)
{
    static const char *next;
    static Uint64 begun;
    static struct { Uint64 at; char name[24]; } up[8];
    static int going, gx, gy;
    if (!begun) {
        const char *given = getenv("DS_PAD_PLAY");
        begun = SDL_GetTicks64() + 1;
        if (given && *given) { next = SDL_strdup(given); P.playing = 1; }
    }
    if (!P.playing) return;
    Uint64 now = SDL_GetTicks64();
    int held = 0;
    for (int k = 0; k < 8; k++) {
        if (up[k].at && now >= up[k].at) { pad_pretend_button(up[k].name, 0); up[k].at = 0; }
        held += up[k].at != 0;
    }
    while (next && *next) {
        double at;
        char step[40], name[24];
        int used, n = 120;
        if (sscanf(next, " %lf:%39s%n", &at, step, &used) != 2) { next = NULL; break; }
        if (now < begun + (Uint64)(at * 1000)) break;
        next += used;
        fprintf(stderr, "[pad] %.3f %s\n", now / 1000.0, step);
        if (sscanf(step, "go=%d,%d", &gx, &gy) == 2) going = 1;
        else if (sscanf(step, "%23[a-z]=%d", name, &n) == 2) pad_pretend_axis(name, n);
        else if (sscanf(step, "%23[a-z]/%d", name, &n) >= 1) {
            int k = 0;
            while (k < 7 && up[k].at) k++;
            pad_pretend_button(name, 1);
            up[k].at = now + n;
            SDL_strlcpy(up[k].name, name, sizeof up[k].name);
            held++;
        }
    }
    if (going) {
        int x, y;
        SDL_GetMouseState(&x, &y);
        float dx = gx - x, dy = gy - y, far = SDL_sqrtf(dx * dx + dy * dy);
        float push = far < 2 ? 0 : SDL_clamp(far / 4, 42, 100);
        going = push > 0;
        pad_pretend_axis("leftx", going ? (int)(push * dx / far) : 0);
        pad_pretend_axis("lefty", going ? (int)(push * dy / far) : 0);
    }
    P.playing = held || going || (next && *next);
}
