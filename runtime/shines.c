/* The magic items' shine (shines.h), read from the Loader's SHINES.DAT (Wake's SHINES2.DAT), drive D: (the mod's dsloader/shines.py): "SHINES1" and a zero,
 * eight runs (each a count and up to eight of the palette's numbers), then a record for each frame:
 * the CRC-32 of its width, height and unpacked numbers, the width and height, how many dots shine (16 bits each), then the
 * way it moves, its run, its moment and its length (a byte each), and for each shining dot seven bytes: its place (16 bits), A, B,
 * C, the number under it and that one's own color. A figure dressed anew while the game runs adds records at the end.
 *
 * What A, B and C are: GLINT: how far along the item, 1 for a dot the game moves (else 0), 0. FIRE: how far along, how near one
 * of those (255 at it), its lane (0 to 5). WATER and VIOLET: the same without lanes. SPARKS: its spark's moment, its brightness, 1 for
 * a dot the game moves. */
#include "shines.h"
#include "paints.h"
#include "runtime.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int dos_host_path(const char *dos, char *out, size_t n, int must_exist);

enum { SLOTS = 1 << 13, RUNS = 8, HEAD = 8 + 9*RUNS, FRAME = 14, DOT = 7, MOST = 1 << 25, WAYS = 5 };
enum { GLINT, FIRE, WATER, VIOLET, SPARKS };
typedef struct Frame { struct Frame *next; uint32_t crc; uint16_t w, h, n; uint8_t way, run, moment, length, dots[]; } Frame;
static Frame *frames[SLOTS];
static uint8_t runs[RUNS][9];
static unsigned news;

/* The kinds of dot met so far: many dots of many frames are of one kind. The game's thread adds them, the window's reads those
 * before KIND_COUNT, both under the wide lock or later than it. */
typedef struct { uint8_t way, run, moment, length, a, b, c, own; uint16_t under; uint8_t number; } Kind;
static Kind kinds[SHINE_MOST];
static uint16_t next_kind[SHINE_MOST], first_kind[SLOTS];       /* (kinds count from 1 there) */
static volatile unsigned kind_count;
uint32_t shine_color[SHINE_MOST];
uint16_t shine_part[SHINE_MOST];

static unsigned word(const uint8_t *p) { return p[0] | (unsigned)p[1] << 8; }

static void read_more(int sequel)
{
    static int off;
    static long read_to;
    char path[1024];
    if (off || !dos_host_path(sequel ? "D:SHINES2.DAT" : "D:SHINES.DAT", path, sizeof path, 1)) return;
    FILE *f = fopen(path, "rb");
    if (!f) return;
    fseek(f, 0, SEEK_END);
    long end = ftell(f);
    if (end > MOST) end = MOST;
    if (!read_to && end >= HEAD) {
        uint8_t head[HEAD];
        fseek(f, 0, SEEK_SET);
        if (fread(head, 1, HEAD, f) != HEAD || memcmp(head, "SHINES1", 8)) { off = 1; fclose(f); return; }
        for (int i = 0; i < RUNS; i++) {
            memcpy(runs[i], head + 8 + 9*i, 9);
            if (runs[i][0] > 8) runs[i][0] = 8;
        }
        read_to = HEAD;
    }
    if (read_to) fseek(f, read_to, SEEK_SET);
    uint8_t at[FRAME];
    while (read_to && read_to + FRAME <= end && fread(at, 1, FRAME, f) == FRAME) {
        unsigned w = word(at+4), h = word(at+6), n = word(at+8);
        if (!w || !h || w > 320 || h > 200 || n > w*h || at[10] >= WAYS || at[11] >= RUNS || !runs[at[11]][0]) { off = 1; break; }
        if (read_to + FRAME + (long)n*DOT > end) break;
        Frame *r = malloc(sizeof *r + n*DOT);
        if (!r || fread(r->dots, DOT, n, f) != n) { free(r); break; }
        r->crc = word(at) | (uint32_t)word(at+2) << 16;
        r->w = (uint16_t)w; r->h = (uint16_t)h; r->n = (uint16_t)n;
        r->way = at[10]; r->run = at[11]; r->moment = at[12]; r->length = at[13];
        r->next = frames[r->crc % SLOTS];
        frames[r->crc % SLOTS] = r;
        read_to += FRAME + (long)n*DOT;
        news++;
    }
    fclose(f);
}

