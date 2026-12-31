#include "own_colors.h"
#include "wide_windows.h"
#include <string.h>

void window_steps(WindowSteps *steps, const uint8_t *live)
{
    if (!live) { memset(steps->count, 0, sizeof steps->count); return; }
    for (int i = 0; i < 64000; i++) {
        int n = steps->count[i], k = 0;
        if (n && steps->colour[0][i] == live[i]) continue;
        while (k < n && steps->colour[k][i] != live[i]) k++;
        if (k == n) {                               /* (a new one: the oldest goes) */
            if (n < WINDOW_STEPS) steps->count[i] = (uint8_t)(n+1);
            else k = n-1;
        }
        for (; k; k--) steps->colour[k][i] = steps->colour[k-1][i];
        steps->colour[0][i] = live[i];
    }
}

/* Half of box A or more is under one of BOXES. */
static int covered(PanelRect a, const PanelRect *boxes, unsigned count)
{
    for (unsigned i = 0; i < count; i++) {
        PanelRect b = boxes[i];
        int w = (a.x+a.w < b.x+b.w ? a.x+a.w : b.x+b.w) - (a.x > b.x ? a.x : b.x);
        int h = (a.y+a.h < b.y+b.h ? a.y+a.h : b.y+b.h) - (a.y > b.y ? a.y : b.y);
        if (w > 0 && h > 0 && 2*w*h >= a.w*a.h) return 1;
    }
    return 0;
}

int window_filling(WindowFill *fill, const uint8_t *live, const PanelRect *boxes, unsigned count, uint64_t now)
{
    PanelRect fresh[WINDOW_FILL_BOXES];
    unsigned opened = 0, waits = 0;
    for (unsigned i = 0; i < count; i++) if (!covered(boxes[i], fill->boxes, fill->count)) fresh[opened++] = boxes[i];
    if (opened || memcmp(fill->last, live, sizeof fill->last)) fill->changed = now;
    /* (one waited for from before: until it is drawn, closed, or under a new one) */
    for (unsigned i = 0; i < fill->waits; i++) {
        if (!covered(fill->fresh[i], boxes, count) || covered(fill->fresh[i], fresh, opened)) continue;
        fill->fresh[waits] = fill->fresh[i];
        fill->since[waits++] = fill->since[i];
    }
    for (unsigned i = 0; i < opened && waits < WINDOW_FILL_BOXES; i++) {
        PanelRect b = fresh[i];
        for (int y = b.y; y < b.y+b.h; y++) memcpy(fill->before + y*320+b.x, fill->last + y*320+b.x, (size_t)b.w);
        fill->fresh[waits] = b;
        fill->since[waits++] = now;
    }
    fill->count = count;
    if (count) memcpy(fill->boxes, boxes, count * sizeof *boxes);
    memcpy(fill->last, live, sizeof fill->last);
    fill->waits = 0;
    for (unsigned i = 0; i < waits; i++) {
        PanelRect b = fill->fresh[i];
        int left = 0, all = b.w*b.h;
        for (int y = b.y; y < b.y+b.h; y++) for (int x = b.x; x < b.x+b.w; x++) left += fill->before[y*320+x] == live[y*320+x];
        /* (some dots are the same by chance in any two pictures: under a twentieth, the box is whole) */
        if (now - fill->since[i] >= WINDOW_FILL_US ||
            !(10*left > 9*all || (20*left > all && now - fill->changed < WINDOW_FILL_STILL_US))) continue;
        fill->fresh[fill->waits] = b;
        fill->since[fill->waits++] = fill->since[i];
    }
    return fill->waits != 0;
}

/* The page kept from before the windows just opened in STACK without them, and the pages for the next one to open. */
static void keep_lead(WindowLift *lift, const uint8_t *live, const WindowStack *stack, uint64_t now)
{
    unsigned count = stack->count, was = lift->last.count;
    int opened = count > was && was && !memcmp(stack->boxes + count - was, lift->last.boxes, was * sizeof *stack->boxes);
    if (opened && lift->leads == 2) for (unsigned k = 0; k < count - was; k++) {
        PanelRect b = stack->boxes[k];
        int x0 = b.x < 0 ? 0 : b.x, x1 = b.x+b.w < 320 ? b.x+b.w : 320, all = 0, same = 0;
        for (int y = b.y < 0 ? 0 : b.y; y < b.y+b.h && y < 200; y++)
            for (int x = x0; x < x1; x++) { all++; same += lift->pages[was][y*320+x] == live[y*320+x]; }
        if (2*same > all) for (int y = b.y < 0 ? 0 : b.y; y < b.y+b.h && y < 200; y++)      /* (drawn already) */
            memcpy(lift->pages[was] + y*320+x0, lift->lead[0] + y*320+x0, (size_t)(x1-x0));
    }
    if (count != was || memcmp(stack->boxes, lift->last.boxes, count * sizeof *stack->boxes)) lift->leads = 0;
    if (!count || (lift->leads && now - lift->lead_since < WINDOW_LEAD_US)) return;
    if (lift->leads) memcpy(lift->lead[0], lift->lead[1], sizeof lift->lead[0]);
    memcpy(lift->lead[1], live, sizeof lift->lead[1]);
    if (lift->leads < 2) lift->leads++;
    lift->lead_since = now;
}

