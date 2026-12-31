/* The lights on the wide map, a row at a time (wide_shed.h). */
#include "wide_shed.h"
#include <stdlib.h>
#include <string.h>

static int room_for(void **at, size_t *room, size_t want)
{
    if (*room >= want) return 1;
    void *more = realloc(*at, want);
    if (!more) return 0;
    *at = more; *room = want;
    return 1;
}

int stamp_fall(LightStamp *t, const uint8_t radius[3], const uint8_t level[3])
{
    if (t->reach && !memcmp(t->fall.radius, radius, 3) && !memcmp(t->fall.level, level, 3)) return 1;
    t->reach = 0;
    light_fall(&t->fall, radius, level);
    int reach = t->fall.reach, side = 2*reach+1;
    size_t dots = (size_t)side*(size_t)side;
    /* (one piece of memory: the directions first, then the steps) */
    void *at = t->aim;
    if (!room_for(&at, &t->step_room, dots*(sizeof *t->aim + 1))) return 0;
    t->aim = at;
    t->step = (uint8_t *)(t->aim + dots);
    memset(at, 0, dots*(sizeof *t->aim + 1));
    for (int y = -reach; y <= reach; y++) for (int x = -reach; x <= reach; x++) {
        int d2 = x*x + y*y, i = (y+reach)*side + x+reach;
        if (d2 > reach*reach) continue;
        t->step[i] = t->fall.step[d2];
        if (d2 < AIM_FAR) aim_add(&t->aim[i], t->step[i], d2, -x, -y);
    }
    t->reach = reach;
    return 1;
}

int stamp_glow(LightStamp *t, const GlowSource *s)
{
    if (t->glow_reach && !memcmp(&t->shine.of, s, sizeof *s)) return 1;
    t->glow_reach = 0;
    glow_fall(&t->shine, s);
    int reach = t->shine.reach, side = 2*reach+1;
    void *at = t->glow;
    if (!room_for(&at, &t->glow_room, (size_t)side*(size_t)side*sizeof *t->glow)) return 0;
    t->glow = at;
    memset(at, 0, (size_t)side*(size_t)side*sizeof *t->glow);
    for (int y = -reach; y <= reach; y++) for (int x = -reach; x <= reach; x++) {
        int d2 = x*x + y*y;
        if (d2 > reach*reach + 2*reach) continue;
        t->glow[(y+reach)*side + x+reach] = d2 < GLOW_REACH*GLOW_REACH ? t->shine.at[d2] : glow_at(&t->shine.of, d2);
    }
    t->glow_reach = reach;
    return 1;
}

/* sight_at for the N dots from WX on of the area's row WY, into OUT. */
static void see_row(const LightSight *s, const uint8_t (*see)[SIGHT_SIDE], int wx, int wy, int n, uint8_t *out)
{
    int y = wy - s->oy, x = wx - s->ox, i = 0;
    if (y < 0 || y/SIGHT_CELL >= s->n-1) { memset(out, 0, (size_t)n); return; }
    unsigned fy = (unsigned)(y % SIGHT_CELL);
    const uint8_t *a = see[y/SIGHT_CELL], *b = see[y/SIGHT_CELL+1];
    for (; i < n && x+i < 0; i++) out[i] = 0;
    while (i < n) {
        int cell = (x+i)/SIGHT_CELL;
        if (cell >= s->n-1) { memset(out+i, 0, (size_t)(n-i)); return; }
        unsigned fx = (unsigned)((x+i) % SIGHT_CELL), left = a[cell]*(SIGHT_CELL-fy) + b[cell]*fy, right = a[cell+1]*(SIGHT_CELL-fy) + b[cell+1]*fy;
        for (; fx < SIGHT_CELL && i < n; fx++, i++) out[i] = (uint8_t)((left*(SIGHT_CELL-fx) + right*fx)/(SIGHT_CELL*SIGHT_CELL));
    }
}

/* sight_of for the N dots from X on of the layer's row Y, into OUT. */
static void sight_row(const LightLayer *l, const LightSight *s, int x, int y, int n, uint8_t *out)
{
    int wx = l->left+x, wy = l->top+y;
    const uint8_t *feet = l->feet + y*l->stride + x;
    /* the ground's first, as if nothing stood on it */
    if (s->cast) {
        see_row(s->open, s->open->see, wx, wy, n, out);
        int side = 2*s->reach + 1, cy = wy - s->y + s->reach, cx = wx - s->x + s->reach;
        if ((unsigned)cy < (unsigned)side) {
            const uint8_t *cast = s->cast + cy*side;
            int from = cx < 0 ? -cx : 0, to = side-cx < n ? side-cx : n;
            for (int i = from; i < to; i++) out[i] = (uint8_t)(out[i]*cast[cx+i]/255);
        }
    } else see_row(s, s->see, wx, wy, n, out);
    for (int i = 0; i < n; ) {
        uint64_t any = 1;
        if (i+8 <= n) memcpy(&any, feet+i, 8);
        if (!any) { i += 8; continue; }
        for (int to = i+8 < n ? i+8 : n; i < to; i++) if (feet[i]) out[i] = (uint8_t)sight_of(s, wx+i, wy, feet[i]);
    }
}

