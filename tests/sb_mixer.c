/* opl.c, sb.c, audio.c: how loud the Sound Blaster plays. The card's mixer (ports 224h/225h) has a
 * volume for the digital sound (register 04h, the "voice"), one for the FM music (26h) and a master
 * volume over both (22h), each a left and a right nibble. AIL's digital driver sets 04h from the
 * game's sound volume for every sound it starts: 77h at both games' own setting, 11h for Shattered
 * Lands' arena crowd, FFh at the game menu's bar's top.
 *   The registers were kept and read back, and nothing else: every 8-bit sample was played at one
 * fixed quarter of the full 16-bit value whatever the mixer held, so the game menu's SOUND EFFECT
 * VOLUME bar did nothing, a sound the game asks for quietly was as loud as any other, and nothing was
 * as loud as in DOSBox (ordinary effects 8.8 dB over it at the game's own volume, speech 12 dB under
 * at full).
 *   The levels are DOSBox 0.74's, the emulator GOG sells both games in (set up as a Sound Blaster
 * 16): a nibble n is the volume 2n + 1 of 31, each step under 31 takes 1.3 dB off the voice or the
 * FM, the master volume is linear, an 8-bit sample is worth 256 times itself and the FM chip's
 * samples count twice. The voice's sixteen steps, the master volume's 77h and the mixer's reset are
 * checked against what DOSBox 0.74-3 itself played: a full-scale square wave recorded there at each
 * setting (the mod's playtest/sound/sbsteps.asm, 13 December 2026), to the sample. Here the real
 * mixer ports, DSP and sound output run with a stand-in for the FM chip (a constant) and the output
 * written to a WAV file (argv[1]), which is then read back. */
#include "../runtime/runtime.h"
#include "opl3.h"
#include <SDL.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int audio_wav_open(const char *path);
void audio_pump(void);
void audio_close(void);
int opl_port_in(uint16_t port, uint8_t *v);
int opl_port_out(uint16_t port, uint8_t v);
int sb_port_out(uint16_t port, uint8_t v);

/* ---- what the three files need of the rest of the program ---------------------------- */
static uint64_t pc_us = 10000000;                   /* the PC's clock */
uint64_t host_us(void) { return pc_us; }
const GameDesc *g_game;                             /* (sound_place.c: no game says where a sound is, so all stay in the middle) */
int recomp_mem_read8(CPU *c, uint32_t at, uint8_t *v) { (void)c; (void)at; (void)v; return 0; }
void trace(const char *fmt, ...) { (void)fmt; }
static CPU cpu;
CPU *g_cpu = &cpu;
static uint32_t code_base[DS_CODE_N];
uint32_t *ds_code_base = code_base;
void irq_raise(int irq) { (void)irq; }
const char *g_mt32_roms, *g_gus_patches;
void mpu_init(const char *roms, int r) { (void)roms; (void)r; }
void gus_init(const char *patches, int r) { (void)patches; (void)r; }
void gus_install(CPU *c) { (void)c; }
int mpu_available(void) { return 0; }
void cd_sample(unsigned r, int *left, int *right) { (void)r; *left = *right = 0; }
void mpu_sample(unsigned r, int *left, int *right) { (void)r; *left = *right = 0; }
void gus_sample(uint64_t t, int *left, int *right) { (void)t; *left = *right = 0; }
/* (no sound device: the output is rendered from the host loop, as with --wav alone) */
int SDL_InitSubSystem(Uint32 flags) { (void)flags; return -1; }
const char *SDL_GetError(void) { return "the test has no sound device"; }
SDL_AudioDeviceID SDL_OpenAudioDevice(const char *device, int iscapture, const SDL_AudioSpec *desired,
                                      SDL_AudioSpec *obtained, int allowed_changes)
{ (void)device; (void)iscapture; (void)desired; (void)obtained; (void)allowed_changes; return 0; }
void SDL_PauseAudioDevice(SDL_AudioDeviceID dev, int pause_on) { (void)dev; (void)pause_on; }
void SDL_LockAudioDevice(SDL_AudioDeviceID dev) { (void)dev; }
void SDL_UnlockAudioDevice(SDL_AudioDeviceID dev) { (void)dev; }