int window_lifting(WindowLift *lift, const uint8_t *live, const WindowStack *stack, uint64_t now)
{
    unsigned count = stack->count, was = lift->last.count, closed = was > count ? was - count : 0;
    int same = count + closed == was && (!count || !memcmp(stack->boxes, lift->last.boxes + closed, count * sizeof *stack->boxes));
    if (!count || !same) lift->waits = 0;       /* (none left, or another one opened: it shows at once) */
    else if (closed) {
        static uint8_t mask[64000];
        window_mask(stack, live, NULL, NULL, mask);
        for (int i = 0; i < 64000; i++) lift->left[i] = lift->waits && lift->left[i] && mask[i];    /* (one closed just before) */
        for (unsigned k = 0; k < closed; k++) {
            PanelRect b = lift->last.boxes[k];
            for (int y = b.y < 0 ? 0 : b.y; y < b.y+b.h && y < 200; y++)
                for (int i = y*320 + (b.x < 0 ? 0 : b.x); i < y*320 + (b.x+b.w < 320 ? b.x+b.w : 320); i++)
                    if (mask[i] && !lift->left[i] && lift->pages[was][i] != lift->pages[count][i]) {
                        lift->left[i] = 1;
                        lift->drawn[i] = lift->pages[was][i];
                    }
        }
        lift->waits = 1;
        lift->since = now;
    }
    keep_lead(lift, live, stack, now);
    if (count) lift->last = *stack;
    else lift->last.count = 0;
    if (lift->waits) {
        int all = 0, left = 0;
        for (int i = 0; i < 64000; i++) if (lift->left[i]) { all++; left += live[i] == lift->drawn[i]; }
        if (20*left > all && now - lift->since < WINDOW_FILL_US) return 1;
        lift->waits = 0;
    }
    int all = 0, back = 0, box = 0;
    if (count > 1 && same && !closed) {
        PanelRect b = stack->boxes[0];
        const uint8_t *top = lift->pages[count], *under = lift->pages[count-1];
        for (int y = b.y < 0 ? 0 : b.y; y < b.y+b.h && y < 200; y++)
            for (int i = y*320 + (b.x < 0 ? 0 : b.x); i < y*320 + (b.x+b.w < 320 ? b.x+b.w : 320); i++) {
                box++;
                if (top[i] != under[i]) { all++; back += live[i] == under[i]; }
            }
    }
    if (2*all >= box && 8*back > all) {
        if (!lift->covered) lift->covered_since = now;
        lift->covered = 1;
        if (now - lift->covered_since < WINDOW_FILL_US) return 1;
    }
    lift->covered = 0;
    if (count) memcpy(lift->pages[count], live, sizeof lift->pages[count]);
    return 0;
}

static int step_before(const WindowSteps *steps, int i, uint8_t colour)
{
    for (int k = 0; steps && k < steps->count[i]; k++) if (steps->colour[k][i] == colour) return 1;
    return 0;
}

