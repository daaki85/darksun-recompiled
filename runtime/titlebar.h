#ifndef DS_TITLEBAR_H
#define DS_TITLEBAR_H
#include <SDL.h>

enum { BAR_H = 40, GRIP = 5 };
typedef struct TitleBar {
    SDL_Window *window;
    int width, height;  /* logical menu dimensions including the bar, zero for the game */
    int hover, pressed;
    SDL_Texture *art;
    int cached_width, cached_hover, cached_pressed;
} TitleBar;

void bar_open(TitleBar *bar, SDL_Window *window, int width, int height);
SDL_Rect game_picture(TitleBar *bar, int width, int height);
void game_present(TitleBar *bar, SDL_Renderer *r, SDL_Texture *tex, const SDL_Rect *src,
                  int width, int height);
int game_event(TitleBar *bar, SDL_Event *event, int width, int height, int calendar);
#endif
