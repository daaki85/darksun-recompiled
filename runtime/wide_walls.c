/* What stops the light of fires, torches and lanterns (wide_walls.h). */
#include "wide_walls.h"
#include <math.h>
#include <string.h>

static uint8_t wall[WALLS_ROWS][WALLS_COLUMNS];         /* (1: one) */
static unsigned walls = 1;                              /* (how often they have changed) */
static const LightPost *post;
static int posts;

static int wall_at(int c, int r) { return (unsigned)c < WALLS_COLUMNS && (unsigned)r < WALLS_ROWS && wall[r][c]; }

void walls_now(const uint8_t *squares, const uint8_t *slim)
{
    int changed = 0;                            /* (somebody's step changes the map of ways too: only a wall that came or went counts) */
    for (int i = 0; i < WALLS_ROWS*WALLS_COLUMNS; i++) {
        uint8_t is = (squares[i] & WALLS_SHUT) == WALLS_SHUT && !(slim && slim[i]), *was = &wall[i/WALLS_COLUMNS][i%WALLS_COLUMNS];
        changed |= is ^ *was;
        *was = is;
    }
    walls += changed;
}
void walls_posts(const LightPost *p, int count) { post = p; posts = count; }

/* Whether nothing stands between two dots of ground. */
static int clear(float x0, float y0, float x1, float y1)
{
    float x = x0/WALLS_SQUARE, y = y0/WALLS_SQUARE, dx = x1/WALLS_SQUARE-x, dy = y1/WALLS_SQUARE-y;
    int c = (int)floorf(x), r = (int)floorf(y), ec = (int)floorf(x1/WALLS_SQUARE), er = (int)floorf(y1/WALLS_SQUARE);
    int sc = dx > 0 ? 1 : -1, sr = dy > 0 ? 1 : -1;
    float ax = dx != 0 ? fabsf(1/dx) : 1e9f, ay = dy != 0 ? fabsf(1/dy) : 1e9f;
    float tx = dx != 0 ? (dx > 0 ? (float)c+1-x : x-(float)c)*ax : 1e9f, ty = dy != 0 ? (dy > 0 ? (float)r+1-y : y-(float)r)*ay : 1e9f;
    for (int n = 0; n < 64 && (c != ec || r != er); n++) {
        if (tx < ty) { tx += ax; c += sc; } else { ty += ay; r += sr; }
        if (wall_at(c, r)) return 0;
    }
    return 1;
}

/* What the walls let the light reach. What is drawn on a wall's squares stands at the wall's foot: its face is lit from the front, not from behind. */
static void look(LightSight *s)
{
    enum { TALL = 2, RAYS = 5 };
    static const float round[RAYS][2] = {{0,0}, {4,0}, {-4,0}, {0,4}, {0,-4}};      /* (a flame has a size: the edge of the dark is soft) */
    float from[RAYS][2];
    for (int k = 0; k < RAYS; k++) {
        from[k][0] = (float)s->x + round[k][0] + .5f; from[k][1] = (float)s->y + round[k][1] + .5f;
        if (wall_at((int)from[k][0]/WALLS_SQUARE, (int)from[k][1]/WALLS_SQUARE)) { from[k][0] = (float)s->x + .5f; from[k][1] = (float)s->y + .5f; }
    }
    int near_by = 0, c0 = s->ox/WALLS_SQUARE, r0 = s->oy/WALLS_SQUARE, side = 2*s->reach/WALLS_SQUARE + 2;
    for (int r = r0; r <= r0+side && !near_by; r++) for (int c = c0; c <= c0+side; c++) near_by |= wall_at(c, r);
    s->whole = !near_by;
    if (!near_by) { memset(s->see, 255, sizeof s->see); return; }
    for (int j = 0; j < s->n; j++) for (int i = 0; i < s->n; i++) {
        int px = s->ox + i*SIGHT_CELL, py = s->oy + j*SIGHT_CELL, sum = 0, base = py/WALLS_SQUARE, c = px/WALLS_SQUARE;
        s->see[j][i] = 0;
        if (px < 0 || py < 0 || (px-s->x)*(px-s->x) + (py-s->y)*(py-s->y) > (s->reach+8)*(s->reach+8)) continue;
        if (wall_at(c, base)) {
            for (int up = 0; up < TALL && wall_at(c, base); up++) base++;
            if (wall_at(c, base)) continue;
            py = base*WALLS_SQUARE + 1;
        }
        for (int k = 0; k < RAYS; k++) sum += clear(from[k][0], from[k][1], (float)px+.5f, (float)py+.5f);
        s->see[j][i] = (uint8_t)(sum*255/RAYS);
    }
}

