/* fight_text.h: the names floating over figures ("Miss", a spell's name, a charge used, the chance to hit),
 * drawn by the program on a layer of their own (fight_text.c). */
#ifndef DS_FIGHT_TEXT_H
#define DS_FIGHT_TEXT_H
#include "wide_things.h"

/* TEXT_MOVING: texts of their own time, kept here once read, so that a slot serves the next one at once (12). */
enum { TEXT_SLOTS = 4, TEXT_MOVING = 12, TEXT_MOST = TEXT_SLOTS + TEXT_MOVING, TEXT_ROW = 16, TEXT_ROWS = 11, TEXT_SIZE = 8 + TEXT_ROW*TEXT_ROWS };

/* One text: its size, how far above the feet it stands, its two colours, its ink (a bit a pixel, bit 0 of a
 * row's first byte the leftmost), and where on the map its figure's feet are. */
typedef struct {
    int number;                 /* the Loader's for this text (0: none) */
    int thing;                  /* (whose it is) */
    int w, h, up;
    uint8_t ink, edge;
    uint32_t full;              /* (its ink in full color, as the picture's dots; 0: the palette's INK) */
    uint32_t home;              /* (what the palette has at INK with no fade on it, for a standing one; 0: FULL as it is) */
    int feet_x, feet_y;
    int put, put_x, put_y;      /* PUT: its top left on the map, as the helper reckons it (out of a fight) */
    uint8_t mask[TEXT_ROW*TEXT_ROWS];
    uint64_t since, seen;       /* (when it came, a moving number later; and when it was last in its slot) */
    int kind;                   /* 0: it stands as long as it is in its slot; else TEXT_WORD, TEXT_NUMBER, TEXT_COUNT */
    uint64_t lasts;             /* (a moving one: how long, in microseconds) */
} FightText;
/* (TEXT_COUNT: what is left of something, arrows say: the last count over the same figure goes; TEXT_NONE: all moving ones taken off) */
enum { TEXT_WORD = 1, TEXT_NUMBER = 2, TEXT_COUNT = 3, TEXT_NONE = 255 };
enum { TEXT_FIGURES = 64 };     /* (as many as fight) */
typedef struct {
    FightText slot[TEXT_SLOTS], moving[TEXT_MOVING];        /* (a moving one's slot draws nothing) */
    struct { int x, y; uint64_t at; } stood[TEXT_FIGURES];  /* where each figure's feet were, and when it was last there */
} FightTexts;


typedef struct { int x0, y0, x1, y1; } TextBox;

int fight_text_any(const FightTexts *t);    /* 1 if there is one to draw */
int fight_text_host(void);                  /* 1 if the program draws them (PORT_HOST_LABELS) */

/* The texts as the helper's slots have them now; T keeps what was there the last time. Out of a FIGHT they stay
 * where the helper reckons them: the names of things to use are clicked there. */
void fight_text_read(CPU *cpu, Things g, int fight, FightTexts *t);

/* Where a map's point is on the picture: LEFT, TOP the map's at the picture's corner, in 64ths of a map pixel,
 * ZOOM in quarters of a picture pixel. */
typedef struct { int left, top, zoom; } TextView;

/* Picture pixels a dot: of the texts that stand, of moving words, of moving numbers. */
typedef struct { int text, word, number; } TextScale;
/* The scales on the wide picture at ZOOM: moving ones never under 3, so that they can be read zoomed out; numbers are larger. */
TextScale fight_text_scale(int zoom);

/* Each text's place on a W by H picture, clear of the KEEP_OFF boxes and of one another, as near its own place over the
 * figure as can be: the slots', then the moving ones'. A moving text rises, and is pushed up by a newer one over the same
 * figure. Those not to be shown get an empty box. */
enum { TEXT_KEEP_OFF = 24 };
void fight_text_place(const FightTexts *t, TextView view, TextScale scale, int w, int h,
                      const TextBox *keep_off, int n, TextBox place[TEXT_MOST]);

/* The texts put on RGBA at their places; SKIP(x, y), if given, says a picture pixel is not to be drawn on. A moving
 * one fades as it ends. */
void fight_text_draw(const FightTexts *t, const TextBox place[TEXT_MOST], TextScale scale,
                     uint32_t *rgba, int w, int h, const uint32_t *pal, int (*skip)(int x, int y));
#endif
