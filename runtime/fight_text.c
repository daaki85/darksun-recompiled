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
 * What happens to a figure (a miss, damage, a saving throw) comes as a moving text (2026-12-30): the Loader marks it in the
 * mask's last row, which never has ink, past the text's width, with how long it lasts. It is kept here from then on, so
 * each blow has a text of its own, and four slots are enough for any number of them: the Loader
 * is told in the same mark that it has been taken. It rises, a newer one over the same
 * figure pushes it up, and it fades. A program before this drew it as any other text.
 *
 * DS_FIGHT_TEXT=0 leaves the texts to the helper, as before.
 */
#include "fight_text.h"
#include <stdlib.h>
#include <string.h>

enum { TEXT_HOLD_US = 60000 };      /* (the Loader empties a slot for a moment as it writes another text there) */
enum { HDR_TAIL = 1834, HDR_SLOTS = 1838 };    /* the helper's header: its tail's segment, the slots' offset there */
enum { MARK_KIND = 8 + TEXT_ROW*(TEXT_ROWS-1) + 14, MARK_TENTHS, MARK_WIDTH = 14*8 };   /* a moving text's mark in its slot */
enum { MARK_FULL = MARK_KIND - 2*TEXT_ROW, MARK_FULL_ON = MARK_KIND - TEXT_ROW + 1 };   /* ... its ink's red and green, then its blue and a 1, in the two rows above */
enum { MARK_STANDS = 8 };        /* a standing text's: a 1, its ink's full color and the palette's nearest, in the mask's first row (which never has ink) */
enum { FALLEN_US = 1000000 };                               /* (a last blow's number comes after its figure has gone) */
enum { MARK_TAKEN = 0x80 };                                 /* (in its tenths, written back: kept here, the slot is free) */
enum { NUMBER_AFTER_US = 300000 };                          /* (the game's red burst, which has the number too, is over by then) */
enum { PUSH_US = 120000, FADE_US = 350000, RISE_DOTS = 8 };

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

