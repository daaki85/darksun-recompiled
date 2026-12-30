/* SAMPLES ONLY (branch claude/bump-map-samples, not for merging): slopes of the map's dots, that light from one side brightens or darkens; a soft glow
 * round what is bright; light thrown back by the ground; and glints on wet ground. The slopes come from files made by hand (DS_BUMP: their folder), and
 * what is on from a text file read four times a second (DS_BUMP_CTL: a sum of BUMP_*, then the strength in 100ths). */
#ifndef WIDE_BUMP_H
#define WIDE_BUMP_H
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
enum { BUMP_ON = 1, BUMP_RAW = 2, BUMP_BLOOM = 4, BUMP_BOUNCE = 8, BUMP_GLINT = 16, BUMP_WALLS = 32 };
#include "wide_walls.h"
typedef struct { uint8_t number[2]; int8_t nx[2], ny[2]; uint8_t gloss[2]; } BumpDot;
static BumpDot *bump_map;
static int bump_region = -1, bump_mode, bump_wanted, bump_strength = 100, bump_split, bump_forced = -1;
static uint8_t bump_gain[WIDE_H][WIDE_W];               /* (128: as it is) */
static GlowDot bump_glint[WIDE_H][WIDE_W];
static float bump_dir[WIDE_H][WIDE_W][2];
static float bump_curve[2049];

static void bump_begin(int region, int sequel)
{
    static uint64_t looked;
    const char *ctl = getenv("DS_BUMP_CTL");
    if (ctl && host_us() - looked > 100000) {
        looked = host_us();
        FILE *f = fopen(ctl, "r");
        int m, s = 100, p = 0;
        if (f) { if (fscanf(f, "%d %d %d", &m, &s, &p) >= 1) { bump_wanted = m; bump_strength = s; bump_split = p; } fclose(f); }
    }
    bump_mode = bump_forced >= 0 ? bump_forced : bump_wanted;
    if (region == bump_region) return;
    walls_load(region, sequel);
    bump_region = region;
    free(bump_map); bump_map = NULL;
    for (int i = 0; i < 2049; i++) bump_curve[i] = tanhf(1.25f*(float)(i-1024)/256);
    char path[600];
    if (!getenv("DS_BUMP")) return;
    snprintf(path, sizeof path, "%s/%s%02x.bin", getenv("DS_BUMP"), sequel ? "wr" : "sl", region);
    FILE *f = fopen(path, "rb");
    size_t n = (size_t)RICH_W*RICH_H;
    if (!f) return;
    bump_map = malloc(n*sizeof *bump_map);
    if (bump_map && fread(bump_map, sizeof *bump_map, n, f) != n) { free(bump_map); bump_map = NULL; }
    fclose(f);
    fprintf(stderr, "[bump] %s %d\n", path, bump_map != NULL);
}
static inline float bump_bend(float v) { int i = (int)(v*256) + 1024; return bump_curve[i < 0 ? 0 : i > 2048 ? 2048 : i]; }
static inline float bump_soft(float v) { return v < 0 ? 0 : v > 1 ? 1 : v*v*(3-2*v); }

/* A light at CX, CY adds which way it comes from to the dots in its fall. */
static void bump_shed(const LightFall *f, int cx, int cy, float much, int w, int h)
{
    enum { HIGH = 13 };
    for (int y = cy-f->reach < 0 ? 0 : cy-f->reach; y <= cy+f->reach && y < h; y++)
        for (int x = cx-f->reach < 0 ? 0 : cx-f->reach; x <= cx+f->reach && x < w; x++) {
            int d2 = (x-cx)*(x-cx) + (y-cy)*(y-cy);
            if (d2 > f->reach*f->reach) continue;
            float part = much*sqrtf((float)f->step[d2]/63)/sqrtf((float)d2 + HIGH*HIGH);
            bump_dir[y][x][0] += part*(float)(cx-x); bump_dir[y][x][1] += part*(float)(cy-y);
        }
}

static void bump_blur(float *f, int w, int h, int r)
{
    static float t[4096];
    float k = 1.f/(float)(2*r+1);
    for (int pass = 0; pass < 2; pass++) {
        for (int y = 0; y < h; y++) {
            float *l = f + y*w, s = l[0]*(float)(r+1);
            for (int x = 1; x <= r; x++) s += l[x < w ? x : w-1];
            for (int x = 0; x < w; x++) { t[x] = s*k; s += l[x+r+1 < w ? x+r+1 : w-1] - l[x-r > 0 ? x-r : 0]; }
            memcpy(l, t, (size_t)w*sizeof *t);
        }
        for (int x = 0; x < w; x++) {
            float s = f[x]*(float)(r+1);
            for (int y = 1; y <= r; y++) s += f[(y < h ? y : h-1)*w + x];
            for (int y = 0; y < h; y++) { t[y] = s*k; s += f[(y+r+1 < h ? y+r+1 : h-1)*w + x] - f[(y-r > 0 ? y-r : 0)*w + x]; }
            for (int y = 0; y < h; y++) f[y*w + x] = t[y];
        }
    }
}

