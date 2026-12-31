/* Shadows that follow the clock (wide_sun.h): an area's ground without the shade painted on it, and what casts shade there. */
#include "wide_sun.h"
#include "gff_read.h"
#include "wide_soft.h"
#include <math.h>
#include <stdlib.h>

enum { W = SUN_W, H = SUN_H, COLUMNS = W/SUN_SQUARE, ROWS = H/SUN_SQUARE };
/* The Loader's file: "SUNSHD1", 0; how many pictures (2 bytes), objects (2) and areas (2); each picture (BMP) that casts shade, 3 bytes: its number, its kind; each
 * object that is a wall, the same; each area, 8: its number (2), 0 (2), where its part is. An area's part: a bit a square for the sky (SKY_SIZE),
 * the shades' numbers (256: 0, or the number out of the shade) and where they count (256: ANYWHERE under the sky, or only WITHIN what the walls
 * shade, or there and in every SQUARE that has much of them), how many feet (2), each foot: its square (2), its wall's height, 0, a bit a dot (32). At the
 * file's end: how many sets of numbers (2), each a bit a number (32), how many pictures that have shade drawn in (2), each its number (2) and which set of
 * numbers that shade is (1); "BARE" and where this begins (4). */
enum { HEAD = 14, SKY_SIZE = ROWS*COLUMNS/8, FOOT_SIZE = 36, SET_SIZE = 32, WITHIN = 2, SQUARE = 3 };
enum { STANDS = SUN_STANDS, PALES = SUN_PALES, FACE = SUN_FACE };

static const uint8_t *file;
static size_t file_n;
static uint8_t casts[65536], wall_kind[SUN_OBJECTS], shade_set[65536];     /* (SHADE_SET: from 1) */
static const uint8_t *shade_sets;

int sun_read(const char *path)
{
    static char have[1024];
    if (file && !strcmp(have, path)) return 1;
    SDL_free((void *)(uintptr_t)file);
    file = host_load(path, &file_n);
    SDL_strlcpy(have, path, sizeof have);
    if (!file || file_n < HEAD || memcmp(file, "SUNSHD1", 8)) { SDL_free((void *)(uintptr_t)file); file = NULL; return 0; }
    unsigned pictures = u16(file+8), objects = u16(file+10), areas = u16(file+12);
    if (HEAD + 3u*(pictures+objects) + 8u*areas > file_n) { SDL_free((void *)(uintptr_t)file); file = NULL; return 0; }
    memset(casts, 0, sizeof casts); memset(wall_kind, 0, sizeof wall_kind);
    const uint8_t *p = file+HEAD;
    for (unsigned i = 0; i < pictures; i++, p += 3) casts[u16(p)] = p[2];
    for (unsigned i = 0; i < objects; i++, p += 3) if (u16(p) < SUN_OBJECTS) wall_kind[u16(p)] = p[2];
    memset(shade_set, 0, sizeof shade_set);
    if (memcmp(file+file_n-8, "BARE", 4)) return 1;
    size_t at = u32(file+file_n-4), end = file_n-8;
    if (at > end || end-at < 4 || (end-at-4)/SET_SIZE < u16(file+at)) return 1;
    unsigned sets = u16(file+at);
    shade_sets = file+at+2;
    p = shade_sets + SET_SIZE*sets;
    if ((size_t)(file+end-p-2)/3 < u16(p)) return 1;
    for (unsigned n = u16(p), i = 0; i < n; i++) if (p[2+3*i+2] < sets) shade_set[u16(p+2+3*i)] = (uint8_t)(p[2+3*i+2]+1);
    return 1;
}

