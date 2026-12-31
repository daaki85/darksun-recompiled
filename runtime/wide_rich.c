/* The sheet of richer colors for an area's map (wide_rich.h): the area drawn from the game's files as its 256 numbers, what each dot
 * is told from them (ground, rock, brick, water, lava, fire, a thing), and the changes laid over it. */
#include "wide_rich.h"
#include "gff_read.h"
#include "picture_unpack.h"
#include "runtime.h"
#include <math.h>
#include <stdlib.h>

enum { W = RICH_W, H = RICH_H, SQUARE = 16, COLUMNS = W/SQUARE, ROWS = H/SQUARE, N = W*H,
       FILES_MOST = 8, FIRES_MOST = 512, FIGURES = 1000, BIGGEST = 640*480 };
enum { GROUND, THINGS };

uint16_t rich_glow[256][3], rich_shade[256][3];
uint32_t rich_dims[RICH_MOST];
enum { STONY = 40 };                            /* (in 100: see tint_stones) */
static const float GLOW_MOST = 1.4f;             /* (what a glow of 255 is) */
static const float RANGE = .7f;                 /* (a change goes from exp(-RANGE) to exp(RANGE)) */

/* ------------------------------------------------------------------ the area as it is drawn */

typedef struct Art { unsigned w, h; int dx, dy; uint8_t *dots, *shade; int tried, water, fire, face, side, stands; struct Art *open; } Art;      /* (WATER: 1 + what water_in says; FIRE too; SHADE: sun_shade's) */
typedef struct {
    int sequel;
    unsigned region;
    Bytes file[FILES_MOST];
    int files, fires;
    struct { int x, y; uint8_t kind; } fire[FIRES_MOST];
    const uint8_t *squares, *tiles;             /* (GMAP: 192 and up a wall, 64 an obstacle; the ground's tile numbers) */
    uint8_t wall[ROWS*COLUMNS];                 /* (a wall's own picture is drawn over the square's ground) */
    float color[256][3], light[256];
    RichMap *posts;                             /* (what throws a shadow from a light goes there; NULL: not asked for) */
    SunMap *sun;                                /* (what of it casts shade under the sky, wide_sun.h; NULL: nothing) */
} Area;
/* The map while its sheet is worked out: RichDot's parts, a plane each. */
typedef struct {
    uint8_t number[2][RICH_H][RICH_W], glow[2][RICH_H][RICH_W], is[RICH_H][RICH_W], foot[RICH_H][RICH_W], like[256];
} Planes;
enum { IS_LAVA = 1, IS_WATER = 2, IS_FIRE = 4, OVER_WATER = 8 };    /* (what a dot is, or a color) */

/* The number of the first chunk of KIND in FILE, or -1. */
static int first_number(Bytes file, const char *kind)
{
    for (int i = 0; i < 1024; i++) if (entry(file, kind, (unsigned)i, 1).data) return i;
    return -1;
}

static Bytes chunk(const Area *a, const char *kind, unsigned id)
{
    for (int i = 0; i < a->files; i++) {
        Bytes b = entry(a->file[i], kind, id, 1);
        if (b.data) return b;
    }
    return (Bytes){0};
}

/* Where water is: no color tells it from blue stone, or a canal from grass. The area, whether it is in tiles or in things' pictures
 * (BMP), their numbers, and what its dots' colors are like there. */
enum { ANY, GREENISH, CYAN, BLUE, OLIVE };
static const struct { uint8_t sequel, region, things; uint16_t first, last; uint8_t like; } waters[] = {
    {0, 0x12, 0, 126, 171, GREENISH}, {0, 0x21, 0, 160, 217, GREENISH},                         /* (the swamps' ponds) */
    {0, 0x22, 0, 105, 138, CYAN}, {0, 0x23, 0, 49, 68, CYAN}, {0, 0x23, 0, 106, 133, CYAN},     /* (pools in the sand) */
    {0, 0x23, 0, 152, 154, CYAN}, {0, 0x23, 1, 1470, 1482, CYAN}, {0, 0x30, 1, 16192, 16228, CYAN},
    {0, 0x29, 0, 171, 171, ANY}, {0, 0x2f, 0, 87, 87, ANY},                                     /* (basins) */
    {0, 0x26, 0, 9, 11, OLIVE}, {0, 0x26, 0, 30, 32, OLIVE}, {0, 0x26, 0, 43, 53, OLIVE},       /* (canals) */
    {0, 0x26, 0, 73, 74, OLIVE}, {0, 0x26, 0, 87, 88, OLIVE}, {0, 0x26, 0, 102, 127, OLIVE},
    {0, 0x26, 0, 140, 174, OLIVE},
    {0, 0x32, 0, 9, 11, OLIVE}, {0, 0x32, 0, 30, 32, OLIVE}, {0, 0x32, 0, 43, 53, OLIVE},
    {0, 0x32, 0, 73, 74, OLIVE}, {0, 0x32, 0, 87, 88, OLIVE}, {0, 0x32, 0, 102, 127, OLIVE},
    {0, 0x32, 0, 140, 174, OLIVE},
    {0, 0x27, 0, 58, 63, BLUE}, {0, 0x27, 0, 74, 76, BLUE}, {0, 0x27, 0, 86, 89, BLUE},         /* (the sewers) */
    {1, 0x01, 1, 144, 168, CYAN}, {1, 0x3b, 1, 2972, 2977, CYAN},                               /* (the sequel's pond and oasis) */
};
static int like(const float *c, int what)
{
    return what == GREENISH ? c[1] > 1.08f*c[0] && c[1] >= c[2] : what == CYAN ? c[2] > 1.2f*c[0] && c[1] > 1.05f*c[0] :
           what == BLUE ? c[2] > 1.1f*c[0] : what == OLIVE ? c[1] >= .97f*c[0] && c[1] > 1.3f*c[2] : 1;
}
/* What color its water is where the picture ID (of a thing: THINGS) has some, else -1. */
static int water_in(const Area *a, int things, unsigned id)
{
    for (size_t i = 0; i < sizeof waters/sizeof *waters; i++)
        if (waters[i].sequel == a->sequel && waters[i].region == a->region && waters[i].things == things &&
            id >= waters[i].first && id <= waters[i].last) return waters[i].like;
    return -1;
}

/* The pictures (BMP) of what burns, how it does and how far below its top (the mod's worldlights.py has them all; here those whose first
 * picture is lit). */
enum { NO_FIRE, FIRE, COALS, CANDLE };
static const struct { uint8_t sequel, kind, down; uint16_t first, last; } fires[] = {
    {0, FIRE, 3, 140, 140}, {0, FIRE, 9, 255, 255}, {0, FIRE, 6, 870, 870}, {0, FIRE, 9, 43, 43}, {0, FIRE, 4, 706, 707}, {0, FIRE, 4, 806, 806},
    {0, FIRE, 4, 1368, 1368}, {0, FIRE, 4, 1982, 1982}, {0, FIRE, 4, 2011, 2011}, {0, FIRE, 6, 1983, 1983}, {0, FIRE, 6, 1990, 1990},
    {0, FIRE, 6, 1996, 1996}, {0, FIRE, 8, 1198, 1198}, {0, FIRE, 37, 580, 581}, {0, FIRE, 36, 1636, 1637}, {0, FIRE, 23, 735, 736},
    {0, FIRE, 35, 1168, 1169}, {0, FIRE, 35, 1761, 1762}, {0, FIRE, 11, 7010, 7010}, {0, FIRE, 11, 8181, 8181}, {0, FIRE, 7, 8182, 8182},
    {0, COALS, 4, 532, 532}, {0, COALS, 33, 134, 134}, {0, COALS, 33, 1396, 1396}, {0, COALS, 9, 153, 153}, {0, COALS, 8, 261, 261},
    {0, CANDLE, 14, 260, 260}, {0, CANDLE, 3, 206, 206}, {0, CANDLE, 2, 208, 208}, {0, CANDLE, 7, 790, 790}, {0, CANDLE, 33, 498, 500},
    {0, CANDLE, 33, 603, 603}, {0, CANDLE, 2, 515, 515}, {0, CANDLE, 2, 740, 740}, {0, CANDLE, 1, 530, 530},
    {1, FIRE, 30, 3343, 3343}, {1, FIRE, 7, 1162, 1162}, {1, FIRE, 24, 2634, 2634}, {1, FIRE, 31, 2638, 2638}, {1, FIRE, 11, 7010, 7010},
    {1, COALS, 6, 2569, 2569}, {1, COALS, 5, 3818, 3820}, {1, COALS, 40, 563, 564}, {1, COALS, 9, 1516, 1516}, {1, COALS, 10, 3061, 3061},
    {1, CANDLE, 5, 3121, 3121}, {1, CANDLE, 5, 3821, 3821}, {1, CANDLE, 4, 3822, 3822}, {1, CANDLE, 11, 2999, 2999},
};
static int fire_in(int sequel, unsigned id)
{
    for (int i = 0; i < (int)(sizeof fires/sizeof *fires); i++)
        if (fires[i].sequel == sequel && id >= fires[i].first && id <= fires[i].last) return i;
    return -1;
}

