#ifndef DS_WIDE_POINTER_H
#define DS_WIDE_POINTER_H
#include <stdint.h>

enum { WIDE_POINTER_MAX = 32 };

typedef struct {
    uint8_t shape[WIDE_POINTER_MAX][WIDE_POINTER_MAX], mask[WIDE_POINTER_MAX][WIDE_POINTER_MAX];
    /* A painted dot's ink (paints.h), for the number in PAINTED; 0: its number's color. STEADY: drawn as before a fade. */
    uint8_t painted[WIDE_POINTER_MAX][WIDE_POINTER_MAX];
    uint16_t ink[WIDE_POINTER_MAX][WIDE_POINTER_MAX];
    int steady, at_x, at_y, tip_x, tip_y, dx, dy;
    unsigned mode, kind;
    uint32_t sprite;
    int have_shape, seen;
} WidePointer;

/* A write to either of the two Mode X pages goes to this draw alone. */
int wide_pointer_write(WidePointer *p, unsigned address, unsigned plane, uint8_t colour);
/* The number NUMBER, about to be drawn there, is painted with INK (0: it isn't). */
void wide_pointer_paint(WidePointer *p, unsigned address, unsigned plane, uint8_t number, uint16_t ink);
/* The color of the shape's dot X, Y. */
uint32_t wide_pointer_dot(const WidePointer *p, int x, int y, const uint32_t *palette);
void wide_pointer_finish(WidePointer *last, const WidePointer *draw);
void wide_pointer_initial(WidePointer *p, const uint32_t *palette);
void wide_pointer_draw(const WidePointer *p, uint32_t *dst, int w, int h, const uint32_t *palette,
                       int x, int y, int scale);

/* The colours the pointer is drawn in: PALETTE, but while a picture fades, or is all one colour until the next one
 * is there, those it had before (KEPT's): it faded with the picture, down to a few loose dots or a white block, for
 * as long as an area took to load. NOW in milliseconds. */
typedef struct {
    uint32_t palette[256], shown[WIDE_POINTER_MAX * WIDE_POINTER_MAX];
    uint64_t since;
    int have;
} PointerColours;
const uint32_t *wide_pointer_colours(PointerColours *kept, const WidePointer *p, const uint32_t *palette, uint64_t now);
#endif