/* The whole map's colors, W by H: the light thrown back, then the glow. BURNS: how bright each dot shines of itself (255ths). At a quarter of the size. */
static void bump_after(uint32_t (*c)[WIDE_W], const uint8_t (*burns)[WIDE_W], int w, int h, int night)
{
    enum { Q = 2, MOST = (WIDE_W/Q+1)*(WIDE_H/Q+1) };
    static float a[3][MOST], b[3][MOST];
    int qw = w/Q, qh = h/Q;
    if (bump_mode & BUMP_BOUNCE) {
        memset(a, 0, sizeof a);
        for (int y = 0; y < qh*Q; y++) for (int x = 0; x < qw*Q; x++)
            for (int k = 0; k < 3; k++) a[k][y/Q*qw + x/Q] += (float)(c[y][x] >> (16-8*k) & 255)/(Q*Q);
        for (int k = 0; k < 3; k++) bump_blur(a[k], qw, qh, 7);
        float much = (night ? 1.2f : .4f)*(float)bump_strength/100;
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            int i = (y/Q < qh ? y/Q : qh-1)*qw + (x/Q < qw ? x/Q : qw-1);
            uint32_t v = c[y][x], out = 0xFF;
            float l = .3f*(float)(v >> 16 & 255) + .59f*(float)(v >> 8 & 255) + .11f*(float)(v & 255);
            float all = .3f*a[0][i] + .59f*a[1][i] + .11f*a[2][i], more = all - l;
            for (int k = 0; k < 3; k++) {
                float is = (float)(v >> (16-8*k) & 255);
                if (more > 0 && !burns[y][x]) is += much*more/255*(is + 10)*(.35f + .65f*a[k][i]/(all + 1));
                out = out << 8 | (uint32_t)(is > 255 ? 255 : is);
            }
            c[y][x] = out;
        }
    }
    if (!(bump_mode & BUMP_BLOOM)) return;
    memset(a, 0, sizeof a);
    for (int y = 0; y < qh*Q; y++) for (int x = 0; x < qw*Q; x++) {
        uint32_t v = c[y][x];
        int r = v >> 16 & 255, g = v >> 8 & 255, e = v & 255, top = r > g ? r > e ? r : e : g > e ? g : e;
        float over = bump_soft(((float)top - 205)/50)*.35f, own = (float)burns[y][x]/255;
        if (own > over) over = own;
        if (over <= 0) continue;
        int i = y/Q*qw + x/Q;
        a[0][i] += over*(float)r/(Q*Q); a[1][i] += over*(float)g/(Q*Q); a[2][i] += over*(float)e/(Q*Q);
    }
    memcpy(b, a, sizeof b);
    float much = (float)bump_strength/100;
    for (int k = 0; k < 3; k++) { bump_blur(a[k], qw, qh, 2); bump_blur(b[k], qw, qh, 10); }
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        float fx = ((float)x+.5f)/Q-.5f, fy = ((float)y+.5f)/Q-.5f;
        fx = fx < 0 ? 0 : fx > (float)qw-1.01f ? (float)qw-1.01f : fx; fy = fy < 0 ? 0 : fy > (float)qh-1.01f ? (float)qh-1.01f : fy;
        int i = (int)fy*qw + (int)fx;
        fx -= (float)(int)fx; fy -= (float)(int)fy;
        uint32_t v = c[y][x], out = 0xFF;
        for (int k = 0; k < 3; k++) {
            #define AT(f) ((f[i]*(1-fx) + f[i+1]*fx)*(1-fy) + (f[i+qw]*(1-fx) + f[i+qw+1]*fx)*fy)
            float is = (float)(v >> (16-8*k) & 255), more = much*((night ? 1.6f : .55f)*AT(a[k]) + 1.15f*AT(b[k]))*(1 - .8f*(float)burns[y][x]/255);
            if (more > 130) more = 130 + (more-130)*.2f;
            is += (255-is)*more/255;
            out = out << 8 | (uint32_t)is;
        }
        c[y][x] = out;
    }
}
#endif
