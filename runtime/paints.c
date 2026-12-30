/* The painted pictures (paints.h), read from two files of the Loader's, drive D:.
 *
 * PAINTS.DAT (Wake's PAINTS2.DAT; the mod's dsloader/paints.py): "PAINTS1" and a zero, then a record for each frame: the CRC-32 of its width, height
 * and unpacked numbers, the width and height (16 bits each), and red, green and blue for each dot (all 0: the dot stays as it is). It
 * is whole before the game starts.
 *
 * COLORS.DAT (Wake's COLORS2.DAT): the same for frames of any kind, with colors that move, and it may grow at its end while the game runs, as a figure is
 * dressed anew. "COLORS1" and a zero; how many palettes, how many runs, two zeros; for each palette 256 times 1 or 0 (a number whose color there
 * never changes but in a fade), red, green, blue: the first is the areas', any other a story scene's; for each run of numbers the game turns round: its palette, its first
 * number, how many (up to RUN_MOST), 0 (two runs of the same numbers: the colors these have in other areas), and red, green and blue of each as they stand at step 0; then the records: the CRC-32, width and height as above, the palette, 0, how many
 * dots move (16 bits), how many have a number other than 0 (32 bits), red, green and blue for each of these in order, and for each that moves its place in the frame
 * (16 bits), its run, 0, and red, green and blue at each step. At step K the run's first number has the color its number K had at step 0. */
#include "paints.h"
#include "runtime.h"
#include "wide_lift.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int dos_host_path(const char *dos, char *out, size_t n, int must_exist);

enum { SLOTS = 1 << 12, HEAD = 8, MOST = 1 << 27, PLACES = 1 << 18, CELLS = 1 << 13, NOWHERE = 0xFFFF,
       SETS = 64, RUNS = 128, RUN_MOST = 16, MOVES = 1 << 13, FAR_OFF = 400 };
typedef struct Frame { struct Frame *next; uint32_t crc; uint16_t w, h, moving; uint8_t set; uint32_t dots; uint8_t rgb[]; } Frame;         /* (DOTS 0: RGB has a color for every dot, else for so many) */
static Frame *frames[SLOTS];
unsigned paint_news;

/* The palettes the frames were painted for (the numbers that never change there, 0: not one) and the runs of numbers the games turn round. */
static uint32_t sets[SETS][256];
static int set_count;
typedef struct { uint8_t set, first, count; uint32_t base[RUN_MOST]; } Run;
static Run runs[RUNS];
static int run_count;

/* The colors of the frames drawn so far. The game's thread adds them, the window's reads those before COLOR_COUNT (as shines.c's kinds). A
 * color has one place for each palette it was painted for. */
static uint32_t colors[PAINT_MOST];
static uint8_t set_of[PAINT_MOST];
static struct { uint32_t color; uint8_t set; unsigned place; } met[PLACES];     /* (every color asked for and its place; color 0: free) */
static unsigned met_count;
static uint16_t in_cell[CELLS], next_in_cell[PAINT_MOST];       /* (the places in each cell of 16 steps of red, 8 of green and 16 of blue, one after the other; PLACE+1, 0: none) */
static unsigned cells_used;
static volatile unsigned color_count;
/* The ones that move: a place of its own for each run and its colors. */
typedef struct { uint16_t place; uint8_t run; uint32_t color[RUN_MOST]; } Move;
static Move moves[MOVES];
static uint16_t met_move[MOVES*2];              /* (its number + 1; 0: free) */
static volatile unsigned move_count;

uint32_t paint_color[PAINT_MOST];
uint8_t paint_is[PAINT_MOST];
unsigned paint_turn;
static OwnFade fades[SETS] = {[0 ... SETS-1] = {.plain = 1}};
static uint8_t set_off[SETS];                    /* (1: another palette is up) */
static uint32_t lifted[PAINT_MOST];             /* (0: not worked out yet) */

/* The game's thread asks for a frame's inks as it draws, the window's for a picture it reads itself: one at a time. */
static char busy;
static void take(void) { while (__atomic_test_and_set(&busy, __ATOMIC_ACQUIRE)) { } }
static void leave(void) { __atomic_clear(&busy, __ATOMIC_RELEASE); }

static unsigned word(const uint8_t *p) { return p[0] | (unsigned)p[1] << 8; }
static uint32_t rgb_of(const uint8_t *p) { return 0xFF000000u | (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2]; }

static void add_frame(Frame *r, const uint8_t *at)
{
    r->crc = word(at) | (uint32_t)word(at+2) << 16;
    r->w = (uint16_t)word(at+4); r->h = (uint16_t)word(at+6);
    r->next = frames[r->crc % SLOTS];
    frames[r->crc % SLOTS] = r;
    paint_news++;
}

