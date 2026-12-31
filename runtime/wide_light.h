/* The wide map's night light in full color (Dark Sun Recompiled alone).
 *
 * The Obsidian Edition's helper lights the game's own 320x200 picture by changing each of the 256 color numbers for the nearest
 * of the same 256 to it in the hour's light (dsloader/nighttint.py): some 40 of an area's 217 are left at midnight, and a torch
 * is three flat rings. Here the map keeps its daylight numbers, and beside each dot stands the light on it, a CODE. A dot's color
 * is the palette's for its number in that light, from a row of 256 worked out when a dot first asks for it: so colors that turn
 * in the palette (water, embers) and the games' fades go on as they were, in the light.
 *
 * A code: how much firelight (0 to 63) and how much of the coin's blue-white (0 to 63, times 64) falls on the dot beside the
 * hour's own light, or 4096 and how deep it lies in magical darkness (0 to 63). */
#ifndef WIDE_LIGHT_H
#define WIDE_LIGHT_H
#include <math.h>
#include <stdint.h>
#include <string.h>

enum { LIGHT_STEPS = 64, LIGHT_DARK = LIGHT_STEPS*LIGHT_STEPS, LIGHT_CODES = LIGHT_DARK + LIGHT_STEPS, LIGHT_REACH = 217 };

/* What the Loader tells (nighttint.py's exact_record, in the BIOS's unused bytes after the program's name): the hour's light
 * in thousandths of the colors as drawn. */
enum { LIGHT_RECORD_AT = 0xFFFD8, LIGHT_RECORD_SIZE = 12 };
typedef struct { int on; float rgb[3]; } LightRecord;
static inline LightRecord light_record_of(const uint8_t *at, const char *name)
{
    LightRecord out = {0, {1, 1, 1}};
    unsigned sum = 0;
    for (int i = 0; i < LIGHT_RECORD_SIZE - 1; i++) sum += at[i];
    if (memcmp(at, name, 4) || !at[4] || (sum & 255) != at[LIGHT_RECORD_SIZE-1]) return out;
    out.on = at[4];
    for (int k = 0; k < 3; k++) {
        out.rgb[k] = (float)(at[5+2*k] | at[6+2*k] << 8)/1000;
        if (out.rgb[k] < .02f || out.rgb[k] > 2) out.on = 0;
    }
    return out;
}
static inline LightRecord light_record(const uint8_t *at) { return light_record_of(at, "LIT1"); }
/* ... and where an area has houses and open ground, the light on the other of the two than where the party's leader stands: ON is 1 when it
 * is the open sky's, 2 when it is the houses'. A code with LIGHT_OTHER in it is in that light. */
enum { OTHER_RECORD_AT = 0xFFF10, LIGHT_OTHER = 0x8000 };

/* The light's own table: rows of colors, by code, for one palette: the area's 256, the pictures' own and the area's
 * lifted (own_colors.h), and what dust goes toward (wide_soft.h). */
enum { LIGHT_COLORS = 769,
       LIGHT_IS = LIGHT_COLORS, LIGHT_KEEPS = LIGHT_IS + 3, LIGHT_ROW = LIGHT_KEEPS + 8 };
/* (after its colors a row has the light itself, red, green and blue as floats, 0 by day, and a bit for each of the area's numbers that shines by
 * itself in it: what a painted dot's color is worked out with) */
typedef struct {
    uint32_t row[LIGHT_CODES][LIGHT_ROW], pal[LIGHT_COLORS];
    uint16_t made[LIGHT_CODES], stamp;
    float hour[3];
    int sequel, cool;                   /* (cool 0: the blue-white light adds nothing, as by day) */
    uint8_t keeps[LIGHT_COLORS];        /* (numbers that shine by themselves) */
} LightRows;

/* The numbers the night leaves as they are: the ones the games turn round (fires, glints, water: 1) and an area's lava (2:
 * dark only in magical darkness), told as nighttint.lava tells it, by its colors. */