void window_mask(const WindowStack *stack, const uint8_t *live, const uint16_t *before, const WindowSteps *steps, uint8_t *mask)
{
    memset(mask, 0, 64000);
    for (unsigned i = 0; i < stack->count && i < WINDOW_STACK; i++) {
        PanelRect b = stack->boxes[i];
        int shadow = stack->bare[i] ? 0 : WINDOW_SHADOW;
        int x0 = b.x-shadow, y0 = b.y-shadow;
        int x1 = b.x+b.w+shadow, y1 = b.y+b.h+shadow;
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 > 320) x1 = 320;
        if (y1 > 200) y1 = 200;
        for (int y = y0; y < y1; y++) memset(mask+y*320+x0, 1, (size_t)(x1-x0 > 0 ? x1-x0 : 0));
    }
    if (!before) return;
    /* (the boxes themselves, without their shadow: under the pointer, see SAME) */
    static uint8_t inside[64000];           /* 1, or 2 where the window is over the HUD */
    memset(inside, 0, sizeof inside);
    for (unsigned i = 0; i < stack->count && i < WINDOW_STACK; i++) {
        PanelRect b = stack->boxes[i];
        for (int y = b.y < 0 ? 0 : b.y; y < b.y+b.h && y < 200; y++)
            for (int x = b.x < 0 ? 0 : b.x; x < b.x+b.w && x < 320; x++) {
                /* (a menu's box holds its own drop shadow, down and to the right: the corners
                 * that leaves at the top right and the bottom left are the map's) */
                int right = b.x+b.w-x <= WINDOW_NOTCH, left = x-b.x < WINDOW_NOTCH;
                int top = y-b.y < WINDOW_NOTCH, foot = b.y+b.h-y <= WINDOW_NOTCH;
                if (stack->bare[i] || b.w == 320 || !((right && top) || (left && foot)))
                    inside[y*320+x] = stack->over_hud[i] ? 2 : inside[y*320+x] ? inside[y*320+x] : 1;
            }
    }
    static uint16_t queue[64000];
    unsigned head = 0, tail = 0;
    /* Still the map: the same as before (the game's own HUD in a box never is: kept). Where the
     * pointer was, in the drop shadow, always; in a box itself only if it shows the map's pixel
     * from under the pointer (WINDOW_UNDER_POINTER): the Look box opens beside the creature the
     * eye was on, and the eye's square, taken for map, cut a bite out of the box's edge. */
#define SAME(i) (before[i] == 0xFFFF ? 1 : \
                 before[i] & WINDOW_HUD ? inside[i] != 1 && (before[i] & 0xFF) == live[i] : \
                 before[i] & WINDOW_UNDER_POINTER ? \
                     !inside[i] || (before[i] & 0xFF) == live[i] : \
                 before[i] == live[i] || step_before(steps, i, live[i]))
    for (int y = 0; y < 200; y++) for (int x = 0; x < 320; x++) {
        int i = y*320+x;
        if (!mask[i] || !SAME(i)) continue;
        int edge = x == 0 || y == 0 || x == 319 || y == 199 ||
                   !mask[i-1] || !mask[i+1] || !mask[i-320] || !mask[i+320];
        if (edge) { mask[i] = 0; queue[tail++] = (uint16_t)i; }
    }
    while (head < tail) {
        int i = queue[head++], x = i % 320;
        int next[4] = { x > 0 ? i-1 : -1, x < 319 ? i+1 : -1, i >= 320 ? i-320 : -1, i < 63680 ? i+320 : -1 };
        for (int k = 0; k < 4; k++) {
            int n = next[k];
            if (n < 0 || !mask[n] || !SAME(n)) continue;
            mask[n] = 0;
            queue[tail++] = (uint16_t)n;
        }
    }
#undef SAME
}

void window_margin(const WindowStack *stack, const uint32_t *palette, const uint8_t *live, uint8_t *mask)
{
    static uint8_t boxed[64000];
    memset(boxed, 0, sizeof boxed);
    for (unsigned i = 0; i < stack->count && i < WINDOW_STACK; i++) {
        PanelRect b = stack->boxes[i];
        for (int y = b.y < 0 ? 0 : b.y; y < b.y+b.h && y < 200; y++)
            for (int x = b.x < 0 ? 0 : b.x; x < b.x+b.w && x < 320; x++) boxed[y*320+x] = 1;
    }
    for (int i = 0; i < 64000; i++)
        if (mask[i] && !boxed[i] && palette[live[i]] & 0xffffff) mask[i] = 0;
}

/* What still stands alone in box B's shadow (its right and bottom DEEP pixels), joined to neither the window nor
 * another one: the map, changed since the last picture without a window (a fighter's hair, by END MOVE). */
static void drop_scraps(PanelRect b, int deep, uint8_t *mask)
{
    static uint8_t kept[64000];
    static uint16_t queue[64000];
    int right = b.x+b.w-1, foot = b.y+b.h-1;
    unsigned head = 0, tail = 0;
    memset(kept, 0, sizeof kept);
    for (int y = 0; y < 200; y++) for (int x = 0; x < 320; x++) {
        int inside = x >= b.x && x <= right && y >= b.y && y <= foot;
        if (mask[y*320+x] == 1 && !(inside && (x >= right-deep || y >= foot-deep)))
            kept[y*320+x] = 1, queue[tail++] = (uint16_t)(y*320+x);
    }
    while (head < tail) {
        int at = queue[head++], x = at % 320;
        int next[4] = { x > 0 ? at-1 : -1, x < 319 ? at+1 : -1, at >= 320 ? at-320 : -1, at < 63680 ? at+320 : -1 };
        for (int k = 0; k < 4; k++)
            if (next[k] >= 0 && mask[next[k]] == 1 && !kept[next[k]])
                kept[next[k]] = 1, queue[tail++] = (uint16_t)next[k];
    }
    for (int y = b.y; y <= foot; y++) for (int x = b.x; x <= right; x++) {
        int at = y*320+x;
        if (mask[at] != 1 || kept[at]) continue;
        mask[at] = (x > b.x && mask[at-1] == 2) || (x < right && mask[at+1] == 2) || (y > b.y && mask[at-320] == 2) ? 2 : 0;
    }
}

