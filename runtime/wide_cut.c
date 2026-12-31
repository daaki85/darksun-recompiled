/* Outlines for soft shadows (wide_cut.h). */
#include "wide_cut.h"
#include <stdlib.h>
#include <string.h>

/* (how far each level's edges reach) */
static const int widths[CUT_LEVELS] = {1, 2, 4, 7};

/* FROM averaged over REACH dots each way into TO, along rows a STEP apart; N dots each, LINES of them, NEXT apart. */
static void average(const uint8_t *from, uint8_t *to, int reach, int n, int step, int lines, int next)
{
    for (int l = 0; l < lines; l++, from += next, to += next) {
        int sum = 0, whole = 2*reach+1;
        for (int i = -reach; i <= reach; i++) sum += from[(i < 0 ? 0 : i >= n ? n-1 : i)*step];
        for (int i = 0; i < n; i++) {
            to[i*step] = (uint8_t)((sum + whole/2)/whole);
            int in = i+reach+1, out = i-reach;
            sum += from[(in >= n ? n-1 : in)*step] - from[(out < 0 ? 0 : out)*step];
        }
    }
}

/* (its feet are one where no more than APART dots lie between them) */
static Cut *make(const uint8_t *dots, int w, int h, int bottom, int apart)
{
    static unsigned ids;
    if (!dots || w <= 0 || bottom < 0 || bottom >= h || w > CUT_MOST || bottom+1 > CUT_MOST) return NULL;
    int stride = w + 2*CUT_PAD, rows = bottom+1 + 2*CUT_PAD;
    size_t size = (size_t)stride*(size_t)rows;
    Cut *cut = calloc(1, sizeof *cut + CUT_LEVELS*size);
    uint8_t *spare = malloc(size);
    if (!cut || !spare) { free(cut); free(spare); return NULL; }
    cut->w = w; cut->h = bottom+1; cut->stride = stride;
    cut->id = __atomic_add_fetch(&ids, 1, __ATOMIC_RELAXED);
    /* (below the feet the lowest row goes on, so the shadow is whole where it begins; and a foot behind the other, or a hem over it, comes down to it) */
    enum { FEET = CUT_PAD, STANDS = 7 };
    uint8_t *sharp = spare;
    memset(sharp, 0, size);
    for (int v = -FEET; v < cut->h; v++) for (int x = 0; x < w; x++)
        sharp[(v+CUT_PAD)*stride + x+CUT_PAD] = dots[(bottom - (v < 0 ? 0 : v))*w + x] ? 255 : 0;
    int first = -1, last = 0;
    for (int x = 0; x < w; x++) {
        int low = 0;
        while (low < STANDS && low < cut->h && !dots[(bottom-low)*w + x]) low++;
        if (low >= STANDS || low >= cut->h) continue;
        for (int v = -FEET; v < low; v++) sharp[(v+CUT_PAD)*stride + x+CUT_PAD] = 255;
        if (first < 0 || (x-last > apart && cut->feet < CUT_FEET)) { first = x; cut->feet++; }
        last = x;
        cut->foot[cut->feet-1].at = (float)(first+last+1)/2; cut->foot[cut->feet-1].half = (float)(last-first+1)/2;
    }
    uint8_t *between = malloc(size);
    if (!between) { free(cut); free(spare); return NULL; }
    for (int k = 0; k < CUT_LEVELS; k++) {
        uint8_t *to = cut->at + (size_t)k*size;
        /* (twice each way: a soft slope and no box) */
        int a = widths[k]/2, b = widths[k]-a;
        average(sharp, to, b, stride, 1, rows, stride);
        average(to, between, b, rows, stride, stride, 1);
        average(between, to, a, stride, 1, rows, stride);
        average(to, between, a, rows, stride, stride, 1);
        memcpy(to, between, size);
    }
    free(between); free(spare);
    return cut;
}

Cut *cut_make(const uint8_t *dots, int w, int h, int bottom)
{
    enum { POSTS = 5 };
    return make(dots, w, h, bottom, POSTS);
}

Cut *cut_of_outline(const uint8_t *slot)
{
    int w = slot[5], h = 0;
    for (int i = 0; i < slot[7]; i++) if (slot[8+3*i]+2 > h) h = slot[8+3*i]+2;
    uint8_t *dots = w && h ? calloc((size_t)w, (size_t)h) : NULL;
    if (!dots) return NULL;
    for (int i = 0; i < slot[7]; i++) {
        const uint8_t *run = slot + 8 + 3*i;
        /* (each row stands for the one above it too) */
        for (int up = run[0]; up <= run[0]+1; up++) for (int x = run[1]; x < run[1]+run[2] && x < w; x++) dots[(h-1-up)*w + x] = 1;
    }
    Cut *cut = make(dots, w, h, h-1, w);
    free(dots);
    return cut;
}

static float level_at(const Cut *cut, int level, float u, float v)
{
    int rows = cut->h + 2*CUT_PAD, x = (int)u, y = (int)v;
    if (u < 0 || v < 0 || x >= cut->stride-1 || y >= rows-1) return 0;
    const uint8_t *a = cut->at + (size_t)level*(size_t)cut->stride*(size_t)rows + (size_t)y*(size_t)cut->stride + (size_t)x, *b = a + cut->stride;
    float fx = u - (float)x, fy = v - (float)y;
    return ((float)a[0]*(1-fx) + (float)a[1]*fx)*(1-fy) + ((float)b[0]*(1-fx) + (float)b[1]*fx)*fy;
}

float cut_at(const Cut *cut, float u, float v, float soft)
{
    u += CUT_PAD - .5f; v += CUT_PAD - .5f;
    int k = 0;
    while (k < CUT_LEVELS-2 && soft > (float)widths[k+1]) k++;
    float part = (soft - (float)widths[k])/(float)(widths[k+1]-widths[k]);
    part = part < 0 ? 0 : part > 1 ? 1 : part;
    float a = level_at(cut, k, u, v);
    return (part > 0 ? a + (level_at(cut, k+1, u, v) - a)*part : a)/255;
}

float cut_spot(const Cut *cut, float u, float v)
{
    static const float UP = 1.5f, EDGE = .45f;  /* (its middle over the lowest row; and where it starts to fade) */
    float most = 0;
    for (int i = 0; i < cut->feet; i++) {
        float wide = cut->foot[i].half + CUT_SPOT_ASIDE - 1, high = wide*.4f;
        high = high < 3 ? 3 : high > CUT_SPOT_UP - UP - 1 ? CUT_SPOT_UP - UP - 1 : high;
        if (v < 0) high = high < CUT_SPOT_DOWN - 1 ? high : CUT_SPOT_DOWN - 1;
        float x = (u - cut->foot[i].at)/wide, y = (v - UP)/high, d = x*x + y*y;
        float is = d >= 1 ? 0 : d <= EDGE ? 1 : (1-d)/(1-EDGE);
        if (is > most) most = is;
    }
    return most;
}
