#ifndef DS_CALENDAR_H
#define DS_CALENDAR_H

struct SDL_Renderer;
struct TitleBar;

void calendar_init(void);
int calendar_poll(struct SDL_Renderer *renderer, struct TitleBar *bar);    /* 1: a page was up, and is closed */
int calendar_awaited(void);     /* 1: a page is on its way: keep the picture there is, and the player's clicks and keys from the game */
void calendar_not_awaited(void);
int calendar_active(void);
int calendar_hold(int open);

#endif
