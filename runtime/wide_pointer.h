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
/* Pixels changed outside the box that make a new picture (5% of the screen). */
enum { WIDE_POINTER_NEW_PICTURE = 3200 };
/* Pictures in a row without the game's pointer before ours goes too (the game hid it). */
enum { WIDE_POINTER_LOST = 30 };
/* The band around the box, and the pixels changed in it, that say the picture changed there. */
enum { WIDE_POINTER_AROUND = 8 };
/* Shapes kept from pointers the game drew itself (marked), for the box way to choose from. */
enum { WIDE_POINTER_KNOWN = 16 };
/* The fewest pixels a known shape has for a whole copy of it elsewhere to be taken for a pointer. */
enum { WIDE_POINTER_STRAY_LEAST = 12 };
/* The game's last places kept, and how near one (or the mouse) a stray copy lies, in pixels. */
enum { WIDE_POINTER_PLACES = 8, WIDE_POINTER_STRAY_NEAR = 2 };
/* How near (in pixels, each way) one of the pointer's pixels lies to the next for both to be one copy of it. */
enum { WIDE_POINTER_JOIN = 2 };
/* How far round the pointer's pixels (each way) the page not on show must hold the picture on show
 * for what lies under the pointer to be read from it. */
enum { WIDE_POINTER_OTHER_ROOM = 6 };

typedef struct {
    uint8_t shape[WIDE_POINTER_MAX][WIDE_POINTER_MAX], mask[WIDE_POINTER_MAX][WIDE_POINTER_MAX];
    int ox, oy;                         /* its top left from where the game drew it */
} WidePointerShape;

typedef struct {
    uint8_t clean[64000];              /* the game's picture with its pointer taken out */
    uint32_t clean_at[64000];          /* (the box way: the picture's number when each was taken) */
    uint32_t frame, new_picture;        /* (the picture's number; the last new picture's) */
    uint8_t shape[WIDE_POINTER_MAX][WIDE_POINTER_MAX], mask[WIDE_POINTER_MAX][WIDE_POINTER_MAX];
    int have_clean, have_shape, dx, dy; /* the shape's top left from the mouse's guest point */
    int at_x, at_y;                     /* where the game says it drew its pointer (its top left), */
    int ox, oy, have_place;             /* this picture; the shape's top left from there */
    int seen;                           /* the last picture had the game's pointer, marked */
    WidePointerShape known[WIDE_POINTER_KNOWN];   /* (shapes the game drew marked, whole) */
    int known_count, known_next;
    int place_x[WIDE_POINTER_PLACES], place_y[WIDE_POINTER_PLACES];  /* (where the game said it drew it lately) */
    int place_count, place_next;
    uint32_t split;                     /* (pictures with the game's pointer marked in more than one copy) */
} WidePointer;

/* Learn from one picture of the game: what lies under its pointer, and the
 * pointer's shape with the game's mouse at (MX, MY) of its screen. SEEN says
 * whether the picture had it: a pointer the game puts there some other way (a copy) is not
 * marked; wide_pointer_track_box finds that one. */
void wide_pointer_track(WidePointer *p, const uint8_t *live, const uint8_t *pointer, int mx, int my);
/* (Set AT_X, AT_Y first: where the game says it drew its pointer in this picture.) */
/* The same for a pointer that carries no mark. Once the game has drawn its pointer marked, the
 * box way takes only a shape it drew so (the one found whole where the game says it drew it):
 * what else changed in the box (an option or button lit as the pointer came) is never shape.
 * Before that, the shape is what differs in the box. (Wake of the Ravager copies its menus' arrow from
 * the page it drew it on; Shattered Lands puts its arrow back from a saved copy): it lies in the box BW x BH at (BX, BY), where the game says it drew
 * it. What is under the box is what the picture had there before the pointer came, while the
 * picture has not changed since; the pointer is what differs from it. POINTER (cleared, then set) gets its pixels. */
void wide_pointer_track_box(WidePointer *p, const uint8_t *live, uint8_t *pointer,
                            int bx, int by, int bw, int bh, int mx, int my);
/* Note where the game says it drew its pointer in this picture (kept: the last few places). */
void wide_pointer_place(WidePointer *p, int x, int y);
/* Whole copies of the shape the game draws now in LIVE that POINTER does not hold yet, lying
 * where the game said it drew it lately or where the mouse (MX, MY) is: the game's pointer
 * caught a moment before or after the place it gives (the picture is read while the game moves
 * it). Their pixels join POINTER, to be hidden from the picture around them (what lies under
 * them is not known). A copy elsewhere is picture: an item or spell the pointer once carried
 * is also drawn in its square. Returns how many. */
int wide_pointer_strays(const WidePointer *p, const uint8_t *live, uint8_t *pointer, int mx, int my);
/* For the map's own picture alone (never a screen with item or spell squares: a shape the pointer
 * once carried is also such a square's picture): most of a copy of the shape it has now or of any
 * shape it drew marked (its pixels of that shape's colours), at one of the places where the game said it drew it lately. The game's
 * pointer left there unmarked (a right click changed its shape and the mouse went off the game's
 * screen) is no part of the map. Their pixels join POINTER; returns how many. */
int wide_pointer_left_copies(const WidePointer *p, const uint8_t *live, uint8_t *pointer);
/* The picture as it would be with no pointer in it: OUT gets LIVE with the
 * pointer's pixels replaced, NO_POINTER is cleared. */
void wide_pointer_hide(const WidePointer *p, const uint8_t *live, const uint8_t *pointer,
                       uint8_t *out, uint8_t *no_pointer);
/* The same, with the page not on show (OTHER, its pointer marks OTHER_TAG; both may be NULL):
 * where it holds the same picture around the pointer, what lies under a pointer resting there
 * since the picture changed is taken from it. */
void wide_pointer_hide_from(const WidePointer *p, const uint8_t *live, const uint8_t *pointer,
                            const uint8_t *other, const uint8_t *other_tag, uint8_t *out, uint8_t *no_pointer);
/* The pointer's shape on the W x H picture DST at (X, Y), its pixels SCALE square. */
void wide_pointer_draw(const WidePointer *p, uint32_t *dst, int w, int h, const uint32_t *palette,
                       int x, int y, int scale);
#endif
