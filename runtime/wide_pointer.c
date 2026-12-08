/* The pointer over the wide view's own drawings (wide_pointer.h). */
#include "wide_pointer.h"
#include <stdlib.h>
#include <string.h>

/* (track_box's: a pixel under the box whose picture is not known; neither pointer nor clean) */
enum { UNKNOWN = 2, MATCHED = 3 };   /* (MATCHED: of the shape's colour, until most of it is) */
/* (wide_pointer_strays': a copy away from where the game says it drew it; what was under it unknown) */
enum { STRAY = 4 };

static void track(WidePointer *p, const uint8_t *live, const uint8_t *pointer, int mx, int my, int marked);

void wide_pointer_track(WidePointer *p, const uint8_t *live, const uint8_t *pointer, int mx, int my)
{
    p->frame++;
    track(p, live, pointer, mx, my, 1);
}

/* A whole shape the game drew marked joins the known ones (the oldest makes room). */
static void know(WidePointer *p)
{
    for (int k = 0; k < p->known_count; k++) {
        const WidePointerShape *s = &p->known[k];
        if (s->ox == p->ox && s->oy == p->oy && !memcmp(s->mask, p->mask, sizeof s->mask)) {
            int same = 1;
            for (int y = 0; y < WIDE_POINTER_MAX && same; y++)
                for (int x = 0; x < WIDE_POINTER_MAX; x++)
                    if (s->mask[y][x] && s->shape[y][x] != p->shape[y][x]) { same = 0; break; }
            if (same) return;
        }
    }
    WidePointerShape *s = &p->known[p->known_next];
    memcpy(s->shape, p->shape, sizeof s->shape);
    memcpy(s->mask, p->mask, sizeof s->mask);
    s->ox = p->ox;
    s->oy = p->oy;
    p->known_next = (p->known_next + 1) % WIDE_POINTER_KNOWN;
    if (p->known_count < WIDE_POINTER_KNOWN) p->known_count++;
}

/* The known shape the picture has where the game says it drew its pointer (AT_X, AT_Y): of its
 * pixels on the screen, at least 7 in 8 and four or more; the one with most such wins. */
static const WidePointerShape *known_here(const WidePointer *p, const uint8_t *live)
{
    const WidePointerShape *best = NULL;
    int best_matched = 0;
    for (int k = 0; k < p->known_count; k++) {
        const WidePointerShape *s = &p->known[k];
        int on_screen = 0, matched = 0;
        for (int y = 0; y < WIDE_POINTER_MAX; y++)
            for (int x = 0; x < WIDE_POINTER_MAX; x++) {
                if (!s->mask[y][x]) continue;
                int sx = p->at_x + s->ox + x, sy = p->at_y + s->oy + y;
                if (sx < 0 || sy < 0 || sx >= 320 || sy >= 200) continue;
                on_screen++;
                matched += live[sy*320 + sx] == s->shape[y][x];
            }
        if (matched >= 4 && matched*8 >= on_screen*7 && matched > best_matched) { best = s; best_matched = matched; }
    }
    return best;
}

/* The pointer's pixels that make one copy of it: the group of POINTER's pixels (each within
 * WIDE_POINTER_JOIN of the next) nearest where the game says it drew it. The game can be caught
 * with its arrow drawn twice in one picture (at its new place before it has taken it from the
 * old), both marked: taken whole, that pair was the shape, and ours was drawn as two arrows a
 * fixed distance apart wherever the mouse went (Daaki's Windows video, 8 December). KEEP gets 1
 * on the pixels of the copy kept; returns how many groups there were. */
static int one_copy(const WidePointer *p, const uint8_t *pointer, uint8_t *keep)
{
    static uint16_t group[64000];
    static int list[64000];
    memset(keep, 0, 64000);
    memset(group, 0, sizeof group);
    int groups = 0, best = 0, best_far = 1 << 30;
    for (int i = 0; i < 64000; i++) {
        if (!pointer[i] || pointer[i] == UNKNOWN || group[i]) continue;
        int g = ++groups, n = 0, far = 1 << 30;
        group[i] = (uint16_t)g;
        list[n++] = i;
        for (int k = 0; k < n; k++) {
            int x = list[k] % 320, y = list[k] / 320;
            int d = abs(x - p->at_x) > abs(y - p->at_y) ? abs(x - p->at_x) : abs(y - p->at_y);
            if (d < far) far = d;
            for (int yy = y - WIDE_POINTER_JOIN; yy <= y + WIDE_POINTER_JOIN; yy++)
                for (int xx = x - WIDE_POINTER_JOIN; xx <= x + WIDE_POINTER_JOIN; xx++) {
                    if (xx < 0 || yy < 0 || xx >= 320 || yy >= 200) continue;
                    int j = yy*320 + xx;
                    if (!pointer[j] || pointer[j] == UNKNOWN || group[j]) continue;
                    group[j] = (uint16_t)g;
                    list[n++] = j;
                }
        }
        if (far < best_far) { best_far = far; best = g; }
        if (groups == 65535) break;
    }
    for (int i = 0; i < 64000; i++) keep[i] = best && group[i] == best;
    return groups;
}