int shines_known(int sequel, unsigned *changed)
{
    static int wanted = -1;
    static uint64_t next;
    if (wanted < 0) { const char *s = getenv("DS_WIDE_SHINE"); wanted = !(s && !strcmp(s, "0")); }
    uint64_t now = host_us();
    if (wanted && now >= next) { read_more(sequel); next = now + 250000; }
    if (changed) *changed = news;
    return news != 0;
}

/* The number of KIND, a new one if it hasn't been met; -1: no room. */
static int kind_of(const Kind *kind)
{
    uint32_t h = 0;
    const uint8_t all[11] = {kind->way, kind->run, kind->moment, kind->length, kind->a, kind->b, kind->c, kind->own,
                             (uint8_t)kind->under, (uint8_t)(kind->under >> 8), kind->number};
    for (int i = 0; i < 11; i++) h = (h ^ all[i]) * 16777619u;
    h = (h ^ h >> 13) % SLOTS;
    for (unsigned k = first_kind[h]; k; k = next_kind[k-1]) {
        const Kind *is = &kinds[k-1];
        if (is->way == kind->way && is->run == kind->run && is->moment == kind->moment && is->length == kind->length && is->a == kind->a &&
            is->b == kind->b && is->c == kind->c && is->own == kind->own && is->under == kind->under && is->number == kind->number) return (int)k-1;
    }
    unsigned k = kind_count;
    if (k == SHINE_MOST) return -1;
    kinds[k] = *kind;
    next_kind[k] = first_kind[h];
    first_kind[h] = (uint16_t)(k+1);
    kind_count = k+1;
    return (int)k;
}

int shines_ink(const uint8_t *pixels, unsigned w, unsigned h, const uint8_t *own, uint16_t *ink)
{
    uint32_t crc = own_crc(pixels, w, h);
    int any = 0;
    /* (a figure has a record for each thing that shines on it) */
    for (const Frame *r = frames[crc % SLOTS]; r; r = r->next) {
        if (r->crc != crc || r->w != w || r->h != h) continue;
        for (unsigned i = 0; i < r->n; i++) {
            const uint8_t *d = r->dots + i*DOT;
            unsigned at = word(d);
            if (at >= w*h || !pixels[at]) continue;
            /* (under a dot the game moves: what the Loader says; under another: itself) */
            unsigned moved = d[5] != pixels[at], mine = d[6] ? d[6] : !moved && own ? own[at] : 0;
            Kind kind = {r->way, r->run, r->moment, r->length, d[2], d[3], d[4], (uint8_t)mine, (uint16_t)(mine ? OWN_FIRST + mine : d[5]), 0};
            if (ink[at] >= PAINT_FIRST) { kind.own = 0; kind.under = ink[at]; kind.number = d[5]; }
            int k = kind_of(&kind);
            if (k >= 0) ink[at] = (uint16_t)(SHINE_FIRST + k);
        }
        any = 1;
    }
    return any;
}

DotMark shine_mark(unsigned kind)
{
    unsigned under = kinds[kind].under;
    DotMark mark = MARK_SHINE | (DotMark)kind << SHINE_AT;
    if (under >= PAINT_FIRST) return mark | OWN_AREA | kinds[kind].number | (DotMark)under << MARK_PAINT;
    return mark | (under >= OWN_FIRST ? OWN_NUMBER : OWN_AREA) | (under & 255);
}

