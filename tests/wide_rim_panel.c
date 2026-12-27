/* A left click on the outer map beside the combat log's panel (wide_rim_click, runtime/wide.c): the party is sent
 * to the view's edge on the line from the view's middle towards the spot, stepping in past the interface. The panel
 * expanded covers the view's middle and most of its right and lower part (guest x 136-315, y 68-197): every point
 * of the line to the right was under it and the click did nothing (Codex, #237). Such a point is given as it is
 * now, marked as the map's (wide_place). Both games' mod builds, every zoom; the real wide_mouse and wide_rim_click on a map seen
 * everywhere; the panel's geometry the Loader's (no panel, docked 78 rows, expanded 130). */
#define main ravager_wide_main
#define panel_picture unused_panel
#include "ravager_wide.c"
#undef panel_picture
#undef main
static int rows;
int panel_picture(int h, const uint8_t **p, int *x, int *y, int *w, int *n)
{
    (void)h; (void)p;
    *x = 136; *y = 198 - rows; *w = 180; *n = rows;
    return rows > 0;
}
#include "../runtime/wide.c"

/* The log in the way in the map's lower right corner, where the picture can go no farther: it goes to the left side, takes
 * its clicks there, and comes back once the picture is off the map's foot; elsewhere it stays. */
static void log_goes_aside(void)
{
    int x, y;
    min_x = min_y = 0; end_x = 2048; end_y = 1568;
    zoom = zoom_levels[0]; crop_w = zoom_crop_w(zoom); crop_h = zoom_crop_h(zoom);
    rows = 78;
    still_go(&still, end_x - 320, end_y - 200, 0, crop_w, crop_h);
    int left = end_x - crop_w, top = end_y - crop_h;
    log_aside(left + 60, top + 60);
    assert(!log_left);                                              /* (somebody in plain view) */
    log_aside(end_x - 60, end_y - 30);
    assert(log_left);
    assert(wide_mouse(100, 1000, &x, &y) && x == 136 + 20 && y == 198 - rows + (1000 - (1080 - 5*rows)) / 5);
    log_aside(end_x - 60, end_y - 30);
    assert(log_left);                                               /* (it doesn't go to and fro) */
    still_go(&still, 600, 500, 0, crop_w, crop_h);
    log_aside(700, 600);
    assert(!log_left);
    rows = 0;
}

/* What wide_place says of a point, without where the hand is (POINT_HAND). */
static int point_kind(int x, int y) { return wide_place(x, y) & (POINT_STANDS_IN | POINT_OFF_LOG); }

int main(void)
{
    lock = SDL_CreateMutex(); assert(lock);
    static CPU game_cpu;                       /* (an empty map: nobody and nothing on it) */
    game_cpu.mem = calloc(1, MEM_SIZE); assert(game_cpu.mem);
    g_cpu = &game_cpu;
    map.ready = 1; memset(map.visible, 1, sizeof map.visible);
    for (int k = 0; k < 2; k++) {
        ravager = k; game.tag = k ? "ds2o" : "ds1o";
        for (int i = 0; i < ZOOM_LEVELS; i++) {
            zoom = zoom_levels[i];
            crop_w = zoom_crop_w(zoom); crop_h = zoom_crop_h(zoom);
            inset_x = (crop_w - 320) / 2; inset_y = (crop_h - 200) / 2;
            map.camera_x = inset_x; map.camera_y = inset_y;
            for (int r = 0; r < 3; r++) {
                rows = r == 0 ? 0 : r == 1 ? 78 : 130;
                int x = -1, y = -1;
                if (rows) assert(wide_mouse(1100, 900, &x, &y));          /* (the panel itself: its own click) */
                /* right of the view, above the panel on the canvas; and left, and above */
                static const int spots[][2] = { { 1800, 400 }, { 100, 540 }, { 960, 40 } };
                for (unsigned s = 0; s < sizeof spots / sizeof *spots; s++) {
                    int wx = spots[s][0], wy = spots[s][1];
                    if (wide_mouse(wx, wy, &x, &y)) continue;               /* (in the view at this zoom) */
                    if (!wide_rim_click(wx, wy, &x, &y)) {
                        fprintf(stderr, "%s %.2fx, panel %d rows: a click at %d,%d did nothing\n", game.tag, zoom / 4., rows, wx, wy);
                        return 1;
                    }
                    assert(x >= 6 && x <= 313 && y >= 6 && y <= 193);
                    int under = rows && x >= 136 && x < 316 && y >= 198 - rows && y < 198;   /* (the map's there) */
                    assert(point_kind(x, y) == (POINT_STANDS_IN | (under ? POINT_OFF_LOG : 0)));
                    assert((wx > 960) == (x > 160) || wx == 960);                         /* (towards the spot's side) */
                }
            }
        }
    }
    log_goes_aside();
    puts("wide rim click beside the panel tests passed");
    return 0;
}