/* PAINTS.DAT; 0: it isn't there yet. */
static int read_paints(int sequel)
{
    char path[1024];
    if (!dos_host_path(sequel ? "D:PAINTS2.DAT" : "D:PAINTS.DAT", path, sizeof path, 1)) return 0;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    uint8_t at[HEAD];
    long size = HEAD;
    if (fread(at, 1, HEAD, f) == HEAD && !memcmp(at, "PAINTS1", 8)) while (fread(at, 1, 8, f) == 8) {
        unsigned w = word(at+4), h = word(at+6), n = w*h*3;
        if (!w || !h || w > 320 || h > 200 || (size += 8 + (long)n) > MOST) break;
        Frame *r = malloc(sizeof *r + n);
        if (!r || fread(r->rgb, 1, n, f) != n) { free(r); break; }
        r->set = 0; r->moving = 0; r->dots = 0;
        add_frame(r, at);
    }
    fclose(f);
    return 1;
}

/* How long a moving dot's part of a record is. */
static unsigned moving_size(unsigned run) { return 4 + 3u*runs[run].count; }

/* COLORS.DAT's palettes and runs; how long they are, 0: not a file of these. */
static long read_colors_head(FILE *f)
{
    uint8_t at[HEAD+4], some[1024];
    if (fread(at, 1, sizeof at, f) != sizeof at || memcmp(at, "COLORS1", 8) || at[8] > SETS || at[9] > RUNS) return 0;
    long size = sizeof at;
    for (int s = 0; s < at[8]; s++, size += 1024) {
        if (fread(some, 1, 1024, f) != 1024) return 0;
        for (int i = 0; i < 256; i++) sets[s][i] = some[4*i] ? rgb_of(some + 4*i + 1) : 0;
    }
    for (int r = 0; r < at[9]; r++) {
        if (fread(some, 1, 4, f) != 4 || some[0] >= at[8] || some[2] < 2 || some[2] > RUN_MOST || some[1] + some[2] > 256) return 0;
        Run *run = &runs[r];
        run->set = some[0]; run->first = some[1]; run->count = some[2];
        if (fread(some, 3, run->count, f) != run->count) return 0;
        for (int i = 0; i < run->count; i++) run->base[i] = rgb_of(some + 3*i);
        size += 4 + 3*run->count;
    }
    set_count = at[8];
    run_count = at[9];
    return size;
}

/* What COLORS.DAT has gained since the last look. A record not all there yet is left for the next one. */
static void read_colors(int sequel)
{
    static int off;
    static long read_to;
    char path[1024];
    if (off || !dos_host_path(sequel ? "D:COLORS2.DAT" : "D:COLORS.DAT", path, sizeof path, 1)) return;
    FILE *f = fopen(path, "rb");
    if (!f) return;
    fseek(f, 0, SEEK_END);
    long end = ftell(f);
    if (end > MOST) end = MOST;
    fseek(f, read_to, SEEK_SET);
    if (!read_to && end && !(read_to = read_colors_head(f))) off = 1;
    uint8_t at[16];
    while (!off && read_to && read_to + 16 <= end && fread(at, 1, 16, f) == 16) {
        unsigned w = word(at+4), h = word(at+6), moving = word(at+10), dots = word(at+12) | word(at+14) << 16, n = dots*3;
        if (!w || !h || w > 320 || h > 200 || at[8] >= set_count || moving > w*h || !dots || dots > w*h) { off = 1; break; }
        size_t room = n + (size_t)moving*(4 + 3*RUN_MOST);
        Frame *r = read_to + 16 + (long)n <= end ? malloc(sizeof *r + room) : NULL;
        if (!r || fread(r->rgb, 1, n, f) != n) { free(r); break; }
        unsigned got = 0;
        uint8_t *to = r->rgb + n;
        for (; got < moving && fread(to, 1, 4, f) == 4; got++) {
            if (to[2] >= run_count || word(to) >= w*h) { off = 1; break; }
            unsigned more = moving_size(to[2]) - 4;
            if (fread(to+4, 1, more, f) != more) break;
            to += 4 + more;
        }
        if (got < moving) { free(r); break; }
        r->set = at[8]; r->moving = (uint16_t)moving; r->dots = dots;
        add_frame(r, at);
        read_to += 16 + (long)(to - r->rgb);
    }
    fclose(f);
}

