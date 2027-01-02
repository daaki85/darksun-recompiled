/* sound_place.c - stereo and a light echo for the digital effects, both games.
 *
 * The games play one digital clip at a time, in the middle, all through one routine, which a dozen and a half places call.
 * tools/lift.py (SOUND_FROM) has each of them say who it is first, and nearly all know the figure or the spot the sound
 * is of (the list of them: ElWardoLoco's decompile). So a clip starts with its place on the map, and is played from that
 * side of the picture, a little quieter the further it is from the picture's middle. The place is taken against the picture shown
 * while the clip plays, for the map can scroll under it.
 *   A clip without a place (a script's, a menu's, speech) stays in the middle, as loud as it was.
 *   Under the ground (sound_underground) the clips of the map ring a little: a Schroeder reverberator. */
#include "sound_place.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int g_sound_stereo = 1, g_sound_echo = 1;

#ifndef M_PI
#define M_PI 3.14159265358979323846
#define M_SQRT2 1.41421356237309504880
#endif
#define RATE 49716
#define WIDEST 0.85                 /* (1: a sound at the picture's edge would be in one ear alone) */
#define ASKED_US 1000000            /* a clip begins this soon after it was asked for, or is another one (the sequel's speech) */
#define NOWHERE 0xFFFF

/* Both cross from the game's thread to the sound device's as one number each, stored and loaded whole (audio.c's gains).
 * clip: x, y (16 bits each; x NOWHERE: in the middle), 1 when it rings, and a count, so that two alike are two.
 * picture: the middle of the one shown, x and y, and its width. */
static uint64_t g_clip = NOWHERE, g_picture, g_camera;      /* (g_camera: the 4:3 picture's, where no wide one is shown, as the clip began) */

static struct { int from, x, y, ring; uint64_t at, shown; } asked;      /* (the game's thread's) */
static unsigned g_count;

/* How loud a sound at x, y is in each ear: 1 and 1 in the picture's middle, as loud together from side to side, and some 4 dB
 * quieter at its edge, 8 a picture away. */
static void ears(int x, int y, uint64_t shown, float *left, float *right)
{
    double half = (shown >> 32 & 0xFFFF) / 2.0;
    double across = (x - (int)(shown & 0xFFFF)) / half, down = (y - (int)(shown >> 16 & 0xFFFF)) / half;
    double far = sqrt(across * across + down * down), side = across < -1 ? -1 : across > 1 ? 1 : across;
    double gain = far <= 0.15 ? 1 : 1 / (1 + 0.75 * (far - 0.15)), turn = (side * WIDEST + 1) * M_PI / 4;
    *left = (float)(gain * cos(turn) * M_SQRT2);
    *right = (float)(gain * sin(turn) * M_SQRT2);
}

static uint64_t pack(int a, int b, int c, unsigned d)
{
    return (uint64_t)(uint16_t)a | (uint64_t)(uint16_t)b << 16 | (uint64_t)(uint16_t)c << 32 | (uint64_t)(uint16_t)d << 48;
}

/* The maps under the ground, whole or a part of one (in the map's dots). The roofed houses, castles and temples above it are
 * not: their rooms would need a list of their own. */
int sound_underground(int sequel, int region, int x, int y)
{
    if (!sequel) switch (region) {
        case 0x0E: case 0x2C:       /* the Wyrm's temple, inside the rock */
        case 0x16:                  /* the mod's Collapsed Tunnel */
        case 0x1B:                  /* the lava caverns */
        case 0x1E:                  /* Undermountain */
        case 0x28:                  /* the sewers (the mod's under Draj too) */
        case 0x2B:                  /* the warrens under Teaquetzl */
        case 0x2D:                  /* the buried temple */
            return 1;
        default: return 0;
    }
    switch (region) {
    case 0x01: return x < 384 && y < 912;                  /* the forest: the caves drawn in its map's corner */
    case 0x36: case 0x38: case 0x39: case 0x3A:            /* the yuan-ti's tunnels, the mines */
    case 0x3D: case 0x3E: case 0x3F:                       /* the volcano */
    case 0x43: case 0x45: return 1;                        /* the crypt, and under Tyr */
    default: return 0;
    }
}