/* ---- the FM chip: one value on both channels ----------------------------------------- */
static int16_t fm_out;
void OPL3_Reset(opl3_chip *chip, uint32_t r) { (void)chip; (void)r; }
void OPL3_Generate(opl3_chip *chip, int16_t *buf) { (void)chip; buf[0] = buf[1] = fm_out; }
void OPL3_WriteRegBuffered(opl3_chip *chip, uint16_t reg, uint8_t v) { (void)chip; (void)reg; (void)v; }

/* ---- the card as a driver uses it ---------------------------------------------------- */
static void mixer(uint8_t reg, uint8_t v) { assert(opl_port_out(0x224, reg) && opl_port_out(0x225, v)); }
static uint8_t mixer_back(uint8_t reg) { uint8_t v; assert(opl_port_out(0x224, reg) && opl_port_in(0x225, &v)); return v; }
/* The DAC holds this 8-bit sample (the DSP's direct output, speaker on): sb.c gives it out until the next. */
static void dac(uint8_t sample)
{
    assert(sb_port_out(0x22C, 0xD1) && sb_port_out(0x22C, 0x10) && sb_port_out(0x22C, sample));
}

/* What was asked for, phase by phase, and what the output must hold for it: to the sample where
 * the value is one recorded in DOSBox (within 0), else by the rule (within 5 of 32,512). */
static struct { const char *what; int left, right, within; } want[96];
static int phases;

/* A tenth of a second of output with the card as it stands. */
static void play_within(const char *what, int left, int right, int within)
{
    assert(phases < 96);
    want[phases].what = what; want[phases].left = left; want[phases].right = right; want[phases].within = within; phases++;
    pc_us += 100000;
    audio_pump();
}
static void play(const char *what, int left, int right) { play_within(what, left, right, 5); }
static void play_as_dosbox(const char *what, int left, int right) { play_within(what, left, right, 0); }

/* DOSBox 0.74's rule: nibble n, the volume 2n + 1 of 31, 1.3 dB a step under 31. */
static double rule(int n) { return pow(10.0, (31 - (2 * n + 1)) * -1.3 / 20.0); }

/* What DOSBox 0.74-3 played of a full sample (FFh: 32,512) and of the lowest (00h: -32,768) at each
 * of the voice volume's sixteen steps, 04h = 00h, 11h ... FFh (recorded there, GOG's settings). */
