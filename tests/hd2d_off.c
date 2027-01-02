/* The tilted view switched off, for the tests that build the wide view without a graphics card. */
#include "wide_hd2d.h"

int hd2d_offered(void) { return 0; }
static int camera;      /* (no camera but the flat one, until a test asks for the next) */
int hd2d_wanted(void) { return camera; }
int hd2d_draw(const HdScene *s, uint32_t *rgba, int w, int h) { (void)s; (void)rgba; (void)w; (void)h; return 0; }
int hd2d_spot(int wx, int wy, float *x, float *y) { (void)wx; (void)wy; (void)x; (void)y; return 0; }
int hd2d_place(float x, float y, float foot, int *wx, int *wy) { (void)x; (void)y; (void)foot; (void)wx; (void)wy; return 0; }
HdReach hd2d_reach(int w, int h, int map_w, int map_h) { (void)w; (void)h; (void)map_w; (void)map_h; return (HdReach){0}; }
void hd2d_camera(int step) { camera += step; }
void hd2d_night(void) {}
