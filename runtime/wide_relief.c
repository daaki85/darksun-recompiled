/* Light on uneven ground (wide_relief.h): an area's slopes from its drawing, and the light on them. */
#include "wide_relief.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { W = RELIEF_W, H = RELIEF_H };
static const size_t N = (size_t)W*H;

int wide_relief_on(void)
{
    const char *on = getenv("DS_WIDE_RELIEF");
    return !(on && !strcmp(on, "0"));
}

static float soft(float v, float lo, float hi) { v = (v-lo)/(hi-lo); v = v < 0 ? 0 : v > 1 ? 1 : v; return v*v*(3-2*v); }
static float held(float v, float most) { return most*tanhf(v/most); }

/* F (a layer of W by H) blurred in place: three running means of R dots each way, close to a bell. T: room for as much. */
static void blur(float *f, float *t, int r)
{
    float k = 1.f/(float)(2*r+1);
    for (int pass = 0; pass < 3; pass++) {
        for (int y = 0; y < H; y++) {
            const float *in = f + (size_t)y*W;
            float *out = t + (size_t)y*W, s = in[0]*(float)(r+1);
            for (int x = 1; x <= r; x++) s += in[x];
            for (int x = 0; x < W; x++) { out[x] = s*k; s += in[x+r+1 < W ? x+r+1 : W-1] - in[x-r > 0 ? x-r : 0]; }
        }
        float sum[W];
        for (int x = 0; x < W; x++) sum[x] = t[x]*(float)(r+1);
        for (int y = 1; y <= r; y++) for (int x = 0; x < W; x++) sum[x] += t[(size_t)y*W + (size_t)x];
        for (int y = 0; y < H; y++) {
            const float *in = t + (size_t)(y+r+1 < H ? y+r+1 : H-1)*W, *gone = t + (size_t)(y-r > 0 ? y-r : 0)*W;
            float *out = f + (size_t)y*W;
            for (int x = 0; x < W; x++) { out[x] = sum[x]*k; sum[x] += in[x] - gone[x]; }
        }
    }
}
/* The finest grain taken off. */
static void smooth(float *f, float *t)
{
    memcpy(t, f, N*sizeof *f);
    for (int y = 0; y < H; y++) {
        const float *b = t + (size_t)y*W, *a = y ? b-W : b, *c = y+1 < H ? b+W : b;
        float *out = f + (size_t)y*W;
        for (int x = 1; x < W-1; x++) out[x] = .19f*(.19f*(a[x-1]+a[x+1]+c[x-1]+c[x+1]) + .62f*(a[x]+c[x]+b[x-1]+b[x+1])) + .3844f*b[x];
    }
}

/* What the painted light of the artists' afternoon, from the upper left, tells of the height: D is brighter where the ground rises to the lower right.
 * So along that way the brightness adds up to the height, with what is far off forgotten. OUT gets it. */
static void heights(const float *d, float *out, float *t)
{
    const float keep = .794f;                           /* (a step is a dot to the right and two thirds down) */
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        size_t i = (size_t)y*W + (size_t)x;
        t[i] = d[i] + (x && y ? keep*(t[i-1]/3 + t[i-1-W]*2/3) : 0);
    }
    memcpy(out, t, N*sizeof *t);
    for (int y = H-1; y >= 0; y--) for (int x = W-1; x >= 0; x--) {
        size_t i = (size_t)y*W + (size_t)x;
        t[i] = d[i] + (x+1 < W && y+1 < H ? keep*(t[i+1]/3 + t[i+1+W]*2/3) : 0);
        out[i] = .667f*(out[i] - t[i]);
    }
}

