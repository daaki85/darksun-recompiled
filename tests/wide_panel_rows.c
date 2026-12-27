/* Ground on the bottom two rows of the game's view, left of the drawn log but under the log's rectangle in the
 * game's own screen (Codex, #250): map_mouse moves rows 198-199 in to row 196 (its screen's edge scrolls the map),
 * inside the rectangle, so the press reached the helper's hidden log, docked or expanded, at every zoom in both
 * games. It is given as the map's (wide_place), never the log's; one column left of the rectangle is no part of
 * it. The real wide_left_click, a synthetic visible map, the Loader's panel geometry. Needs SDL2. */
#define main ravager_wide_main
#define panel_picture unused_panel
#include "ravager_wide.c"
#undef panel_picture
#undef main
static int rows;
int panel_picture(int h,const uint8_t **p,int *x,int *y,int *w,int *n) {
    *x=136; *y=198-rows; *w=180; *n=rows;
    return rows>0;
}
#include "../runtime/wide.c"
int dos_host_path(const char *dos, char *out, size_t n, int must_exist) { (void)dos; (void)out; (void)n; (void)must_exist; return 0; }

/* What wide_place says of a point, without where the hand is (POINT_HAND). */
static int point_kind(int x, int y) { return wide_place(x, y) & (POINT_STANDS_IN | POINT_OFF_LOG); }

int main(void)
{
    lock=SDL_CreateMutex(); assert(lock);
    map.ready=1; memset(map.visible,1,sizeof map.visible);
    int bad=0;
    for(int k=0;k<2;k++) {
        ravager=k; game.tag=k?"ds2o":"ds1o";
        for(int i=0;i<ZOOM_LEVELS;i++) {
            zoom=zoom_levels[i];
            crop_w=zoom_crop_w(zoom); crop_h=zoom_crop_h(zoom);
            inset_x=(crop_w-320)/2; inset_y=(crop_h-200)/2;
            map.camera_x=inset_x; map.camera_y=inset_y;
            for (int r=78;r<=130;r+=52) {
                rows=r;
                for (int row=198; row<=199; row++) {
                    int x,y,wy=display_y(row);
                    assert(wy<1080 && native_y(wy)==row);
                    assert(wide_left_click(display_x(135),wy,&x,&y));
                    assert(x==135 && y==196 && !rim.pending && !point_kind(x,y));
                    assert(wide_left_click(940,wy,&x,&y));
                    int hidden=point_kind(x,y)!=POINT_OFF_LOG;
                    fprintf(stderr,"%s %.1fx rows=%d click=940,%d -> %d,%d hidden=%d walk=%d\n",
                        game.tag,zoom/4.,rows,wy,x,y,hidden,rim.pending);
                    bad+=hidden || y!=196 || rim.pending;
                }
            }
        }
    }
    assert(!bad);
    puts("wide ground on the bottom rows beside the log tests passed");
    return 0;
}