static const int dosbox_high[16] = { 361, 488, 662, 892, 1206, 1627, 2194, 2964, 3996, 5393, 7274, 9814, 13243, 17863, 24098, 32512 };
static const int dosbox_low[16] = { -364, -492, -668, -900, -1216, -1640, -2212, -2988, -4028, -5436, -7332, -9892, -13348, -18004, -24288, -32768 };

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: sb_mixer OUT.wav\n"); return 2; }
    assert(audio_wav_open(argv[1]));
    audio_pump();                                   /* (the clock's first look: nothing is due yet) */
    sb_port_out(0x226, 1); sb_port_out(0x226, 0);   /* the DSP reset, as the driver does first */

    /* 1. As the card starts, and after a mixer reset: nothing off. A full sample is 256 times itself. */
    dac(0xFF); play_as_dosbox("a full sample before any mixer write", 127 * 256, 127 * 256);
    dac(0x00); play_as_dosbox("the lowest sample before any mixer write", -128 * 256, -128 * 256);
    dac(0x80); play_as_dosbox("silence", 0, 0);

    /* 2. The games' own sound volume, 63 of 127: the driver writes 77h, and a full sample peaks where
     *    DOSBox 0.74 plays it (2,963 to 2,984 measured there on three of Shattered Lands' fight sounds). */
    dac(0xFF); mixer(0x04, 0x77);
    play_as_dosbox("a full sample at the games' own volume (04h = 77h)", 2964, 2964);

    /* 3. Every step of the voice volume as DOSBox played it, to the sample, and by the rule (a volume
     *    is kept in 8192ths, so the rule's own value is within 5 of it). The same value read back: a
     *    driver reads what it wrote. */
    for (int n = 0; n < 16; n++) {
        static char what[2][16][64];
        uint8_t v = (uint8_t)(n * 0x11);
        mixer(0x04, v);
        assert(mixer_back(0x04) == v);
        assert(abs((int)(127 * 256 * rule(n)) - dosbox_high[n]) <= 5);
        snprintf(what[0][n], sizeof what[0][n], "a full sample with 04h = %02Xh", v);
        dac(0xFF); play_as_dosbox(what[0][n], dosbox_high[n], dosbox_high[n]);
        snprintf(what[1][n], sizeof what[1][n], "the lowest sample with 04h = %02Xh", v);
        dac(0x00); play_as_dosbox(what[1][n], dosbox_low[n], dosbox_low[n]);
    }
    dac(0xFF);

    /* 4. Left and right are the register's two halves (F0h and 0Fh as DOSBox played them). */
    mixer(0x04, 0xF0); play_as_dosbox("04h = F0h: left full, right at 0", 127 * 256, 361);
    mixer(0x04, 0x0F); play_as_dosbox("04h = 0Fh: left at 0, right full", 361, 127 * 256);
    mixer(0x04, 0xF7); play_as_dosbox("04h = F7h: left full, right at 7", 127 * 256, 2964);

    /* 5. The master volume is over the voice, and linear: the nibble 7 is 15 of 31, B is 23 of 31
     *    (15,728 and 24,118 in DOSBox). */
    mixer(0x04, 0xFF); mixer(0x22, 0x77);
    play_as_dosbox("a full sample under the master volume 77h", 15728, 15728);
    mixer(0x22, 0xBB);
    play_as_dosbox("a full sample under the master volume BBh", 24118, 24118);
    mixer(0x22, 0xF1);
    play("the master volume F1h: left full, right 3 of 31", 127 * 256, 127 * 256 * 3 / 31);

    /* 6. A mixer reset puts every volume back to full, whatever it clears. */
    mixer(0x04, 0x11); mixer(0x00, 0x00);
    play_as_dosbox("a full sample after the mixer's reset", 127 * 256, 127 * 256);

    /* 7. The FM chip: its samples count twice (DOSBox 0.74's FM scale), under its own volume (26h)
     *    and the master, and the voice volume leaves it alone. */
    dac(0x80); fm_out = 1000;
    play("the FM chip alone, mixer at its reset", 2000, 2000);
    mixer(0x04, 0x11);
    play("the FM chip with the voice turned down", 2000, 2000);
    mixer(0x26, 0x77);
    play("the FM chip at its volume 77h", (int)(2000 * rule(7)), (int)(2000 * rule(7)));
    mixer(0x26, 0xFF); mixer(0x22, 0x77);
    play("the FM chip under the master volume 77h", 2000 * 15 / 31, 2000 * 15 / 31);
    mixer(0x22, 0xFF);

    /* 8. Both at once add up, and the sum stops at the 16-bit limits. */
    mixer(0x04, 0x77); dac(0xFF);
    play("FM and a sample together", 2000 + 2964, 2000 + 2964);
    mixer(0x04, 0xFF); fm_out = 20000;
    play("a sum past the limit", 32767, 32767);
    fm_out = 0; dac(0x80);

    /* 9. The microphone level still reads back as a Sound Blaster Pro's (the FM driver's test). */
    mixer(0x0A, 0xFF);
    assert(mixer_back(0x0A) == 0x06);

    audio_close();

    /* The file: 16-bit stereo frames after a 44-byte header, a run of equal frames for each phase. */
    FILE *f = fopen(argv[1], "rb");
    assert(f);
    static int16_t frame[2 * 49716 * 12];
    assert(fseek(f, 44, SEEK_SET) == 0);
    size_t n = fread(frame, 4, sizeof frame / 4, f);
    fclose(f);
    size_t at = 0;
    int failed = 0;
    for (int p = 0; p < phases; p++) {
        size_t run = 0;
        int l = at < n ? frame[2 * at] : 0, r = at < n ? frame[2 * at + 1] : 0;
        while (at + run < n && frame[2 * (at + run)] == l && frame[2 * (at + run) + 1] == r) run++;
        if (at >= n || run < 4000) {                 /* (a tenth of a second is 4,971 frames) */
            fprintf(stderr, "%s: the output has no tenth of a second for it (frame %zu of %zu, a run of %zu)\n", want[p].what, at, n, run);
            return 1;
        }
        if (abs(l - want[p].left) > want[p].within || abs(r - want[p].right) > want[p].within) {
            fprintf(stderr, "%s: the output is %d left, %d right; %s %d and %d\n", want[p].what, l, r,
                    want[p].within ? "the mixer's rule gives" : "DOSBox 0.74 plays", want[p].left, want[p].right);
            failed = 1;
        }
        /* (the next phase may hold the same value: its run then goes on, and takes its own tenth) */
        at += run > 4971 + 2 ? 4971 : run;
    }
    if (failed) return 1;
    puts("Sound Blaster mixer tests passed");
    return 0;
}
