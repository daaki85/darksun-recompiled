#ifndef DS_TITLEBAR_H
#define DS_TITLEBAR_H
#include <SDL.h>

enum { BAR_H = 28, GRIP = 5 };
typedef struct TitleBar {
    SDL_Window *window;
    int hover, pressed;
    SDL_Texture *art;
    const char *note;           /* words in the picture's upper left corner (the frames a second), or NULL */
    SDL_Texture *pointer;       /* the pointer over the picture, or NULL: none of ours */
    SDL_Rect pointer_at;        /* (where, in window pixels) */
    void (*capture)(SDL_Rect picture);  /* read the completed window before the next swap */
    int cached_width, cached_hover, cached_pressed;
    int alt_plays;      /* Alt and a click are the game's (bar_open) */
} TitleBar;

/* ALT_PLAYS: Alt and a drag on the picture doesn't move the window, as the window system would then keep each click made
 * with Alt held from the game (the mod: Alt shows what can be used, and a click on a name takes the thing). BAR stays put. */
void bar_open(TitleBar *bar, SDL_Window *window, int alt_plays);
/* The game's window for a picture of *W by *H, title bar and frame and all, inside ROOM: the picture made
 * smaller in its own shape when it is too big. The window's place and size. */
SDL_Rect window_in(SDL_Rect room, int *w, int *h);
SDL_Rect game_picture(TitleBar *bar, int width, int height, float *scale);
void game_present(TitleBar *bar, SDL_Renderer *r, SDL_Texture *tex, const SDL_Rect *src,
                  int width, int height);
int game_event(TitleBar *bar, SDL_Event *event, int width, int height, int calendar);
#endif