/* A test's (DS_WIDE_PAINT_TEST): every frame counts as painted, "same" in the colors it has, anything else in others, so what can't carry colors stands out. */
static int testing(void)
{
    static int test = -1;
    if (test < 0) { const char *s = getenv("DS_WIDE_PAINT_TEST"); test = !s || !*s ? 0 : strcmp(s, "same") ? 2 : 1; }
    return test;
}
static uint32_t test_pal[LIFT_FIRST];

int paints_known(int sequel, unsigned *changed)
{
    static int wanted = -1, whole;
    static uint64_t next;
    if (wanted < 0) { const char *s = getenv("DS_WIDE_PAINT"); wanted = !(s && !strcmp(s, "0")); }
    if (wanted) {
        uint64_t now = host_us();
        if (now >= next) {
            take();
            if (!whole) whole = read_paints(sequel);
            read_colors(sequel);
            next = now + 250000;
            leave();
        }
    }
    if (changed) *changed = paint_news;
    return paint_news != 0;
}

static unsigned cell_of(uint32_t color) { return (color >> 20 & 15) << 9 | (color >> 11 & 31) << 4 | (color >> 4 & 15); }

/* The place of the color nearest COLOR of its cell's, for one of SET. A cell is small, so it is never far. */
static unsigned nearest(uint32_t color, unsigned set)
{
    unsigned best = NOWHERE;
    int least = 1 << 30;
    for (unsigned k = in_cell[cell_of(color)]; k && least; k = next_in_cell[k-1]) {
        uint32_t is = colors[k-1];
        int r = (int)(is >> 16 & 255) - (int)(color >> 16 & 255), g = (int)(is >> 8 & 255) - (int)(color >> 8 & 255);
        int b = (int)(is & 255) - (int)(color & 255), far = 3*r*r + 4*g*g + 2*b*b;
        if (set_of[k-1] == set && far < least) { least = far; best = k-1; }
    }
    return best;
}

static unsigned new_place(uint32_t color, unsigned set)
{
    unsigned k = color_count;
    if (k == PAINT_MOST) return NOWHERE;
    colors[k] = color;
    set_of[k] = (uint8_t)set;
    paint_is[k] = PAINT_OFF | (set ? PAINT_SCENE : 0);      /* (till paints_now has its color) */
    color_count = k+1;
    return k;
}

/* The place of COLOR (0xFFRRGGBB) among SET's colors, NOWHERE if there is none for it: a new one if it hasn't been met, as long as the places left would do for
 * one in each cell that has none; then the nearest there is. */
static unsigned place_of(uint32_t color, unsigned set)
{
    unsigned h = ((color + set*0x3D4D51CBu)*2654435761u) >> 14, cell = cell_of(color), k;
    for (; met[h].color; h = (h+1) % PLACES) if (met[h].color == color && met[h].set == set) return met[h].place;
    if (in_cell[cell] && PAINT_MOST - color_count <= CELLS - cells_used && (k = nearest(color, set)) != NOWHERE) { }
    else if ((k = new_place(color, set)) != NOWHERE) {
        cells_used += !in_cell[cell];
        next_in_cell[k] = in_cell[cell];
        in_cell[cell] = (uint16_t)(k+1);
    } else return NOWHERE;
    if (met_count < PLACES - 1) { met_count++; met[h].color = color; met[h].set = (uint8_t)set; met[h].place = k; }
    return k;
}

/* The place of a dot of RUN with RGB at each of its steps; NOWHERE: no room. */
static unsigned moving_place(unsigned run, const uint8_t *rgb)
{
    Move m = {.run = (uint8_t)run};
    uint32_t h = run;
    int still = 1;
    for (int i = 0; i < runs[run].count; i++) {
        m.color[i] = rgb_of(rgb + 3*i);
        still &= m.color[i] == m.color[0];
        h = (h ^ m.color[i])*16777619u;
        h ^= h >> 15;
    }
    if (still) return place_of(m.color[0], runs[run].set);
    for (h %= MOVES*2; met_move[h]; h = (h+1) % (MOVES*2)) {
        const Move *is = &moves[met_move[h]-1];
        if (is->run == run && !memcmp(is->color, m.color, sizeof m.color)) return is->place;
    }
    unsigned k = move_count, place = k < MOVES ? new_place(m.color[0], runs[run].set) : NOWHERE;
    if (place == NOWHERE) return NOWHERE;
    paint_is[place] |= PAINT_MOVES;
    m.place = (uint16_t)place;
    moves[k] = m;
    met_move[h] = (uint16_t)(k+1);
    move_count = k+1;
    return place;
}

