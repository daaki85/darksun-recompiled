#ifndef DS_WIDE_POINTER_H
#define DS_WIDE_POINTER_H
/* The pointer over the wide view's own drawings. Over a part of the wide
 * picture that has no place in the game's 320x200 screen (the creation
 * parchment, the redrawn sheet's right side, a widened message box), the game
 * cannot be told where the mouse is, so its pointer stayed where it last had
 * one. There the runtime hides the game's pointer (the picture under it, as
 * the game last showed it) and draws the game's own pointer shape itself,
 * where the mouse is. */
#include <stdint.h>

enum { WIDE_POINTER_MAX = 32 };

typedef struct {
    uint8_t clean[64000];              /* the game's picture with its pointer taken out */
    uint8_t shape[WIDE_POINTER_MAX][WIDE_POINTER_MAX], mask[WIDE_POINTER_MAX][WIDE_POINTER_MAX];
    int have_clean, have_shape, dx, dy; /* the shape's top left from the mouse's guest point */
    int seen;                           /* the last picture had the game's pointer, marked */
} WidePointer;

/* Learn from one picture of the game: what lies under its pointer, and the
 * pointer's shape with the game's mouse at (MX, MY) of its screen. SEEN says
 * whether the picture had it: a pointer the game draws some other way (Wake of
 * the Ravager's menus) is not marked, and is then left to the game. */
void wide_pointer_track(WidePointer *p, const uint8_t *live, const uint8_t *pointer, int mx, int my);
/* The picture as it would be with no pointer in it: OUT gets LIVE with the
 * pointer's pixels replaced, NO_POINTER is cleared. */
void wide_pointer_hide(const WidePointer *p, const uint8_t *live, const uint8_t *pointer,
                       uint8_t *out, uint8_t *no_pointer);
/* The pointer's shape on the W x H picture DST at (X, Y), its pixels SCALE square. */
void wide_pointer_draw(const WidePointer *p, uint32_t *dst, int w, int h, const uint32_t *palette,
                       int x, int y, int scale);
#endif
