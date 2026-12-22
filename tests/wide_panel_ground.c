/* Visible ground left of the expanded combat log (Codex, #246): the wide view draws the log's panel at the
 * canvas's corner, but in the game's own screen the panel's rectangle covers that ground (an expanded log, 130
 * rows, spans the view's middle). A click there was refused by both handlers at every zoom, in both games. It is
 * taken now as a walk towards the spot (wide_rim_click): an open point of the view outside the panel's rectangle
 * is clicked, the spot kept in world coordinates; the docked log's click and the panel's own buttons are as they
 * were. The ground at the native place of the game's own icons was as dead, for the left button and the right. The
 * real wide.c handlers, a synthetic visible map, the Loader's panel geometry.
 * Needs SDL2. */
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

int main(void)
{
    lock = SDL_CreateMutex(); assert(lock);
    map.ready = 1; memset(map.visible, 1, sizeof map.visible);
    for (int k = 0; k < 2; k++) {
        ravager = k; game.tag = k ? "ds2o" : "ds1o";
        for (int i = 0; i < ZOOM_LEVELS; i++) {
            zoom = zoom_levels[i];
            crop_w = zoom_crop_w(zoom); crop_h = zoom_crop_h(zoom);
            inset_x = (crop_w - 320) / 2; inset_y = (crop_h - 200) / 2;
            map.camera_x = inset_x; map.camera_y = inset_y;
            int x, y;
            rows = 78;                                              /* docked: the game takes it as it is */
            assert(wide_mouse(940, 490, &x, &y));
            rows = 130;                                             /* expanded */
            assert(wide_mouse(1820, 460, &x, &y) && x == 296 && y == 74);   /* (its minus, as before) */
            rim.pending = 0;
            int direct = wide_mouse(940, 490, &x, &y);
            assert(!direct);                                        /* (never to the game's hidden panel) */
            assert(wide_rim_click(940, 490, &x, &y));
            fprintf(stderr, "%s %.1fx: a walk from %d,%d to world %d,%d\n", game.tag, zoom/4., x, y, rim.x, rim.y);
            assert(rim.pending && x >= 0 && y >= 0 && x < 320 && y < 200);
            assert(!(x >= 136 && y >= 68));                         /* (an open point, outside the panel) */
            int cx = zoom_to_crop(940, zoom), cy = zoom_to_crop(490, zoom);
            assert(rim.x == world_left + cx && rim.y == world_top + cy);
            assert(wide_rim_point(940, 490, &x, &y));               /* (a right click there: the pointer changed) */
            assert(!(x >= 136 && y >= 68));
            /* The game's icons in its screen's bottom left corner (40 x 20 here): drawn at the canvas's own 5x
             * place, so the map shows, and is clicked, at the native one. */
            rows = 0;
            for (int j = 180; j < 200; j++) memset(map.ui + j*320, 1, 40);
            assert(wide_mouse(UI_LEFT + 50, UI_TOP + 950, &x, &y) && x == 10 && y == 190);   /* (an icon) */
            if (zoom < 20) {                                        /* (at 5x the icon is on that ground itself) */
                int wx = display_x(20), wy = display_y(190);
                assert(wx >= 0 && wy < WIDE_OUTPUT_H);
                rim.pending = 0;
                if (wx >= UI_LEFT + 200 || wy < UI_TOP + 900) {     /* (not where an icon is drawn over it) */
                    assert(!wide_mouse(wx, wy, &x, &y) && wide_rim_click(wx, wy, &x, &y));
                    assert(rim.pending && !map.ui[y*320 + x]);
                    assert(rim.x == world_left + inset_x + 20 && rim.y == world_top + inset_y + 190);
                    assert(wide_rim_point(wx, wy, &x, &y) && !map.ui[y*320 + x]);
                }
            }
            memset(map.ui, 0, sizeof map.ui);
        }
    }
    puts("wide ground beside the expanded log tests passed");
    return 0;
}
