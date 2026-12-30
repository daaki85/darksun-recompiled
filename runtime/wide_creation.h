#ifndef DS_WIDE_CREATION_H
#define DS_WIDE_CREATION_H
/* The wide character creation: the stock board widened to 16:9 with its own
 * art. At 4x the 1920x1080 picture is 480x270 board texels: the game's stone
 * (BMP 13001) fills them, the live board sits at the left, and on the right a
 * burned parchment (BMP 13005) carries, from the Obsidian Loader's index
 * (DS_WIDE_CREATION, its creationinfo.py), the manual's words for the class or
 * kit being made. A stock game has no index: creation stays square 5x. */
#include <stddef.h>
#include <stdint.h>

enum { CREATION_SCALE = 4, CREATION_TEXELS_W = 480, CREATION_TEXELS_H = 270,
       CREATION_BOARD_X = 5, CREATION_BOARD_Y = 35,          /* in board texels */
       CREATION_LEFT = CREATION_BOARD_X*CREATION_SCALE, CREATION_TOP = CREATION_BOARD_Y*CREATION_SCALE,
       CREATION_PATCH_X = 328, CREATION_PATCH_Y = 36, CREATION_PATCH_W = 144, CREATION_PATCH_H = 196 };

/* Map a texel of the widened board to the stock picture's texel on one axis
 * (LENGTH texels wide, the picture SOURCE, the board at OFFSET, its edge EDGE
 * texels thick): the edges stay at the outside, the board's own interior
 * stays in place, and the rest mirrors that interior. */
int creation_fold(int texel, int length, int source, int offset, int edge);

/* A record's fields: a class or kit's title, text, need, gives, costs and limits (what a sphere
 * means for its weapons: "wield", a rule of its own, or none); a race's scores, notes and
 * classes; a sphere's wield; a discipline's about. */
typedef struct {
    const char *key, *title, *text, *need, *gives, *costs, *limits, *scores, *notes, *classes,
               *wield, *about, *uses;
} CreationEntry;

/* Parse an index ("DSC1" then key / field lines / "end" records). DATA is
 * kept and changed in place. Returns the number of records, 0 if not one. */
int creation_index_parse(char *data, size_t length);
const CreationEntry *creation_find(const char *key);
/* The subjects of the character being made, as its sheet has them, tried in this order: its
 * kit's entry when a kit is chosen and the index has it (returns 1); else, for two or three
 * classes, the combination's own entry ("multi a,b[,c]") when the index has one (returns 1);
 * else one entry for each of its classes the index has, in class order (returns 0 to 3). */
int creation_subjects(int race, const uint8_t classes[3], int kit_byte, const CreationEntry *out[3]);
/* What a sphere does to the weapons of the COUNT entries SHOWN: "wield" (it binds them), a rule of
 * the kit's own, or NULL (nothing). */
const char *creation_limits(const CreationEntry *const shown[], int count);
/* A priest's sphere (the creation byte: 80h air, 40h earth, 20h fire, 10h water), a psionic
 * discipline (80h, 40h, 20h) and a race (the sheet's byte, 1-8): NULL if none. */
const CreationEntry *creation_sphere(int bits);
const CreationEntry *creation_race(int race);
const CreationEntry *creation_discipline(int bits);
/* 1 for a window that is a screen of its own over the board (as wide as the game's screen and
 * nearly as tall), not one of creation's (board 3011-3013, Ravager 19503-19505): the game's
 * VIEW CHARACTER (11500) after a new character's last pick comes up over the board, still in
 * the list under it. */
int creation_covering(unsigned id, int x, int y, int w, int h);
/* 1 for a window of the creation board itself. */
int creation_window(unsigned id);
/* Whether ID is a window the game picks on: spells (17500), powers (17501), what 17502 is, and the mod's own, weapon specs
 * (3021) and a ranger's species enemy (3090). */
int pick_window(unsigned id);

#ifndef CREATION_PURE
#include "runtime.h"
void wide_creation_read(CPU *cpu, unsigned ds, int ravager, int screen);
/* A picture has just been taken of the game's screen (the game's thread, with the pictures' lock). */
void wide_creation_published(CPU *cpu);
/* The creation board (or DONE's window over it) was up a moment ago and the game has closed it, the next screen not drawn
 * yet: 1 while LIVE, in the same colours PAL, still has the board. It was shown for some pictures in 4:3 at 5x, with what
 * was left of the window: the last canvas stays instead. */
int wide_creation_leaving(const uint32_t *pal, const uint8_t *live);
/* The creation layout, or a new character's pick window drawn large over the board; 0 when
 * neither is up (the caller draws the whole picture). LIVE includes the POINTER's pixels. */
int wide_creation_draw(uint32_t *dst, const uint32_t *palette, const uint8_t *live, const uint8_t *pointer);
/* 1 when the creation layout or a pick window is up: *HIT says whether (WX,WY) is on the board. */
int wide_creation_mouse(int wx, int wy, int *x, int *y, int *hit);
/* A press of the mouse at (WX,WY) on the wide picture: 1 when it was on a pick button under the
 * parchment (SPELLS, PSIONICS, SPECS), taken here and not passed to the game. */
int wide_creation_press(int wx, int wy, int button);
/* After DONE, a game pick window up and a pick made on the board for it: 1 and the game's point
 * (*X, *Y) of that pick's icon, to be clicked once (the host presses and lets go there). */
int wide_creation_autoclick(int *x, int *y, int *press);
/* The game's own pick window a pick button asked for, opened on the game's thread (bios.c's tick) */
void wide_creation_tick(CPU *cpu);
/* A pick button's window (SPELLS, PSIONICS, WEAPONS) is up over the board. The host then keeps the
 * keyboard from the game: E, the character screen's own key for EFFECTS, turned the window into that
 * page, which nothing closes there (24 December 2026). The mouse does everything the window has. */
int wide_creation_window(void);
/* A script's wait step (host.c): the board has come to WHAT. "picks": its own spells window is up at the page
 * the turn allows, N spells picked; "board": the board itself, no window over it; "window": the game's
 * window N is up after DONE. */
int wide_creation_reached(const char *what, int n);
/* The creation board is up (not a pick list over it). */
int wide_creation_board(void);
/* How large the board's pixels are drawn now (the pointer drawn off the board, wide_pointer.h). */
int wide_creation_pointer_scale(void);
/* Where on the wide picture the board shows the game's point (GX, GY) of its screen, as the
 * last picture had it (STORE and RECALL lower): 0 when the board is not up. */
int wide_creation_pointer_at(int gx, int gy, int *x, int *y);
#endif
#endif