/* The first frame of a TILE, BMP or WALL chunk. */
static void frame_of(Bytes b, unsigned which, Art *art)
{
    art->tried = 1;
    if (b.n < 10 + 4*which || (which && which >= u16(b.data+4))) return;
    unsigned at = u32(b.data+6+4*which);
    if (at >= b.n || b.n-at < 10) return;
    const uint8_t *frame = b.data+at;
    unsigned w = u16(frame), h = u16(frame+2);
    int zeros = 0;
    if (!w || !h || w*h > BIGGEST || !(art->dots = calloc(w, h))) return;
    /* (many of the sequel's end in a run that is longer than what is left of the frame: what came before it stands) */
    if (!(in_runs(frame) ? unpack_runs : unpack_codes)(frame, b.data+b.n, w, h, art->dots, &zeros) && in_runs(frame)) {
        free(art->dots); art->dots = NULL;
        return;
    }
    art->w = w; art->h = h;
}
static void first_frame(Bytes b, Art *art) { frame_of(b, 0, art); }

/* The second frame of the picture BMP, where what it shows is another shape than ART, the first: a gate's when it is open. */
static Art *open_frame(Bytes b, unsigned bmp, const Art *art)
{
    Art *open = art->dots ? calloc(1, sizeof *open) : NULL;
    if (!open) return NULL;
    frame_of(b, 1, open);
    int same = open->dots && open->w == art->w && open->h == art->h;
    for (unsigned i = 0; same && i < art->w*art->h; i++) same = !open->dots[i] == !art->dots[i];
    if (!open->dots || same) { free(open->dots); free(open); return NULL; }
    open->dx = art->dx; open->dy = art->dy;
    open->shade = sun_shade(bmp, open->dots, (int)open->w, (int)open->h);
    return open;
}

/* The lowest row of ART with a dot in it, in column C (-1: in any), or -1. */
static int lowest(const Art *art, int c)
{
    int w = (int)art->w;
    for (int r = (int)art->h-1; r >= 0; r--) for (int x = c < 0 ? 0 : c; x < (c < 0 ? w : c+1); x++) if (art->dots[r*w+x]) return r;
    return -1;
}

/* What stands or hangs on a wall at X, Y, or in a doorway through it, is seen from the front: how many dots further down the ground before the wall begins (0: no
 * wall there). */
static int under(const Area *a, int x, int y)
{
    enum { DEEP = 4, WIDE = 3 };
    int c = x/SQUARE, r = y/SQUARE, n = 0;
    if (x < 0 || y < 0 || c >= COLUMNS) return 0;
    for (; n <= DEEP && r+n < ROWS; n++) {
        const uint8_t *row = a->squares + (r+n)*COLUMNS;
        int left = 0, right = 0;
        while (left <= WIDE && c-left >= 0 && row[c-left] < 192) left++;
        while (right <= WIDE && c+right < COLUMNS && row[c+right] < 192) right++;
        if (left + right - 1 > WIDE || c-left < 0 || c+right >= COLUMNS) break;
    }
    return n && n <= DEEP ? (r+n)*SQUARE + 2 - (y+1) : 0;
}

/* What throws a shadow from a light beside it, noted: OBJECT's picture BMP as it stands on the ground. */
static void note_post(RichMap *map, unsigned object, unsigned bmp, const Art *art)
{
    enum { FOOT = 8 };
    int kind = sun_casts(bmp), bottom = kind && art->dots ? lowest(art, -1) : -1, w = (int)art->w, x0 = w, x1 = 0, top = 0;
    if (bottom < 0 || map->posts >= RICH_POSTS) return;
    while (top < bottom) { int any = 0; for (int x = 0; x < w; x++) any |= art->dots[top*w+x]; if (any) break; top++; }
    for (int r = kind == SUN_BULKY ? top : bottom-FOOT < top ? top : bottom-FOOT; r <= bottom; r++) for (int x = 0; x < w; x++)
        if (art->dots[r*w+x]) { if (x < x0) x0 = x; if (x > x1) x1 = x; }
    int half = (x1-x0+1)/2, deep = kind == SUN_BULKY ? half/2 : 2;
    map->post[map->posts++] = (RichPost){(int16_t)art->dx, (int16_t)art->dy, (int16_t)((x0+x1+1)/2), (int16_t)(bottom-deep), (int16_t)w,
                                         (int16_t)(half < 3 ? 3 : half), (int16_t)(bottom-top+1), cut_make(art->dots, w, (int)art->h, bottom)};
    map->post_of[object] = (uint16_t)map->posts;
    if (bmp < 65536 && !map->post_of_picture[bmp]) map->post_of_picture[bmp] = (uint16_t)map->posts;
}

/* The row of the foot of column C of a wall's picture seen from the front, by the lowest dots of its W columns: its own, or over a doorway that of the wall on
 * both sides of it. */
static int face_foot(const int16_t *low, int w, int c)
{
    enum { DOOR = 3*SQUARE };
    int left = low[c], right = low[c];
    for (int d = 1; d <= DOOR; d++) {
        if (c-d >= 0 && low[c-d] > left) left = low[c-d];
        if (c+d < w && low[c+d] > right) right = low[c+d];
    }
    return left < right ? left : right;
}
static void put(const Area *a, Planes *m, const Art *art, int x0, int y0, int mirrored, int layer)
{
    if (!art->dots) return;
    int bottom = lowest(art, -1), feet = layer == THINGS ? y0+bottom+1 : 0, up = 0;
    if (feet && !art->face && !art->side) {
        int before = 0;                         /* (a wall or a doorway is behind it) */
        for (int k = 1; k < 4 && !up; k++) up = under(a, x0 + (int)art->w*k/4, feet-1);
        for (int back = 1; back <= 2 && back*SQUARE < bottom; back++) before |= under(a, x0 + (int)art->w/2, feet-1 - back*SQUARE);
        if (!up && !before && !art->stands) feet = 0;       /* (it lies flat, or hides nothing) */
    }
    int16_t low[W];
    for (int c = 0; art->face && c < (int)art->w && c < W; c++) low[c] = (int16_t)lowest(art, c);
    for (int c = 0; c < (int)art->w; c++) for (int r = 0, foot = art->face && art->w <= W ? y0 + face_foot(low, (int)art->w, mirrored ? (int)art->w-1-c : c) + 1 : feet+up; r < (int)art->h; r++) {
        int x = x0+c, y = y0+r;
        uint8_t n = art->dots[r*(int)art->w + (mirrored ? (int)art->w-1-c : c)];
        if (!n || x < 0 || y < 0 || x >= W || y >= H) continue;
        m->number[layer][y][x] = n;
        m->foot[y][x] = (uint8_t)(!feet ? 0 : art->side ? WALL_BESIDE : foot <= y ? 0 : (foot-y > FOOT_MOST ? FOOT_MOST : foot-y) | (art->face ? FOOT_FACE : 0));
        if (layer == GROUND) m->number[THINGS][y][x] = 0;
        int wet = art->water && like(a->color[n], art->water-1);
        m->is[y][x] = wet ? IS_WATER : layer == THINGS && m->is[y][x] & (IS_WATER | OVER_WATER) ? OVER_WATER : 0;
        if (wet) m->like[n] |= IS_WATER;
    }
}

typedef struct { int x, y, lift, mirrored; unsigned object; int order; } Placed;
static int by_row(const void *a, const void *b)
{
    const Placed *p = a, *q = b;
    return p->y != q->y ? p->y - q->y : p->order - q->order;
}