/* (a picture's stone or bark has dots of the same numbers here and there: shade is what hangs together and reaches the picture's edge, or a speck with nothing else beside it) */
uint8_t *sun_shade(unsigned bmp, uint8_t *dots, int w, int h)
{
    enum { LEAST = 6 };
    if (!file || !dots || w <= 0 || h <= 0 || bmp >= 65536 || !shade_set[bmp]) return NULL;
    const uint8_t *set = shade_sets + SET_SIZE*(shade_set[bmp]-1u);
    size_t all = (size_t)w*(size_t)h;
    uint8_t *shade = calloc(all, 1), *seen = calloc(all, 1);
    int *found = malloc(all*sizeof *found), any = 0;
    for (int i = 0; shade && seen && found && i < w*h; i++) {
        int n = 0, edge = 0, alone = 1;
        if (seen[i] || !(set[dots[i]/8] >> dots[i]%8 & 1)) continue;
        seen[i] = 1;
        found[n++] = i;
        for (int k = 0; k < n; k++) for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
            int x = found[k]%w+dx, y = found[k]/w+dy;
            if (x < 0 || y < 0 || x >= w || y >= h || !dots[y*w+x]) { edge = 1; continue; }
            if (!(set[dots[y*w+x]/8] >> dots[y*w+x]%8 & 1)) { alone = 0; continue; }
            if (seen[y*w+x]) continue;
            seen[y*w+x] = 1;
            found[n++] = y*w+x;
        }
        if ((n < LEAST && !alone) || !edge) continue;
        any = 1;
        for (int k = 0; k < n; k++) shade[found[k]] = dots[found[k]];
    }
    for (size_t i = 0; any && i < all; i++) if (shade[i]) dots[i] = 0;
    free(seen); free(found);
    if (!any) { free(shade); shade = NULL; }
    return shade;
}

int sun_casts(unsigned bmp) { return file && bmp < 65536 ? casts[bmp] : 0; }
int sun_wall(unsigned object) { return file && object < SUN_OBJECTS ? wall_kind[object] : 0; }

static const uint8_t *area_part(unsigned region)
{
    const uint8_t *p = file + HEAD + 3u*(u16(file+8)+u16(file+10));
    for (unsigned i = 0; i < u16(file+12); i++, p += 8) {
        size_t at = u32(p+4);
        if (u16(p) != region || at > file_n || file_n-at < SKY_SIZE+512+2 || (file_n-at-SKY_SIZE-514)/FOOT_SIZE < u16(file+at+SKY_SIZE+512)) continue;
        return file+at;
    }
    return NULL;
}

static void add_foot(SunMap *m, int y, int x0, int x1, int height)
{
    if (m->foots == m->foots_most) {
        int most = m->foots_most ? 2*m->foots_most : 4096;
        SunFoot *more = realloc(m->foot, (size_t)most*sizeof *more);
        if (!more) return;
        m->foot = more; m->foots_most = most;
    }
    m->foot[m->foots++] = (SunFoot){y, x0, x1, height};
}
static void add_run(SunMap *m, int x, int n, int up, int tall)
{
    if (m->runs == m->runs_most) {
        int most = m->runs_most ? 2*m->runs_most : 8192;
        SunRun *more = realloc(m->run, (size_t)most*sizeof *more);
        if (!more) return;
        m->run = more; m->runs_most = most;
    }
    m->run[m->runs++] = (SunRun){(uint16_t)x, (uint16_t)n, (uint8_t)up, (uint8_t)tall};
}

/* A roof over a few squares is none: a tile of floor in the open ground, which some areas have here and there. */
static void few_roofs(uint8_t *sky)
{
    enum { FEW = 12 };
    uint8_t *seen = calloc(ROWS*COLUMNS, 1);
    int *found = malloc(ROWS*COLUMNS*sizeof *found);
    for (int i = 0; seen && found && i < ROWS*COLUMNS; i++) {
        int n = 0;
        if (sky[i] || seen[i]) continue;
        seen[i] = 1;
        found[n++] = i;
        for (int k = 0; k < n; k++) {
            int c = found[k]%COLUMNS, next[4] = {c ? found[k]-1 : -1, c < COLUMNS-1 ? found[k]+1 : -1, found[k]-COLUMNS, found[k]+COLUMNS};
            for (int d = 0; d < 4; d++) if (next[d] >= 0 && next[d] < ROWS*COLUMNS && !sky[next[d]] && !seen[next[d]]) { seen[next[d]] = 1; found[n++] = next[d]; }
        }
        for (int k = 0; n < FEW && k < n; k++) sky[found[k]] = 1;
    }
    free(seen); free(found);
}

