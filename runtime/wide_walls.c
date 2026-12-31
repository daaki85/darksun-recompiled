/* What stops the light of fires, torches and lanterns (wide_walls.h). */
#include "wide_walls.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static uint8_t wall[WALLS_ROWS][WALLS_COLUMNS];         /* (1: one) */
static uint8_t down[WALLS_ROWS][WALLS_COLUMNS];         /* (1: one that runs down the map) */
static unsigned walls = 1;                              /* (how often they have changed) */
static const LightPost *post;
static int posts;

static int wall_at(int c, int r) { return (unsigned)c < WALLS_COLUMNS && (unsigned)r < WALLS_ROWS && wall[r][c]; }

/* Whether column C, row R is a doorway in a wall seen from the front: the wall's columns on both sides of it. */
static int doorway_in(int c, int r, int *left, int *right)
{
    enum { WIDE = 3 };
    if (wall_at(c, r)) return 0;
    *left = c-1; *right = c+1;
    while (c - *left < WIDE && !wall_at(*left, r)) --*left;
    while (*right - c < WIDE && !wall_at(*right, r)) ++*right;
    return wall_at(*left, r) && wall_at(*right, r);
}
/* ... of every square, and how many walls stand above and left of it: worked out when the walls change, as every ray of light asks. */
static struct { uint8_t left, right; } door[WALLS_ROWS][WALLS_COLUMNS];         /* (how many columns off; 0: no doorway) */
static int walls_before[WALLS_ROWS+1][WALLS_COLUMNS+1];
static void learn_walls(void)
{
    for (int r = 0; r < WALLS_ROWS; r++) for (int c = 0; c < WALLS_COLUMNS; c++) {
        int left = c, right = c;
        if (!doorway_in(c, r, &left, &right)) left = right = c;
        door[r][c].left = (uint8_t)(c-left);
        door[r][c].right = (uint8_t)(right-c);
        walls_before[r+1][c+1] = walls_before[r][c+1] + walls_before[r+1][c] - walls_before[r][c] + wall[r][c];
    }
}
static int doorway(int c, int r, int *left, int *right)
{
    if ((unsigned)c >= WALLS_COLUMNS || (unsigned)r >= WALLS_ROWS || !door[r][c].left) return 0;
    *left = c - door[r][c].left;
    *right = c + door[r][c].right;
    return 1;
}
/* Whether no wall stands from C0, R0 to C1, R1, these squares too. */
static int no_wall(int c0, int r0, int c1, int r1)
{
    if (c0 < 0) c0 = 0;
    if (r0 < 0) r0 = 0;
    if (c1 >= WALLS_COLUMNS) c1 = WALLS_COLUMNS-1;
    if (r1 >= WALLS_ROWS) r1 = WALLS_ROWS-1;
    return c0 > c1 || r0 > r1 || walls_before[r1+1][c1+1] - walls_before[r0][c1+1] - walls_before[r1+1][c0] + walls_before[r0][c0] == 0;
}

