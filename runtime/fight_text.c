/*
 * fight_text.c - the names floating over figures, drawn by the program over its picture.
 *
 * The mod's Loader writes each text ("Miss", a spell's name over its caster, "Armor: 7 left", the chance to
 * hit) into one of the helper's four slots, and the helper stamps it on the game's screen from its timer, over
 * and over, as the game draws figures over it. So a text could be cut by whoever moved in front of it, was
 * gone while the view scrolled, ended at the edge of the game's own 320x200 screen (the wide view's middle),
 * and two over neighbours lay on one another. Here, as with the combat log's panel (panel.c), the helper's
 * routine that puts them on the screen does nothing (the lifter's guard, PORT_HOST_LABELS) and the program draws the texts last, over the
 * map and everybody on it: whole, over their figures wherever those are on the picture, clear of the
 * interface, the log and each other.
 *
 * DS_FIGHT_TEXT=0 leaves the texts to the helper, as before.
 */
#include "fight_text.h"
#include <stdlib.h>
#include <string.h>

enum { TEXT_HOLD_US = 60000 };      /* (the Loader empties a slot for a moment as it writes another text there) */
enum { HDR_TAIL = 1834, HDR_SLOTS = 1838 };    /* the helper's header: its tail's segment, the slots' offset there */

int fight_text_host(void)
{
    static int on = -1;
    if (on < 0) {
        const char *e = getenv("DS_FIGHT_TEXT");
        on = !(e && *e == '0') && panel_host();   /* (the helper's log would lie under them) */
    }
    return on;
}

static int in_bounds(const uint8_t *s) { return s[0] && s[1] && s[2] && s[1] <= TEXT_ROW*8 && s[2] <= TEXT_ROWS; }

/* The feet of thing N, if it is on the map and shown. */
static int feet_of(CPU *cpu, Things g, unsigned n, int *x, int *y)
{
    enum { SHOWN = 0x10 };
    if (n >= (unsigned)(g.ravager ? RAV_THINGS_MAX : SL_THINGS_MAX)) return 0;
    unsigned at = thing_at(g, n), flags = mem_read8(cpu, g.ds, at), feet = at + (g.ravager ? 0x0A : 9);
    if (flags == 0xFF || !(flags & SHOWN)) return 0;
    *x = (int16_t)mem_read16(cpu, g.ds, feet);
    *y = (int16_t)mem_read16(cpu, g.ds, feet+2);
    return 1;
}

/* Where the helper reckons F is (LABEL_WHERE: on the game's 320x200 view, under the feet where it would reach the
 * boxes at the top), on the map; none for a figure off that view. */
static void put_as_helper(CPU *cpu, Things g, FightText *f)
{
    enum { TOP = 40, CAMERA_SL = 0x1178, CAMERA_RAV = 0x1408 };
    unsigned camera = g.ravager ? CAMERA_RAV : CAMERA_SL;
    int cx = (int16_t)mem_read16(cpu, g.ds, camera), cy = (int16_t)mem_read16(cpu, g.ds, camera+2);
    int fx = f->feet_x - cx, fy = f->feet_y - cy, x = fx - f->w/2, y = fy - f->up - f->h;
    f->put = fx >= 0 && fx < 320 && fy >= 0 && fy < 200 + f->up;
    if (y < TOP) y = fy + 2;
    f->put_x = cx + (x < 0 ? 0 : x > 320 - f->w ? 320 - f->w : x);
    f->put_y = cy + (y > 200 - f->h ? 200 - f->h : y);
}

void fight_text_read(CPU *cpu, Things g, int fight, FightTexts *t)
{
    unsigned hdr = g_game ? g_game->tsr_code : 0, base = 0;
    int there = hdr && fight_text_host() && !(g.ravager && memcmp(cpu->mem + hdr*16u, "DSCLOGR1", 8));
    if (there) {
        unsigned tail = mem_read16(cpu, hdr, HDR_TAIL);
        base = tail*16u + mem_read16(cpu, hdr, HDR_SLOTS);
        there = tail && base + TEXT_SLOTS*TEXT_SIZE <= MEM_SIZE;
    }
    if (!there) { memset(t, 0, sizeof *t); return; }
    uint64_t now = host_us();
    for (int i = 0; i < TEXT_SLOTS; i++) {
        FightText *f = &t->slot[i];
        uint8_t s[TEXT_SIZE];
        memcpy(s, cpu->mem + base + i*TEXT_SIZE, sizeof s);
        /* (written by the Loader while the game runs: its number is 0 till the rest is whole) */
        if (!in_bounds(s) || s[0] != cpu->mem[base + i*TEXT_SIZE]) {
            if (f->number && now - f->seen >= TEXT_HOLD_US) f->number = 0;
            continue;
        }
        int x, y, placed = feet_of(cpu, g, s[6] | s[7] << 8, &x, &y);
        if (s[0] != f->number) {
            if (!placed) { f->number = 0; continue; }
            f->number = s[0];
            f->since = now;
        }
        f->seen = now;
        f->thing = s[6] | s[7] << 8;
        f->w = s[1]; f->h = s[2]; f->up = s[3];
        f->ink = s[4]; f->edge = s[5];
        memcpy(f->mask, s+8, sizeof f->mask);
        /* (a figure that goes from sight under its text, its own Invisibility's say: the text stays where it was) */
        if (placed) { f->feet_x = x; f->feet_y = y; }
        if (fight) f->put = 0;
        else put_as_helper(cpu, g, f);
    }
}