SunMap *sun_make(const char *path, int sequel, unsigned region)
{
    if (!sun_read(path)) return NULL;
    const uint8_t *part = area_part(region);
    SunMap *m = part ? calloc(1, sizeof *m) : NULL;
    if (!m) return NULL;
    m->region = (int)region; m->sequel = sequel;
    for (int i = 0; i < ROWS*COLUMNS; i++) m->sky[i/COLUMNS][i%COLUMNS] = part[i/8] >> i%8 & 1;
    few_roofs(&m->sky[0][0]);
    const uint8_t *foot = part+SKY_SIZE+514;
    uint8_t *stands = calloc(W, H);             /* (how tall the wall is on each dot of ground) */
    for (unsigned n = stands ? u16(part+SKY_SIZE+512) : 0; n; n--, foot += FOOT_SIZE) {
        int at = (int)u16(foot);
        if (at >= ROWS*COLUMNS) continue;
        for (int i = 4; i < FOOT_SIZE; i++) if (foot[i] != 0xFF) m->part[at/COLUMNS][at%COLUMNS] = 1;
        for (int r = 0; r < SUN_SQUARE; r++) for (int c = 0; c < SUN_SQUARE; c++)
            if (u16(foot+4+2*r) >> c & 1) stands[(size_t)(at/COLUMNS*SUN_SQUARE+r)*W + (size_t)(at%COLUMNS*SUN_SQUARE+c)] = foot[2];
    }
    for (int y = 0; stands && y < H; y++) for (int x = 0; x < W; ) {
        int e = x, height = stands[(size_t)y*W+(size_t)x];
        while (e < W && stands[(size_t)y*W+(size_t)e] == height) e++;
        if (height) add_foot(m, y, x, e-1, height);
        x = e;
    }
    free(stands);
    return m;
}
void sun_free(SunMap *m)
{
    if (!m) return;
    for (int i = 0; i < m->things; i++) free(m->thing[i].cut);
    free(m->foot); free(m->run); free(m->solid); free(m->bare[0]); free(m->bare[1]); free(m);
}

/* What stands on one foot (a tree, a pillar) is laid down whole, row by row from its lowest. What is as deep as it is wide (a tent, a boulder) stands on
 * the lowest dot of each of its columns. A row of pales up the screen (the arena's bones) shows them one before the other: the shade drawn beside each says
 * where it stands, and light falls through between them. */
static void pales(SunMap *m, const uint8_t *shade, int w, int h, int bottom)
{
    enum { APART = 9 };
    static const uint8_t tall[] = {20, 32, 38, 26};
    for (int y = h-1, last = h+APART; shade && y >= 0; y--) {
        int x = 0;
        while (x < w && !shade[y*w+x]) x++;
        if (x == w || last-y < APART) continue;
        last = y;
        for (int k = 0; k < (int)sizeof tall; k++)
            if (x-(int)sizeof tall+k >= 0 && y <= bottom) add_run(m, x-(int)sizeof tall+k, 1, bottom-y, tall[k]);
    }
}
static int stood(SunMap *m, unsigned bmp, const uint8_t *dots, const uint8_t *shade, int w, int h, int dx, int dy)     /* (its place from 1, or 0) */
{
    int kind = bmp < 65536 ? casts[bmp] : 0, bottom = h-1;
    if (!kind || !dots || m->things >= (int)(sizeof m->thing/sizeof *m->thing)) return 0;
    for (int x = 0; bottom >= 0 && !dots[bottom*w+x]; ) if (++x == w) { bottom--; x = 0; }
    if (bottom < 0) return 0;
    SunThing *t = &m->thing[m->things++];
    *t = (SunThing){m->runs, 0, w, bottom, dx, dy, 0, kind == STANDS ? cut_make(dots, w, h, bottom) : NULL};
    if (kind == PALES) pales(m, shade, w, h, bottom);
    else if (kind == STANDS && !t->cut) for (int y = bottom; y >= 0 && bottom-y <= SUN_ROWS; y--) for (int x = 0; x < w; ) {
        int e = x;
        while (e < w && dots[y*w+e]) e++;
        if (e > x) add_run(m, x, e-x, bottom-y, 0);
        x = e+1;
    } else for (int x = 0; !t->cut && x < w; x++) {
        enum { HANGS = 24 };                    /* (a column that ends higher than this has nothing under it) */
        int low = bottom, high = 0;
        while (low >= 0 && !dots[low*w+x]) low--;
        while (high < low && !dots[high*w+x]) high++;
        if (low >= 0 && bottom-low <= HANGS) add_run(m, x, 1, bottom-low, low-high < SUN_ROWS ? low-high : SUN_ROWS);
    }
    t->runs = m->runs - t->first;
    return m->things;
}