/* The games' own shadow in box B: pure black, from the box's right and bottom sides inwards. Only a box that leaves
 * the map in the corners its shadow is moved from (top right, bottom left) holds one. */
static void shade_box(PanelRect b, const uint32_t *palette, const uint8_t *live, uint8_t *mask)
{
    enum { DEEP = WINDOW_SHADOW+6 };
    int right = b.x+b.w-1, foot = b.y+b.h-1;
    if (b.w >= 320 || b.x < 0 || b.y < 0 || right > 319 || foot > 199) return;
    if (mask[b.y*320+right] == 1 || mask[foot*320+b.x] == 1) return;
    static uint16_t queue[64000];
    unsigned head = 0, tail = 0;
    for (int y = b.y; y <= foot; y++) queue[tail++] = (uint16_t)(y*320+right);
    for (int x = b.x; x < right; x++) queue[tail++] = (uint16_t)(foot*320+x);
    unsigned edge = tail;
    for (unsigned i = tail = 0; i < edge; i++) {
        int at = queue[i];
        if (mask[at] == 1 && !(palette[live[at]] & 0xffffff)) { mask[at] = 2; queue[tail++] = (uint16_t)at; }
        else if (!mask[at]) queue[tail++] = (uint16_t)at;           /* (the map in a cut corner: on through it) */
    }
    while (head < tail) {
        int at = queue[head++], x = at % 320, y = at / 320;
        int next[4] = { x > b.x ? at-1 : -1, x < right ? at+1 : -1, y > b.y ? at-320 : -1, y < foot ? at+320 : -1 };
        for (int k = 0; k < 4; k++) {
            int n = next[k];
            if (n < 0 || mask[n] != 1 || palette[live[n]] & 0xffffff ||
                (n % 320 < right-DEEP && n / 320 < foot-DEEP)) continue;
            mask[n] = 2;
            queue[tail++] = (uint16_t)n;
        }
    }
    if (tail) drop_scraps(b, DEEP, mask);
}

void window_shade(const WindowStack *stack, const uint32_t *palette, const uint8_t *live, uint8_t *mask)
{
    static uint8_t boxed[64000];
    memset(boxed, 0, sizeof boxed);
    for (unsigned i = 0; i < stack->count && i < WINDOW_STACK; i++) {
        PanelRect b = stack->boxes[i];
        for (int y = b.y < 0 ? 0 : b.y; y < b.y+b.h && y < 200; y++)
            for (int x = b.x < 0 ? 0 : b.x; x < b.x+b.w && x < 320; x++) boxed[y*320+x] = 1;
    }
    for (int i = 0; i < 64000; i++)
        if (mask[i] && !boxed[i] && !(palette[live[i]] & 0xffffff)) mask[i] = 2;
    /* (the top one's alone: a shadow under another window's box would be looked for in that box) */
    if (stack->count) shade_box(stack->boxes[0], palette, live, mask);
}

void window_outline(uint8_t *shape, uint8_t *mask, const PanelRect *box, uint64_t *at, uint64_t now, unsigned ms)
{
    int outlined = 0;
    for (int i = 0; i < 64000; i++) outlined += shape[i];
    if (2*outlined < box->w*box->h) *at = now;
    for (int i = 0; i < 64000; i++)
        if (now - *at < ms) shape[i] |= mask[i];
        else mask[i] &= shape[i];
}

void window_paint(uint32_t *dst, const uint32_t *palette, const uint8_t *live,
                  const uint8_t *mask)
{
    for (int i = 0; i < 64000; i++) {
        if (!mask[i]) continue;
        int x0 = WINDOW_LEFT + i % 320 * WINDOW_SCALE, y0 = WINDOW_TOP + i / 320 * WINDOW_SCALE;
        uint32_t colour = palette[own_ink_in(live, (unsigned)i)];
        int shade = mask[i] == 2;
        for (int y = y0; y < y0+WINDOW_SCALE; y++) {
            if (y < 0 || y >= 1080) continue;
            for (int x = x0; x < x0+WINDOW_SCALE; x++)
                if (x >= 0 && x < 1920)
                    dst[y*1920+x] = shade ? 0xff000000u | (dst[y*1920+x] >> 1 & 0x7f7f7f) : colour;
        }
    }
}