int relief_make(ReliefDot *dots, const uint8_t *ground, const uint8_t *things, const uint8_t *is, int lava, int water, const float colors[256][3], int mud,
                int (*goes_on)(void))
{
    enum { FINE = 3, WIDE = 6, LAYERS = 9 };
    float *f[LAYERS], light[256];
    int ok = 1;
    for (int i = 0; i < LAYERS; i++) ok &= (f[i] = malloc(N*sizeof *f[i])) != NULL;
    for (int i = 0; i < 256; i++) light[i] = .3f*colors[i][0] + .59f*colors[i][1] + .11f*colors[i][2];
    memset(dots, 0, N*sizeof *dots);
    float *l = f[0], *a = f[1], *b = f[2], *share = f[3], *t = f[4], *d = f[5], *h = f[6], *up = f[7], *edge = f[8];
    int waters = 0, lavas = 0;
    for (size_t i = 0; i < N; i++) { waters |= is[i] & water; lavas |= is[i] & lava; }
    for (int layer = 0; ok && layer < 2; layer++) {
        const uint8_t *number = layer ? things : ground;
        for (size_t i = 0; i < N; i++) { l[i] = light[number[i]]; if (!number[i]) l[i] = 0; }
        memcpy(a, l, N*sizeof *a); memcpy(b, l, N*sizeof *b);
        blur(a, t, FINE); blur(b, t, WIDE);
        if (layer) {                                    /* (a thing's dots are weighed against its own alone) */
            for (size_t i = 0; i < N; i++) share[i] = number[i] != 0;
            blur(share, t, FINE);
            for (size_t i = 0; i < N; i++) { a[i] /= share[i]+.001f; share[i] = number[i] != 0; }
            blur(share, t, WIDE);
            for (size_t i = 0; i < N; i++) { b[i] /= share[i]+.001f; if (!number[i]) l[i] = a[i]; }
        }
        if (!(ok = goes_on())) break;
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
            size_t i = (size_t)y*W + (size_t)x;
            /* (where one ground ends and another begins, the light changes and the height doesn't) */
            float gx = b[i + (x+3 < W ? 3 : 0)] - b[i - (x >= 3 ? 3 : 0)], gy = b[i + (y+3 < H ? 3*W : 0)] - b[i - (y >= 3 ? 3*W : 0)];
            edge[i] = layer ? 1 : 1 - .85f*soft(sqrtf(gx*gx + gy*gy)/(b[i]+14), .10f, .30f);
            d[i] = l[i] == a[i] ? 0 : edge[i]*held((l[i]-a[i])/(a[i]+14), .32f);
            h[i] = l[i] == b[i] ? 0 : edge[i]*held((l[i]-b[i])/(b[i]+14), .22f);
        }
        heights(d, up, t);
        smooth(d, t);
        blur(h, t, 1);
        for (size_t i = 0; i < N; i++) h[i] = 2.6f*(.8f*d[i] + 1.5f*h[i] + .5f*up[i]);
        if (!(ok = goes_on())) break;
        for (int y = 1; y < H-1; y++) for (int x = 1; x < W-1; x++) {
            size_t i = (size_t)y*W + (size_t)x;
            if (!number[i]) continue;
            float nx = (h[i-1]-h[i+1])/2, ny = (h[i-W]-h[i+W])/2, r2 = nx*nx + ny*ny, k = 127/sqrtf(1 + r2);
            if (layer) k *= .75f;
            if (is[i] & water && (layer || !things[i])) k *= .5f;
            if (is[i] & lava && (layer || !things[i])) k = 0;
            dots[i].slope[layer][0] = (int8_t)lrintf(nx*k); dots[i].slope[layer][1] = (int8_t)lrintf(ny*k);
        }
    }
    /* what is wet: water, dark ground on its bank, and mud */
    if (ok) {
        if (waters) { for (size_t i = 0; i < N; i++) d[i] = is[i] & water ? 1 : 0; blur(d, t, 14); }
        if (waters || mud) for (int k = 0; k < 2; k++) {
            float *c = k ? h : up;
            for (size_t i = 0; i < N; i++) c[i] = colors[ground[i]][k ? 2 : 0];
            blur(c, t, 2);
        }
        for (size_t i = 0; i < N; i++) {
            float wet = .12f;
            if (waters || mud) {
                float red = (up[i]+4)/(h[i]+4), lit = light[ground[i]];
                if (waters && d[i] > 0) { float bank = .85f*soft(d[i], .02f, .25f)*soft(150-lit, 0, 20)*soft(1.25f-red, 0, .1f); if (bank > wet) wet = bank; }
                if (mud) { float m = .85f*soft(red, 1.15f, 1.4f)*soft(95-lit, 0, 20); if (m > wet) wet = m; }
            }
            int pool = is[i] & water;
            dots[i].wet[0] = (uint8_t)(255*(pool && !things[i] ? 1 : wet));
            dots[i].wet[1] = pool ? 255 : 30;
        }
    }
    if (ok && lavas) {
        for (size_t i = 0; i < N; i++) d[i] = h[i] = is[i] & lava ? 1 : 0;
        blur(d, t, 3); blur(h, t, 14);
        for (size_t i = 0; i < N; i++) {
            float v = .45f*d[i] + .75f*h[i];
            if (is[i] & lava) v = .10f;                 /* (it is as bright as it gets) */
            dots[i].halo = (uint8_t)(255*(v > 1 ? 1 : v));
        }
    }
    for (int i = 0; i < LAYERS; i++) free(f[i]);
    return ok;
}