void sun_kind(SunMap *m, unsigned object, unsigned bmp, const uint8_t *dots, const uint8_t *shade, int w, int h, int dx, int dy)
{
    if (object >= SUN_OBJECTS || m->of[object]) return;
    m->of[object] = (int16_t)stood(m, bmp, dots, shade, w, h, dx, dy);
    if (m->of[object] && !m->of_picture[bmp]) m->of_picture[bmp] = m->of[object];
}

void sun_open(SunMap *m, unsigned bmp, const uint8_t *dots, const uint8_t *shade, int w, int h, int dx, int dy)
{
    int first = bmp < 65536 ? m->of_picture[bmp] : 0;
    if (first && !m->thing[first-1].open && (m->thing[first-1].open = stood(m, bmp, dots, shade, w, h, dx, dy))) m->gates++;
}

void sun_placed(SunMap *m, unsigned object, const uint8_t *dots, const uint8_t *shade, int w, int h, int x, int y, int mirrored)
{
    uint8_t **bare = &m->bare[!object];
    if (shade && (*bare || (*bare = calloc(W, H)))) for (int i = 0; i < w*h; i++) {
        int across = x + (mirrored ? w-1 - i%w : i%w), down = y + i/w;
        if (shade[i] && across >= 0 && down >= 0 && across < W && down < H) (*bare)[(size_t)down*W + (size_t)across] = shade[i];
    }
    int kind = object < SUN_OBJECTS ? wall_kind[object] : 0;
    if (!kind || !dots || (!m->solid && !(m->solid = calloc(W, H)))) return;
    m->walls = 1;
    for (int c = 0; c < w; c++) {
        int on = 0, at = x + (mirrored ? w-1-c : c);
        for (int r = 0; r < h; r++) {           /* (a face is solid from its top down, whatever door or window is in it) */
            on = dots[r*w+c] || (on && kind == FACE);
            if (on && at >= 0 && at < W && y+r >= 0 && y+r < H) m->solid[(size_t)(y+r)*W + (size_t)at] = 1;
        }
    }
}

/* The ground under the walls that are pictures, the sequel's (playtest/wallshade.py's feet): a picture is its foot drawn again and again
 * up to its height, so ground is foot where the picture goes on unbroken from there up so far; at the lower edge a lower piece counts for what it has. */
static void find_feet(SunMap *m)
{
    enum { HEIGHT = 52, THICK = 12, REACH = 32 };
    static uint16_t run[W];
    memset(run, 0, sizeof run);
    for (int y = 0; y < H; y++) {
        const uint8_t *row = m->solid + (size_t)y*W;
        int from = 0, was = 0;
        for (int x = 0; x <= W; x++) {
            int slide = 0;
            if (x < W) {
                run[x] = row[x] ? (uint16_t)(run[x]+1) : 0;
                if (run[x] > HEIGHT) slide = REACH;
                else if (row[x] && (y+THICK >= H || !row[x + THICK*W])) slide = run[x] > THICK ? (run[x]-THICK)*REACH/HEIGHT : 0;
            }
            if (slide == was) continue;
            if (was) add_foot(m, y, from, x-1, 2*was);
            from = x; was = slide;
        }
    }
    free(m->solid); m->solid = NULL;
}

static void fill(uint8_t *out, int w, int h, int y, int x0, int x1)
{
    if (y < 0 || y >= h) return;
    if (x0 < 0) x0 = 0;
    if (x1 >= w) x1 = w-1;
    if (x0 <= x1) memset(out + (size_t)y*(size_t)w + (size_t)x0, 255, (size_t)(x1-x0+1));
}
/* The shade of dots X0 to X1 that stand on Y and are HEIGHT tall, from FROM dots up. */
static void sweep(uint8_t *out, int w, int h, int y, int x0, int x1, int from, int height, float lean)
{
    for (int d = from/2; d <= height/2; d++) {
        int a = (int)lrintf(lean*(float)(2*d > from ? 2*d-1 : from)), b = (int)lrintf(lean*(float)(2*d+1 < height ? 2*d+1 : height));
        fill(out, w, h, y+d, x0 + (a < b ? a : b), x1 + (a < b ? b : a));
    }
}