void sound_place_picture(int x, int y, int w) { __atomic_store_n(&g_picture, pack(x, y, w, 0), __ATOMIC_RELAXED); }

void sound_place_event(CPU *cpu, int from)
{
    int sequel = !strncmp(g_game->tag, "ds2", 3);
    uint16_t ss = cpu->ss, bp = cpu->bp;                   /* (the games' data and stack are one segment) */
#define WORD(at) ((int16_t)mem_read16(cpu, ss, (uint16_t)(at)))
    if (from == SOUND_ASKED) {
        if (!asked.from) asked.ring = 0, asked.x = NOWHERE;     /* (nobody said who: a menu's, the mod's) */
        asked.from = 0;
        asked.at = host_us();
        static int stats = -1;
        if (stats < 0) stats = getenv("DS_SOUND_STATS") != NULL;
        if (stats) fprintf(stderr, "[sound] %d at %d,%d ring=%d t=%llu, the picture's middle %d,%d, %d wide\n", mem_read8(cpu, ss, (uint16_t)(cpu->sp + 4)),
                           asked.x == NOWHERE ? -1 : asked.x, asked.y, asked.ring, (unsigned long long)asked.at,
                           (int)(asked.shown & 0xFFFF), (int)(asked.shown >> 16 & 0xFFFF), (int)(asked.shown >> 32 & 0xFFFF));
        return;
    }
    uint64_t shown = __atomic_load_n(&g_picture, __ATOMIC_RELAXED);
    int camera = sequel ? 0x1408 : 0x1178, region = (uint16_t)WORD(sequel ? 0x140C : 0x117C);
    if (!(shown >> 32)) shown = pack(WORD(camera) + 160, WORD(camera + 2) + 100, 320, 0);      /* (the game's 4:3 picture: its camera's) */
    asked.shown = shown;
    int x = NOWHERE, y = 0, figure = -1, size = sequel ? 0x25 : 0x20;      /* (a picture's record, and where its x and y are in it) */
    int records = sequel ? 0x67BB : 0x6695, in = sequel ? 0xA : 8;
    switch (from) {
    case SOUND_PICTURE: { int record = (uint16_t)WORD(bp + 6); x = WORD(record + in + 1); y = WORD(record + in + 3); break; }
    case SOUND_FIGURE: figure = WORD(bp + 6); break;
    case SOUND_FIGURE8: figure = WORD(bp + 8); break;
    case SOUND_SPOT: x = WORD(bp + 0xC); y = WORD(bp + 0xE); break;
    case SOUND_MISSED: figure = WORD(sequel ? 0x4206 : 0x494A); break;
    case SOUND_LANDS:
        figure = WORD(bp + 8);
        if (figure < 0) { x = (WORD(bp + 0xE) + WORD(bp + 0x12)) / 2; y = (WORD(bp + 0x10) + WORD(bp + 0x14)) / 2; }
        break;
    }
    if (figure >= 0 && figure < 400) { x = WORD(records + figure * size + in); y = WORD(records + figure * size + in + 2); }
#undef WORD
    if (x < 0 || x >= 2048 || y < 0 || y >= 1568) x = NOWHERE;             /* (off the map: a thing that stands nowhere) */
    int placed = x != NOWHERE;
    asked.from = from; asked.x = x; asked.y = y;
    asked.ring = sound_underground(sequel, region, placed ? x : (int)(shown & 0xFFFF), placed ? y : (int)(shown >> 16 & 0xFFFF));
}

void sound_place_start(void)
{
    int known = asked.at && host_us() - asked.at < ASKED_US;
    asked.at = 0;
    __atomic_store_n(&g_camera, asked.shown, __ATOMIC_RELAXED);
    __atomic_store_n(&g_clip, pack(known ? asked.x : NOWHERE, asked.y, known && asked.ring, ++g_count), __ATOMIC_RELEASE);
}

/* ---- the sound device's thread ------------------------------------------------------- */
/* The echo: Schroeder's reverberator with Moorer's damped combs (8 combs side by side, then 4 all-passes, an ear), 22 ms after the
 * sound; about a second to silence. */