static void track(WidePointer *p, const uint8_t *live, const uint8_t *pointer, int mx, int my, int marked)
{
    static uint8_t keep[64000];
    int left = 320, top = 200, right = -1, bottom = -1, changed = 0;
    if (one_copy(p, pointer, keep) > 1) p->split++;
    for (int i = 0; i < 64000; i++) {
        if (pointer[i] == UNKNOWN) continue;
        if (!pointer[i]) {
            changed += p->have_clean && live[i] != p->clean[i];
            p->clean[i] = live[i];
            p->clean_at[i] = p->frame;   /* (for the box way, should the mark go) */
            continue;
        }
        if (!p->have_clean) p->clean[i] = live[i];
        if (!keep[i]) continue;          /* (another copy: neither shape nor what lies under it) */
        int x = i % 320, y = i / 320;
        if (x < left) left = x;
        if (x > right) right = x;
        if (y < top) top = y;
        if (y > bottom) bottom = y;
    }
    if (changed > WIDE_POINTER_NEW_PICTURE) p->new_picture = p->frame;
    p->have_clean = 1;
    p->seen = right >= 0 && right - left < WIDE_POINTER_MAX && bottom - top < WIDE_POINTER_MAX;
    /* No pointer in this picture (hidden, or not drawn yet), or one cut by the screen's edge
     * (the mouse left over the edge: a sliver of it): keep the last shape. */
    if (!p->seen) return;
    if (p->have_shape && (left == 0 || top == 0 || right == 319 || bottom == 199)) return;
    memset(p->mask, 0, sizeof p->mask);
    for (int y = top; y <= bottom; y++)
        for (int x = left; x <= right; x++) {
            p->mask[y-top][x-left] = keep[y*320 + x];
            p->shape[y-top][x-left] = live[y*320 + x];
        }
    p->dx = left - mx;
    p->dy = top - my;
    p->ox = left - p->at_x;
    p->oy = top - p->at_y;
    p->have_shape = p->have_place = 1;
    if (marked && left > 0 && top > 0 && right < 319 && bottom < 199) know(p);
}

/* Whether OTHER (the page not on show) holds the picture on show around the pointer's pixels:
 * of the pixels in the box round them (WIDE_POINTER_OTHER_ROOM wider each way) that are not the
 * pointer's, nearly all the same in both. Then what lies under the pointer is OTHER's there. */
static int other_agrees(const uint8_t *live, const uint8_t *pointer, const uint8_t *other, const uint8_t *other_tag)
{
    int left = 320, top = 200, right = -1, bottom = -1;
    for (int i = 0; i < 64000; i++) {
        if (!pointer[i]) continue;
        int x = i % 320, y = i / 320;
        if (x < left) left = x;
        if (x > right) right = x;
        if (y < top) top = y;
        if (y > bottom) bottom = y;
    }
    if (right < 0 || right - left >= 2*WIDE_POINTER_MAX || bottom - top >= 2*WIDE_POINTER_MAX) return 0;
    int around = 0, same = 0, under = 0;
    for (int y = top - WIDE_POINTER_OTHER_ROOM; y <= bottom + WIDE_POINTER_OTHER_ROOM; y++)
        for (int x = left - WIDE_POINTER_OTHER_ROOM; x <= right + WIDE_POINTER_OTHER_ROOM; x++) {
            if (x < 0 || y < 0 || x >= 320 || y >= 200) continue;
            int i = y*320 + x;
            if (pointer[i]) { under += !other_tag[i] && other[i] != live[i]; continue; }
            around++;
            same += other[i] == live[i];
        }
    /* (and the pointer not there too: OTHER differs where it is, untagged) */
    return around >= 64 && same*32 >= around*31 && under > 0;
}

void wide_pointer_hide(const WidePointer *p, const uint8_t *live, const uint8_t *pointer,
                       uint8_t *out, uint8_t *no_pointer)
{
    wide_pointer_hide_from(p, live, pointer, NULL, NULL, out, no_pointer);
}