static int test_ink(const uint8_t *pixels, unsigned n, uint16_t *ink)
{
    if (!test_pal[0]) return 0;
    for (unsigned i = 0; i < n; i++) {
        unsigned number = ink[i] >= OWN_FIRST && ink[i] < LIFT_FIRST ? ink[i] : pixels[i];
        if (!pixels[i] || (number < 32) || (number >= 224 && number < 249)) continue;       /* (what may move) */
        uint32_t c = test_pal[number];
        if (testing() == 2) c = 0xFF000000 | (c >> 9 & 127) << 16 | ((c >> 16 & 255) + (c >> 8 & 255) + 2*(c & 255))/4 << 8 | ((c >> 17 & 127) + 90);     /* (greens and violets) */
        unsigned k = place_of(c, 0);
        if (k != NOWHERE) ink[i] = (uint16_t)(PAINT_FIRST + k);
    }
    return 1;
}

/* The last two story pictures drawn: the games lay one on the screen by the dot at times, which tells nothing of the colors. */
static struct { uint8_t number[64000]; uint16_t ink[64000]; int there; } scenes[2];
static int scene_now;

static void keep_scene(const uint8_t *pixels, const uint16_t *ink)
{
    if (!scenes[scene_now].there || memcmp(scenes[scene_now].number, pixels, sizeof scenes[0].number)) scene_now ^= 1;
    memcpy(scenes[scene_now].number, pixels, sizeof scenes[0].number);
    memcpy(scenes[scene_now].ink, ink, sizeof scenes[0].ink);
    scenes[scene_now].there = 1;
}

void paints_scene(const uint8_t *pixels, uint16_t *inks)
{
    for (int s = scene_now, k = 0; k < 2 && scenes[s].there; k++, s ^= 1)
        for (int i = 0; i < 64000; i++) if (!inks[i] && pixels[i] == scenes[s].number[i]) inks[i] = scenes[s].ink[i];
}

static int find_ink(const uint8_t *pixels, unsigned w, unsigned h, uint16_t *ink)
{
    if (testing()) return test_ink(pixels, w*h, ink);
    uint32_t crc = own_crc(pixels, w, h);
    unsigned there = 0, next = 0;
    for (unsigned i = 0; i < w*h; i++) there += pixels[i] != 0;
    const Frame *shown = NULL;
    for (const Frame *r = frames[crc % SLOTS]; r; r = r->next) {
        if (r->crc != crc || r->w != w || r->h != h || (r->dots && there != r->dots)) continue;
        if (!shown || set_off[shown->set] > set_off[r->set]) shown = r;     /* (painted for more than one palette: the one that is up now) */
    }
    if (shown) {
        const Frame *r = shown;
        for (unsigned i = 0; i < w*h; i++) {
            const uint8_t *c = r->rgb + 3*(r->dots && pixels[i] ? next++ : i);
            if (!pixels[i] || !(c[0] | c[1] | c[2])) continue;
            unsigned k = place_of(rgb_of(c), r->set);
            if (k != NOWHERE) ink[i] = (uint16_t)(PAINT_FIRST + k);
        }
        const uint8_t *at = r->rgb + 3*(r->dots ? r->dots : w*h);
        for (unsigned i = 0; i < r->moving; i++, at += moving_size(at[2])) {
            unsigned k = pixels[word(at)] ? moving_place(at[2], at+4) : NOWHERE;
            if (k != NOWHERE) ink[word(at)] = (uint16_t)(PAINT_FIRST + k);
        }
        if (r->set && w == 320 && h == 200) keep_scene(pixels, ink);
        return 1;
    }
    return 0;
}

int paints_ink(const uint8_t *pixels, unsigned w, unsigned h, uint16_t *ink)
{
    take();
    int found = find_ink(pixels, w, h, ink);
    leave();
    return found;
}

/* Whether FROM's palette, faded, isn't PAL: more than a quarter of its numbers have other colors there. (A scene turns some of its numbers round, the fire
 * of a title.) */
static int not_up(const OwnFade *fade, const uint32_t *from, const uint32_t *pal)
{
    int off = 0, n = 0;
    for (int i = 0; i < 256; i++) if (from[i]) {
        uint32_t c = own_fade_color(fade, from[i]);
        float far = 0;
        for (int at = 0; at < 24; at += 8) { float d = (float)(c >> at & 255) - (float)(pal[i] >> at & 255); far += d*d; }
        n++;
        off += far > FAR_OFF;
    }
    return 4*off >= n;
}