void walls_now(const uint8_t *squares, const uint8_t *slim)
{
    int changed = 0;                            /* (somebody's step changes the map of ways too: only a wall that came or went counts) */
    for (int i = 0; i < WALLS_ROWS*WALLS_COLUMNS; i++) {
        uint8_t is = (squares[i] & WALLS_SHUT) == WALLS_SHUT && !(slim && slim[i]), *was = &wall[i/WALLS_COLUMNS][i%WALLS_COLUMNS];
        changed |= is ^ *was;
        *was = is;
    }
    walls += changed;
    if (!changed) return;
    learn_walls();
    enum { LONG = 4 };
    memset(down, 0, sizeof down);
    for (int c = 0; c < WALLS_COLUMNS; c++) for (int r = 0, run = 0; r <= WALLS_ROWS; r++) {
        if (wall_at(c, r)) { run++; continue; }
        if (run >= LONG) for (int k = r-run; k < r; k++) down[k][c] = 1;
        run = 0;
    }
}
/* ... or a few dots (SLACK) from it. */
static int doorway_by(int x, int slack, int r, int *left, int *right)
{
    return doorway(x/WALLS_SQUARE, r, left, right) || doorway((x+slack)/WALLS_SQUARE, r, left, right) || (x >= slack && doorway((x-slack)/WALLS_SQUARE, r, left, right));
}
unsigned wall_foot(int x, int y, unsigned foot)
{
    enum { DOOR = 46 };                         /* (how tall the open part of one is) */
    if (!foot || foot == WALL_BESIDE) return foot;
    unsigned up = foot & ~(unsigned)FOOT_FACE;
    int c = x/WALLS_SQUARE, r = (y+(int)up-1)/WALLS_SQUARE, left, right;
    if (!(foot & FOOT_FACE)) return wall_at(c, r) && down[r][c] ? WALL_BESIDE : up;
    return up > DOOR && r > 0 && (doorway_by(x, SIGHT_CELL, r, &left, &right) || doorway_by(x, SIGHT_CELL, r-1, &left, &right)) ? WALL_OVER : up;
}
/* Shattered Lands draws a wall's TOP on the row of squares behind it, which the map of ways gives a number. */
enum { WALLS_TOP = 15, WALL_DEEP = 3 };         /* (as many squares as a wall is deep with its top, seen from the front) */
static const uint8_t *ways;
/* (a square nobody can walk on, with walls on both sides of it, is a wall's too: one of theirs lets sight through) */
static int wall_whole(int c, int r)
{
    return wall_at(c, r) || (wall_at(c-1, r) && wall_at(c+1, r) && ways[r*WALLS_COLUMNS + c] & WALLS_SHUT);
}
static int wall_drawn(int c, int r) { return wall_whole(c, r) || (wall_whole(c, r+1) && r >= 0 && ways[r*WALLS_COLUMNS + c] & WALLS_TOP); }
/* Whether the ground before the wall drawn at C, R is open, that wall seen from the front (1), or a room's floor (0); -1: it runs down the map. */
static int front_open(const uint8_t sky[WALLS_ROWS][WALLS_COLUMNS], int c, int r)
{
    int front = r;
    while (front < r+WALL_DEEP && wall_drawn(c, front)) front++;
    return front >= WALLS_ROWS || wall_drawn(c, front) ? -1 : sky[front][c] != 0;
}
unsigned walls_turn(void) { return walls; }
void walls_open(const uint8_t *squares, const uint8_t sky[WALLS_ROWS][WALLS_COLUMNS], uint8_t open[WALLS_ROWS][WALLS_COLUMNS])
{
    ways = squares;
    for (int r = 0; r < WALLS_ROWS; r++) for (int c = 0; c < WALLS_COLUMNS; c++) {
        open[r][c] = sky[r][c] != 0;
        if (!wall_drawn(c, r)) continue;
        int front = front_open(sky, c, r), near = 0;
        if (front >= 0) { open[r][c] = (uint8_t)front; continue; }
        for (int way = -1; way <= 1; way += 2) {        /* (the nearer of the grounds on its two sides, or before the walls that meet it there; the top between them: a room's) */
            int x = c + way, beside = -1;
            while (abs(x-c) <= WALL_DEEP && wall_drawn(x, r) && (beside = front_open(sky, x, r)) < 0) x += way;
            if (abs(x-c) > WALL_DEEP || (unsigned)x >= WALLS_COLUMNS) continue;
            if (beside < 0) beside = sky[r][x] != 0;
            if (!near || abs(x-c) < near) open[r][c] = (uint8_t)beside;
            else if (abs(x-c) == near) open[r][c] &= (uint8_t)beside;
            else continue;
            near = abs(x-c);
        }
    }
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

/* How much of a flame (FROM: its middle and its edges) reaches PX, PY, in 255ths. What is drawn on a wall's squares stands at the wall's foot: its face is lit from the
 * front, not from behind. */
enum { TALL = 2, THICK = 3, RAYS = 5 };
typedef struct { float at[RAYS][2]; int c0, r0, c1, r1; } Flame;        /* (and the squares it stands on) */
static uint8_t reaches(const Flame *from, int px, int py, int tall)
{
    int r = py/WALLS_SQUARE, c = px/WALLS_SQUARE, sum = 0;
    if (wall_at(c, r)) {
        for (int up = 0; up < tall && wall_at(c, r); up++) r++;
        if (wall_at(c, r)) return 0;
        py = r*WALLS_SQUARE + 1;
    }
    /* (most of the ground has no wall anywhere between: no ray needs following) */
    r = py/WALLS_SQUARE;
    if (no_wall(from->c0 < c ? from->c0 : c, from->r0 < r ? from->r0 : r, from->c1 > c ? from->c1 : c, from->r1 > r ? from->r1 : r)) return 255;
    for (int k = 0; k < RAYS; k++) sum += clear(from->at[k][0], from->at[k][1], (float)px+.5f, (float)py+.5f);
    return (uint8_t)(sum*255/RAYS);
}

/* What the walls let the light reach. */
static void look(LightSight *s)
{
    static const float round[RAYS][2] = {{0,0}, {4,0}, {-4,0}, {0,4}, {0,-4}};      /* (a flame has a size: the edge of the dark is soft) */
    Flame from = {.c0 = WALLS_COLUMNS, .r0 = WALLS_ROWS, .c1 = -1, .r1 = -1};
    for (int k = 0; k < RAYS; k++) {
        float x = (float)s->x + round[k][0] + .5f, y = (float)s->y + round[k][1] + .5f;
        if (wall_at((int)x/WALLS_SQUARE, (int)y/WALLS_SQUARE)) { x = (float)s->x + .5f; y = (float)s->y + .5f; }
        from.at[k][0] = x; from.at[k][1] = y;
        int c = (int)floorf(x/WALLS_SQUARE), r = (int)floorf(y/WALLS_SQUARE);
        if (c < from.c0) from.c0 = c;
        if (c > from.c1) from.c1 = c;
        if (r < from.r0) from.r0 = r;
        if (r > from.r1) from.r1 = r;
    }
    int c0 = s->ox/WALLS_SQUARE, r0 = s->oy/WALLS_SQUARE, side = 2*s->reach/WALLS_SQUARE + 2, near_by = !no_wall(c0, r0, c0+side, r0+side);
    s->whole = !near_by;
    if (!near_by) { memset(s->see, 255, sizeof s->see); memset(s->beside, 255, sizeof s->beside); memset(s->over, 255, sizeof s->over); return; }
    for (int j = 0; j < s->n; j++) for (int i = 0; i < s->n; i++) {
        int px = s->ox + i*SIGHT_CELL, py = s->oy + j*SIGHT_CELL, r = py/WALLS_SQUARE, c = px/WALLS_SQUARE;
        s->see[j][i] = s->beside[j][i] = s->over[j][i] = 0;
        if (px < 0 || py < 0 || (px-s->x)*(px-s->x) + (py-s->y)*(py-s->y) > (s->reach+8)*(s->reach+8)) continue;
        s->see[j][i] = s->beside[j][i] = reaches(&from, px, py, TALL);
        if (r >= WALLS_ROWS || c >= WALLS_COLUMNS) continue;
        int left, right, step_down = r;         /* (a doorway's floor is as light as the ground before it: no patch on its step) */
        while (step_down < r+TALL && step_down < WALLS_ROWS && doorway(c, step_down, &left, &right)) step_down++;
        if (step_down > r) {
            uint8_t before = reaches(&from, px, step_down*WALLS_SQUARE + 1, TALL);
            if (before > s->see[j][i]) s->see[j][i] = before;
        }
        enum { LOW = 2, HIGH = 5 };             /* (how many squares below a dot over a doorway the doorway is; one inside the house may lie nearer) */
        s->over[j][i] = s->see[j][i];
        for (int k = HIGH; k >= LOW; k--) if (r+k < WALLS_ROWS && doorway_by(px, 2*SIGHT_CELL, r+k, &left, &right)) {
            uint8_t a = reaches(&from, left*WALLS_SQUARE + WALLS_SQUARE/2, (r+k)*WALLS_SQUARE, TALL), b = reaches(&from, right*WALLS_SQUARE + WALLS_SQUARE/2, (r+k)*WALLS_SQUARE, TALL);
            s->over[j][i] = a < b ? a : b;
            break;
        }
        if (!down[r][c]) continue;
        int step = px < s->x ? 1 : -1, side = c+step;
        while (side != c+THICK*step && wall_at(side, r)) side += step;
        /* (its end, where it turns into a wall seen from the front, is lit by its foot too; and where such a wall meets it, that one is drawn over the squares
         * behind it: no light comes past there) */
        uint8_t end = reaches(&from, px, py, 2*TALL), by = 0;
        if (!wall_at(side, r) && !(s->y < py && (wall_at(side, r+1) || wall_at(side, r+2))))
            by = reaches(&from, step > 0 ? side*WALLS_SQUARE + 1 : (side+1)*WALLS_SQUARE - 2, py, TALL);
        s->beside[j][i] = end > by ? end : by;
    }
    /* (ground drawn on a wall's square, a cliff's or a rock's, would end in the square's corners: there its edges fade) */
    static uint8_t was[SIGHT_SIDE][SIGHT_SIDE];
    for (int j = 0; j < s->n; j++) memcpy(was[j], s->see[j], (size_t)s->n);
    for (int j = 1; j < s->n-1; j++) for (int i = 1; i < s->n-1; i++) {
        if (!wall_at((s->ox + i*SIGHT_CELL)/WALLS_SQUARE, (s->oy + j*SIGHT_CELL)/WALLS_SQUARE)) continue;
        int sum = 0;
        for (int y = j-1; y <= j+1; y++) for (int x = i-1; x <= i+1; x++) sum += was[y][x]*(x == i ? 2 : 1)*(y == j ? 2 : 1);
        s->see[j][i] = (uint8_t)(sum/16);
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
        s->beside[j][i] = (uint8_t)((float)s->beside[j][i]*(1-dark));
        s->over[j][i] = (uint8_t)((float)s->over[j][i]*(1-dark));
        s->whole = 0;
    }
}

/* The shadow P throws on the ground, by its outline, taken off CAST: each dot looks past P toward the flame, HIGH dots up. The flame has a size, so the
 * further from P the softer. */
static void draw_shadow(uint8_t *cast, const LightSight *s, const LightPost *p)
{
    enum { AROUND = 6, LAMP_FOOT = 2 };       /* (LAMP_FOOT: a post stands so far over its picture's lowest row, wide.c and wide_rich.c) */
    static const float HIGH = 60, FLAME = 4;
    float dx = (float)(p->x - s->x), dy = (float)(p->y - s->y), d = sqrtf(dx*dx + dy*dy), reach = (float)s->reach;
    const Cut *cut = p->cut;
    if (d < (float)p->half + 6 || d >= reach) return;
    int side = 2*s->reach + 1;
    /* (the spot under the feet first: what lies on it already is not made darker again) */
    static uint8_t spot[CUT_SPOT_UP+CUT_SPOT_DOWN][CUT_MOST+2*CUT_SPOT_ASIDE];
    int wide = cut->w + 2*CUT_SPOT_ASIDE, corner = p->x - (p->mirrored ? cut->w - p->in : p->in) - CUT_SPOT_ASIDE, top = p->y + LAMP_FOOT - CUT_SPOT_UP;
    for (int r = 0; r < CUT_SPOT_UP+CUT_SPOT_DOWN; r++) for (int c = 0; c < wide; c++) {
        float u = (float)(c - CUT_SPOT_ASIDE) + .5f;
        spot[r][c] = (uint8_t)(255*cut_spot(cut, p->mirrored ? (float)cut->w - u : u, (float)(CUT_SPOT_UP - r) + .5f));
        int x = corner + c - s->x + s->reach, y = top + r - s->y + s->reach;
        if (x < 0 || y < 0 || x >= side || y >= side || !spot[r][c]) continue;
        uint8_t *dot = &cast[y*side + x];
        *dot = (uint8_t)((float)*dot*(1 - p->deep*(float)spot[r][c]/255) + .5f);
    }
    dx /= d; dy /= d;
    /* (the outline stands across the light's way; its left stays on the left, whichever side the light is on) */
    float ax = dy >= 0 ? dy : -dy, ay = dy >= 0 ? -dx : dx, left = (float)p->in + AROUND, right = (float)(cut->w - p->in) + AROUND;
    if (p->mirrored) { float was = left; left = right; right = was; }
    float ends = (float)cut->h + 2 >= HIGH ? reach : d*((float)cut->h + 2)/(HIGH - (float)cut->h - 2) + d;
    if (ends > reach) ends = reach;
    /* (its corners: at P and at its end) */
    float x0 = reach, x1 = -reach, y0 = reach, y1 = -reach;
    for (int k = 0; k < 4; k++) {
        float along = k & 1 ? ends : d, aside = (k & 2 ? right : -left)*along/d;
        float x = dx*along + ax*aside, y = dy*along + ay*aside;
        x0 = fminf(x0, x); x1 = fmaxf(x1, x); y0 = fminf(y0, y); y1 = fmaxf(y1, y);
    }
    x0 = fmaxf(x0, -reach); x1 = fminf(x1, reach); y0 = fmaxf(y0, -reach); y1 = fminf(y1, reach);
    for (int y = (int)floorf(y0); y <= (int)y1; y++) for (int x = (int)floorf(x0); x <= (int)x1; x++) {
        float along = (float)x*dx + (float)y*dy, past = along - d;
        if (past < 0 || along > ends) continue;
        float u = ((float)x*ax + (float)y*ay)*d/along, v = HIGH*past/along;
        if (u < -left || u > right) continue;
        float is = cut_at(cut, (float)p->in + .5f + (p->mirrored ? -u : u), v + .5f, 1 + FLAME*past/along);
        if (is <= 0) continue;
        int r = y + s->y - top, c = x + s->x - corner;
        float deep = is*(1 - .4f*v/HIGH), had = r >= 0 && r < CUT_SPOT_UP+CUT_SPOT_DOWN && c >= 0 && c < wide ? (float)spot[r][c]/255 : 0;
        if (deep <= had) continue;
        uint8_t *dot = &cast[(y + s->reach)*side + x + s->reach];
        *dot = (uint8_t)((float)*dot*(1 - p->deep*deep)/(1 - p->deep*had) + .5f);
    }
}
/* The shadows on the ground round the light of S; NULL: none of them has an outline. Kept while nothing of them has changed. */
static const uint8_t *shadows_on(const LightSight *s)
{
    static struct { uint8_t *at; size_t size; int x, y, reach; uint64_t of; unsigned used; } kept[SIGHTS_MOST];
    static unsigned now;
    uint64_t of = 14695981039346656037u;
    int any = 0, old = 0;
    for (int i = 0; i < posts; i++) {
        const LightPost *p = &post[i];
        int dx = p->x - s->x, dy = p->y - s->y;
        if (!p->cut || dx*dx + dy*dy >= s->reach*s->reach) continue;
        const int is[] = {p->x, p->y, (int)p->cut->id, p->half, p->in, p->mirrored, (int)(p->deep*100)};
        for (int k = 0; k < (int)(sizeof is/sizeof *is); k++) of = (of ^ (uint32_t)is[k])*1099511628211u;
        any = 1;
    }
    if (!any) return NULL;
    now++;
    for (int i = 0; i < SIGHTS_MOST; i++) {
        if (kept[i].at && kept[i].of == of && kept[i].x == s->x && kept[i].y == s->y && kept[i].reach == s->reach) { kept[i].used = now; return kept[i].at; }
        if (kept[i].used < kept[old].used) old = i;
    }
    size_t size = (size_t)(2*s->reach+1)*(size_t)(2*s->reach+1);
    if (kept[old].size < size) {
        free(kept[old].at);
        kept[old].at = malloc(size);
        kept[old].size = kept[old].at ? size : 0;
        if (!kept[old].at) return NULL;
    }
    memset(kept[old].at, 255, size);
    kept[old].x = s->x; kept[old].y = s->y; kept[old].reach = s->reach; kept[old].of = of; kept[old].used = now;
    for (int i = 0; i < posts; i++) if (post[i].cut) draw_shadow(kept[old].at, s, &post[i]);
    return kept[old].at;
}

const LightSight *walls_sight(int x, int y, int reach)
{
    static LightSight kept[SIGHTS_MOST], shown[SIGHTS_MOST];
    static int next, next_shown;
    if (reach > SIGHT_REACH) reach = SIGHT_REACH;
    /* (a flame on a wall burns before it, a square and a half out: worldlights.py's sees has the same) */
    if (wall_at(x/WALLS_SQUARE, y/WALLS_SQUARE)) {
        for (int n = 0; n < 6 && wall_at(x/WALLS_SQUARE, y/WALLS_SQUARE); n++) y = (y/WALLS_SQUARE+1)*WALLS_SQUARE + WALLS_SQUARE/2;
        if (!wall_at(x/WALLS_SQUARE, y/WALLS_SQUARE+1)) y += WALLS_SQUARE;
    }
    LightSight *s = NULL;
    for (int i = 0; i < SIGHTS_MOST && !s; i++)
        if (kept[i].walls == walls && kept[i].reach == reach && kept[i].x == x && kept[i].y == y) s = &kept[i];
    if (!s) {
        s = &kept[next = (next+1) % SIGHTS_MOST];
        s->x = x; s->y = y; s->reach = reach; s->walls = walls; s->open = NULL; s->cast = NULL;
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
    if (with) { with->open = s; with->cast = shadows_on(s); if (with->cast) with->whole = 0; s = with; }
    return s->whole ? NULL : s;
}