/* The square P stands on, if it is no wider: no wall to the light, though nobody walks through it. */
static void stand(RichMap *map, const Placed *p)
{
    const RichPost *post = &map->post[map->post_of[p->object]-1];
    int x = p->x - post->dx + (p->mirrored ? post->w - post->x : post->x), y = p->y - post->dy + post->y;
    for (int d = -1; 2*post->half <= SQUARE+4 && d <= 1; d++) {
        int c = (x + d*(post->half-1))/SQUARE, r = y/SQUARE;
        if (x > post->half && y > 0 && c < COLUMNS && r < ROWS) map->slim[r*COLUMNS + c] = 1;
    }
}

/* Tiles, then row by row the things and the walls, as the games draw them. */
static int draw_area(Area *a, Planes *m)
{
    Bytes squares = chunk(a, "GMAP", a->region), tiles = chunk(a, a->sequel ? "MAP " : "RMAP", a->region);
    Bytes placed = chunk(a, "ETAB", a->region), pal = chunk(a, "PAL ", a->region);
    if (squares.n < ROWS*COLUMNS || tiles.n < ROWS*COLUMNS || pal.n < 768) return 0;
    a->squares = squares.data; a->tiles = tiles.data;
    for (int i = 0; i < 256; i++) {
        for (int k = 0; k < 3; k++) { int v = 4*pal.data[3*i+k]; a->color[i][k] = (float)(v > 255 ? 255 : v); }
        a->light[i] = .3f*a->color[i][0] + .59f*a->color[i][1] + .11f*a->color[i][2];
    }
    static Art tile[256], wall[32];
    memset(tile, 0, sizeof tile); memset(wall, 0, sizeof wall);
    enum { OBJECTS = 32768 };
    Art *object = calloc(OBJECTS, sizeof *object);
    size_t count = placed.n/8;
    Placed *list = calloc(count+1, sizeof *list);
    int done = object && list;
    for (int i = 0; done && i < ROWS*COLUMNS; i++) {
        unsigned t = tiles.data[i];
        if (!t) continue;
        if (!tile[t].tried) { first_frame(chunk(a, "TILE", t), &tile[t]); tile[t].water = 1+water_in(a, 0, t); }
        put(a, m, &tile[t], i%COLUMNS*SQUARE, i/COLUMNS*SQUARE, 0, GROUND);
    }
    for (size_t i = 0; done && i < count; i++) {
        const uint8_t *p = placed.data + 8*i;
        int o = (int16_t)u16(p+6);
        list[i] = (Placed){(int16_t)u16(p), (int16_t)u16(p+2), p[4], p[5] >> 7, (unsigned)(o < 0 ? -o : o), (int)i};
    }
    if (done) qsort(list, count, sizeof *list, by_row);
    size_t next = 0;
    for (int r = 0; done && r < ROWS; r++) {
        for (; next < count && list[next].y < (r+1)*SQUARE; next++) {
            const Placed *p = &list[next];
            if (p->object < FIGURES || p->object >= OBJECTS) continue;
            Art *art = &object[p->object];
            if (!art->tried) {
                Bytes o = chunk(a, "OJFF", p->object);
                art->tried = 1;
                if (o.n >= 14) {
                    art->dx = (int16_t)u16(o.data+2); art->dy = (int16_t)u16(o.data+4);
                    first_frame(chunk(a, "BMP ", u16(o.data+12)), art);
                    art->water = 1+water_in(a, 1, u16(o.data+12));
                    art->fire = 1+fire_in(a->sequel, u16(o.data+12));
                    art->face = sun_wall(p->object) == SUN_FACE;
                    art->side = sun_wall(p->object) == SUN_SIDE;
                    if (a->sun && sun_casts(u16(o.data+12))) art->open = open_frame(chunk(a, "BMP ", u16(o.data+12)), u16(o.data+12), art);
                    if (a->sun) art->shade = sun_shade(u16(o.data+12), art->dots, (int)art->w, (int)art->h);
                    art->stands = sun_casts(u16(o.data+12)) != 0;
                    if (a->posts) note_post(a->posts, p->object, u16(o.data+12), art);
                    if (a->sun) sun_kind(a->sun, p->object, u16(o.data+12), art->dots, art->shade, (int)art->w, (int)art->h, art->dx, art->dy);
                    if (art->open) sun_open(a->sun, u16(o.data+12), art->open->dots, art->open->shade, (int)art->open->w, (int)art->open->h, art->dx, art->dy);
                }
            }
            if (art->fire && art->dots && a->fires < FIRES_MOST) {
                a->fire[a->fires].x = p->x - art->dx + (int)art->w/2;
                a->fire[a->fires].y = p->y - art->dy - p->lift + fires[art->fire-1].down;
                a->fire[a->fires++].kind = fires[art->fire-1].kind;
            }
            if (a->sun) sun_placed(a->sun, p->object, art->dots, art->shade, (int)art->w, (int)art->h, p->x - art->dx, p->y - art->dy - p->lift, p->mirrored);
            if (art->open) sun_placed(a->sun, 0, art->open->dots, art->open->shade, (int)art->open->w, (int)art->open->h, p->x - art->dx, p->y - art->dy - p->lift, p->mirrored);
            if (a->posts && a->posts->post_of[p->object]) stand(a->posts, p);
            put(a, m, art, p->x - art->dx, p->y - art->dy - p->lift, p->mirrored, THINGS);
        }
        for (int c = 0; c < COLUMNS; c++) {
            unsigned w = squares.data[r*COLUMNS+c] & 31;
            if (!w) continue;
            if (!wall[w].tried) first_frame(chunk(a, "WALL", a->region*100 + w-1), &wall[w]);
            if (wall[w].dots) a->wall[r*COLUMNS+c] = 1;
            put(a, m, &wall[w], c*SQUARE+8 - (int)wall[w].w/2, (r+1)*SQUARE - (int)wall[w].h, 0, GROUND);
        }
    }
    for (int i = 0; i < 256; i++) free(tile[i].dots);
    for (int i = 0; i < 32; i++) free(wall[i].dots);
    for (int i = 0; object && i < OBJECTS; i++) {
        if (object[i].open) { free(object[i].open->dots); free(object[i].open->shade); free(object[i].open); }
        free(object[i].dots); free(object[i].shade);
    }
    free(object); free(list);
    return done;
}

/* ------------------------------------------------------------------ fields over the map */

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float between(float v, float lo, float hi) { v = clampf((v-lo)/(hi-lo), 0, 1); return v*v*(3-2*v); }

/* F, W2 by H2, blurred in place along both ways by about SX and SY dots (three running means come close to the bell). */
static void blur(float *f, int w, int h, float sx, float sy)
{
    int longest = w > h ? w : h;
    float *t = malloc((size_t)longest*sizeof *t), *sum = malloc((size_t)w*sizeof *sum);
    float *rows = malloc((size_t)w*(size_t)h*sizeof *rows);
    if (t && sum && rows) for (int pass = 0; pass < 3; pass++) {
        int rx = (int)((sqrtf(4*sx*sx+1)-1)/2 + .5f), ry = (int)((sqrtf(4*sy*sy+1)-1)/2 + .5f);
        if (rx) for (int y = 0; y < h; y++) {
            float *line = f + (size_t)y*w, s = line[0]*(float)(rx+1), k = 1.f/(float)(2*rx+1);
            for (int x = 1; x <= rx; x++) s += line[x < w ? x : w-1];
            for (int x = 0; x < w; x++) {
                t[x] = s*k;
                s += line[x+rx+1 < w ? x+rx+1 : w-1] - line[x-rx > 0 ? x-rx : 0];
            }
            memcpy(line, t, (size_t)w*sizeof *t);
        }
        if (ry) {
            float k = 1.f/(float)(2*ry+1);
            memcpy(rows, f, (size_t)w*(size_t)h*sizeof *f);
            for (int x = 0; x < w; x++) sum[x] = rows[x]*(float)(ry+1);
            for (int y = 1; y <= ry; y++) { const float *l = rows + (size_t)(y < h ? y : h-1)*w; for (int x = 0; x < w; x++) sum[x] += l[x]; }
            for (int y = 0; y < h; y++) {
                float *out = f + (size_t)y*w;
                const float *in = rows + (size_t)(y+ry+1 < h ? y+ry+1 : h-1)*w, *off = rows + (size_t)(y-ry > 0 ? y-ry : 0)*w;
                for (int x = 0; x < w; x++) { out[x] = sum[x]*k; sum[x] += in[x] - off[x]; }
            }
        }
    }
    free(t); free(sum); free(rows);
}