/* ---- the colors at a moment ---- */
typedef struct { float c[3]; } Color;
static Color between(Color a, Color b, float w)
{
    for (int k = 0; k < 3; k++) a.c[k] += (b.c[k]-a.c[k])*w;
    return a;
}
static float bound(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

/* A run's colors from dark (0) to light (1). */
typedef struct { Color c[8]; int n; } Ramp;
static Color ramp(const Ramp *r, float v)
{
    v = bound(v)*(float)(r->n-1);
    int i = (int)v;
    return i >= r->n-1 ? r->c[r->n-1] : between(r->c[i], r->c[i+1], v - (float)i);
}
static float luma(Color c) { return .3f*c.c[0] + .59f*c.c[1] + .11f*c.c[2]; }

static float scatter(int x, int lane)
{
    uint32_t h = (uint32_t)x*374761393u + (uint32_t)lane*668265263u;
    h = (h ^ h >> 13)*1274126177u;
    return (float)((h ^ h >> 16) & 0xFFFF)/65535.f;
}
static float noise(float x, int lane)
{
    float i = floorf(x), f = x - i;
    f = f*f*(3 - 2*f);
    return scatter((int)i, lane)*(1-f) + scatter((int)i+1, lane)*f;
}

/* C over what is there already: the color COLOR, PART of it. */
static void over(Color *color, float *part, Color c, float w)
{
    float all = 1 - (1 - *part)*(1 - w);
    if (all <= 0) return;
    *color = between(*color, c, w/all);
    *part = all;
}

static const float TURN = 6.2831853f, ALONG = .75f;      /* (steps of A to a dot across and down: the item lies slantwise) */
void shines_now(const uint32_t *pal, uint64_t now)
{
    unsigned count = kind_count;
    if (!count) return;
    Ramp ramps[RUNS];
    float most = 0;
    for (int i = 0; i < 256; i++) for (int at = 0; at < 24; at += 8) if ((float)(pal[i] >> at & 255) > most) most = (float)(pal[i] >> at & 255);
    for (int r = 0; r < RUNS; r++) {
        ramps[r].n = runs[r][0];
        for (int i = 0; i < runs[r][0]; i++) {
            uint32_t p = pal[runs[r][1+i]];
            Color c = {{(float)(p >> 16 & 255), (float)(p >> 8 & 255), (float)(p & 255)}};
            int at = i;
            for (; at > 0 && luma(ramps[r].c[at-1]) > luma(c); at--) ramps[r].c[at] = ramps[r].c[at-1];
            ramps[r].c[at] = c;
        }
    }
    /* (every period divides two minutes, so the clock may wrap there) */
    double t = (double)(now % 120000000u)/1e6;
    const Color white = {{most, most, most}};
    for (unsigned k = 0; k < count; k++) {
        const Kind *d = &kinds[k];
        const Ramp *r = &ramps[d->run];
        float off = (float)d->moment/256, s = (float)d->a*ALONG, near_by = (float)d->b/255, part = 0;
        Color color = {{0}};
        switch (d->way) {
        case GLINT: {
            if (d->b) over(&color, &part, ramp(r, .6f + .3f*sinf(TURN*((float)fmod(t/2.4, 1) + off) - s*.5f)), .92f);
            float length = (float)d->length*ALONG + 1, at = (float)fmod(t + off*3, 3)/(.45f + length*.03f);
            at = -3 + at*(length + 9);
            if (s < at) over(&color, &part, ramp(r, .7f), .65f*expf(-(at-s)/3));
            float head = (s-at)/1.25f;
            over(&color, &part, between(ramp(r, 1), white, .45f), .92f*expf(-head*head));
            break; }
        case FIRE: {
            float n = .6f*noise(s*.45f - (float)fmod(t, 60)*4 + off*50, d->c % 2) + .4f*noise(s*.9f - (float)fmod(t, 60)*7, 3 + d->c % 3);
            part = .95f*bound((n - .42f)*3.2f)*(.12f + .88f*near_by);
            color = ramp(r, .15f + n);
            break; }
        case WATER: {
            float v = .5f + .5f*sinf(TURN*(s/7 - (float)fmod(t*.75, 1) + off));
            part = (.12f + .8f*v*v)*(.2f + .8f*near_by);
            color = ramp(r, .25f + .75f*v);
            break; }
        case VIOLET: {
            float e = .5f - .5f*cosf(TURN*((float)fmod(t/2.4, 1) + off)), far_off = near_by > 0 ? -2.2f*logf(near_by) : 99;
            part = expf(-far_off/(.5f + 1.5f*e))*(.35f + .6f*e);
            color = ramp(r, .2f + .75f*e*near_by);
            break; }
        case SPARKS: {
            float age = (float)fmod(t/2 + (float)d->a/256, 1), w = powf(bound(1 - fabsf(age - .25f)/.25f), 1.3f)*near_by;
            part = w*.95f > .35f ? w*.95f : d->c ? .35f : w*.95f;
            color = ramp(r, .35f + .65f*w);
            break; }
        }
        uint32_t c = 0xFF;
        for (int i = 0; i < 3; i++) c = c << 8 | (uint32_t)(color.c[i] < 0 ? 0 : color.c[i] > 255 ? 255 : color.c[i] + .5f);
        shine_color[k] = c;
        shine_part[k] = (uint16_t)(256*bound(part) + .5f);
    }
}

void shines_window(uint32_t *pal)
{
    for (unsigned k = 0, n = kind_count; k < n; k++) pal[SHINE_FIRST + k] = color_mix(pal[kinds[k].under >= PAINT_FIRST && PAINT_IS(kinds[k].under) & PAINT_OFF ? kinds[k].number : kinds[k].under], shine_color[k], shine_part[k]);
}