/* The same for a moving text over a figure that fell just now: where it stood. */
static int stood_at(const FightTexts *t, unsigned n, uint64_t now, int *x, int *y)
{
    if (n >= TEXT_FIGURES || !t->stood[n].at || now - t->stood[n].at > FALLEN_US) return 0;
    *x = t->stood[n].x;
    *y = t->stood[n].y;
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

/* A moving text's kind, by the mark in its slot S. */
static int kind_of(const uint8_t *s)
{
    int kind = s[MARK_KIND];
    return s[1] <= MARK_WIDTH && s[2] == TEXT_ROWS && s[MARK_TENTHS] & ~MARK_TAKEN && ((kind >= TEXT_WORD && kind <= TEXT_COUNT) || kind == TEXT_NONE) ? kind : 0;
}

/* A moving text's ink in full color, by the mark in its slot S, or 0: the sequel's 256 colors have no bright green, say. */
static uint32_t full_of(const uint8_t *s)
{
    if (s[MARK_FULL_ON] != 1) return 0;
    return 0xFF000000u | (uint32_t)s[MARK_FULL] << 16 | (uint32_t)s[MARK_FULL+1] << 8 | s[MARK_FULL_ON-1];
}

/* The same for a standing one, and into HOME what the palette has for its ink with no fade on it. */
static uint32_t standing_full(const uint8_t *s, uint32_t *home)
{
    const uint8_t *m = s + MARK_STANDS;
    *home = 0;
    if (m[0] != 1 || s[2] != TEXT_ROWS) return 0;
    *home = 0xFF000000u | (uint32_t)m[4] << 16 | (uint32_t)m[5] << 8 | m[6];
    return 0xFF000000u | (uint32_t)m[1] << 16 | (uint32_t)m[2] << 8 | m[3];
}

/* F's ink now that the palette is PAL: a fade makes it as much darker or lighter as it made the palette's nearest. */
static uint32_t ink_now(const FightText *f, const uint32_t *pal)
{
    if (!f->full) return pal[f->ink];
    if (!f->home || !((f->home ^ pal[f->ink]) & 0xFFFFFF)) return f->full;
    uint32_t out = 0xFF;
    for (int at = 16; at >= 0; at -= 8) {
        unsigned home = f->home >> at & 255, now = pal[f->ink] >> at & 255, v = home ? (f->full >> at & 255)*now/home : now;
        out = out << 8 | (v > 255 ? 255 : v);
    }
    return out;
}

static int waiting(const FightText *f, uint64_t now) { return f->number && now < f->since; }
static int ended(const FightText *f, uint64_t now) { return !f->number || (now >= f->since && now - f->since >= f->lasts); }

/* F, just read, kept as a moving text from SINCE on: in a free place, else the oldest one's. */
static void keep_moving(FightTexts *t, const FightText *f, uint64_t since)
{
    uint64_t now = host_us();
    int to = 0;
    for (int i = 0; f->kind == TEXT_COUNT && i < TEXT_MOVING; i++)
        if (t->moving[i].kind == TEXT_COUNT && t->moving[i].thing == f->thing) t->moving[i].number = 0;
    for (int i = 0; i < TEXT_MOVING; i++) {
        if (ended(&t->moving[i], now)) { to = i; break; }
        if (t->moving[i].since < t->moving[to].since) to = i;
    }
    t->moving[to] = *f;
    t->moving[to].since = since;
    /* (a newer one stays as long as those it pushes up, which would drop as it went: this one, or a number still to come) */
    for (int i = 0; i < TEXT_MOVING; i++) for (int j = 0; j < TEXT_MOVING; j++) {
        FightText *under = &t->moving[i];
        const FightText *over = &t->moving[j];
        if ((i != to && j != to) || under->thing != over->thing || under->since <= over->since || ended(under, now) || ended(over, now)) continue;
        if (over->since + over->lasts > under->since + under->lasts) under->lasts = over->since + over->lasts - under->since;
    }
}

int fight_text_any(const FightTexts *t)
{
    uint64_t now = host_us();
    for (int i = 0; i < TEXT_SLOTS; i++) if (t->slot[i].number && !t->slot[i].kind) return 1;
    for (int i = 0; i < TEXT_MOVING; i++) if (!ended(&t->moving[i], now) && !waiting(&t->moving[i], now)) return 1;
    return 0;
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
    for (unsigned n = 0; n < TEXT_FIGURES; n++)
        if (feet_of(cpu, g, n, &t->stood[n].x, &t->stood[n].y)) t->stood[n].at = now;
    for (int i = 0; i < TEXT_SLOTS; i++) {
        FightText *f = &t->slot[i];
        uint8_t s[TEXT_SIZE];
        memcpy(s, cpu->mem + base + i*TEXT_SIZE, sizeof s);
        /* (written by the Loader while the game runs: its number is 0 till the rest is whole) */
        if (!in_bounds(s) || s[0] != cpu->mem[base + i*TEXT_SIZE]) {
            if (f->number && now - f->seen >= TEXT_HOLD_US) f->number = 0;
            continue;
        }
        int x, y, placed = feet_of(cpu, g, s[6] | s[7] << 8, &x, &y), kind = kind_of(s), fresh = s[0] != f->number;
        int taken = s[MARK_TENTHS] & MARK_TAKEN;            /* (another picture's reader has shown it: not again here) */
        if (kind && !placed) placed = stood_at(t, s[6] | s[7] << 8, now, &x, &y);
        if (kind && !taken) cpu->mem[base + i*TEXT_SIZE + MARK_TENTHS] |= MARK_TAKEN;
        if (fresh && kind == TEXT_NONE) memset(t->moving, 0, sizeof t->moving);
        if (fresh) {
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
        f->kind = kind;
        f->home = 0;
        f->full = kind ? full_of(s) : standing_full(s, &f->home);
        if (!kind && f->full) memset(f->mask, 0, TEXT_ROW);
        f->lasts = (s[MARK_TENTHS] & ~MARK_TAKEN) * 100000u;
        if (!kind) continue;
        f->put = 0;
        if (!fresh || taken || kind == TEXT_NONE) continue;
        keep_moving(t, f, kind == TEXT_NUMBER ? now + NUMBER_AFTER_US : now);
    }
    /* (one whose figure falls or goes stays where it was) */
    for (int i = 0; i < TEXT_MOVING; i++) {
        FightText *f = &t->moving[i];
        if (ended(f, now)) f->number = 0;
        else feet_of(cpu, g, (unsigned)f->thing, &f->feet_x, &f->feet_y);
    }
}

static int overlap(TextBox a, TextBox b) { return a.x0 < b.x1 && b.x0 < a.x1 && a.y0 < b.y1 && b.y0 < a.y1; }
static int within(int v, int most) { return v > most ? most < 0 ? 0 : most : v < 0 ? 0 : v; }

/* The nearest place to X, Y for a text of TW by TH that touches none of the N boxes: beside or past some of them,
 * or, with BELOW, under the figure's feet. */
static TextBox nearest_clear(int x, int y, int below, int tw, int th, int w, int h, const TextBox *box, int n)
{
    int xs[1 + 2*(TEXT_KEEP_OFF + TEXT_MOST)], ys[2 + 2*(TEXT_KEEP_OFF + TEXT_MOST)], nx = 0, ny = 0;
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

TextScale fight_text_scale(int zoom)
{
    int s = (zoom + 2) / 4, word = s < 3 ? 3 : s;
    return (TextScale){s, word, word + (word < 5)};
}

static int scale_of(const FightText *f, TextScale s) { return f->kind == TEXT_NUMBER ? s.number : f->kind ? s.word : s.text; }

/* Where F's feet are on the picture; 0 if off it (with some room for one whose feet alone are). */
static int feet_on(const FightText *f, TextView view, int w, int h, int *x, int *y)
{
    *x = (int)(((int64_t)f->feet_x*64 - view.left) * view.zoom / 256);
    *y = (int)(((int64_t)f->feet_y*64 - view.top) * view.zoom / 256);
    return *x >= 0 && *x < w && *y >= 0 && *y < h + f->up*view.zoom/4;
}

/* The moving texts: those of one figure in a pile, the newest at its foot, each pile clear of the N boxes and of the
 * piles before it (the oldest first). A pile keeps room for the whole rise, so it stands still as its texts move. */
static void place_moving(const FightTexts *t, TextView view, TextScale scale, int w, int h, TextBox *box, int n, TextBox *place)
{
    uint64_t now = host_us();
    int done[TEXT_MOVING] = {0};
    for (;;) {
        int first = -1, pile[TEXT_MOVING], many = 0;
        for (int i = 0; i < TEXT_MOVING; i++)
            if (!done[i] && !ended(&t->moving[i], now) && !waiting(&t->moving[i], now) && (first < 0 || t->moving[i].since < t->moving[first].since)) first = i;
        if (first < 0) return;
        int tw = 0, th = RISE_DOTS*scale.word, x, y;
        for (int i = 0; i < TEXT_MOVING; i++) {
            const FightText *f = &t->moving[i];
            if (done[i] || f->thing != t->moving[first].thing || ended(f, now) || waiting(f, now)) continue;
            int s = scale_of(f, scale), at = many++;
            done[i] = 1;
            while (at && t->moving[pile[at-1]].since < f->since) { pile[at] = pile[at-1]; at--; }   /* (the newest first) */
            pile[at] = i;
            if (f->w*s > tw) tw = f->w*s;
            th += f->h*s;
        }
        const FightText *f = &t->moving[pile[0]];
        if (!feet_on(f, view, w, h, &x, &y)) continue;
        TextBox b = nearest_clear(x - tw/2, y - f->up*view.zoom/4 - th, y + 2*view.zoom/4, tw, th, w, h, box, n);
        box[n++] = b;
        int foot = b.y1;
        for (int k = 0; k < many; k++) {
            f = &t->moving[pile[k]];
            uint64_t age = now - f->since;
            int s = scale_of(f, scale), fw = f->w*s, fh = f->h*s, left = b.x0 + (tw - fw)/2;
            int bottom = foot - (int)(RISE_DOTS*scale.word * age / f->lasts);
            place[pile[k]] = (TextBox){left, bottom - fh, left + fw, bottom};
            foot -= age < PUSH_US ? (int)(fh * age / PUSH_US) : fh;     /* (it makes room for itself, and all over it go up) */
        }
    }
}

void fight_text_place(const FightTexts *t, TextView view, TextScale scale, int w, int h,
                      const TextBox *keep_off, int n, TextBox place[TEXT_MOST])
{
    TextBox box[TEXT_KEEP_OFF + TEXT_MOST];
    int done[TEXT_SLOTS] = {0};
    if (n > TEXT_KEEP_OFF) n = TEXT_KEEP_OFF;
    if (n) memcpy(box, keep_off, n * sizeof *box);
    memset(place, 0, TEXT_MOST * sizeof *place);
    for (int k = 0; k < TEXT_SLOTS; k++) {
        /* (the oldest first: one that comes later never moves one that is up) */
        int i = -1;
        for (int j = 0; j < TEXT_SLOTS; j++)
            if (!done[j] && t->slot[j].number && !t->slot[j].kind && (i < 0 || t->slot[j].since < t->slot[i].since)) i = j;
        if (i < 0) break;
        done[i] = 1;
        const FightText *f = &t->slot[i];
        int x, y;
        if (!feet_on(f, view, w, h, &x, &y)) continue;
        int tw = f->w*scale.text, th = f->h*scale.text;
        if (f->put) {
            int middle = (int)(((int64_t)(2*f->put_x + f->w)*32 - view.left) * view.zoom / 256);
            int px = within(middle - tw/2, w-tw), py = within((int)(((int64_t)f->put_y*64 - view.top) * view.zoom / 256), h-th);
            place[i] = box[n++] = (TextBox){px, py, px+tw, py+th};
            continue;
        }
        place[i] = nearest_clear(x - tw/2, y - f->up*view.zoom/4 - th, y + 2*view.zoom/4, tw, th, w, h, box, n);
        box[n++] = place[i];
    }
    place_moving(t, view, scale, w, h, box, n, place + TEXT_SLOTS);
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

/* INK over UNDER, SHARE 256ths of it. */
static uint32_t faded(uint32_t under, uint32_t ink, unsigned share)
{
    uint32_t out = 0;
    for (int at = 0; at < 32; at += 8)
        out |= (((under >> at & 255) * (256 - share) + (ink >> at & 255) * share) >> 8) << at;
    return out;
}

void fight_text_draw(const FightTexts *t, const TextBox place[TEXT_MOST], TextScale scale,
                     uint32_t *rgba, int w, int h, const uint32_t *pal, int (*skip)(int x, int y))
{
    uint64_t now = host_us();
    for (int i = 0; i < TEXT_MOST; i++) {
        const FightText *f = i < TEXT_SLOTS ? &t->slot[i] : &t->moving[i - TEXT_SLOTS];
        TextBox b = place[i];
        if (b.x0 >= b.x1 || b.x0 < 0 || b.y0 < 0 || b.x1 > w || b.y1 > h) continue;
        int s = scale_of(f, scale);
        uint32_t ink = ink_now(f, pal);
        unsigned share = 256;
        if (f->kind) {
            uint64_t left = ended(f, now) ? 0 : f->lasts - (now - f->since);
            if (left < FADE_US) share = (unsigned)(left * 256 / FADE_US);
        }
        for (int y = 0; y < f->h; y++) for (int x = 0; x < f->w; x++) {
            int colour = dot(f, x, y);
            if (colour < 0) continue;
            uint32_t rgb = colour == f->ink ? ink : pal[colour];
            for (int r = b.y0 + y*s; r < b.y0 + (y+1)*s; r++) for (int c = b.x0 + x*s; c < b.x0 + (x+1)*s; c++)
                if (!skip || !skip(c, r)) rgba[r*w + c] = share == 256 ? rgb : faded(rgba[r*w + c], rgb, share);
        }
    }
}