/* A field at a quarter of the map's size, for what changes slowly. */
enum { QW = W/4, QH = H/4, QN = QW*QH };
static float at_quarter(const float *q, int x, int y)
{
    float fx = clampf(((float)x+.5f)/4 - .5f, 0, QW-1.001f), fy = clampf(((float)y+.5f)/4 - .5f, 0, QH-1.001f);
    int ix = (int)fx, iy = (int)fy;
    const float *p = q + (size_t)iy*QW + ix;
    fx -= (float)ix; fy -= (float)iy;
    return (p[0]*(1-fx) + p[1]*fx)*(1-fy) + (p[QW]*(1-fx) + p[QW+1]*fx)*fy;
}
static uint32_t scramble(uint32_t v) { v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; return v ^ v >> 16; }
/* Slow noise, -2 to 2, that changes over about SX by SY dots. */
static void noise(float *q, unsigned seed, float sx, float sy)
{
    for (int i = 0; i < QN; i++) {
        uint32_t a = scramble((uint32_t)i*31u + seed*7919u), b = scramble(a + 0x9e3779b9u);
        q[i] = (float)(a & 0xFFFF)/65536.f + (float)(b & 0xFFFF)/65536.f - 1.f;
    }
    blur(q, QW, QH, sx/4, sy/4);
    double s = 0, ss = 0;
    for (int i = 0; i < QN; i++) { s += q[i]; ss += q[i]*q[i]; }
    float mean = (float)(s/QN), each = 1.f/(sqrtf((float)(ss/QN) - mean*mean) + 1e-9f);
    for (int i = 0; i < QN; i++) q[i] = clampf((q[i]-mean)*each, -2, 2);
}

/* How far each dot of IN is from the nearest that is not, in thirds of a dot, up to MOST. */
static void inward(const uint8_t *in, uint8_t *far, unsigned most)
{
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        size_t i = (size_t)y*W + x;
        unsigned d = in[i] ? most : 0;
        if (d && y) {
            if (far[i-W]+3u < d) d = far[i-W]+3u;
            if (x && far[i-W-1]+4u < d) d = far[i-W-1]+4u;
            if (x < W-1 && far[i-W+1]+4u < d) d = far[i-W+1]+4u;
        }
        if (d && x && far[i-1]+3u < d) d = far[i-1]+3u;
        far[i] = (uint8_t)d;
    }
    for (int y = H-1; y >= 0; y--) for (int x = W-1; x >= 0; x--) {
        size_t i = (size_t)y*W + x;
        unsigned d = far[i];
        if (d && y < H-1) {
            if (far[i+W]+3u < d) d = far[i+W]+3u;
            if (x < W-1 && far[i+W+1]+4u < d) d = far[i+W+1]+4u;
            if (x && far[i+W-1]+4u < d) d = far[i+W-1]+4u;
        }
        if (d && x < W-1 && far[i+1]+3u < d) d = far[i+1]+3u;
        far[i] = (uint8_t)d;
    }
}

/* The touching dots of IN as numbered pieces (0: not in one), and how many there are; -1: no memory. */
static int pieces(const uint8_t *in, int32_t *piece)
{
    int32_t *up = malloc(((size_t)N/2+2)*sizeof *up);
    if (!up) return -1;
    int32_t n = 0;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        size_t i = (size_t)y*W + x;
        piece[i] = 0;
        if (!in[i]) continue;
        int32_t a = x ? piece[i-1] : 0, b = y ? piece[i-W] : 0;
        while (a && up[a] != a) a = up[a] = up[up[a]];
        while (b && up[b] != b) b = up[b] = up[up[b]];
        if (!a && !b) { ++n; up[n] = n; piece[i] = n; }
        else if (a && b) { int32_t least = a < b ? a : b; up[a] = up[b] = least; piece[i] = least; }
        else piece[i] = a ? a : b;
    }
    for (int32_t i = 1; i <= n; i++) { int32_t a = i; while (up[a] != a) a = up[a]; up[i] = a; }
    for (size_t i = 0; i < N; i++) if (piece[i]) piece[i] = up[piece[i]];
    free(up);
    return n;
}

/* ------------------------------------------------------------------ what is what, and its changes */

typedef struct {
    Area area;
    Planes *map;
    uint8_t rock_tile[256];             /* (each tile: whether its squares are mostly blocked) */
    float *a, *b, *c;                   /* (three fields of the whole map, for use in turn) */
    float *q[6];                        /* (and six of a quarter) */
    float *rock;                        /* (0 to 1: rock itself, softly) */
    uint8_t *mask, *far, *what;         /* (two more; and the map's IS) */
    int32_t *piece;
    int16_t *more[2];                   /* (each layer's changes so far, as logarithms in 4096ths) */
    struct { uint8_t shade; int8_t dx, dy; } *by;       /* (each dot's shade of a thing, and where that is: RichDot) */
} Work;

static void change(Work *w, int layer, size_t i, float by, const float *color)
{
    int16_t *m = w->more[layer] + 3*i;
    for (int k = 0; k < 3; k++) m[k] = (int16_t)(m[k] + lrintf(by*color[k]*4096));
}
/* The changes at their most: what a dot's red, green and blue are multiplied by. */
static float tints[][3] = {
#define EACH(name, r, g, b) {r, g, b},
#define ALL_TINTS \
    EACH(RED_SAND, 1.04f, 1.24f, 1.10f) EACH(RED_SAND_2, 1.07f, .97f, .90f) \
    EACH(TAN, 1.045f, 1.08f, 1.05f) EACH(TAN_2, 1.03f, .995f, .94f) \
    EACH(GREEN, 1.20f, 1.06f, .92f) EACH(GREEN_2, .92f, 1.04f, 1.18f) \
    EACH(GREY, 1.05f, 1.01f, .96f) EACH(GREY_2, .98f, 1.01f, 1.04f) \
    EACH(TEXTURE, 1.07f, 1.015f, .90f) EACH(STONES, 1.06f, .99f, .90f) EACH(STONES_2, 1.05f, 1.05f, 1.05f) \
    EACH(RIM_RED, 1.10f, 1.20f, 1.10f) EACH(FOOT_RED, .80f, .70f, .86f) \
    EACH(RIM, 1.12f, 1.13f, 1.02f) EACH(RIM_GREY, 1.10f, 1.10f, 1.08f) EACH(FOOT, .85f, .81f, .96f) \
    EACH(SHADE, .87f, .86f, .96f) EACH(ROUND, 1.20f, 1.17f, 1.06f) \
    EACH(SHALLOW, 1.03f, 1.08f, .99f) EACH(DEEP, .70f, .80f, .93f) EACH(RIPPLE, .95f, 1.03f, 1.05f) EACH(SHORE, .84f, .84f, .88f) \
    EACH(HOT, 1.05f, 1.36f, 1.40f) EACH(COOLER, .90f, .68f, .80f)
    ALL_TINTS
#undef EACH
};
#define EACH(name, r, g, b) name,
enum { ALL_TINTS TINTS };
#undef EACH

static const float *color_of(const Work *w, int layer, size_t i) { return w->area.color[(&w->map->number[layer][0][0])[i]]; }
static float light_of_dot(const Work *w, int layer, size_t i) { return w->area.light[(&w->map->number[layer][0][0])[i]]; }
static int top(const Work *w, size_t i) { return (&w->map->number[THINGS][0][0])[i] != 0; }

/* Which numbers are lava or fire in this area's colors. */
static void sort_numbers(Work *w)
{
    for (int i = 1; i < 256; i++) {
        const float *c = w->area.color[i];
        int lava = w->area.sequel ? i >= 40 && i < 48 : i >= 224 && i < 240;
        int flame = w->area.sequel ? i < 32 : i >= 240 && i < 249;
        if (lava && c[0] > 125 && c[0] > 1.7f*c[1] && c[2] < 40) w->map->like[i] |= IS_LAVA;
        if (flame && c[0] > 180 && c[0] > 1.5f*c[2]) w->map->like[i] |= IS_FIRE;
    }
}