void sun_ground(SunMap *m, const uint8_t *numbers, const uint8_t *things, const uint8_t *squares, const float colors[256][3])
{
    enum { ROUND = 2 };                         /* (the painted shade's edge is not quite where the rule has it) */
    memcpy(m->ground, numbers, sizeof m->ground);
    /* (the tops of Shattered Lands' walls are ground tiles) */
    for (int i = 0; m->foots && i < ROWS*COLUMNS; i++)
        if (squares[i] >= 192 && !m->part[i/COLUMNS][i%COLUMNS] && m->sky[i/COLUMNS][i%COLUMNS]) m->sky[i/COLUMNS][i%COLUMNS] = SUN_TOP;
    if (m->solid) find_feet(m);
    const uint8_t *part = area_part((unsigned)m->region), *to = part+SKY_SIZE, *where = to+256;
    for (int i = 0; i < m->foots; i++) {
        const SunFoot *f = &m->foot[i];
        for (int d = -ROUND; d <= ROUND; d += ROUND) sweep((uint8_t *)m->still, W, H, f->y+d, f->x0-ROUND, f->x1+ROUND, 0, f->height, .5f);
    }
    const uint8_t *shade = (const uint8_t *)m->still;
    uint8_t *lift = (uint8_t *)m->lift;
    static uint8_t shaded[ROWS][COLUMNS];
    enum { MUCH = SUN_SQUARE*SUN_SQUARE/8 };
    for (int i = 0; i < ROWS*COLUMNS; i++) {
        int n = 0;
        for (int k = 0; k < SUN_SQUARE*SUN_SQUARE; k++)
            n += where[numbers[(size_t)(i/COLUMNS*SUN_SQUARE + k/SUN_SQUARE)*W + (size_t)(i%COLUMNS*SUN_SQUARE + k%SUN_SQUARE)]] == SQUARE;
        shaded[i/COLUMNS][i%COLUMNS] = n >= MUCH;
    }
    for (size_t i = 0; i < (size_t)W*H; i++) {
        uint8_t n = numbers[i];
        if (m->sky[i/W/SUN_SQUARE][i%W/SUN_SQUARE] != SUN_OPEN) continue;
        /* (the sequel's helper paints its walls' shade as it draws the floor: there the ground itself is told, to be put back) */
        if (m->walls && shade[i]) lift[i] = n;
        else if (to[n] && (where[n] == WITHIN ? shade[i] : where[n] != SQUARE || shade[i] || shaded[i/W/SUN_SQUARE][i%W/SUN_SQUARE])) lift[i] = to[n];
    }
    memset(m->still, 0, sizeof m->still);
    /* (where the shade in a picture falls on another thing it stays, as it does under a roof) */
    for (int k = 0; k < 2; k++) for (size_t i = 0; m->bare[k] && i < (size_t)W*H; i++) if (m->bare[k][i]) {
        size_t row = i/W/SUN_SQUARE, column = i%W/SUN_SQUARE;
        if (things[i] || m->sky[row][column] != SUN_OPEN) m->bare[k][i] = 0;
        else m->bared[row][column] = 1;
    }
    /* (the new shade is as deep and as warm as the painted was, where there was enough of it to go by) */
    enum { ENOUGH = 20000 };
    double painted[3] = {0}, bare[3] = {0};
    int dots = 0;
    for (size_t i = 0; !m->walls && i < (size_t)W*H; i++) if (lift[i]) {
        dots++;
        for (int k = 0; k < 3; k++) { painted[k] += colors[numbers[i]][k]; bare[k] += colors[lift[i]][k]; }
    }
    for (int k = 0; k < 3; k++) m->left[k] = dots >= ENOUGH && bare[k] > 0 ? (float)(painted[k]/bare[k]) : soft_whole[m->sequel != 0][k];
}

/* A run of an outline laid on the ground of OUT, from feet at Y and a corner at X. */
static void lay(uint8_t *out, int w, int h, int y, int x, int n, int up, float lean)
{
    int a = (int)lrintf(lean*(float)(up ? up-1 : 0)), b = (int)lrintf(lean*(float)(up+1));
    if (fabsf(lean) <= .5f) a = b = (int)lrintf(lean*(float)up);
    fill(out, w, h, y + up/2, x + (a < b ? a : b), x + n-1 + (a < b ? b : a));
}