ReliefSky relief_sky(int on, float lean, int strength, int moon)
{
    ReliefSky s = {0};
    if (!on || strength <= 0) return s;
    float long_ = sqrtf(lean*lean + .25f + .36f);
    s.strong = (float)strength/5*(moon ? .55f : 1);
    s.x = -lean/long_; s.y = -.5f/long_; s.up = 1/sqrtf(1 + long_*long_);
    s.moon = moon;
    return s;
}

/* How a slope's light bends with its angle, and how fast a glint fades beside its place: tables, for each dot asks. */
enum { BEND = 1024, FADE = 512 };
static float bend[2*BEND+1], fade[FADE+1];
static void tables(void)
{
    for (int i = -BEND; i <= BEND; i++) bend[i+BEND] = tanhf(1.25f*2*(float)i/BEND);
    for (int i = 0; i <= FADE; i++) fade[i] = expf(-6*(float)i/FADE);
    fade[FADE] = 0;
}
static float bent(float v) { int i = (int)(v*BEND/2); return bend[(i < -BEND ? -BEND : i > BEND ? BEND : i) + BEND]; }
static float faded(float v) { int i = (int)(v*FADE/6); return fade[i > FADE ? FADE : i]; }

uint32_t relief_color(uint32_t color, const int8_t slope[2], unsigned wet, const ReliefSky *sky, float open, ReliefAim fire, int cool, float share, float left)
{
    enum { DEEP = 62, OFF = 72 };                       /* (100ths: how much a slope counts, and how much of the painted light is taken off) */
    if (!bend[0]) tables();
    float nx = (float)slope[0]/127, ny = (float)slope[1]/127, strong = open*sky->strong, near2 = fire.x*fire.x + fire.y*fire.y;
    if (strong <= 0 && near2 < .0004f) return color;
    float near_ = sqrtf(near2), all = strong + near_, deep = DEEP/100.f*share;
    if (all > 1) all = 1;
    float gain = 1 + deep*bent(nx*(strong*sky->x + fire.x) + ny*(strong*sky->y + fire.y));
    float was = 1 + deep*bent(-.539f*(nx + ny));
    gain *= 1 + OFF/100.f*all*(1/was - 1);
    float glint = 0;
    if (wet) {
        /* (seen from above and from the front: the slope that throws the light to the eye is half way between) */
        if (strong > 0) {
            float tx = 1.6f*nx - .7f*sky->x, ty = 1.6f*ny - .7f*(sky->y+.55f);
            glint = 78*strong*sky->up*1.5f*faded(14*(tx*tx + ty*ty));
        }
        if (near_ > .02f) {
            float tx = 1.6f*nx - .7f*fire.x/(near_+.15f), ty = 1.6f*ny - .7f*(fire.y/(near_+.15f)+.35f), v = 230*(near_ > 1 ? 1 : near_)*faded(11*(tx*tx + ty*ty));
            glint += v;
        }
        glint *= (float)wet/255*share*left;
    }
    static const float sheen[3][3] = {{1.f, .66f, .32f}, {.62f, .8f, 1.f}, {1.f, .94f, .84f}};      /* (fire, moon and coin, sun) */
    const float *c = sheen[near_ > strong ? cool : sky->moon ? 1 : 2];
    uint32_t out = 0xFF;
    for (int k = 0; k < 3; k++) {
        int v = (int)((float)(color >> (16-8*k) & 255)*gain + glint*c[k] + .5f);
        out = out << 8 | (uint32_t)(v > 255 ? 255 : v < 0 ? 0 : v);
    }
    return out;
}