/* The tiles that may be rock: their squares are mostly blocked. */
static void sort_tiles(Work *w)
{
    static int uses[256], blocked[256];
    memset(uses, 0, sizeof uses); memset(blocked, 0, sizeof blocked);
    for (int i = 0; i < ROWS*COLUMNS; i++) {
        uses[w->area.tiles[i]]++;
        blocked[w->area.tiles[i]] += w->area.squares[i] >= 64;
    }
    for (int t = 1; t < 256; t++) w->rock_tile[t] = uses[t] && 2*blocked[t] > uses[t];
}

static int tile_at(const Work *w, size_t i) { return w->area.tiles[i/W/SQUARE*COLUMNS + i%W/SQUARE]; }
static int wall_at(const Work *w, size_t i) { return w->area.wall[i/W/SQUARE*COLUMNS + i%W/SQUARE]; }

/* F: each dot's light, of the ground (LAYER) or as shown (-1). */
static void lights(const Work *w, int layer, float *f)
{
    for (size_t i = 0; i < N; i++) f[i] = light_of_dot(w, layer < 0 ? top(w, i) : layer, i);
}

/* The slow shifts in the ground, by its own color round about, and the texture's lights a little warmer than its darks. */
static void shift_ground(Work *w)
{
    float *r = w->q[0], *g = w->q[1], *b = w->q[2], *slow = w->q[3], *quick = w->q[4];
    memset(r, 0, QN*sizeof *r); memset(g, 0, QN*sizeof *g); memset(b, 0, QN*sizeof *b);
    for (size_t i = 0; i < N; i++) {
        size_t q = i/W/4*QW + i%W/4;
        const float *c = color_of(w, GROUND, i);
        r[q] += c[0]/16; g[q] += c[1]/16; b[q] += c[2]/16;
    }
    blur(r, QW, QH, 3, 3); blur(g, QW, QH, 3, 3); blur(b, QW, QH, 3, 3);
    noise(slow, w->area.region*2+1, 90, 64);
    noise(quick, w->area.region*2+2, 38, 26);
    lights(w, GROUND, w->a);
    memcpy(w->b, w->a, N*sizeof *w->b);
    blur(w->b, W, H, 5, 5);
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        size_t i = (size_t)y*W + x;
        if (!(&w->map->number[GROUND][0][0])[i] || w->what[i] & IS_LAVA) continue;
        float cr = at_quarter(r, x, y)+4, cg = at_quarter(g, x, y)+4, cb = at_quarter(b, x, y)+4;
        float red = between(cr/cg, 1.55f, 2.1f), green = between(cg/cr, .92f, 1.12f)*between(cg/cb, 1.0f, 1.25f);
        float pale = 1 - .4f*between(w->b[i], 140, 200), warm = (1-red)*(1-green)*between(cr/cb, 1.05f, 1.45f), grey = 1-red-green-warm, s = .5f*at_quarter(slow, x, y), t = .5f*pale*at_quarter(quick, x, y);
        s *= pale;
        if (grey < 0) grey = 0;
        change(w, GROUND, i, s*red, tints[RED_SAND]); change(w, GROUND, i, t*red, tints[RED_SAND_2]);
        change(w, GROUND, i, s*warm, tints[TAN]); change(w, GROUND, i, t*warm, tints[TAN_2]);
        change(w, GROUND, i, .8f*s*green, tints[GREEN]); change(w, GROUND, i, .8f*t*green, tints[GREEN_2]);
        change(w, GROUND, i, s*grey, tints[GREY]); change(w, GROUND, i, t*grey, tints[GREY_2]);
        change(w, GROUND, i, tanhf((w->a[i]-w->b[i])/28)*(1 - .8f*between(w->a[i], 185, 235))*(1 - .7f*grey), tints[TEXTURE]);
    }
}

/* Each brick and paving stone, as its own dark edges cut it out, in a slightly different color. How dark the edges are is another
 * thing in each drawing, so three depths are tried, and a tile is of brick or paving where at its best one most of its dots are in
 * pieces of a stone's size and shape. */
typedef struct { int size; short x0, y0, x1, y1; } Stone;
static Stone *cut_stones(Work *w, const uint8_t *hundredths, int *n)
{
    for (size_t i = 0; i < N; i++) {
        unsigned least = hundredths[tile_at(w, i)];
        w->mask[i] = least && 100*w->a[i] > (float)least*w->b[i] && w->a[i] > 8 && !wall_at(w, i) && !(w->what[i] & IS_LAVA);
    }
    if ((*n = pieces(w->mask, w->piece)) < 0) return NULL;
    Stone *stone = calloc((size_t)*n+1, sizeof *stone);
    for (int y = 0; stone && y < H; y++) for (int x = 0; x < W; x++) {
        Stone *s = &stone[w->piece[(size_t)y*W + x]];
        if (!s->size++) *s = (Stone){1, (short)x, (short)y, (short)x, (short)y};
        if (x < s->x0) s->x0 = (short)x;
        if (x > s->x1) s->x1 = (short)x;
        s->y1 = (short)y;
    }
    return stone;
}
static int like_a_stone(const Stone *s)
{
    int wide = s->x1-s->x0+1, high = s->y1-s->y0+1;
    return s->size >= 14 && s->size <= 400 && wide >= 4 && high >= 3 && wide <= 7*high && high <= 4*wide && 100*s->size >= 62*wide*high;
}
static int tint_stones(Work *w)
{
    static const uint8_t depths[] = {80, 88, 95};
    static int bright[256], stones[256], best[256];
    uint8_t depth[256], all[256];
    int n;
    lights(w, GROUND, w->a);
    memcpy(w->b, w->a, N*sizeof *w->b);
    blur(w->b, W, H, 3, 3);
    memset(best, 0, sizeof best); memset(depth, 0, sizeof depth);
    for (size_t d = 0; d < sizeof depths; d++) {
        memset(all, depths[d], sizeof all);
        Stone *stone = cut_stones(w, all, &n);
        if (!stone) return 0;
        memset(bright, 0, sizeof bright); memset(stones, 0, sizeof stones);
        for (int p = 1; p <= n; p++) if (!like_a_stone(&stone[p])) stone[p].size = 0;
        for (size_t i = 0; i < N; i++) {
            int p = w->piece[i], t = tile_at(w, i);
            if (p) { bright[t]++; stones[t] += stone[p].size > 0; }
        }
        for (int t = 1; t < 256; t++) if (bright[t]) {
            int share = (int)(100LL*stones[t]/bright[t]);
            if (share >= STONY && share > best[t]) { best[t] = share; depth[t] = depths[d]; }
        }
        free(stone);
    }
    Stone *stone = cut_stones(w, depth, &n);
    if (!stone) return 0;
    for (size_t i = 0; i < N; i++) {
        int p = w->piece[i];
        if (!p || stone[p].size > 600 || stone[p].size < 4) continue;
        uint32_t h = scramble((uint32_t)p*2654435761u + w->area.region);
        change(w, GROUND, i, (float)(h & 1023)/512.f - 1, tints[STONES]);
        change(w, GROUND, i, (float)(h >> 10 & 1023)/512.f - 1, tints[STONES_2]);
    }
    free(stone);
    return 1;
}

/* Rock itself, from 0 to 1: a square with rock in it holds ground too, and no change may stop at a square's edge. */
static void find_rock(Work *w)
{
    lights(w, GROUND, w->a);
    memcpy(w->b, w->a, N*sizeof *w->b);
    blur(w->b, W, H, 3, 3);
    for (size_t i = 0; i < N; i++) w->b[i] = fabsf(w->a[i]-w->b[i]);
    blur(w->b, W, H, 2.5f, 2.5f);
    for (size_t i = 0; i < N; i++)
        w->rock[i] = (w->rock_tile[tile_at(w, i)] || wall_at(w, i)) && !(w->what[i] & IS_LAVA) && w->b[i] > .10f*w->a[i]+3;
    blur(w->rock, W, H, 1.6f, 1.6f);
    /* (the ground beside the sequel's walls, blocked with them, is none) */
    const uint8_t *beside = w->area.sun && w->area.sun->walls ? w->area.sun->lift[0] : NULL;
    for (size_t i = 0; i < N; i++) w->rock[i] = w->rock[i] > .45f && !(beside && beside[i]);
    blur(w->rock, W, H, 2.2f, 2.2f);
}