/* CUT laid on the ground of OUT, its lowest row at Y and its left edge at X: sharp at the feet and softer the further it falls. */
static void lay_cut(uint8_t *out, int w, int h, const Cut *cut, int x, int y, int mirrored, float lean)
{
    enum { AROUND = 3 };
    int tall = cut->h < SUN_ROWS ? cut->h : SUN_ROWS;
    for (int r = -CUT_SPOT_UP; r < CUT_SPOT_DOWN; r++) for (int c = -CUT_SPOT_ASIDE; c < cut->w + CUT_SPOT_ASIDE; c++) {
        if (y+r < 0 || y+r >= h || x+c < 0 || x+c >= w) continue;
        float u = (float)c + .5f;
        uint8_t *dot = out + (size_t)(y+r)*(size_t)w + (size_t)(x+c), is = (uint8_t)(255*cut_spot(cut, mirrored ? (float)cut->w - u : u, .5f - (float)r));
        if (is > *dot) *dot = is;
    }
    for (int d = 0; 2*d <= tall+AROUND; d++) {
        int row = y+d;
        if (row < 0 || row >= h) continue;
        float v = 2*(float)d + .5f, soft = 1.2f + .04f*v, falls = (float)x + lean*v;
        int from = (int)floorf(falls) - AROUND, to = from + cut->w + 2*AROUND + 1;
        if (from < 0) from = 0;
        if (to >= w) to = w-1;
        uint8_t *dot = out + (size_t)row*(size_t)w;
        for (int c = from; c <= to; c++) {
            float u = (float)c + .5f - falls;
            int is = (int)(255*cut_at(cut, mirrored ? (float)cut->w - u : u, v, soft) + .5f);
            if (is > dot[c]) dot[c] = (uint8_t)is;
        }
    }
}

/* What thing ID of the game's stands as, from 1: its picture's place, or its open gate's. */
static int stands_as(const SunMap *m, Things g, unsigned id)
{
    int which = m->of_picture[thing_picture(g, id)];
    return which && m->thing[which-1].open && thing_frame(g, id) ? m->thing[which-1].open : which;
}

/* The gates in the game's list, folded into one word. */
static unsigned gates(const SunMap *m, Things g)
{
    unsigned is = 0;
    if (!m->gates) return 0;
    DrawList list = draw_list(g);
    for (unsigned e = 0; e < list.count && e < 4096; e++) {
        unsigned id = mem_read16(g.cpu, list.seg, (uint16_t)(list.off + e*8 + 6));
        if (id >= (g.ravager ? RAV_THINGS_MAX : SL_THINGS_MAX)) continue;
        int first = m->of_picture[thing_picture(g, id)];
        if (first && m->thing[first-1].open) is = is*31 + 2*id + (stands_as(m, g, id) != first) + 1;
    }
    return is;
}
int sun_stale(const SunMap *m, Things g) { return m->stood != gates(m, g); }

void sun_cast(SunMap *m, Things g, SunNow now)
{
    m->stood = gates(m, g);
    memset(m->still, 0, sizeof m->still);
    if (!now.on || !now.strength) return;
    for (int i = 0; i < m->foots; i++) sweep((uint8_t *)m->still, W, H, m->foot[i].y, m->foot[i].x0, m->foot[i].x1, 0, m->foot[i].height, now.lean);
    DrawList list = draw_list(g);
    for (unsigned e = 0; e < list.count && e < 4096; e++) {
        uint16_t at = (uint16_t)(list.off + e*8);
        int id = (int16_t)mem_read16(g.cpu, list.seg, at+6);
        unsigned flags = mem_read8(g.cpu, list.seg, at+5);
        if (flags & 0x10 || id <= -SUN_OBJECTS || (id >= 0 && id >= (g.ravager ? RAV_THINGS_MAX : SL_THINGS_MAX))) continue;
        int which = id < 0 ? m->of[-id] : stands_as(m, g, (unsigned)id);
        if (!which) continue;
        const SunThing *t = &m->thing[which-1];
        int x = (int16_t)mem_read16(g.cpu, list.seg, at) - t->dx, y = (int16_t)mem_read16(g.cpu, list.seg, at+2) - t->dy + t->bottom;
        if (t->cut) { lay_cut((uint8_t *)m->still, W, H, t->cut, x, y, (flags & 0x80) != 0, now.lean); continue; }
        for (const SunRun *r = m->run + t->first, *end = r + t->runs; r < end; r++) {
            int left = x + (flags & 0x80 ? t->w - r->x - r->n : r->x);
            if (r->tall) sweep((uint8_t *)m->still, W, H, y - r->up, left, left, 0, r->tall, now.lean);
            else lay((uint8_t *)m->still, W, H, y, left, r->n, r->up, now.lean);
        }
    }
}