static inline void light_keeps(LightRows *l)
{
    static const int runs[3] = {224, 232, 40};
    for (int i = 0; i < 256; i++) l->keeps[i] = l->sequel ? i < 32 : i < 16 || (i >= 240 && i < 249);
    for (int k = l->sequel ? 2 : 0; k < (l->sequel ? 3 : 2); k++) {
        int hot = 1;
        for (int i = runs[k]; i < runs[k]+8; i++) {
            int r = l->pal[i] >> 18 & 63, g = l->pal[i] >> 10 & 63, b = l->pal[i] >> 2 & 63;
            if (r < 2*g || b > 4 || r < 10) hot = 0;
        }
        if (hot) memset(l->keeps + runs[k], 2, 8);
    }
    memcpy(l->keeps + 512, l->keeps, 256);
}

/* A light's three bands (nighttint.light_tables): how far from the hour's light to the light's own color, and that color. A code's
 * steps run from the hour (0) over the edge's band and the middle's to the core's (63), so the flat rings become one fall. */
enum { LIGHT_EDGE = 20, LIGHT_MIDDLE = 42, LIGHT_CORE = 63 };
static inline float light_part(float hour, int step, float middle, float target)
{
    float edge = hour + .32f*(1 - hour), mid = hour + middle*(target - hour);
    return step <= LIGHT_EDGE ? hour + (edge - hour)*step/LIGHT_EDGE :
           step <= LIGHT_MIDDLE ? edge + (mid - edge)*(step - LIGHT_EDGE)/(LIGHT_MIDDLE - LIGHT_EDGE) :
           mid + (target - mid)*(step - LIGHT_MIDDLE)/(LIGHT_CORE - LIGHT_MIDDLE);
}

/* The light a code stands for, red, green and blue as parts of the colors as drawn. */
static inline void light_of(const LightRows *l, int code, float out[3])
{
    static const float fire[3] = {1.16f, .98f, .72f}, coin[3] = {1.f, 1.09f, 1.24f};
    for (int k = 0; k < 3; k++) {
        float hour = l->hour[k];
        if (code >= LIGHT_DARK) { out[k] = hour*(1 - .78f*(code - LIGHT_DARK)/(LIGHT_STEPS-1)); continue; }
        float a = light_part(hour, code % LIGHT_STEPS, .70f, fire[k]);
        float b = l->cool ? light_part(hour, code/LIGHT_STEPS, .66f, coin[k]) : hour;
        /* (two lights on one dot: each color of the brighter; a part under the hour's own is firelight taking the blue away) */
        out[k] = code % LIGHT_STEPS == 0 ? b : code/LIGHT_STEPS == 0 || a > b ? a : b;
    }
}

/* A color in a light. Night takes the colors themselves as well as the light: NIGHT_GRAY of the way to gray, all of it at
 * midnight and none where a flame gives the light its red back. The gray is what turns blue, so a red rock is not left
 * the one red thing in the night, nor green leaves the one green. */
static const float LIGHT_NIGHT_GRAY = .55f;
static inline uint32_t light_color(uint32_t color, const float light[3])
{
    float c[3] = {(float)(color >> 16 & 255), (float)(color >> 8 & 255), (float)(color & 255)};
    float night = (1 - light[0]/light[2])/(1 - .36f/.74f), gray = (2*c[0] + 4*c[1] + c[2])/7;
    night = night < 0 ? 0 : night > 1 ? 1 : night;
    uint32_t out = 0xFF;
    for (int k = 0; k < 3; k++) {
        float v = (c[k] + night*LIGHT_NIGHT_GRAY*(gray - c[k]))*light[k] + .5f;
        out = out << 8 | (uint32_t)(v > 255 ? 255 : v);
    }
    return out;
}