/* Rock faces: lit and warm at the rim, darker and cooler toward the foot, and soft shade on the ground beside them. */
static void light_cliffs(Work *w)
{
    enum { FULL = 50 };
    float *down = w->b, *high = w->c, *bright = w->a;
    memset(down, 0, N*sizeof *down); memset(high, 0, N*sizeof *high);
    double sum = 0; size_t count = 0;
    for (int x = 0; x < W; x++) for (int y = 0; y < H; ) {
        if (w->rock[(size_t)y*W+x] <= .4f) { y++; continue; }
        int e = y;
        while (e < H && w->rock[(size_t)e*W+x] > .4f) e++;
        for (int k = y; k < e; k++) {
            size_t i = (size_t)k*W + x;
            down[i] = (float)(k-y)/FULL; high[i] = e-y > 30 ? 1 : (float)(e-y)/30;
            sum += light_of_dot(w, GROUND, i); count++;
        }
        y = e;
    }
    if (!count) return;
    float usual = (float)(sum/(double)count);
    float *under = malloc(N*sizeof *under);
    if (!under) return;
    for (size_t i = 0; i < N; i++) { int in = w->rock[i] > .4f; under[i] = (float)in; bright[i] = in ? light_of_dot(w, GROUND, i) : 0; if (down[i] > 1) down[i] = 1; }
    blur(under, W, H, 5, 2); blur(down, W, H, 5, 2); blur(high, W, H, 5, 2);
    blur(bright, W, H, 4, 4);
    for (size_t i = 0; i < N; i++) {
        float on = clampf(w->rock[i]*1.3f - .15f, 0, 1);
        if (on <= 0) continue;
        float u = under[i]+1e-4f, a = clampf(down[i]/u, 0, 1), h = clampf(high[i]/u, 0, 1);
        const float *c = color_of(w, GROUND, i);
        float red = between((c[0]+4)/(c[1]+4), 1.55f, 2.1f), dark = clampf(1 - (bright[i]/u - usual*1.05f)/22, 0, 1);
        float warm = between((c[0]+4)/(c[2]+4), .95f, 1.3f), rim = on*h*clampf(1-2*a, 0, 1), foot = on*dark*h*clampf(1.5f*a-.4f, 0, 1);
        change(w, GROUND, i, rim*red, tints[RIM_RED]); change(w, GROUND, i, rim*(1-red)*warm, tints[RIM]); change(w, GROUND, i, rim*(1-red)*(1-warm), tints[RIM_GREY]);
        change(w, GROUND, i, foot*red, tints[FOOT_RED]); change(w, GROUND, i, foot*(1-red), tints[FOOT]);
    }
    free(under);
}

/* From each dot, the way to the nearest of a thing's that the ground under it can be told from. Two passes over the map, each dot trying
 * the ways of those beside it; NOWHERE: none within RICH_REACH. */
enum { NOWHERE = 127 };
static void ways_to_things(Work *w)
{
    static const int beside[2][4][2] = {{{-1, 0}, {-1, -1}, {0, -1}, {1, -1}}, {{1, 0}, {1, 1}, {0, 1}, {-1, 1}}};
    for (size_t i = 0; i < N; i++)
        w->by[i].dx = w->by[i].dy = w->mask[i] && (&w->map->number[GROUND][0][0])[i] != (&w->map->number[THINGS][0][0])[i] ? 0 : NOWHERE;
    for (int pass = 0; pass < 2; pass++) for (int j = 0; j < N; j++) {
        int i = pass ? N-1-j : j, x = i%W, y = i/W;
        int best = w->by[i].dx == NOWHERE ? RICH_REACH*RICH_REACH+1 : w->by[i].dx*w->by[i].dx + w->by[i].dy*w->by[i].dy;
        for (int k = 0; best && k < 4; k++) {
            int sx = beside[pass][k][0], sy = beside[pass][k][1];
            if (x+sx < 0 || x+sx >= W || y+sy < 0 || y+sy >= H) continue;
            int o = i + sy*W + sx, dx = w->by[o].dx + sx, dy = w->by[o].dy + sy;
            if (w->by[o].dx == NOWHERE || dx*dx + dy*dy >= best) continue;
            best = dx*dx + dy*dy; w->by[i].dx = (int8_t)dx; w->by[i].dy = (int8_t)dy;
        }
    }
}

/* Things: rounder, by light from the upper left, each with what it touches as one; and soft shade beside what stands on the ground. */
static int round_things(Work *w)
{
    for (size_t i = 0; i < N; i++) w->mask[i] = top(w, i) && !(w->what[i] & (IS_WATER | IS_LAVA | IS_FIRE));
    int n = pieces(w->mask, w->piece);
    if (n < 0) return 0;
    /* (what lies flat, a path or a drawn floor, has the ground's own look at its edges: no light rounds it, and it has no shade) */
    typedef struct { int size, edges; float across, within; } Thing;
    Thing *thing = calloc((size_t)n+1, sizeof *thing);
    if (!thing) return 0;
    for (size_t i = W; i < N-W; i++) {
        int p = w->piece[i];
        if (!p) continue;
        thing[p].size++;
        const float *c = color_of(w, THINGS, i);
        static const int next[4] = {1, -1, W, -W};
        for (int k = 0; k < 4; k++) {
            size_t j = (size_t)((ptrdiff_t)i + next[k]);
            const float *d = color_of(w, top(w, j), j);
            float far = fabsf(c[0]-d[0]) + fabsf(c[1]-d[1]) + fabsf(c[2]-d[2]);
            if (!w->piece[j]) { thing[p].edges++; thing[p].across += far; } else thing[p].within += far;
        }
    }
    float *small = w->a, *large = w->b, *stands = w->c;
    for (size_t i = 0; i < N; i++) {
        const Thing *t = &thing[w->piece[i]];
        int on = w->piece[i] && t->size >= 40;
        if (on) { float in = t->within/(float)(4*t->size - t->edges + 1), out = t->across/(float)(t->edges+1); on = out > 1.25f*in || out > 90; }
        w->mask[i] = (uint8_t)(!on ? 0 : t->size < 1500 ? 1 : 2);
        small[i] = large[i] = stands[i] = (float)(on != 0);
    }
    blur(small, W, H, 2.2f, 2.2f); blur(large, W, H, 4, 4);
    for (size_t i = 0; i < N; i++) if (w->rock[i] > stands[i]) stands[i] = w->rock[i];
    blur(stands, W, H, 6, 6);
    ways_to_things(w);
    for (int y = 1; y < H-1; y++) for (int x = 1; x < W-1; x++) {
        size_t i = (size_t)y*W + x;
        if (w->mask[i]) {
            const float *f = w->mask[i] == 1 ? small : large;
            float s = w->mask[i] == 1 ? 2.2f : 4;
            change(w, THINGS, i, clampf(((f[i+1]-f[i-1])*.35f + (f[i+W]-f[i-W])*.375f)*s*1.9f, -1, 1), tints[ROUND]);
        }
        if (w->what[i] & IS_LAVA) continue;
        /* (the shade falls to the lower right) */
        float shade = x >= 3 && y >= 4 ? clampf(1.5f*stands[i - 4*(size_t)W - 3], 0, 1)*(1 - clampf(w->rock[i], 0, 1)) : 0;
        /* (a thing's goes with it, as the tents in the jann's camp do: rich_color looks. What is under it is shaded with it, unseen) */
        if (w->by[i].dx != NOWHERE) {
            if (!w->mask[i] && !(w->what[i] & IS_FIRE && top(w, i))) w->by[i].shade = (uint8_t)(255*shade + .5f);
            continue;
        }
        /* (walls that cast the hour's shade have no other) */
        if (w->area.sun && w->area.sun->foots && sun_sky(w->area.sun, x, y)) continue;
        change(w, GROUND, i, shade, tints[SHADE]);
        if (top(w, i) && !w->mask[i] && !(w->what[i] & IS_FIRE)) change(w, THINGS, i, shade, tints[SHADE]);
    }
    free(thing);
    return 1;
}