void wide_pointer_hide_from(const WidePointer *p, const uint8_t *live, const uint8_t *pointer,
                            const uint8_t *other, const uint8_t *other_tag, uint8_t *out, uint8_t *no_pointer)
{
    /* The page not on show with the same picture around the pointer has what lies under one
     * resting there since the picture changed: a screen opened by a key from the game's menu,
     * the mouse still (the game's arrow drawn on the shown page only). Without it, the row's
     * nearest pixels smeared the letters it rested on ("GYT?KA", 8 December). */
    int from_other = other && other_tag && other_agrees(live, pointer, other, other_tag);
    for (int i = 0; i < 64000; i++) {
        if (!pointer[i] || !p->have_clean) { out[i] = live[i]; continue; }
        if (pointer[i] != STRAY && p->clean_at[i] >= p->new_picture) { out[i] = p->clean[i]; continue; }
        if (from_other && !other_tag[i]) { out[i] = other[i]; continue; }
        /* Under a pointer resting there since the picture changed, nothing is known: the
         * nearest picture beside it in its row (the old picture would show through) */
        int x = i % 320, j = -1;
        for (int d = 1; d < 320 && j < 0; d++) {
            if (x - d >= 0 && !pointer[i - d]) j = i - d;
            else if (x + d < 320 && !pointer[i + d]) j = i + d;
        }
        out[i] = j >= 0 ? live[j] : live[i];
    }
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
    int inside = 0, changed = 0, matched = 0, shape_pixels = 0;
    /* Its shape is learnt only from a pointer just moved (the game drew it afresh, over what
     * the picture had there a moment before); one resting there is known by that shape alone,
     * as what changes under it then (a figure walking past, a scene drawn in) is not it. */
    int moved = !p->have_place || bx + 1 != p->at_x || by + 1 != p->at_y;
    /* Nor from a picture that also changed right around the box (outside where the pointer
     * was a picture before): the game redrew what is under it too (a reply line lit up
     * where the pointer came onto it), and that change is not the pointer. */
    if (moved && p->have_clean && p->have_place) {
        int around = 0, ax = p->at_x - 1, ay = p->at_y - 1;
        for (int y = by - WIDE_POINTER_AROUND; y < by + bh + WIDE_POINTER_AROUND; y++)
            for (int x = bx - WIDE_POINTER_AROUND; x < bx + bw + WIDE_POINTER_AROUND; x++) {
                if (x < 0 || y < 0 || x >= 320 || y >= 200) continue;
                if (x >= bx && x < bx + bw && y >= by && y < by + bh) continue;
                if (x >= ax && x < ax + bw && y >= ay && y < ay + bh) continue;
                around += live[y*320 + x] != p->clean[y*320 + x];
            }
        if (around >= WIDE_POINTER_AROUND) moved = 0;
    }
    p->at_x = bx + 1;   /* (the box starts a pixel above and left of where the game drew it) */
    p->at_y = by + 1;
    p->frame++;
    /* A new picture (a fade, another screen) also changes what lies under the pointer, unseen:
     * what the box held before it no longer says what is under it. */
    for (int i = 0; i < 64000 && p->have_clean; i++) {
        int x = i % 320, y = i / 320;
        if (!(x >= bx && x < bx + bw && y >= by && y < by + bh) && live[i] != p->clean[i]) changed++;
    }
    if (changed > WIDE_POINTER_NEW_PICTURE) p->new_picture = p->frame;
    if (p->known_count) {
        /* A shape the game drew marked, whole where it says it drew it: that is the pointer,
         * and the rest of the box is picture. */
        const WidePointerShape *s = known_here(p, live);
        if (s) {
            memcpy(p->shape, s->shape, sizeof p->shape);
            memcpy(p->mask, s->mask, sizeof p->mask);
            p->ox = s->ox;
            p->oy = s->oy;
            p->dx = p->at_x + p->ox - mx;
            p->dy = p->at_y + p->oy - my;
            p->have_shape = p->have_place = 1;
            for (int y = 0; y < WIDE_POINTER_MAX; y++)
                for (int x = 0; x < WIDE_POINTER_MAX; x++) {
                    int sx = p->at_x + p->ox + x, sy = p->at_y + p->oy + y;
                    if (p->mask[y][x] && sx >= 0 && sy >= 0 && sx < 320 && sy < 200) pointer[sy*320 + sx] = 1;
                }
            for (int i = 0; i < 64000; i++)
                if (!pointer[i]) { p->clean[i] = live[i]; p->clean_at[i] = p->frame; }
            p->have_clean = 1;
            p->seen = 1;
            return;
        }
    }
    for (int i = 0; i < 64000; i++) {
        int x = i % 320, y = i / 320;
        int in = x >= bx && x < bx + bw && y >= by && y < by + bh;
        if (!in || !p->have_clean) { p->clean[i] = live[i]; p->clean_at[i] = p->frame; continue; }
        if (moved && p->clean_at[i] >= p->new_picture) {
            if (live[i] != p->clean[i]) { pointer[i] = 1; inside++; }
            else p->clean_at[i] = p->frame;
            continue;
        }
        /* By its shape where the game drew it; the rest left as it is, neither hidden nor
         * taken for what lies under the pointer */
        int sx = x - p->at_x - p->ox, sy = y - p->at_y - p->oy;
        int on_shape = p->have_shape && sx >= 0 && sy >= 0 && sx < WIDE_POINTER_MAX && sy < WIDE_POINTER_MAX &&
                       p->mask[sy][sx];
        shape_pixels += on_shape;
        if (on_shape && live[i] == p->shape[sy][sx]) { pointer[i] = MATCHED; matched++; }
        else if (live[i] == p->clean[i] && p->clean_at[i] >= p->new_picture) p->clean_at[i] = p->frame;
        else pointer[i] = UNKNOWN;
    }
    /* (most of the shape, or it is another pointer now, or none, and a few pixels of the
     * picture happened to be its colours) */
    int shape_found = matched > 0 && matched*4 >= shape_pixels*3;
    for (int y = by < 0 ? 0 : by; y < by + bh && y < 200; y++)
        for (int x = bx < 0 ? 0 : bx; x < bx + bw && x < 320; x++)
            if (pointer[y*320 + x] == MATCHED) pointer[y*320 + x] = shape_found ? 1 : UNKNOWN;
    if (shape_found) inside += matched;
    p->have_clean = 1;
    p->seen = inside > 0;
    /* (with known shapes, none of them here: no new one from what changed) */
    if (inside && moved && !p->known_count) track(p, live, pointer, mx, my, 0);
    for (int y = by < 0 ? 0 : by; y < by + bh && y < 200; y++)
        for (int x = bx < 0 ? 0 : bx; x < bx + bw && x < 320; x++)
            if (pointer[y*320 + x] == UNKNOWN) pointer[y*320 + x] = 0;
}