static inline int light_kept(const LightRows *l, int i, int code) { return l->keeps[i] == 1 || (l->keeps[i] == 2 && code < LIGHT_DARK); }
/* Number I's color in CODE's light, which is LIGHT. */
static inline uint32_t light_one(const LightRows *l, int i, int code, const float light[3])
{
    return light_kept(l, i, code) ? l->pal[i] : light_color(l->pal[i], light);
}
/* What a row says of its light to painted dots. */
static inline void light_tells(const LightRows *l, int code, const float light[3], uint32_t row[LIGHT_ROW])
{
    memcpy(row + LIGHT_IS, light, 3*sizeof *light);
    memset(row + LIGHT_KEEPS, 0, 8*sizeof *row);
    for (int i = 0; i < 256; i++) if (light_kept(l, i, code)) row[LIGHT_KEEPS + (i >> 5)] |= 1u << (i & 31);
}
/* COLOR, that of a dot painted over NUMBER, in ROW's light. */
static inline uint32_t light_painted(const uint32_t *row, uint32_t color, unsigned number)
{
    if (!row[LIGHT_IS]) return color;
    if (!(number & 256) && row[LIGHT_KEEPS + (number >> 5 & 7)] >> (number & 31) & 1) return color;
    float light[3];
    memcpy(light, row + LIGHT_IS, sizeof light);
    return light_color(color, light);
}

/* The palette and the hour the rows are asked for next. */
enum { LIGHT_FEW = 64 };
static inline void light_use(LightRows *l, const uint32_t pal[LIGHT_COLORS], const float hour[3], int sequel, int cool)
{
    int same = l->stamp && !memcmp(l->hour, hour, sizeof l->hour) && l->sequel == sequel && l->cool == cool;
    if (same && !memcmp(l->pal, pal, sizeof l->pal)) return;
    uint8_t kept[LIGHT_COLORS];
    int changed[LIGHT_FEW], n = 0;
    memcpy(kept, l->keeps, sizeof kept);
    for (int i = 0; same && i < LIGHT_COLORS; i++) if (l->pal[i] != pal[i]) {
        if (n == LIGHT_FEW) same = 0; else changed[n++] = i;
    }
    memcpy(l->pal, pal, sizeof l->pal);
    memcpy(l->hour, hour, sizeof l->hour);
    l->sequel = sequel;
    l->cool = cool;
    light_keeps(l);
    if (same && !memcmp(kept, l->keeps, sizeof kept)) {
        /* (a few numbers the games run through the palette, water and embers, some ten times a second: the rows keep the rest) */
        for (int code = 0; code < LIGHT_CODES; code++) {
            if (l->made[code] != l->stamp) continue;
            float light[3];
            light_of(l, code, light);
            for (int k = 0; k < n; k++) l->row[code][changed[k]] = light_one(l, changed[k], code, light);
        }
        return;
    }
    if (!++l->stamp) { memset(l->made, 0, sizeof l->made); l->stamp = 1; }
}

/* The colors as they stand in CODE's light. */
static inline const uint32_t *light_row(LightRows *l, int code)
{
    uint32_t *row = l->row[code];
    if (l->made[code] == l->stamp) return row;
    float light[3];
    light_of(l, code, light);
    for (int i = 0; i < LIGHT_COLORS; i++)
        row[i] = light_one(l, i, code, light);
    light_tells(l, code, light, row);
    l->made[code] = l->stamp;
    return row;
}

/* ... in that of ROWS' two hours which CODE has: the leader's, or LIGHT_OTHER's. */
static inline const uint32_t *light_row_of(LightRows rows[2], unsigned code) { return light_row(&rows[code/LIGHT_OTHER], (int)(code % LIGHT_OTHER)); }

/* How a light falls off: its step (0 to 63) by the square of the distance, from the three radii and the band tables (1 the
 * edge's, 2 and 4 the middle's, 3 and 5 the core's) the helper draws its rings with. Half way between two rings' edges the soft
 * light has the brightness of the outer one's band; it ends a little past the last ring, where nothing of it is left to see. */