/* Water deeper and lava hotter away from the edge, and what either does to what is beside it. */
static void deepen(Work *w)
{
    size_t water = 0, lava = 0;
    for (size_t i = 0; i < N; i++) { water += (w->what[i] & IS_WATER) != 0; lava += (w->what[i] & IS_LAVA) != 0; }
    float *slow = w->q[3], *near_by = w->q[4], *wide = w->q[5];
    if (lava) {
        for (size_t i = 0; i < N; i++) w->a[i] = (w->what[i] & IS_LAVA) != 0;
        blur(w->a, W, H, 1.2f, 1.2f);
        for (size_t i = 0; i < N; i++) w->mask[i] = w->a[i] > .5f;
        inward(w->mask, w->far, 78);
        for (size_t i = 0; i < N; i++) w->a[i] = (float)w->far[i]/78;
        blur(w->a, W, H, 3, 3);
        noise(slow, w->area.region+77, 26, 16);
        lights(w, -1, w->b); memcpy(w->c, w->b, N*sizeof *w->c); blur(w->c, W, H, 5, 5);
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
            size_t i = (size_t)y*W + x;
            if (!(w->what[i] & IS_LAVA)) continue;
            float hot = clampf(.9f*w->a[i] + .22f*at_quarter(slow, x, y), 0, 1);
            int layer = top(w, i);
            change(w, layer, i, hot, tints[HOT]); change(w, layer, i, 1-hot, tints[COOLER]);
            change(w, layer, i, tanhf((w->b[i]-w->c[i])/28), tints[TEXTURE]);
        }
        memset(near_by, 0, QN*sizeof *near_by);
        for (size_t i = 0; i < N; i++) if (w->what[i] & (IS_LAVA | IS_FIRE)) near_by[i/W/4*QW + i%W/4] += 1.f/16;
        memcpy(wide, near_by, QN*sizeof *wide);
        blur(near_by, QW, QH, 2, 2); blur(wide, QW, QH, 6, 6);
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
            size_t i = (size_t)y*W + x;
            if (w->what[i] & IS_LAVA) continue;
            /* (what stands in it is red already: less) */
            w->map->glow[0][y][x] = (uint8_t)(255/GLOW_MOST*(top(w, i) ? .4f : 1)*clampf(.75f*at_quarter(near_by, x, y) + .75f*at_quarter(wide, x, y), 0, 1));
        }
    }
    if (water) {
        for (size_t i = 0; i < N; i++) w->a[i] = (w->what[i] & (IS_WATER | OVER_WATER)) != 0;
        blur(w->a, W, H, 2.5f, 2.5f);
        for (size_t i = 0; i < N; i++) w->mask[i] = w->a[i] > .4f;
        inward(w->mask, w->far, 102);
        for (size_t i = 0; i < N; i++) w->a[i] = powf((float)w->far[i]/102, .8f);
        blur(w->a, W, H, 3, 3);
        for (size_t i = 0; i < N; i++) w->mask[i] = !w->mask[i];
        inward(w->mask, w->far, 36);
        noise(slow, w->area.region+99, 40, 9);
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
            size_t i = (size_t)y*W + x;
            if (w->what[i] & (IS_WATER | OVER_WATER)) {
                int layer = w->what[i] & IS_WATER && top(w, i);
                const float *c = color_of(w, layer, i);
                /* (green water keeps more of its green) */
                float deep = w->a[i]*(c[1] > c[2] ? .7f : 1);
                change(w, layer, i, 1-w->a[i], tints[SHALLOW]); change(w, layer, i, deep, tints[DEEP]);
                change(w, layer, i, .5f*at_quarter(slow, x, y), tints[RIPPLE]);
            } else if (w->far[i] && w->far[i] < 36) change(w, GROUND, i, 1-(float)w->far[i]/36, tints[SHORE]);
        }
    }
}

/* The warm light round what burns: strong beside it, soft and fading out. */
static void shine(Work *w)
{
    static const float strong[] = {0, .92f, .55f, .36f}, reach[] = {1, 1, .8f, .55f};
    enum { FAR = 100 };
    for (int f = 0; f < w->area.fires; f++) {
        int cx = w->area.fire[f].x, cy = w->area.fire[f].y, kind = w->area.fire[f].kind;
        int seen = 0;                           /* (something else may stand before it) */
        for (int y = cy-5; y <= cy+5; y++) for (int x = cx-6; x <= cx+6; x++) {
            if (x < 0 || y < 0 || x >= W || y >= H) continue;
            size_t i = (size_t)y*W + x;
            const float *c = color_of(w, THINGS, i);
            seen += top(w, i) && c[0] > 200 && c[1] > 50 && c[0] > 1.8f*c[2];
        }
        if (seen < 3) continue;
        for (int y = cy-FAR < 0 ? 0 : cy-FAR; y < cy+FAR && y < H; y++) for (int x = cx-FAR < 0 ? 0 : cx-FAR; x < cx+FAR && x < W; x++) {
            float far = (float)((x-cx)*(x-cx) + (y-cy)*(y-cy))/(reach[kind]*reach[kind]);
            if (far > FAR*FAR || w->what[(size_t)y*W + x] & (IS_FIRE | IS_LAVA)) continue;
            float g = strong[kind]*(.62f*expf(-far/220) + .32f*expf(-far/1400) + .06f*expf(-far/4500))*(1 - far/(FAR*FAR));
            uint8_t *glow = &w->map->glow[1][y][x];
            float sum = (float)*glow + 255/GLOW_MOST*g;
            *glow = (uint8_t)(sum > 255 ? 255 : sum);
        }
    }
}

/* The sheet from its parts. */
static void gather(const Work *w, RichMap *map)
{
    static float times[4096];                   /* (of a change from exp(-RANGE) to exp(RANGE)) */
    enum { STEPS = sizeof times/sizeof *times };
    for (int i = 0; i < STEPS; i++) times[i] = 1024*expf(RANGE*(2*(float)i/(STEPS-1) - 1)) + .5f;
    const Planes *p = w->map;
    for (size_t i = 0; i < N; i++) {
        RichDot *dot = &map->dot[0][0] + i;
        const uint16_t *lava = rich_glow[(&p->glow[0][0][0])[i]];
        for (int l = 0; l < 2; l++) {
            dot->number[l] = (&p->number[l][0][0])[i];
            for (int k = 0; k < 3; k++) {
                float at = ((float)w->more[l][3*i+(size_t)k]/(RANGE*4096) + 1)*(STEPS-1)/2 + .5f;
                dot->gain[l][k] = (uint16_t)(times[(int)clampf(at, 0, STEPS-1)] + lava[k]);
            }
        }
        dot->shade = w->by[i].shade; dot->dx = w->by[i].dx; dot->dy = w->by[i].dy;
        dot->fire = (&p->glow[1][0][0])[i]; dot->is = (&p->is[0][0])[i];
    }
    memcpy(map->like, p->like, sizeof map->like);
}

static void tables(void)
{
    for (unsigned i = 1; i < RICH_MOST; i++) rich_dims[i] = 255*65536u/i;
    static const float glow[3] = {1.28f, .56f, .11f};
    for (int i = 0; i < 256; i++) {
        for (int k = 0; k < 3; k++) rich_shade[i][k] = (uint16_t)(1024*expf(tints[SHADE][k]*(float)i/255) + .5f);
        for (int k = 0; k < 3; k++) rich_glow[i][k] = (uint16_t)(1024*glow[k]*GLOW_MOST*(float)i/255 + .5f);
    }
}

static SDL_atomic_t late;                       /* (another area's file has come: this one's sheet is not wanted any more) */
static int goes_on(void) { return !SDL_AtomicGet(&late); }

void rich_free(RichMap *map)
{
    for (int i = 0; map && i < map->posts; i++) free(map->post[i].cut);
    free(map);
}

