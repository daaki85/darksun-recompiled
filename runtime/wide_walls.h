/* SAMPLES ONLY (branch claude/walls-stop-light, not for merging): the light of fires, torches and lanterns stopped by walls.
 *
 * A wall is a square the games' map of ways has as one (GMAP, 192 and up: a doorway is a gap in them), read from DS_WALLS, a folder. What a light reaches is
 * worked out for every fourth dot, from five places round the flame, so the edge of the dark is soft, and kept while the light stands still. */
#ifndef WIDE_WALLS_H
#define WIDE_WALLS_H
enum { WALLS_COLUMNS = 128, WALLS_ROWS = 98, WALL_CELL = 4, WALL_REACH = 256, WALL_SIDE = 2*WALL_REACH/WALL_CELL + 2 };
static uint8_t walls_is[WALLS_ROWS][WALLS_COLUMNS];
static uint8_t walls_up[1568][2048];               /* (how far below a dot of a wall's face its foot is) */
static int walls_have;

static void walls_load(int region, int sequel)
{
    char path[600];
    walls_have = 0;
    if (!getenv("DS_WALLS")) return;
    snprintf(path, sizeof path, "%s/%s%02x.walls", getenv("DS_WALLS"), sequel ? "wr" : "sl", region);
    FILE *f = fopen(path, "rb");
    if (!f) return;
    walls_have = fread(walls_is, 1, sizeof walls_is, f) == sizeof walls_is && fread(walls_up, 1, sizeof walls_up, f) == sizeof walls_up;
    fclose(f);
}
static inline int wall_at(int c, int r) { return (unsigned)c < WALLS_COLUMNS && (unsigned)r < WALLS_ROWS && walls_is[r][c] >= 192; }

/* Whether nothing stands between two dots of ground. */
static int walls_clear(float x0, float y0, float x1, float y1)
{
    float x = x0/16, y = y0/16, dx = x1/16-x, dy = y1/16-y;
    int c = (int)floorf(x), r = (int)floorf(y), ec = (int)floorf(x1/16), er = (int)floorf(y1/16);
    int sc = dx > 0 ? 1 : -1, sr = dy > 0 ? 1 : -1;
    float ax = dx ? fabsf(1/dx) : 1e9f, ay = dy ? fabsf(1/dy) : 1e9f;
    float tx = dx ? (dx > 0 ? (float)c+1-x : x-(float)c)*ax : 1e9f, ty = dy ? (dy > 0 ? (float)r+1-y : y-(float)r)*ay : 1e9f;
    for (int n = 0; n < 64 && (c != ec || r != er); n++) {
        if (tx < ty) { tx += ax; c += sc; } else { ty += ay; r += sr; }
        if (wall_at(c, r)) return 0;
    }
    return 1;
}

typedef struct { int x, y, reach, region, ox, oy; uint8_t see[WALL_SIDE][WALL_SIDE]; } WallSight;

/* What the light at X, Y (dots of the area) reaches. What is drawn on a wall's square stands at the wall's foot: its face is lit from the
 * front, not from behind. */
