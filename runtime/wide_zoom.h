#ifndef DS_WIDE_ZOOM_H
#define DS_WIDE_ZOOM_H

/* The wide map's zoom, in quarters of a canvas pixel per map pixel: 12 is
 * the 3x of 640x360 on the 1920x1080 canvas. The crop is the part of the
 * world shown at that zoom, drawn from 320x200 pages of the game's own
 * whole-view routine. Pure arithmetic, shared with tests/wide_zoom.c. */
enum { ZOOM_CANVAS_W = 1920, ZOOM_CANVAS_H = 1080, ZOOM_DEFAULT = 12, ZOOM_LEVELS = 5 };

static const int zoom_levels[ZOOM_LEVELS] = { 8, 10, 12, 16, 20 };   /* 2x 2.5x 3x 4x 5x */

static inline int zoom_crop_w(int zoom) { return ZOOM_CANVAS_W*4/zoom; }
static inline int zoom_crop_h(int zoom) { return ZOOM_CANVAS_H*4/zoom; }

/* The nearest level to a setting (dsun.ini's zoom=2.5 is 10 quarters). */
static inline int zoom_nearest(int quarters)
{
    int best = ZOOM_DEFAULT;
    for (int i = 0; i < ZOOM_LEVELS; i++) {
        int d = zoom_levels[i] - quarters, b = best - quarters;
        if ((d < 0 ? -d : d) < (b < 0 ? -b : b)) best = zoom_levels[i];
    }
    return best;
}

/* One level in (steps > 0) or out (steps < 0), held at the ends. */
static inline int zoom_step(int zoom, int steps)
{
    int i = 0;
    while (i < ZOOM_LEVELS-1 && zoom_levels[i] < zoom) i++;
    i += steps;
    return zoom_levels[i < 0 ? 0 : i >= ZOOM_LEVELS ? ZOOM_LEVELS-1 : i];
}

/* Pages along one side: as few 320 (or 200) pages as cover the crop, the
 * first at the crop's edge and the last at its far edge, so the strip a
 * camera move exposes always lies inside the outermost page. */
static inline int zoom_pages(int crop, int page) { return crop <= page ? 1 : crop <= 2*page ? 2 : 3; }
static inline int zoom_page_origin(int i, int pages, int crop, int page)
{
    return pages == 1 ? 0 : i*(crop-page)/(pages-1);
}

/* Canvas <-> crop coordinates. A canvas pixel shows crop pixel X*4/zoom; a
 * crop pixel's first canvas pixel is the smallest X that maps to it. */
static inline int zoom_to_crop(int canvas, int zoom) { return canvas*4/zoom; }
static inline int zoom_to_canvas(int crop, int zoom) { return (crop*zoom+3)/4; }

#endif