void wide_pointer_place(WidePointer *p, int x, int y)
{
    int last = (p->place_next + WIDE_POINTER_PLACES - 1) % WIDE_POINTER_PLACES;
    if (p->place_count && p->place_x[last] == x && p->place_y[last] == y) return;
    p->place_x[p->place_next] = x;
    p->place_y[p->place_next] = y;
    p->place_next = (p->place_next + 1) % WIDE_POINTER_PLACES;
    if (p->place_count < WIDE_POINTER_PLACES) p->place_count++;
}

/* Whether a copy of the shape with its top left at (X, Y) lies where the game's pointer has been
 * lately (its places, the shape's offset from them) or where the mouse is (MX, MY) */
static int near_path(const WidePointer *p, int x, int y, int mx, int my)
{
    enum { NEAR = WIDE_POINTER_STRAY_NEAR };
    if (abs(x - (mx + p->dx)) <= NEAR && abs(y - (my + p->dy)) <= NEAR) return 1;
    for (int k = 0; k < p->place_count; k++)
        if (abs(x - (p->place_x[k] + p->ox)) <= NEAR && abs(y - (p->place_y[k] + p->oy)) <= NEAR) return 1;
    return 0;
}

int wide_pointer_strays(const WidePointer *p, const uint8_t *live, uint8_t *pointer, int mx, int my)
{
    /* Only the shape the game draws now, and only on its way: a shape it drew once (an item or
     * a spell carried on the pointer) is also the picture of that item or spell in its square,
     * and those vanished from the inventory, the spell list and the effects (Daaki's videos,
     * 7 December) */
    if (!p->have_shape || !p->have_place) return 0;
    int left = WIDE_POINTER_MAX, top = WIDE_POINTER_MAX, right = -1, bottom = -1, pixels = 0, fx = -1, fy = -1;
    for (int y = 0; y < WIDE_POINTER_MAX; y++)
        for (int x = 0; x < WIDE_POINTER_MAX; x++) {
            if (!p->mask[y][x]) continue;
            if (fx < 0) { fx = x; fy = y; }
            pixels++;
            if (x < left) left = x;
            if (x > right) right = x;
            if (y < top) top = y;
            if (y > bottom) bottom = y;
        }
    if (pixels < WIDE_POINTER_STRAY_LEAST) return 0;
    int strays = 0;
    uint8_t first = p->shape[fy][fx];
    for (int oy = -top; oy + bottom < 200; oy++)
        for (int ox = -left; ox + right < 320; ox++) {
            if (live[(oy + fy)*320 + ox + fx] != first) continue;
            if (!near_path(p, ox, oy, mx, my)) continue;
            int whole = 1, ours = 0;
            for (int y = top; y <= bottom && whole; y++)
                for (int x = left; x <= right; x++) {
                    if (!p->mask[y][x]) continue;
                    int i = (oy + y)*320 + ox + x;
                    if (live[i] != p->shape[y][x]) { whole = 0; break; }
                    ours += pointer[i] != 0;
                }
            if (!whole || ours) continue;
            for (int y = top; y <= bottom; y++)
                for (int x = left; x <= right; x++) {
                    if (!p->mask[y][x]) continue;
                    pointer[(oy + y)*320 + ox + x] = STRAY;
                }
            strays++;
        }
    return strays;
}

