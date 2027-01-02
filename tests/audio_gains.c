/* audio.c, opl.c: the mixer's volumes cross from the game's thread to the sound device's. A driver
 * writes the Sound Blaster's mixer on the game's thread (opl.c works out the four volumes: the
 * digital sound's and the FM music's, left and right), and the sound device's thread multiplies
 * every frame by them (audio.c's render).
 *   They were four plain numbers, written one after another and read one after another: a frame
 * rendered while a write was under way could take the left volume of one write and the right of
 * the one before, or the new voice volume with the old FM volume (and two threads at plain numbers
 * is a data race, whatever `volatile` says: Codex's review of #195). The four now cross as one
 * number, stored and loaded whole.
 *   Here one thread writes the master volume (22h, which changes all four) from full to its lowest
 * and back as fast as it can, through the real mixer ports, while this one renders two million
 * frames of a held full sample over a constant from the FM chip's stand-in. Every frame must be one
 * of the two the card can give, whole: the same on both channels, voice and FM of the same write.
 * (With the plain numbers a third to five sixths of the frames were mixed ones on a quiet machine with
 * four processors, and once a single frame of the two million with the machine busy elsewhere: how
 * many depends on how the two threads fall beside each other, so this test can only catch the old
 * fault, not prove it gone. ThreadSanitizer named the race in the old code and finds none in this.)
 * The output is written to a WAV file (argv[1]) and read back. */
#include "../runtime/runtime.h"
#include "opl3.h"
#include <SDL.h>
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int audio_wav_open(const char *path);
void audio_pump(void);
void audio_close(void);
int opl_port_out(uint16_t port, uint8_t v);
int sb_port_out(uint16_t port, uint8_t v);

/* ---- what the three files need of the rest of the program ---------------------------- */
static uint64_t pc_us = 10000000;                   /* the PC's clock (this thread's alone) */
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
/* (no sound device: the output is rendered by this thread, as with --wav alone) */
int SDL_InitSubSystem(Uint32 flags) { (void)flags; return -1; }
const char *SDL_GetError(void) { return "the test has no sound device"; }
SDL_AudioDeviceID SDL_OpenAudioDevice(const char *device, int iscapture, const SDL_AudioSpec *desired,
                                      SDL_AudioSpec *obtained, int allowed_changes)
{ (void)device; (void)iscapture; (void)desired; (void)obtained; (void)allowed_changes; return 0; }
void SDL_PauseAudioDevice(SDL_AudioDeviceID dev, int pause_on) { (void)dev; (void)pause_on; }
void SDL_LockAudioDevice(SDL_AudioDeviceID dev) { (void)dev; }
void SDL_UnlockAudioDevice(SDL_AudioDeviceID dev) { (void)dev; }

/* ---- the FM chip: one value on both channels ----------------------------------------- */
#define FM_OUT 100
void OPL3_Reset(opl3_chip *chip, uint32_t r) { (void)chip; (void)r; }
void OPL3_Generate(opl3_chip *chip, int16_t *buf) { (void)chip; buf[0] = buf[1] = FM_OUT; }
void OPL3_WriteRegBuffered(opl3_chip *chip, uint16_t reg, uint8_t v) { (void)chip; (void)reg; (void)v; }

static void mixer(uint8_t reg, uint8_t v) { opl_port_out(0x224, reg); opl_port_out(0x225, v); }

/* ---- the game's thread: a driver that never stops turning the master volume ---------- */
static int done;
static void *game_thread(void *arg)
{
    (void)arg;
    for (unsigned n = 0; !__atomic_load_n(&done, __ATOMIC_RELAXED); n++)
        mixer(0x22, n & 1 ? 0xFF : 0x00);
    return NULL;
}

/* The two frames the card can give: the master volume full (the FM constant twice over and the full
 * sample, 200 + 32,512), and at its lowest, 1 of 31 (264 of 8192: 6 + 1,047). */
#define FULL 32712
#define LOWEST 1053
#define CALM 4972                                   /* frames in a tenth of a second */
#define FRAMES 2000000

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: audio_gains OUT.wav\n"); return 2; }
    assert(audio_wav_open(argv[1]));
    audio_pump();                                   /* (the clock's first look: nothing is due yet) */
    sb_port_out(0x226, 1); sb_port_out(0x226, 0);   /* the DSP reset, as a driver does first */
    sb_port_out(0x22C, 0xD1); sb_port_out(0x22C, 0x10); sb_port_out(0x22C, 0xFF);   /* speaker on, the DAC at a full sample */

    /* with nothing else running: a tenth of a second at each of the two settings */
    mixer(0x22, 0xFF); pc_us += 100000; audio_pump();
    mixer(0x22, 0x00); pc_us += 100000; audio_pump();

    pthread_t game;
    assert(pthread_create(&game, NULL, game_thread, NULL) == 0);
    for (int n = 0; n < FRAMES; n += 994) { pc_us += 20000; audio_pump(); }
    __atomic_store_n(&done, 1, __ATOMIC_RELAXED);
    assert(pthread_join(game, NULL) == 0);
    audio_close();

    FILE *f = fopen(argv[1], "rb");
    assert(f && fseek(f, 44, SEEK_SET) == 0);
    static int16_t frame[2];
    long at = 0, full = 0, lowest = 0, mixed = 0;
    while (fread(frame, sizeof frame, 1, f) == 1) {
        int whole = frame[0] == frame[1] && (frame[0] == FULL || frame[0] == LOWEST);
        if (at < CALM - 100) assert(frame[0] == FULL && frame[1] == FULL);                /* (the calm tenths, but */
        else if (at >= CALM + 100 && at < 2 * CALM - 100) assert(frame[0] == LOWEST && frame[1] == LOWEST);   /*  where they meet) */
        else if (at >= 2 * CALM + 100) {
            if (!whole && mixed++ < 5)
                fprintf(stderr, "frame %ld is %d, %d: neither %d nor %d on both channels\n", at, frame[0], frame[1], FULL, LOWEST);
            full += whole && frame[0] == FULL; lowest += whole && frame[0] == LOWEST;
        }
        at++;
    }
    fclose(f);
    assert(at >= FRAMES);
    if (mixed) { fprintf(stderr, "%ld of %ld frames took their volumes from two writes\n", mixed, at); return 1; }
    /* (both settings were heard while the other thread wrote: it did run beside this one) */
    assert(full > 0 && lowest > 0);
    puts("mixer volumes across threads: tests passed");
    return 0;
}