static const WallSight *walls_sight(int x, int y, int reach, int region)
{
    enum { KEPT = 64, TALL = 2 };
    static WallSight kept[KEPT];
    static int next;
    if (reach > WALL_REACH) reach = WALL_REACH;
    for (int i = 0; i < KEPT; i++) if (kept[i].reach == reach && kept[i].x == x && kept[i].y == y && kept[i].region == region) return &kept[i];
    WallSight *s = &kept[next = (next+1) % KEPT];
    s->x = x; s->y = y; s->reach = reach; s->region = region;
    s->ox = (x-reach) & ~(WALL_CELL-1); s->oy = (y-reach) & ~(WALL_CELL-1);
    int fy = y;                                 /* (a flame on a wall burns before it) */
    for (int n = 0; n < 6 && wall_at(x/16, fy/16); n++) fy = (fy/16+1)*16 + 1;
    static const float round[5][2] = {{0,0}, {4,0}, {-4,0}, {0,4}, {0,-4}};
    int n = 2*reach/WALL_CELL + 2;
    for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
        int px = s->ox + i*WALL_CELL, py = s->oy + j*WALL_CELL, sum = 0, base;
        s->see[j][i] = 0;
        if (px < 0 || py < 0 || (px-x)*(px-x) + (py-y)*(py-y) > (reach+8)*(reach+8)) continue;
        if (px < 2048 && py < 1568) py += walls_up[py][px];
        base = py/16;
        if (wall_at(px/16, base)) {
            for (int up = 0; up < TALL && wall_at(px/16, base); up++) base++;
            if (wall_at(px/16, base)) continue;
            py = base*16 + 1;
        }
        for (int k = 0; k < 5; k++) {
            float lx = (float)x + round[k][0], ly = (float)fy + round[k][1];
            if (wall_at((int)lx/16, (int)ly/16)) { lx = (float)x; ly = (float)fy; }
            sum += walls_clear(lx, ly, (float)px+.5f, (float)py+.5f);
        }
        s->see[j][i] = (uint8_t)(sum*51);
    }
    return s;
}
static inline unsigned wall_seen(const WallSight *s, int wx, int wy)
{
    int x = wx - s->ox, y = wy - s->oy;
    if (x < 0 || y < 0 || x/WALL_CELL >= WALL_SIDE-1 || y/WALL_CELL >= WALL_SIDE-1) return 0;
    unsigned fx = (unsigned)(x % WALL_CELL), fy = (unsigned)(y % WALL_CELL);
    const uint8_t *a = &s->see[y/WALL_CELL][x/WALL_CELL], *b = a + WALL_SIDE;
    return ((a[0]*(WALL_CELL-fx) + a[1]*fx)*(WALL_CELL-fy) + (b[0]*(WALL_CELL-fx) + b[1]*fx)*fy)/(WALL_CELL*WALL_CELL);
}

/* light_shed and glow_shed (wide_light.h, wide_glow.h), as far as the light S reaches; LEFT, TOP: the layer's corner on the area. */
static void walls_light(uint16_t *codes, int stride, int w, int h, const LightFall *f, int cx, int cy, int shift, const WallSight *s, int left, int top)
{
    int y0 = cy - f->reach < 0 ? 0 : cy - f->reach, y1 = cy + f->reach >= h ? h-1 : cy + f->reach;
    int x0 = cx - f->reach < 0 ? 0 : cx - f->reach, x1 = cx + f->reach >= w ? w-1 : cx + f->reach;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        int d2 = (x-cx)*(x-cx) + (y-cy)*(y-cy);
        if (d2 > f->reach*f->reach) continue;
        uint16_t *code = &codes[y*stride + x];
        int is = *code/shift % LIGHT_STEPS, v = (int)(f->step[d2]*wall_seen(s, left+x, top+y)/255);
        if (v > is) *code = (uint16_t)(*code + (v - is)*shift);
    }
}
static void walls_glow(GlowDot *dots, int stride, int w, int h, const GlowFall *f, int cx, int cy, const WallSight *s, int left, int top)
{
    int reach = f->reach;
    int y0 = cy - reach < 0 ? 0 : cy - reach, y1 = cy + reach >= h ? h-1 : cy + reach;
    int x0 = cx - reach < 0 ? 0 : cx - reach, x1 = cx + reach >= w ? w-1 : cx + reach;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        int d2 = (x-cx)*(x-cx) + (y-cy)*(y-cy);
        if (d2 > reach*reach + 2*reach) continue;
        unsigned see = wall_seen(s, left+x, top+y);
        if (!see) continue;
        GlowDot g = d2 < GLOW_REACH*GLOW_REACH ? f->at[d2] : glow_at(&f->of, d2), *dot = &dots[y*stride + x];
        for (int k = 0; k < 3; k++) { glow_add(&dot->light[k], g.light[k]*see/255); glow_add(&dot->halo[k], g.halo[k]*see/255); }
    }
}
#endif
