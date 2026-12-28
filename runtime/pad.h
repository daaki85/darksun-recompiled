/* A game controller played as the mouse and the keys (pad.c, docs/PLAYING.md "With a controller"). */
#ifndef DS_PAD_H
#define DS_PAD_H
#include <SDL.h>

/* dsun.ini: controller=0 (off), controllerspeed=50..200 (the pointer's, in hundredths), controllerswap=1 (A and B
 * the other way round). Set by main.c before the first window. */
extern int g_pad_off, g_pad_speed, g_pad_swap;

/* On a ROG Ally: 1 while its own buttons are the only mouse there is (main.c, ally_mouse_only). NULL on any other
 * computer. */
extern int (*g_pad_ally_mouse)(void);

/* 1: the tip about the Ally's Control Mode is to be shown now. The controller is there and has sent nothing, and a
 * mouse moves that can only be the Ally's own buttons: its Desktop mode. Once in a run, TIP_MS long at most. */
int pad_tip(void);

/* What the buttons mean just now. AREA: where the pointer may go, in window pixels (an empty one: the whole window). */
typedef struct {
    enum { PAD_MENU, PAD_GAME } place;       /* one of the program's own windows, or the game */
    int mod;                                 /* the Obsidian Edition's keys are there */
    int map, fight, leader;                  /* the map is up (the D-pad walks); a fight is on; who leads (0 to 3) */
    SDL_Rect area;
} PadLook;

/* SDL_PollEvent and SDL_WaitEventTimeout with a controller read as well: its moves come out as the pointer's
 * moves, clicks, wheel turns and key presses in WIN, its own events are kept back. */
int pad_poll(SDL_Window *win, const PadLook *look, SDL_Event *e);
int pad_wait(SDL_Window *win, const PadLook *look, SDL_Event *e, int ms);

/* 1 while a controller is connected and read. */
int pad_connected(void);

/* The tests' pretend controller (DS_PAD_PLAY in pad.c): NAME is SDL's name of a button or an axis. */
void pad_pretend_button(const char *name, int down);
void pad_pretend_axis(const char *name, int percent);
#endif
