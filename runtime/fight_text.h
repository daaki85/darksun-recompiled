/* fight_text.h: the names floating over figures ("Miss", a spell's name, a charge used, the chance to hit),
 * drawn by the program on a layer of their own (fight_text.c). */
#ifndef DS_FIGHT_TEXT_H
#define DS_FIGHT_TEXT_H
#include "wide_things.h"

enum { TEXT_SLOTS = 4, TEXT_ROW = 16, TEXT_ROWS = 11, TEXT_SIZE = 8 + TEXT_ROW*TEXT_ROWS };

/* One text: its size, how far above the feet it stands, its two colours, its ink (a bit a pixel, bit 0 of a
 * row's first byte the leftmost), and where on the map its figure's feet are. */
typedef struct {
    int number;                 /* the Loader's for this text (0: none) */
    int thing;                  /* (whose it is) */
    int w, h, up;
    uint8_t ink, edge;
    int feet_x, feet_y;
    int put, put_x, put_y;      /* PUT: its top left on the map, as the helper reckons it (out of a fight) */
    uint8_t mask[TEXT_ROW*TEXT_ROWS];
    uint64_t since, seen;       /* (when it came, and when it was last in its slot) */
} FightText;
typedef struct { FightText slot[TEXT_SLOTS]; } FightTexts;

typedef struct { int x0, y0, x1, y1; } TextBox;

int fight_text_host(void);                  /* 1 if the program draws them (PORT_HOST_LABELS) */

/* The texts as the helper's slots have them now; T keeps what was there the last time. Out of a FIGHT they stay
 * where the helper reckons them: the names of things to use are clicked there. */
void fight_text_read(CPU *cpu, Things g, int fight, FightTexts *t);

/* Where a map's point is on the picture: LEFT, TOP the map's at the picture's corner, in 64ths of a map pixel,
 * ZOOM in quarters of a picture pixel. */
typedef struct { int left, top, zoom; } TextView;

/* Each text's place on a W by H picture at SCALE picture pixels a dot, clear of the KEEP_OFF boxes and of one
 * another, as near its own place over the figure as can be. Those not to be shown get an empty box. */
enum { TEXT_KEEP_OFF = 24 };
void fight_text_place(const FightTexts *t, TextView view, int scale, int w, int h,
                      const TextBox *keep_off, int n, TextBox place[TEXT_SLOTS]);

/* The texts put on RGBA at their places; SKIP(x, y), if given, says a picture pixel is not to be drawn on. */
void fight_text_draw(const FightTexts *t, const TextBox place[TEXT_SLOTS], int scale,
                     uint32_t *rgba, int w, int h, const uint32_t *pal, int (*skip)(int x, int y));
#endif
