#ifndef DS_WIDE_LAYOUT_H
#define DS_WIDE_LAYOUT_H

/* Coordinates on the 1920x1080 SDL logical canvas. The first region wins.
 * The same rectangles are traversed in reverse for painting. */
typedef struct {
    int x, y, w, h;
} PanelRect;

typedef struct {
    PanelRect guest, display;
} PanelRegion;

typedef struct {
    PanelRegion regions[16];
    unsigned count;
} PanelLayout;

/* The 468 x 226 inventory face extends the native 320 x 200 stone. Both
 * folds meet on the same texel. Only the outer bounds get an outside bevel. */
static inline unsigned inventory_stone_offset(int x,int y)
{
    int sx=x<232 ? x : x<306 ? 463-x : x-148;
    int sy=y<179 ? y : y<192 ? 357-y : y-26;
    return (unsigned)(320*sy+sx);
}

static inline int panel_contains(PanelRect r, int x, int y)
{
    return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
}

static inline int panel_hit(const PanelLayout *layout, int x, int y, int *gx, int *gy)
{
    for (unsigned i = 0; i < layout->count; i++) {
        PanelRegion region = layout->regions[i];
        PanelRect d = region.display, g = region.guest;
        if (!panel_contains(d, x, y)) continue;
        *gx = g.x + (x-d.x)*g.w/d.w;
        *gy = g.y + (y-d.y)*g.h/d.h;
        return 1;
    }
    return 0;
}

#endif
