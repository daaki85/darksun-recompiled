/* The pointer over the wide view's own drawings (wide_pointer.h). */
#include "wide_pointer.h"
#include <string.h>

void wide_pointer_track(WidePointer *p, const uint8_t *live, const uint8_t *pointer, int mx, int my)
{
    int left = 320, top = 200, right = -1, bottom = -1;
    for (int i = 0; i < 64000; i++) {
        if (!pointer[i]) {
            p->clean[i] = live[i];
            continue;
        }
        if (!p->have_clean) p->clean[i] = live[i];
        int x = i % 320, y = i / 320;
        if (x < left) left = x;
        if (x > right) right = x;
        if (y < top) top = y;
        if (y > bottom) bottom = y;
    }
    p->have_clean = 1;
    p->seen = right >= 0 && right - left < WIDE_POINTER_MAX && bottom - top < WIDE_POINTER_MAX;
    /* No pointer in this picture (hidden, or not drawn yet), or one cut by the screen's edge
     * (the mouse left over the edge: a sliver of it): keep the last shape. */
    if (!p->seen) return;
    if (p->have_shape && (left == 0 || top == 0 || right == 319 || bottom == 199)) return;
    memset(p->mask, 0, sizeof p->mask);
    for (int y = top; y <= bottom; y++)
        for (int x = left; x <= right; x++) {
            p->mask[y-top][x-left] = pointer[y*320 + x] != 0;
            p->shape[y-top][x-left] = live[y*320 + x];
        }
    p->dx = left - mx;
    p->dy = top - my;
    p->have_shape = 1;
}

void wide_pointer_hide(const WidePointer *p, const uint8_t *live, const uint8_t *pointer,
                       uint8_t *out, uint8_t *no_pointer)
{
    for (int i = 0; i < 64000; i++) out[i] = pointer[i] && p->have_clean ? p->clean[i] : live[i];
    memset(no_pointer, 0, 64000);
}

void wide_pointer_draw(const WidePointer *p, uint32_t *dst, int w, int h, const uint32_t *palette,
                       int x, int y, int scale)
{
    if (!p->have_shape || scale < 1) return;
    for (int sy = 0; sy < WIDE_POINTER_MAX; sy++)
        for (int sx = 0; sx < WIDE_POINTER_MAX; sx++) {
            if (!p->mask[sy][sx]) continue;
            int left = x + (p->dx + sx)*scale, top = y + (p->dy + sy)*scale;
            for (int r = 0; r < scale; r++) {
                if (top + r < 0 || top + r >= h) continue;
                for (int c = 0; c < scale; c++)
                    if (left + c >= 0 && left + c < w) dst[(top + r)*w + left + c] = palette[p->shape[sy][sx]];
            }
        }
}

void wide_pointer_track_box(WidePointer *p, const uint8_t *live, uint8_t *pointer,
                            int bx, int by, int bw, int bh, int mx, int my)
{
    if (bw > WIDE_POINTER_MAX) bw = WIDE_POINTER_MAX;
    if (bh > WIDE_POINTER_MAX) bh = WIDE_POINTER_MAX;
    memset(pointer, 0, 64000);
    int inside = 0;
    p->frame++;
    for (int i = 0; i < 64000; i++) {
        int x = i % 320, y = i / 320;
        int in = x >= bx && x < bx + bw && y >= by && y < by + bh;
        if (!in || !p->have_clean) { p->clean[i] = live[i]; p->clean_at[i] = p->frame; continue; }
        /* Under a pointer that has rested there a while (since the screen came up), what is
         * under it is not known: left as it is, neither hidden nor taken for the pointer. */
        if (p->frame - p->clean_at[i] > WIDE_POINTER_STALE) continue;
        if (live[i] != p->clean[i]) { pointer[i] = 1; inside++; }
    }
    p->have_clean = 1;
    p->seen = inside > 0;
    if (inside) wide_pointer_track(p, live, pointer, mx, my);
}