typedef struct { uint8_t radius[3], level[3], step[LIGHT_REACH*LIGHT_REACH]; int reach; } LightFall;
static inline float light_smooth(float f) { return f*f*(3 - 2*f); }
static inline void light_fall(LightFall *f, const uint8_t radius[3], const uint8_t level[3])
{
    static const uint8_t at_level[6] = {0, LIGHT_EDGE, LIGHT_MIDDLE, LIGHT_CORE, LIGHT_MIDDLE, LIGHT_CORE};
    if (f->reach && !memcmp(f->radius, radius, 3) && !memcmp(f->level, level, 3)) return;
    memcpy(f->radius, radius, 3);
    memcpy(f->level, level, 3);
    float end[4] = {radius[0]*1.12f, (radius[0]+radius[1])/2.f, (radius[1]+radius[2])/2.f, radius[2]*.6f};
    float step[4] = {0, at_level[level[0] % 6], at_level[level[1] % 6], at_level[level[2] % 6]};
    f->reach = (int)end[0] + 1;
    if (f->reach > LIGHT_REACH - 1) f->reach = LIGHT_REACH - 1;
    memset(f->step, 0, sizeof f->step);
    for (int d = 0, d2 = 0; d <= f->reach; d2++) {      /* (d: the whole root of d2, kept as it grows) */
        if ((d+1)*(d+1) <= d2) d++;
        float away = d + (d2 - d*d)/(2.f*d + 1), v = step[3];
        if (d2 >= LIGHT_REACH*LIGHT_REACH) break;
        if (away >= end[0]) v = 0;
        else for (int k = 0; k < 3; k++)
            if (away <= end[k] && away > end[k+1]) v = step[k] + light_smooth((end[k]-away)/(end[k]-end[k+1]))*(step[k+1]-step[k]);
        f->step[d2] = (uint8_t)(v + .5f);
    }
}

/* The light of F at (CX, CY) on the codes of a map W by H, each step the greater of what is there and it; SHIFT 1 for
 * firelight, LIGHT_STEPS for the blue-white. */
static inline void light_shed(uint16_t *codes, int stride, int w, int h, const LightFall *f, int cx, int cy, int shift)
{
    int y0 = cy - f->reach < 0 ? 0 : cy - f->reach, y1 = cy + f->reach >= h ? h-1 : cy + f->reach;
    int x0 = cx - f->reach < 0 ? 0 : cx - f->reach, x1 = cx + f->reach >= w ? w-1 : cx + f->reach;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        int d2 = (x-cx)*(x-cx) + (y-cy)*(y-cy);
        if (d2 > f->reach*f->reach) continue;
        uint16_t *code = &codes[y*stride + x];
        int is = *code/shift % LIGHT_STEPS, v = f->step[d2];
        if (v > is) *code = (uint16_t)(*code + (v - is)*shift);
    }
}
/* Where a dot's light comes from: the lights' directions, each as long as its light is strong, in AIM_ONEths. */
typedef struct { int8_t x, y; } LightAim;
enum { AIM_ONE = 64 };
/* A light of STEP adds its own to A, a dot DX, DY from it (D2: the square of that, under AIM_FAR). It burns so high that right under it no side is lit
 * more than the other. */
enum { AIM_FAR = 256*256 };
static inline void aim_add(LightAim *a, int step, int d2, int dx, int dy)
{
    enum { HIGH = 13 };
    static float part[LIGHT_STEPS], far[AIM_FAR];
    if (part[LIGHT_STEPS-1] == 0) {
        for (int i = 0; i < LIGHT_STEPS; i++) part[i] = AIM_ONE*sqrtf((float)i/(LIGHT_STEPS-1));
        for (int i = 0; i < AIM_FAR; i++) far[i] = 1/sqrtf((float)(i + HIGH*HIGH));
    }
    float p = part[step]*far[d2];
    int x = a->x + (int)(p*(float)dx), y = a->y + (int)(p*(float)dy);
    a->x = (int8_t)(x > 127 ? 127 : x < -127 ? -127 : x); a->y = (int8_t)(y > 127 ? 127 : y < -127 ? -127 : y);
}
/* The light F at (CX, CY) adds its own to AIMS. */
static inline void light_aim(LightAim *aims, int stride, int w, int h, const LightFall *f, int cx, int cy)
{
    int y0 = cy - f->reach < 0 ? 0 : cy - f->reach, y1 = cy + f->reach >= h ? h-1 : cy + f->reach;
    int x0 = cx - f->reach < 0 ? 0 : cx - f->reach, x1 = cx + f->reach >= w ? w-1 : cx + f->reach;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        int d2 = (x-cx)*(x-cx) + (y-cy)*(y-cy);
        if (d2 <= f->reach*f->reach && d2 < AIM_FAR) aim_add(&aims[y*stride + x], f->step[d2], d2, cx-x, cy-y);
    }
}
#endif