/* The shadow of P taken off what S sees. */
static void stand_in(LightSight *s, const LightPost *p)
{
    float dx = (float)(p->x - s->x), dy = (float)(p->y - s->y), d = sqrtf(dx*dx + dy*dy), half = (float)p->half, far = d + half + (float)p->length;
    if (d < half + 6 || d >= (float)s->reach) return;      /* (the one who holds the light, or what burns) */
    dx /= d; dy /= d;
    float wide = half*far/d + 6*far/d + 2, x0 = (float)p->x, x1 = (float)s->x + dx*far, y0 = (float)p->y, y1 = (float)s->y + dy*far;
    int i0 = (int)((x0 < x1 ? x0 : x1) - wide - (float)s->ox)/SIGHT_CELL, i1 = (int)((x0 < x1 ? x1 : x0) + wide - (float)s->ox)/SIGHT_CELL + 1;
    int j0 = (int)((y0 < y1 ? y0 : y1) - wide - (float)s->oy)/SIGHT_CELL, j1 = (int)((y0 < y1 ? y1 : y0) + wide - (float)s->oy)/SIGHT_CELL + 1;
    if (i0 < 0) i0 = 0;
    if (j0 < 0) j0 = 0;
    for (int j = j0; j <= j1 && j < s->n; j++) for (int i = i0; i <= i1 && i < s->n; i++) {
        float x = (float)(s->ox + i*SIGHT_CELL - s->x), y = (float)(s->oy + j*SIGHT_CELL - s->y);
        float along = x*dx + y*dy, past = along - d, aside = fabsf(x*dy - y*dx);
        if (past <= 0 || past >= half + (float)p->length) continue;
        float soft = 2 + 5*past/d, in = (half*along/d + soft - aside)/(2*soft);
        if (in <= 0) continue;
        if (in > 1) in = 1;
        float dark = p->deep*in*in*(3-2*in)*(1 - past/(half + (float)p->length));
        if (past < half) dark *= past/half;
        s->see[j][i] = (uint8_t)((float)s->see[j][i]*(1-dark));
        s->whole = 0;
    }
}

const LightSight *walls_sight(int x, int y, int reach)
{
    static LightSight kept[SIGHTS_MOST], shown[SIGHTS_MOST];
    static int next, next_shown;
    if (reach > SIGHT_REACH) reach = SIGHT_REACH;
    /* (a flame on a wall burns before it) */
    for (int n = 0; n < 6 && wall_at(x/WALLS_SQUARE, y/WALLS_SQUARE); n++) y = (y/WALLS_SQUARE+1)*WALLS_SQUARE + WALLS_SQUARE/2;
    LightSight *s = NULL;
    for (int i = 0; i < SIGHTS_MOST && !s; i++)
        if (kept[i].walls == walls && kept[i].reach == reach && kept[i].x == x && kept[i].y == y) s = &kept[i];
    if (!s) {
        s = &kept[next = (next+1) % SIGHTS_MOST];
        s->x = x; s->y = y; s->reach = reach; s->walls = walls;
        s->ox = (x-reach) & ~(SIGHT_CELL-1); s->oy = (y-reach) & ~(SIGHT_CELL-1);
        s->n = 2*reach/SIGHT_CELL + 2;
        look(s);
    }
    LightSight *with = NULL;
    for (int i = 0; i < posts; i++) {
        int dx = post[i].x - x, dy = post[i].y - y;
        if (dx*dx + dy*dy >= reach*reach) continue;
        if (!with) { with = &shown[next_shown = (next_shown+1) % SIGHTS_MOST]; *with = *s; }
        stand_in(with, &post[i]);
    }
    if (with) s = with;
    return s->whole ? NULL : s;
}

void sight_shed(const LightLayer *l, uint16_t *codes, LightAim *aims, const LightFall *f, int cx, int cy, int shift, const LightSight *s)
{
    int y0 = cy - f->reach < 0 ? 0 : cy - f->reach, y1 = cy + f->reach >= l->h ? l->h-1 : cy + f->reach;
    int x0 = cx - f->reach < 0 ? 0 : cx - f->reach, x1 = cx + f->reach >= l->w ? l->w-1 : cx + f->reach;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        int d2 = (x-cx)*(x-cx) + (y-cy)*(y-cy), at = y*l->stride + x;
        if (d2 > f->reach*f->reach) continue;
        unsigned see = sight_of(s, l->left+x, l->top+y, l->feet[at]);
        if (!see) continue;
        int is = codes[at]/shift % LIGHT_STEPS, v = (int)(f->step[d2]*see/255);
        if (v > is) codes[at] = (uint16_t)(codes[at] + (v - is)*shift);
        if (aims && d2 < AIM_FAR) aim_add(&aims[at], v, d2, cx-x, cy-y);
    }
}

void sight_glow(const LightLayer *l, GlowDot *dots, const GlowFall *f, int cx, int cy, const LightSight *s)
{
    int reach = f->reach;
    int y0 = cy - reach < 0 ? 0 : cy - reach, y1 = cy + reach >= l->h ? l->h-1 : cy + reach;
    int x0 = cx - reach < 0 ? 0 : cx - reach, x1 = cx + reach >= l->w ? l->w-1 : cx + reach;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        int d2 = (x-cx)*(x-cx) + (y-cy)*(y-cy), at = y*l->stride + x;
        if (d2 > reach*reach + 2*reach) continue;
        GlowDot g = d2 < GLOW_REACH*GLOW_REACH ? f->at[d2] : glow_at(&f->of, d2), *dot = &dots[at];
        unsigned see = g.light[0] | g.light[1] | g.light[2] ? sight_of(s, l->left+x, l->top+y, l->feet[at]) : 0;
        /* (the halo is in the air before it all) */
        for (int k = 0; k < 3; k++) { glow_add(&dot->light[k], g.light[k]*see/255); glow_add(&dot->halo[k], g.halo[k]); }
    }
}