/* The step RUN stands at in PAL, -1 where its colors aren't there. */
static int step_of(const Run *run, const OwnFade *fade, const uint32_t *pal)
{
    int best = -1;
    float least = (float)FAR_OFF*run->count;
    uint32_t base[RUN_MOST];
    for (int i = 0; i < run->count; i++) base[i] = own_fade_color(fade, run->base[i]);
    for (int k = 0; k < run->count; k++) {
        float off = 0;
        for (int i = 0; i < run->count; i++) for (int at = 0; at < 24; at += 8) {
            float d = (float)(base[(i+k) % run->count] >> at & 255) - (float)(pal[run->first+i] >> at & 255);
            off += d*d;
        }
        if (off < least) { least = off; best = k; }
    }
    return best;
}

/* own_fade, but none where it is next to nothing: a few of the steady colors are a step off, and the painted ones are to be shown as they were painted. */
static OwnFade fade_of(const uint32_t *from, const uint32_t *pal)
{
    OwnFade f = own_fade(from, pal);
    int none = 1;
    for (int k = 0; k < 3; k++) none &= fabsf(f.a[k] - 1) < .01f && fabsf(f.b[k]) < 1.5f;
    return f.plain || none ? (OwnFade){.plain = 1} : f;
}

void paints_now(const uint32_t *pal)
{
    static unsigned done;                       /* (the colors so far as they were at the last call) */
    static OwnFade was[SETS];
    static uint8_t was_off[SETS];
    unsigned count = color_count, moving = move_count;
    uint32_t home[256], steady[256];
    uint8_t off[SETS] = {0};
    int known = own_palette(home, steady);
    if (testing()) {
        OwnFade f = known ? fade_of(steady, pal) : (OwnFade){0};
        int other = 0;                          /* (the area's numbers, as those of the last one or not) */
        for (int i = 32; i < 224; i++) other |= test_pal[i] != pal[i];
        if (f.plain && other) { memcpy(test_pal, pal, sizeof home); memcpy(test_pal+256, home, sizeof home); paint_news++; }
    }
    if (!count) return;
    fades[0] = known ? fade_of(steady, pal) : set_count ? fade_of(sets[0], pal) : (OwnFade){.plain = 1};
    for (int s = 1; s < set_count; s++) {
        fades[s] = fade_of(sets[s], pal);
        off[s] = (uint8_t)not_up(&fades[s], sets[s], pal);
        if (off[s]) fades[s] = (OwnFade){.plain = 1};       /* (none of its colors show: what fire and water do to the fit is no change) */
    }
    int turned = memcmp(was, fades, sizeof was) || memcmp(was_off, off, sizeof off);
    for (unsigned i = turned ? 0 : done; i < count; i++) {
        paint_color[i] = own_fade_color(&fades[set_of[i]], colors[i]);
        paint_is[i] = (uint8_t)((paint_is[i] & ~PAINT_OFF) | (off[set_of[i]] ? PAINT_OFF : 0));
    }
    if (turned) { memcpy(was, fades, sizeof was); memcpy(was_off, off, sizeof off); memcpy(set_off, off, sizeof off); paint_turn++; }
    done = count;
    int step[RUNS];
    for (int r = 0; moving && r < run_count; r++) step[r] = off[runs[r].set] ? -1 : step_of(&runs[r], &fades[runs[r].set], pal);
    /* (the same numbers can have other colors in another area: a run of these then says where they stand) */
    int stands[RUNS];
    for (int r = 0; moving && r < run_count; r++) {
        stands[r] = step[r];
        for (int q = 0; q < run_count && stands[r] < 0; q++)
            if (runs[q].set == runs[r].set && runs[q].first == runs[r].first && runs[q].count == runs[r].count) stands[r] = step[q];
    }
    for (unsigned k = 0; k < moving; k++) {
        const Move *m = &moves[k];
        int s = stands[m->run];
        if (m->place >= count) break;
        paint_is[m->place] = (uint8_t)((paint_is[m->place] & ~PAINT_OFF) | (s < 0 ? PAINT_OFF : 0));
        if (s < 0) continue;
        if (colors[m->place] != m->color[s]) { colors[m->place] = m->color[s]; lifted[m->place] = 0; }
        paint_color[m->place] = own_fade_color(&fades[set_of[m->place]], m->color[s]);
    }
}

void paints_window(uint32_t *pal) { memcpy(pal + PAINT_FIRST, paint_color, color_count*sizeof *paint_color); }

uint32_t paint_unfaded(unsigned place) { return colors[place]; }

uint32_t paint_lifted(unsigned place)
{
    if (!lifted[place]) lifted[place] = lift_color(colors[place]);
    return own_fade_color(&fades[set_of[place]], lifted[place]);
}
