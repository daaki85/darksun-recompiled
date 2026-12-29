/* Wake of the Ravager's map in Shattered Lands' tone (Dark Sun Recompiled alone).
 *
 * The sequel's ground, walls and things are darker than the first game's, and its figures are not: so the wide map shows
 * every color that no person or creature wears lighter and a little warmer, in more than the game's 256 colors. What is all but
 * black stays so, as the dark round a cave: lifted, it was a gray box. The night's light falls on the lighter colors. */
#ifndef WIDE_LIFT_H
#define WIDE_LIFT_H
#include <math.h>
#include <stdint.h>
#include "own_colors.h"

/* The curve: a lightness (CIE L*, 0 to 100) as drawn, and as shown. WARMER is added to b* (blue to yellow), less for a gray. */
static const float LIFT_FROM[6] = {0, 3, 15, 47, 85, 100}, LIFT_TO[6] = {0, 3, 28, 60, 89, 100}, LIFT_WARMER = 6, LIFT_GRAY = 20;
/* Strong colors, from a chroma of 40 to one of 90, are lifted less, down to LIFT_STRONG of the way: all the way, red was orange. */
static const float LIFT_STRONG = .3f;

static inline float lift_f(float t) { return t > .008856f ? cbrtf(t) : 7.787f*t + 16/116.f; }
static inline float lift_un_f(float f) { return f*f*f > .008856f ? f*f*f : (f - 16/116.f)/7.787f; }

/* 0xFFRRGGBB as shown. */
static inline uint32_t lift_color(uint32_t color)
{
    float v[3];
    for (int k = 0; k < 3; k++) {
        float c = (float)(color >> (16 - 8*k) & 255)/255;
        v[k] = c > .04045f ? powf((c + .055f)/1.055f, 2.4f) : c/12.92f;
    }
    float x = lift_f((.4124f*v[0] + .3576f*v[1] + .1805f*v[2])/.9505f), y = lift_f(.2126f*v[0] + .7152f*v[1] + .0722f*v[2]);
    float z = lift_f((.0193f*v[0] + .1192f*v[1] + .9505f*v[2])/1.089f);
    float light = 116*y - 16, a = 500*(x - y), b = 200*(y - z), chroma = sqrtf(a*a + b*b);
    float share = 1 - (1 - LIFT_STRONG)*(chroma <= 40 ? 0 : chroma >= 90 ? 1 : (chroma - 40)/50);
    int i = 0;
    while (i < 4 && light > LIFT_FROM[i+1]) i++;
    float full = LIFT_TO[i] + (LIFT_TO[i+1] - LIFT_TO[i])*(light - LIFT_FROM[i])/(LIFT_FROM[i+1] - LIFT_FROM[i]);
    light += share*(full - light);
    b += share*LIFT_WARMER*(chroma < LIFT_GRAY ? chroma/LIFT_GRAY : 1);
    y = (light + 16)/116;
    x = lift_un_f(y + a/500)*.9505f;
    z = lift_un_f(y - b/200)*1.089f;
    y = lift_un_f(y);
    v[0] = 3.2406f*x - 1.5372f*y - .4986f*z;
    v[1] = -.9689f*x + 1.8758f*y + .0415f*z;
    v[2] = .0557f*x - .2040f*y + 1.0570f*z;
    uint32_t out = 0xFF;
    for (int k = 0; k < 3; k++) {
        float c = v[k] > .0031308f ? 1.055f*powf(v[k], 1/2.4f) - .055f : 12.92f*v[k];
        out = out << 8 | (uint32_t)(c <= 0 ? 0 : c >= 1 ? 255 : c*255 + .5f);
    }
    return out;
}

/* The area's 256 colors NOW, lifted. A fade (FADE: own_colors.h) is taken off them first and laid on again after, so a dark
 * screen is as dark as the game makes it. */
static inline void lift_colors(const uint32_t now[256], const OwnFade *fade, uint32_t out[256])
{
    static uint32_t was[256], lifted[256];      /* (the last color lifted for each number, and what came of it) */
    for (int i = 0; i < 256; i++) {
        uint32_t day = own_unfaded(fade, now[i]);
        if (was[i] != day) { was[i] = day; lifted[i] = lift_color(day); }
        out[i] = own_fade_color(fade, lifted[i]);
    }
}
#endif
