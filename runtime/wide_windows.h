#ifndef DS_WIDE_WINDOWS_H
#define DS_WIDE_WINDOWS_H
#include <stdint.h>
#include "wide_layout.h"

/* Any other stack of game windows: each at the interface's 5x in its own place
 * on the 1080-line canvas, over the darkened wide map. */
enum { WINDOW_SCALE = 5, WINDOW_LEFT = (1920-320*5)/2, WINDOW_TOP = (1080-200*5)/2,
       WINDOW_SHADOW = 8, WINDOW_NOTCH = 16, WINDOW_STACK = 8, WINDOW_UNDER_POINTER = 0x8000, WINDOW_HUD = 0x4000 };

typedef struct {
    PanelRect boxes[WINDOW_STACK];
    uint8_t bare[WINDOW_STACK];     /* a box with no drop shadow: no margin round it */
    uint8_t over_hud[WINDOW_STACK]; /* drawn over the game's HUD: what its edge leaves of the HUD is the map's */
    unsigned count;
} WindowStack;

/* The last colours each pixel of the map had, while the game's view stood where it is (window_steps with NULL
 * forgets them). A tree in the wind, a torch or a body at rest can take its next step in the very picture a window opens
 * in: against the last picture alone it was the window's, a bright scrap beside the frame. */
enum { WINDOW_STEPS = 6 };
typedef struct {
    uint8_t colour[WINDOW_STEPS][64000], count[64000];
} WindowSteps;
void window_steps(WindowSteps *steps, const uint8_t *live);

/* Mark the window pixels of a 320x200 picture. Starting at the outside of each
 * box (grown by the drop shadow), pixels that still show the map as it was
 * before the windows opened are cleared, so cut corners and spikes show the
 * wide map behind them. before[] holds the last map picture's indices;
 * where the pointer was, WINDOW_UNDER_POINTER with the map's index under it
 * (taken as the map in the shadow, in a box only if the picture shows that
 * index) or 0xFFFF when that is not known (the map either way); WINDOW_HUD with
 * its index on the game's HUD: kept in a box (the Ravager status box overlaps full-screen
 * windows) that isn't over_hud, cleared where it is unchanged in the shadow's margin (a strip of the fight's
 * status box showed above a menu that covers the rest);
 * NULL keeps every box whole. STEPS, or NULL: the other colours that are the map's too. */
void window_mask(const WindowStack *stack, const uint8_t *live, const uint16_t *before, const WindowSteps *steps, uint8_t *mask);

/* Outside the boxes the games draw only their drop shadow, a black block: anything else MASK still marks there
 * is the map, changed since the last picture without a window (a body that flashed as it was clicked). */
void window_margin(const WindowStack *stack, const uint32_t *palette, const uint8_t *live, uint8_t *mask);

/* The games put a window in their list before they draw it: in the boxes shown by themselves on the wide screen, the
 * inventory's and a talk's, the map or whatever was up showed for a moment, in pieces. 1 while a box new in BOXES is, in LIVE,
 * still mostly the last picture without it, or is part of each and still changing; never for longer than WINDOW_FILL_US. */
enum { WINDOW_FILL_BOXES = 2, WINDOW_FILL_US = 1000000, WINDOW_FILL_STILL_US = 150000 };
typedef struct {
    uint8_t before[64000], last[64000];     /* (before: in each box waited for, the picture as it opened) */
    PanelRect boxes[WINDOW_FILL_BOXES], fresh[WINDOW_FILL_BOXES];   /* (those of the last call; those waited for) */
    unsigned count, waits;      /* (how many of each) */
    uint64_t since[WINDOW_FILL_BOXES], changed;
} WindowFill;
int window_filling(WindowFill *fill, const uint8_t *live, const PanelRect *boxes, unsigned count, uint64_t now);

/* The games take a closed window off their list before they put back what it covered: the window left under it showed the
 * rest of the closed one, cut off at its own box, till then (an item's parchment over a chest, issue 501). 1 while more than a
 * twentieth of what the closed windows drew in the boxes of STACK is still in LIVE; never for longer than WINDOW_FILL_US.
 * The mod's T draws the chest again before the parchment is off the list, over it: 1 too while more than an eighth of what
 * the top window drew is again what was there before it. The picture can be ahead of the list: a window already drawn as
 * it is listed got into the page kept from before it, and each move of its lit row then looked like a closing (the game menu's
 * Saves: the old row stood for seconds). So that page is from WINDOW_LEAD_US earlier in the new window's box, and a
 * window that differs from it in less than half of its box is not judged. */
enum { WINDOW_LEAD_US = 100000 };
typedef struct {
    uint8_t pages[WINDOW_STACK+1][64000];   /* (the last picture with so many windows open) */
    uint8_t left[64000], drawn[64000];      /* (1: a dot a closed window drew; the color it gave it) */
    uint8_t lead[2][64000];                 /* (the page with LAST open: WINDOW_LEAD_US old or more, and the one to follow it) */
    WindowStack last;
    int waits, covered, leads;              /* (leads: how many of LEAD are from LAST) */
    uint64_t since, covered_since, lead_since;
} WindowLift;
int window_lifting(WindowLift *lift, const uint8_t *live, const WindowStack *stack, uint64_t now);

/* The games' black drop shadow in MASK (round the boxes, and inside the top one's right and bottom sides) marked 2:
 * a shade over the wide map, where a block of black belonged to the 4:3 screen. */
void window_shade(const WindowStack *stack, const uint32_t *palette, const uint8_t *live, uint8_t *mask);

/* A window's outline, SHAPE, learned from its first moments and kept after them: MASK is added to it until MS
 * milliseconds after most of BOX is drawn, then cut to it. *AT is when those moments began: NOW for as long as
 * most of the window is still to come. (Counted from the window's opening, they were over before a busy computer
 * had drawn it: an outline of nothing, and the window unseen for as long as it was up.) */
void window_outline(uint8_t *shape, uint8_t *mask, const PanelRect *box, uint64_t *at, uint64_t now, unsigned ms);
/* The marked pixels, at 5x in place, those marked 2 as a shade. (Not the pointer: it is drawn on its own (wide_pointer.h), and what the
 * page still has marked as its drawing is the map it kept under it: a body looked at showed a second time,
 * at the windows' size, beside its open window.) */
void window_paint(uint32_t *dst, const uint32_t *palette, const uint8_t *live, const uint8_t *mask);
#endif
