#ifndef DS_CALENDAR_H
#define DS_CALENDAR_H

struct SDL_Renderer;
struct TitleBar;

void calendar_init(void);
void calendar_poll(struct SDL_Renderer *renderer, struct TitleBar *bar);
int calendar_active(void);
int calendar_hold(int open);

#endif