/* Whether most of SHAPE (half its pixels or more, WIDE_POINTER_STRAY_LEAST at least) lies in LIVE with
 * its top left at (X, Y), less than half of it in POINTER yet; then those pixels join POINTER. (Most, not
 * all: the game's copy left behind can be another shape's mix, the sign with an arrow's tip.) */
static int most_at(const uint8_t *shape, const uint8_t *mask, const uint8_t *live, uint8_t *pointer, int x, int y)
{
    int pixels = 0, matched = 0, held = 0;
    for (int sy = 0; sy < WIDE_POINTER_MAX; sy++)
        for (int sx = 0; sx < WIDE_POINTER_MAX; sx++) {
            if (!mask[sy*WIDE_POINTER_MAX + sx]) continue;
            int px = x + sx, py = y + sy;
            pixels++;
            if (px < 0 || py < 0 || px >= 320 || py >= 200) continue;
            matched += live[py*320 + px] == shape[sy*WIDE_POINTER_MAX + sx];
            held += pointer[py*320 + px] != 0;
        }
    if (held*2 >= pixels || matched < WIDE_POINTER_STRAY_LEAST || matched*2 < pixels) return 0;   /* (the copy held already: the game's at its place) */
    for (int sy = 0; sy < WIDE_POINTER_MAX; sy++)
        for (int sx = 0; sx < WIDE_POINTER_MAX; sx++) {
            int px = x + sx, py = y + sy;
            if (mask[sy*WIDE_POINTER_MAX + sx] && px >= 0 && py >= 0 && px < 320 && py < 200 &&
                live[py*320 + px] == shape[sy*WIDE_POINTER_MAX + sx] && !pointer[py*320 + px]) pointer[py*320 + px] = STRAY;
        }
    return 1;
}

/* Every pixel of MASK with its top left at (X, Y) on the screen, joined to POINTER */
static void cover(const uint8_t *mask, uint8_t *pointer, int x, int y)
{
    for (int sy = 0; sy < WIDE_POINTER_MAX; sy++)
        for (int sx = 0; sx < WIDE_POINTER_MAX; sx++) {
            int px = x + sx, py = y + sy;
            if (mask[sy*WIDE_POINTER_MAX + sx] && px >= 0 && py >= 0 && px < 320 && py < 200 && !pointer[py*320 + px])
                pointer[py*320 + px] = STRAY;
        }
}

int wide_pointer_left_copies(const WidePointer *p, const uint8_t *live, uint8_t *pointer)
{
    int found = 0;
    for (int k = 0; k < p->place_count; k++) {
        int x = p->place_x[k], y = p->place_y[k], here = 0;
        if (p->have_shape && most_at(&p->shape[0][0], &p->mask[0][0], live, pointer, x + p->ox, y + p->oy)) here = 1;
        for (int n = 0; n < p->known_count && !here; n++) {
            const WidePointerShape *s = &p->known[n];
            here = most_at(&s->shape[0][0], &s->mask[0][0], live, pointer, x + s->ox, y + s->oy);
        }
        if (!here) continue;
        /* (the copy left can be two shapes' mix, one drawn over the other: every shape's place
         * there goes, or the other's pixels stayed as crumbs) */
        found++;
        if (p->have_shape) cover(&p->mask[0][0], pointer, x + p->ox, y + p->oy);
        for (int n = 0; n < p->known_count; n++) cover(&p->known[n].mask[0][0], pointer, x + p->known[n].ox, y + p->known[n].oy);
    }
    return found;
}