#define COMBS 8
#define PASSES 4
#define SPREAD 23                   /* the right ear's delays are longer by this, so that the ring is all round */
#define DELAY(n) ((int)((n) * (RATE / 44100.0)))
enum { BEFORE = RATE * 22 / 1000, RINGS = 3 * RATE };      /* (after RINGS frames of silence nothing is left of it) */
static const int comb_n[COMBS] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617}, pass_n[PASSES] = {556, 441, 341, 225};
static const float ROOM = .84f, DAMP = .45f, WET = .18f, LEVEL = .87f;     /* (LEVEL: with its echo a clip is as loud as without) */
static struct {
    float comb[2][COMBS][2048], low[2][COMBS], pass[2][PASSES][768], before[2][BEFORE];
    int comb_at[2][COMBS], pass_at[2][PASSES], before_at, left;            /* (left: the frames till it is silent) */
} echo;

static void echo_frame(float in_l, float in_r, float *out_l, float *out_r)
{
    if (in_l != 0 || in_r != 0) echo.left = RINGS;
    else if (!echo.left) return;
    else if (!--echo.left) { memset(&echo, 0, sizeof echo); return; }
    float was[2] = {echo.before[0][echo.before_at], echo.before[1][echo.before_at]}, *out[2] = {out_l, out_r};
    echo.before[0][echo.before_at] = in_l; echo.before[1][echo.before_at] = in_r;
    if (++echo.before_at == BEFORE) echo.before_at = 0;
    for (int ear = 0; ear < 2; ear++) {
        float in = .25f * (was[0] + was[1]) + .5f * was[ear], sum = 0;
        for (int i = 0; i < COMBS; i++) {
            float *at = &echo.comb[ear][i][echo.comb_at[ear][i]], y = *at;
            echo.low[ear][i] = y * (1 - DAMP) + echo.low[ear][i] * DAMP;
            *at = in + echo.low[ear][i] * ROOM;
            if (++echo.comb_at[ear][i] >= DELAY(comb_n[i] + ear * SPREAD)) echo.comb_at[ear][i] = 0;
            sum += y;
        }
        sum /= COMBS;
        for (int i = 0; i < PASSES; i++) {
            float *at = &echo.pass[ear][i][echo.pass_at[ear][i]], y = *at;
            *at = sum + y * .5f;
            sum = y - sum;
            if (++echo.pass_at[ear][i] >= DELAY(pass_n[i] + ear * SPREAD)) echo.pass_at[ear][i] = 0;
        }
        *out[ear] += WET * sum;
    }
}

void sound_place_mix(int voice_l, int voice_r, int *left, int *right)
{
    static uint64_t clip = NOWHERE;
    static float l = 1, r = 1;
    static unsigned frame;
    static int ring;
    uint64_t now = __atomic_load_n(&g_clip, __ATOMIC_ACQUIRE);
    int began = now != clip, x = (int)(now & 0xFFFF);
    if (began) { clip = now; ring = g_sound_echo && (now >> 32 & 1); if (x == NOWHERE || !g_sound_stereo) l = r = 1; }
    if (x != NOWHERE && g_sound_stereo && (began || !(++frame & 255))) {       /* (the picture moves under a clip) */
        uint64_t shown = __atomic_load_n(&g_picture, __ATOMIC_RELAXED);
        float to_l, to_r;
        if (!(shown >> 32)) shown = __atomic_load_n(&g_camera, __ATOMIC_RELAXED);
        ears(x, (int)(now >> 16 & 0xFFFF), shown, &to_l, &to_r);
        l += (to_l - l) / (began ? 1 : 8); r += (to_r - r) / (began ? 1 : 8);
    }
    if (l == 1 && r == 1 && !ring && !echo.left) { *left = voice_l; *right = voice_r; return; }      /* (as it always was, to the last bit) */
    float out_l = voice_l * l, out_r = voice_r * r, in_l = ring ? out_l : 0, in_r = ring ? out_r : 0;
    if (ring) { out_l *= LEVEL; out_r *= LEVEL; }
    float wet_l = 0, wet_r = 0;
    echo_frame(in_l, in_r, &wet_l, &wet_r);
    *left = (int)(out_l + wet_l * LEVEL);
    *right = (int)(out_r + wet_r * LEVEL);
}