static int overlap(TextBox a, TextBox b) { return a.x0 < b.x1 && b.x0 < a.x1 && a.y0 < b.y1 && b.y0 < a.y1; }
static int within(int v, int most) { return v > most ? most < 0 ? 0 : most : v < 0 ? 0 : v; }

/* The nearest place to X, Y for a text of TW by TH that touches none of the N boxes: beside or past some of them,
 * or, with BELOW, under the figure's feet. */
static TextBox nearest_clear(int x, int y, int below, int tw, int th, int w, int h, const TextBox *box, int n)
{
    int xs[1 + 2*(TEXT_KEEP_OFF + TEXT_SLOTS)], ys[2 + 2*(TEXT_KEEP_OFF + TEXT_SLOTS)], nx = 0, ny = 0;
    long best = -1;
    TextBox found = {within(x, w-tw), within(y, h-th), 0, 0};
    xs[nx++] = found.x0;
    ys[ny++] = found.y0;
    ys[ny++] = below;
    for (int i = 0; i < n; i++) {
        xs[nx++] = box[i].x0 - tw; xs[nx++] = box[i].x1;
        ys[ny++] = box[i].y0 - th; ys[ny++] = box[i].y1;
    }
    for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) {
        TextBox b = {xs[i], ys[j], xs[i]+tw, ys[j]+th};
        if (b.x0 < 0 || b.y0 < 0 || b.x1 > w || b.y1 > h) continue;
        long far = labs((long)b.x0 - x) + labs((long)b.y0 - y);
        if (best >= 0 && far >= best) continue;
        int clear = 1;
        for (int k = 0; k < n && clear; k++) clear = !overlap(b, box[k]);
        if (clear) { best = far; found = b; }
    }
    found.x1 = found.x0 + tw;
    found.y1 = found.y0 + th;
    return found;
}

void fight_text_place(const FightTexts *t, TextView view, int scale, int w, int h,
                      const TextBox *keep_off, int n, TextBox place[TEXT_SLOTS])
{
    TextBox box[TEXT_KEEP_OFF + TEXT_SLOTS];
    int done[TEXT_SLOTS] = {0};
    if (n > TEXT_KEEP_OFF) n = TEXT_KEEP_OFF;
    if (n) memcpy(box, keep_off, n * sizeof *box);
    memset(place, 0, TEXT_SLOTS * sizeof *place);
    for (int k = 0; k < TEXT_SLOTS; k++) {
        /* (the oldest first: one that comes later never moves one that is up) */
        int i = -1;
        for (int j = 0; j < TEXT_SLOTS; j++)
            if (!done[j] && t->slot[j].number && (i < 0 || t->slot[j].since < t->slot[i].since)) i = j;
        if (i < 0) return;
        done[i] = 1;
        const FightText *f = &t->slot[i];
        int x = (int)(((int64_t)f->feet_x*64 - view.left) * view.zoom / 256), y = (int)(((int64_t)f->feet_y*64 - view.top) * view.zoom / 256);
        /* (a figure off the picture, with some room for one whose feet alone are) */
        if (x < 0 || x >= w || y < 0 || y >= h + f->up*view.zoom/4) continue;
        int tw = f->w*scale, th = f->h*scale;
        if (f->put) {
            int middle = (int)(((int64_t)(2*f->put_x + f->w)*32 - view.left) * view.zoom / 256);
            int px = within(middle - tw/2, w-tw), py = within((int)(((int64_t)f->put_y*64 - view.top) * view.zoom / 256), h-th);
            place[i] = box[n++] = (TextBox){px, py, px+tw, py+th};
            continue;
        }
        place[i] = nearest_clear(x - tw/2, y - f->up*view.zoom/4 - th, y + 2*view.zoom/4, tw, th, w, h, box, n);
        box[n++] = place[i];
    }
}

/* The text's colour at its column X, row Y: the ink, the dark edge on each dot off the ink with ink among its
 * eight neighbours (labels.py's masks), or -1. */
static int dot(const FightText *f, int x, int y)
{
#define INK(cx, cy) ((cx) >= 0 && (cy) >= 0 && (cx) < f->w && (cy) < f->h && f->mask[(cy)*TEXT_ROW + (cx)/8] >> ((cx)%8) & 1)
    if (INK(x, y)) return f->ink;
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) if (INK(x+dx, y+dy)) return f->edge;
    return -1;
#undef INK
}

void fight_text_draw(const FightTexts *t, const TextBox place[TEXT_SLOTS], int scale,
                     uint32_t *rgba, int w, int h, const uint32_t *pal, int (*skip)(int x, int y))
{
    for (int i = 0; i < TEXT_SLOTS; i++) {
        const FightText *f = &t->slot[i];
        TextBox b = place[i];
        if (b.x0 >= b.x1 || b.x0 < 0 || b.y0 < 0 || b.x1 > w || b.y1 > h) continue;
        for (int y = 0; y < f->h; y++) for (int x = 0; x < f->w; x++) {
            int colour = dot(f, x, y);
            if (colour < 0) continue;
            for (int r = b.y0 + y*scale; r < b.y0 + (y+1)*scale; r++) for (int c = b.x0 + x*scale; c < b.x0 + (x+1)*scale; c++)
                if (!skip || !skip(c, r)) rgba[r*w + c] = pal[colour];
        }
    }
}