/* RUN dots of a row at once: all of the light reaches them. (The compiler makes a few wide steps of each loop.) */
enum { RUN = 8 };
static inline void run_codes(uint16_t *codes, const uint8_t *step, int shift)
{
    uint16_t was[RUN], out[RUN];
    memcpy(was, codes, sizeof was);
    if (shift == 1) for (int i = 0; i < RUN; i++) { uint16_t is = was[i] % LIGHT_STEPS, v = step[i]; out[i] = (uint16_t)(was[i] - is + (v > is ? v : is)); }
    else for (int i = 0; i < RUN; i++) { uint16_t is = was[i]/LIGHT_STEPS % LIGHT_STEPS, v = step[i]; out[i] = (uint16_t)(was[i] + ((v > is ? v : is) - is)*LIGHT_STEPS); }
    memcpy(codes, out, sizeof out);
}
static inline void run_aims(LightAim *aims, const LightAim *add)
{
    int8_t a[2*RUN], b[2*RUN];
    memcpy(a, aims, sizeof a); memcpy(b, add, sizeof b);
    for (int i = 0; i < 2*RUN; i++) {
        int16_t v = (int16_t)(a[i] + b[i]);
        a[i] = (int8_t)(v > 127 ? 127 : v < -127 ? -127 : v);
    }
    memcpy(aims, a, sizeof a);
}
static inline void run_glows(GlowDot *dots, const GlowDot *add)
{
    enum { BYTES = RUN*(int)sizeof(GlowDot) };
    uint8_t a[BYTES], b[BYTES];
    memcpy(a, dots, BYTES); memcpy(b, add, BYTES);
    for (int i = 0; i < BYTES; i++) { uint8_t sum = (uint8_t)(a[i] + b[i]); a[i] = sum < a[i] ? 255 : sum; }
    memcpy(dots, a, BYTES);
}

/* The dots X0 to X1 (that one too) of row Y that REACH dots round CX, CY can have. */
static int span(const LightLayer *l, int reach, int cx, int *x0, int *x1)
{
    *x0 = cx-reach < 0 ? 0 : cx-reach;
    *x1 = cx+reach >= l->w ? l->w-1 : cx+reach;
    return *x0 <= *x1;
}

static void put_steps(const LightLayer *l, uint16_t *codes, LightAim *aims, const LightStamp *t, int cx, int y, int dy, int shift, const uint8_t *see)
{
    int side = 2*t->reach+1, x0, x1, row = (dy+t->reach)*side, d2 = dy*dy;
    if (!span(l, t->reach, cx, &x0, &x1)) return;
    const uint8_t *step = t->step + row + t->reach - cx;
    const LightAim *aim = t->aim + row + t->reach - cx;
    codes += y*l->stride;
    if (aims) aims += y*l->stride;
    for (int x = x0; x <= x1; ) {
        uint64_t all = 1;
        if (x+RUN <= x1+1) memcpy(&all, see+x, sizeof all);
        if (!all) { x += RUN; continue; }
        if (all == UINT64_MAX) {
            run_codes(codes+x, step+x, shift);
            if (aims) run_aims(aims+x, aim+x);
            x += RUN;
            continue;
        }
        for (int to = x+RUN <= x1+1 ? x+RUN : x1+1; x < to; x++) {
            int v = step[x]*see[x]/255, is = codes[x]/shift % LIGHT_STEPS, away = (x-cx)*(x-cx) + d2;
            if (v > is) codes[x] = (uint16_t)(codes[x] + (v-is)*shift);
            if (aims && v && away < AIM_FAR) aim_add(&aims[x], v, away, cx-x, -dy);
        }
    }
}

static void put_glow(const LightLayer *l, GlowDot *glows, const LightStamp *t, int cx, int y, int dy, const uint8_t *see)
{
    int side = 2*t->glow_reach+1, x0, x1;
    if (!span(l, t->glow_reach, cx, &x0, &x1)) return;
    const GlowDot *glow = t->glow + (dy+t->glow_reach)*side + t->glow_reach - cx;
    int halo = (int)t->shine.of.halo_reach + 1;       /* (further off there is none: what gets no light either is passed over) */
    glows += y*l->stride;
    for (int x = x0; x <= x1; ) {
        uint64_t all = 1;
        if (x+RUN <= x1+1) memcpy(&all, see+x, sizeof all);
        if (!all && (dy > halo || dy < -halo || x > cx+halo || x+RUN <= cx-halo)) { x += RUN; continue; }
        if (all == UINT64_MAX) { run_glows(glows+x, glow+x); x += RUN; continue; }
        for (int to = x+RUN <= x1+1 ? x+RUN : x1+1; x < to; x++) for (int k = 0; k < 3; k++) {
            glow_add(&glows[x].light[k], glow[x].light[k]*(unsigned)see[x]/255);
            glow_add(&glows[x].halo[k], glow[x].halo[k]);       /* (it is in the air before it all) */
        }
    }
}

void stamp_put(const LightLayer *l, uint16_t *codes, LightAim *aims, GlowDot *glows, const LightStamp *t, int cx, int cy, int shift, const LightSight *s)
{
    enum { MOST = 4096 };
    static uint8_t see[MOST];
    int reach = glows && t->glow_reach > t->reach ? t->glow_reach : t->reach, x0, x1;
    if (l->w > MOST || !span(l, reach, cx, &x0, &x1)) return;
    int y0 = cy-reach < 0 ? 0 : cy-reach, y1 = cy+reach >= l->h ? l->h-1 : cy+reach;
    if (!s) memset(see + x0, 255, (size_t)(x1-x0+1));
    for (int y = y0; y <= y1; y++) {
        int dy = y-cy;
        if (s) sight_row(l, s, x0, y, x1-x0+1, see + x0);
        if (abs(dy) <= t->reach) put_steps(l, codes, aims, t, cx, y, dy, shift, see);
        if (glows && abs(dy) <= t->glow_reach) put_glow(l, glows, t, cx, y, dy, see);
    }
}