int rich_make(RichMap *map, SunMap **sun, const char *sun_file, int sequel, const char *const *files, int count)
{
    if (sun) *sun = NULL;
    if (map) memset(map, 0, offsetof(RichMap, relief));     /* (the slopes' memory is touched when they are wanted) */
    static int have;
    if (!have) { for (int i = 0; i < TINTS; i++) for (int k = 0; k < 3; k++) tints[i][k] = logf(tints[i][k]); tables(); have = 1; }
    Work *w = calloc(1, sizeof *w);
    if (!w) return 0;
    Planes *planes = w->map = calloc(1, sizeof *planes);
    int ok = 0;
    w->area.sequel = sequel;
    for (int i = 0; i < count && w->area.files < FILES_MOST; i++) {
        size_t n;
        uint8_t *data = host_load(files[i], &n);
        if (data) w->area.file[w->area.files++] = (Bytes){data, n};
        else if (!i) break;
    }
    int region = w->area.files ? first_number(w->area.file[0], "GMAP") : -1;
    w->area.region = (unsigned)region;
    w->a = malloc(N*sizeof *w->a); w->b = malloc(N*sizeof *w->b); w->c = malloc(N*sizeof *w->c); w->rock = malloc(N*sizeof *w->rock);
    w->what = planes ? planes->is[0] : NULL;
    w->mask = calloc(N, 1); w->far = calloc(N, 1); w->piece = malloc(N*sizeof *w->piece);
    w->by = calloc(N, sizeof *w->by);
    int room = planes && w->by && w->a && w->b && w->c && w->rock && w->mask && w->far && w->piece;
    for (int i = 0; i < 2; i++) room &= (w->more[i] = calloc(N, 3*sizeof **w->more)) != NULL;
    for (int i = 0; i < 6; i++) room &= (w->q[i] = malloc(QN*sizeof **w->q)) != NULL;
    if (sun_file && sun_file[0]) sun_read(sun_file);
    w->area.posts = map;
    if (room && region >= 0 && sun) w->area.sun = sun_make(sun_file, sequel, (unsigned)region);
    int drawn = room && region >= 0 && (map || w->area.sun) && draw_area(&w->area, planes);
    if (w->area.sun) {
        if (drawn) {
            sun_ground(w->area.sun, planes->number[GROUND][0], planes->number[THINGS][0], w->area.squares, w->area.color);
            *sun = w->area.sun;
            /* (the sheet is for the ground as it is out of the painted shade: worked out from that shade, its changes would leave its outline) */
            const uint8_t *lit = w->area.sun->lift[0];
            uint8_t *ground = planes->number[GROUND][0];
            for (size_t i = 0; i < N; i++) if (lit[i]) ground[i] = lit[i];
        } else sun_free(w->area.sun);
    }
    if (drawn && map) {
        sort_numbers(w);
        for (size_t i = 0; i < N; i++) w->what[i] |= planes->like[(&planes->number[top(w, i)][0][0])[i]] & (IS_LAVA | IS_FIRE);
        sort_tiles(w);
        shift_ground(w);
        if (goes_on()) { find_rock(w); light_cliffs(w); }
        ok = goes_on() && tint_stones(w) && goes_on() && round_things(w) && goes_on();
        if (ok) { deepen(w); shine(w); }
        if (ok && wide_relief_on()) {
            int mud = sequel && region == 0x32;         /* (Tyr's streets) */
            map->has_relief = relief_make(map->relief[0], planes->number[GROUND][0], planes->number[THINGS][0], planes->is[0], IS_LAVA, IS_WATER,
                                          (const float (*)[3])w->area.color, mud, goes_on);
            for (int y = 0; y < RICH_H; y++) for (int x = 0; x < RICH_W; x++) map->relief[y][x].foot = planes->foot[y][x];
            ok = goes_on();
        }
        gather(w, map);
        map->region = region; map->sequel = sequel;
    }
    for (int i = 0; i < w->area.files; i++) SDL_free((void *)(uintptr_t)w->area.file[i].data);
    for (int i = 0; i < 2; i++) free(w->more[i]);
    for (int i = 0; i < 6; i++) free(w->q[i]);
    free(w->a); free(w->b); free(w->c); free(w->rock); free(w->mask); free(w->far); free(w->piece); free(w->by); free(planes); free(w);
    return ok;
}

/* ------------------------------------------------------------------ which area's, and when */

int dos_host_path(const char *dos, char *out, size_t n, int must_exist);
enum { NAME = 16, PATH = 1024 };
static struct { char path[PATH]; } opened[FILES_MOST];      /* (the pictures' files, the last opened first; under LOCK) */
static char area_path[PATH];
static int started, colors, sequel_now, working, wanted;                        /* (WANTED: another area's file came meanwhile) */
static int current;                                                     /* (the sheet being made, or the last made, is AREA_PATH's, from OPENED as it is) */
static SDL_mutex *rich_lock;
static SunMap *sun_made, *sun_shown;                                    /* (the same of the shadows) */
static char sun_path[PATH];
static RichMap *made, *shown;                                           /* (one not yet asked for, and the one in use) */

static int work(void *unused)
{
    (void)unused;
    SDL_LockMutex(rich_lock);
    while (wanted) {
        static char paths[FILES_MOST][PATH];
        const char *files[FILES_MOST];
        int n = 0, sequel = sequel_now;
        wanted = 0; current = 1;
        SDL_AtomicSet(&late, 0);
        memcpy(paths[0], area_path, PATH);
        static char sun_file[PATH];
        memcpy(sun_file, sun_path, PATH);
        files[n++] = paths[0];
        for (int i = 0; i < FILES_MOST-1; i++) if (opened[i].path[0]) { memcpy(paths[n], opened[i].path, PATH); files[n] = paths[n]; n++; }
        SDL_UnlockMutex(rich_lock);
        uint32_t from = SDL_GetTicks();
        RichMap *map = colors ? malloc(sizeof *map) : NULL;
        SunMap *sun = NULL;
        if (!rich_make(map, sun_file[0] && wide_sun_on() ? &sun : NULL, sun_file, sequel, files, n)) { rich_free(map); map = NULL; }
        if (getenv("DS_WIDE_STATS")) fprintf(stderr, "[rich] area %d: %u ms\n", map ? map->region : -1, SDL_GetTicks() - from);
        SDL_LockMutex(rich_lock);
        if (sun) { sun_free(sun_made); sun_made = sun; }
        if (!map) { current = !colors; continue; }
        rich_free(made);
        made = map;
    }
    working = 0;
    SDL_UnlockMutex(rich_lock);
    return 0;
}

void rich_start(int sequel, int with_colors)
{
    colors = with_colors;
    if (!rich_lock) rich_lock = SDL_CreateMutex();
    sequel_now = sequel;
    started = rich_lock != NULL;
}

static int begins(const char *name, const char *with) { return !SDL_strncasecmp(name, with, strlen(with)); }

void rich_opened(const char *name, const char *path)
{
    if (!started) return;
    for (const char *p = name; *p; p++) if (*p == '\\' || *p == '/' || *p == ':') name = p+1;
    size_t n = strlen(name);
    if (n < 5 || n >= NAME || strlen(path) >= PATH || SDL_strcasecmp(name+n-4, ".GFF")) return;
    int area = begins(name, "RGN");
    if (!area && !begins(name, "OBJEX") && !begins(name, "SEGOBJEX") && !begins(name, "GPLDAT")) return;
    SDL_LockMutex(rich_lock);
    if (area) {
        if (current && !wanted && !strcmp(area_path, path)) { SDL_UnlockMutex(rich_lock); return; }      /* (the games open it twice) */
        SDL_strlcpy(area_path, path, PATH);
        if (!dos_host_path(sequel_now ? "D:SUNSHAD2.DAT" : "D:SUNSHADE.DAT", sun_path, sizeof sun_path, 1)) sun_path[0] = 0;
        wanted = 1;
        SDL_AtomicSet(&late, 1);
        if (!working) {
            SDL_Thread *t = SDL_CreateThread(work, "map colors", NULL);
            working = t != NULL;
            if (t) SDL_DetachThread(t);
        }
    } else {
        int i = 0;
        while (i < FILES_MOST-1 && SDL_strcasecmp(opened[i].path, path)) i++;
        if (i == FILES_MOST-1) { i--; current = 0; }
        memmove(opened+1, opened, (size_t)i*sizeof *opened);
        SDL_strlcpy(opened[0].path, path, PATH);
    }
    SDL_UnlockMutex(rich_lock);
}

RichMap *rich_sheet(int region)
{
    if (!started) return NULL;
    SDL_LockMutex(rich_lock);
    if (made && made->region == region) { rich_free(shown); shown = made; made = NULL; }
    SDL_UnlockMutex(rich_lock);
    return shown && shown->region == region ? shown : NULL;
}

SunMap *rich_sun(int region)
{
    if (!started) return NULL;
    SDL_LockMutex(rich_lock);
    if (sun_made && sun_made->region == region) { sun_free(sun_shown); sun_shown = sun_made; sun_made = NULL; }
    SDL_UnlockMutex(rich_lock);
    return sun_shown && sun_shown->region == region ? sun_shown : NULL;
}