void sun_figure(uint8_t *out, const Cut *cut, int x, int y, int mirrored, float lean, int left, int top)
{
    lay_cut(out, 320, 200, cut, x - left, y - top, mirrored, lean);
}

int sun_floor(const SunMap *m, DotMark *marks, const uint8_t *numbers, const uint8_t *figures, SunNow now, int left, int top)
{
    int changed = 0;
    for (int r = 0; r < 200; r++) for (int c = 0; c < 320; c++) {
        int x = left+c, y = top+r, i = r*320+c;
        int sky = sun_sky(m, x, y);
        if (!sky) continue;
        DotMark mark = marks[i];
        if (mark & OWN_NUMBER) continue;
        uint8_t n = mark & OWN_AREA ? (uint8_t)mark : numbers[i], lit = n;
        if (m->lift[y][x] && (n == m->ground[y][x] || m->walls)) lit = m->lift[y][x];
        int deep = sky != SUN_OPEN ? 0 : m->still[y][x] > figures[i] ? m->still[y][x] : figures[i], shade = (deep*now.strength + 127)/255;
        if (lit == numbers[i] && !shade && !(mark & SOFT_SHADE)) continue;
        marks[i] = (mark & ~(SOFT_SHADE | 255u)) | OWN_AREA | lit | (DotMark)shade << SHADE_AT;
        changed = 1;
    }
    return changed;
}

int sun_bare_in(const SunMap *m, int left, int top)
{
    if (!m || !(m->bare[0] || m->bare[1])) return 0;
    for (int r = top < 0 ? 0 : top/SUN_SQUARE; r < ROWS && r*SUN_SQUARE < top+200; r++)
        for (int c = left < 0 ? 0 : left/SUN_SQUARE; c < COLUMNS && c*SUN_SQUARE < left+320; c++) if (m->bared[r][c]) return 1;
    return 0;
}

void sun_unshade(const SunMap *m, DotMark *marks, uint8_t *numbers, const DotMark *floor_marks, const uint8_t *floor, int left, int top)
{
    for (int i = 0; i < 64000; i++) {
        int x = left + i%320, y = top + i/320;
        if (!numbers[i] || (numbers[i] != sun_left_out(m, x, y, 0) && numbers[i] != sun_left_out(m, x, y, 1)) || marks[i] & (OWN_FIGURE | OWN_NUMBER)) continue;
        numbers[i] = floor[i];
        marks[i] = floor_marks[i];
    }
}

int wide_sun_on(void)
{
    const char *moves = getenv("DS_WIDE_SUN");
    return !(moves && !strcmp(moves, "0"));
}

SunNow sun_now(const uint8_t *at)
{
    enum { STEP = 15 };                         /* (minutes: ten of ours) */
    SunNow now = {0};
    unsigned sum = 0, minute = u16(at+4);
    for (int i = 0; i < SUN_SIZE-1; i++) sum += at[i];
    if (memcmp(at, "SUN1", 4) || !minute || minute > 24*60 || (sum & 255) != at[SUN_SIZE-1]) return now;
    now.on = 1;
    now.minute = (int)(minute-1)/STEP*STEP;
    float t = (float)now.minute/60, around = t-12, deep = fminf(1, fminf(t-6, 18-t));     /* (AROUND: hours past the highest) */
    if (deep <= 0) {                            /* (one moon, highest at 18:00 and gone by midnight; another up at 3:00, highest at 9:00) */
        around = t >= 18 ? t-18 : t-9;
        deep = .75f*(t >= 18 ? fminf(1, fminf(t-18.5f, 24-t)) : fminf(1, fminf(t-3, (6-t)/.6f)));
        now.moon = 1;
    }
    float lean = .5f*tanf(around*15*.97f*(float)M_PI/180);
    now.lean = lean < -SUN_MOST ? -SUN_MOST : lean > SUN_MOST ? SUN_MOST : lean;
    now.strength = deep > 0 ? (int)lrintf(deep*SHADE_ONE) : 0;
    if (!now.strength) now.lean = 0;
    return now;
}
