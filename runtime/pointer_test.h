#ifndef DS_POINTER_TEST_H
#define DS_POINTER_TEST_H
/* Test tools for the mouse pointer, read by tests/pointer_check.py and driven by tests/pointer_run.py.
 * Each is off unless its environment setting is given, and none changes what the game is told or shown:
 *
 *   DS_POINTER_TRACE=FILE  a CSV line for each mouse event the window takes (where it was in the window, the
 *                          logical point SDL made of it, which conversion answered, the game point handed over,
 *                          the driver's ranged point, a move dropped) and for each picture shown (where the game
 *                          says it drew its arrow, ours and its scale, the zoom, the kind of view)
 *   DS_WINDOW_SHOTS=DIR    after each window step (win* in --input) and each winshot: the window read back as the
 *                          player sees it, the composed picture, and what the program knew (a .json beside them,
 *                          with the arrow's shape)
 *   DS_POINTER_SELFTEST=1  the program moves the system pointer through a grid of its window on its own, at
 *                          several window sizes and full screen, with the trace and the shots on (the Windows
 *                          DPI check: tests/pointer_selftest.bat)
 *
 * The window steps (host.c's parse_input) post real input: winmove warps the system pointer
 * (SDL_WarpMouseInWindow, so the motion comes back through the window system and SDL's renderer as a
 * hand's does), and the buttons and the wheel are posted as SDL events at window pixels, which the
 * renderer's event watch scales as it scales a hand's. */
#include <SDL.h>
#include <stdint.h>

enum { PTEST_SHAPE = 32, PTEST_KNOWN = 16 };

/* What the wide view knew at its last picture (wide.c's wide_pointer_report). */
typedef struct {
    const char *view;            /* map, window, screen, board, or 43 (the 4:3 picture) */
    int screen, zoom, inset_x, inset_y, fallback_q, fallback_left, fallback_top;
    int game_x, game_y;          /* where the game says it drew its arrow (its top left: pointer_pos) */
    int tip_x, tip_y;            /* the mouse point it drew it for (pointer_pos-12, -10) */
    int mode;                    /* the game's pointer mode word (SL DS:11B8h, Ravager DS:1440h) */
    int own_pointer, cover, host_map, off_game, seen, mouse_wx, mouse_wy;
    int drawn, drawn_x, drawn_y, drawn_scale;   /* our arrow on the canvas, its tip there, this picture */
    int have_shape, shape_dx, shape_dy;         /* the shape's top left from the tip, in shape pixels */
    uint8_t shape[PTEST_SHAPE][PTEST_SHAPE], mask[PTEST_SHAPE][PTEST_SHAPE];
    int known_count;
    uint8_t known_shape[PTEST_KNOWN][PTEST_SHAPE][PTEST_SHAPE], known_mask[PTEST_KNOWN][PTEST_SHAPE][PTEST_SHAPE];
    uint32_t palette[256];
} PointerReport;

void ptest_init(SDL_Window *win);        /* before the renderer is made (its raw event watch goes first) */
void ptest_renderer(SDL_Renderer *ren);
int ptest_tracing(void);
int ptest_shots(void);
/* Which conversion answered the event being handled (a short word; the last call wins). */
void ptest_answer(const char *who);
/* Our arrow drawn this picture: its tip on the canvas, and the size of its pixels. */
void ptest_drawn(int x, int y, int scale);
void ptest_frame_begin(void);
/* host.c, for each mouse event handled: the game point it left (GX, GY), and whether it was dropped. */
void ptest_mouse_event(const SDL_Event *e, int gx, int gy, const char *dropped);
/* host.c, for each picture shown, after it is drawn and before it is presented (a shot reads it back
 * then): WIDE says which picture, PIXELS (PW x PH) the canvas. */
void ptest_picture(int wide, const uint32_t *pixels, int pw, int ph, int gx, int gy, double now);
/* A shot wanted at NOW + the settling time (DS_SHOT_SETTLE, default 0.3 s), labelled with STEP. */
void ptest_want_shot(const char *step, double now);
/* The self-test's steps (DS_POINTER_SELFTEST), as --input text; NULL when off. */
const char *ptest_selftest_steps(SDL_Window *win);

/* wide.c */
void wide_pointer_report(PointerReport *r);
unsigned wide_lock_misses(void);
/* bios.c: the driver's last ranged point */
void mouse_driver_point(int *x, int *y);
/* The hand in window pixels, and its buttons (runtime/host.c) */
uint32_t host_hand(SDL_Window *win, int *x, int *y);
/* A move of the hand to its place now, posted as the window's own (after a resize) */
void host_hand_again(SDL_Window *win);
#endif
