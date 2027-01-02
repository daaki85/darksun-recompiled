/* audio.c: the clock of the sound output. Each write the music driver makes to the FM chip is stamped
 * with the PC's time, and the chip is rendered up to that moment before the write is applied, so what
 * is heard keeps the driver's timing; for that the rendering runs a little behind the PC's clock. The
 * frames are asked for by the sound device, at its own pace: never quite the PC clock's, and on some
 * systems several buffers at a time.
 *   The clock once ran ahead of the PC's when the device asked for frames faster than time passed (a
 * device a little fast, or one that takes more buffers at a time than the delay holds: at the
 * program's start that is two, the clock being younger than the delay): the writes of the time
 * ahead were not made yet, each was applied at the start of the next buffer, and the notes fell on
 * that grid, for minutes or for the rest of the session.
 *   And it once lost the part of each buffer's length under a microsecond (48 millionths of the time):
 * on a device exactly at its rate the music fell 60 ms further behind in 21 minutes and then skipped
 * that much, again and again; with no device more frames were rendered than time had passed.
 * Here the test is the sound device (it stands in for SDL's), the PC's clock and the driver (a write
 * every 120th of a second), and the chip notes at which frame each write reaches it. Both games'
 * music goes through this clock. */
#include "../runtime/runtime.h"
#include "opl3.h"
#include <SDL.h>
#include <assert.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

int audio_init(void);
void audio_pump(void);
int audio_wav_open(const char *path);
void audio_close(void);
void audio_opl_write(int bank, uint8_t reg, uint8_t val);

/* ---- what audio.c needs of the rest of the program ---------------------------------- */
static uint64_t pc_us;                              /* the PC's clock */
uint64_t host_us(void) { return pc_us; }
const GameDesc *g_game;                             /* (sound_place.c: no game says where a sound is, so all stay in the middle) */
int recomp_mem_read8(CPU *c, uint32_t at, uint8_t *v) { (void)c; (void)at; (void)v; return 0; }
static uint32_t code_base[DS_CODE_N];
uint32_t *ds_code_base = code_base;
void trace(const char *fmt, ...) { (void)fmt; }
static CPU cpu;
CPU *g_cpu = &cpu;
const char *g_mt32_roms, *g_gus_patches;
static unsigned rate;                               /* the rate the program renders at, as it tells its cards */
void mpu_init(const char *roms, int r) { (void)roms; rate = (unsigned)r; }
void gus_init(const char *patches, int r) { (void)patches; (void)r; }
void gus_install(CPU *c) { (void)c; }
int mpu_available(void) { return 0; }
int16_t sb_sample(unsigned r) { (void)r; return 0; }
int sb_port_out(uint16_t port, uint8_t v) { (void)port; (void)v; return 0; }
void cd_sample(unsigned r, int *left, int *right) { (void)r; *left = *right = 0; }
void mpu_sample(unsigned r, int *left, int *right) { (void)r; *left = *right = 0; }
void gus_sample(uint64_t t, int *left, int *right) { (void)t; *left = *right = 0; }

/* ---- the sound device: SDL's, as far as audio.c uses it ------------------------------ */
static int have_card;                               /* is there a sound device at all */
static SDL_AudioCallback card_wants;                /* the program's callback: it fills one buffer */
static unsigned card_frames;                        /* ...of so many frames */
int SDL_InitSubSystem(Uint32 flags) { (void)flags; return have_card ? 0 : -1; }
const char *SDL_GetError(void) { return "the test has no sound device"; }
SDL_AudioDeviceID SDL_OpenAudioDevice(const char *device, int iscapture, const SDL_AudioSpec *desired,
                                      SDL_AudioSpec *obtained, int allowed_changes)
{
    (void)device; (void)iscapture; (void)allowed_changes;
    assert((unsigned)desired->freq == rate && desired->channels == 2 && desired->format == AUDIO_S16SYS);
    card_wants = desired->callback; card_frames = desired->samples;
    *obtained = *desired;
    return 2;
}
void SDL_PauseAudioDevice(SDL_AudioDeviceID dev, int pause_on) { (void)dev; (void)pause_on; }
void SDL_LockAudioDevice(SDL_AudioDeviceID dev) { (void)dev; }
void SDL_UnlockAudioDevice(SDL_AudioDeviceID dev) { (void)dev; }

/* ---- the chip: it counts its frames and notes when each write reaches it ------------- */
enum { TICK = 8333,                                 /* the driver's timer: 120 Hz */
       STEP = 100 };                                /* two writes a tick apart must sound a tick apart: to these microseconds */
static uint64_t t0 = 10000000;                      /* the PC's clock at the device's first buffer: the program ten seconds old */
static uint64_t frames;                             /* frames made so far */
static int fast;                                    /* the device's pace: so many millionths faster than the PC's clock */
static uint64_t made[64];                           /* when the last writes were made */
static unsigned made_n, heard_n;                    /* writes made, and those the chip has */
static int64_t first, last, least, most;            /* from a write to its sound: the first write's time, the last's, the range */
static int64_t worst_step;                          /* the most that time changed from one write to the next */
static uint64_t lost_at;                            /* when it first changed by more than STEP */

/* The device plays frame n at this moment of the PC's clock (its own delay, the same for every frame, left out). */
static uint64_t plays_at(uint64_t n) { return t0 + n * (uint64_t)(1000000 - fast) / rate; }

void OPL3_Reset(opl3_chip *chip, uint32_t r) { (void)chip; (void)r; }
void OPL3_Generate(opl3_chip *chip, int16_t *buf) { (void)chip; buf[0] = buf[1] = 0; frames++; }
void OPL3_WriteRegBuffered(opl3_chip *chip, uint16_t reg, uint8_t v)
{
    (void)chip;
    assert(heard_n < made_n && reg == ((heard_n >> 8) & 0x1FF) && v == (heard_n & 0xFF));   /* in the order made */
    uint64_t at = made[heard_n % 64];
    int64_t delay = (int64_t)(plays_at(frames) - at);                /* it sounds from the frame made next */
    if (!heard_n) first = least = most = delay;
    else {
        int64_t step = delay > last ? delay - last : last - delay;
        if (step > worst_step) worst_step = step;
        if (step > STEP && !lost_at) lost_at = at;
    }
    if (delay < least) least = delay;
    if (delay > most) most = delay;
    last = delay; heard_n++;
}

/* The driver writes a register, at this moment. */
static void write_at(uint64_t t)
{
    assert(made_n - heard_n < 64);
    pc_us = t; made[made_n % 64] = t;
    audio_opl_write((made_n >> 16) & 1, (uint8_t)(made_n >> 8), (uint8_t)made_n);
    made_n++;
}

/* The device at work for so many seconds, `ppm` millionths faster than the PC's clock: it asks for
 * `at_once` buffers each time, at the moment it starts to play the first of them. The driver writes
 * on every tick of its timer. */
static const char *wav_path;                        /* --wav FILE, if given */
static void play(int ppm, unsigned at_once, unsigned seconds)
{
    static int16_t buf[4096 * 2];
    have_card = 1; fast = ppm;
    pc_us = t0 - t0 / 10;
    assert(audio_init() && card_wants && card_frames && card_frames <= 4096);
    if (wav_path) assert(audio_wav_open(wav_path));        /* (after audio_init, as main.c opens it) */
    uint64_t next_write = t0 + TICK;
    for (uint64_t k = 0; plays_at(k * card_frames) < t0 + seconds * 1000000ull; k += at_once) {
        uint64_t now = plays_at(k * card_frames);
        for (; next_write <= now; next_write += TICK) write_at(next_write);
        pc_us = now;
        for (unsigned b = 0; b < at_once; b++) card_wants(NULL, (Uint8 *)buf, (int)card_frames * 4);
    }
    assert(heard_n > seconds * 100);
}

/* A device exactly at its rate, two hours: every write sounds the same time after it was made, to
 * the frame. */
static int exact(void)
{
    play(0, 1, 7200);
    if (most - least > 1000000 / rate + 1) {
        fprintf(stderr, "a sound device exactly at its rate, two hours: the time from a write to its sound went from %.2f ms to between %.2f and %.2f ms\n",
                first / 1e3, least / 1e3, most / 1e3);
        return 1;
    }
    return 0;
}

/* A device 100 millionths fast, half an hour: the latency shrinks as the device gets ahead, and
 * then the clock is held at the PC's; the writes keep their distances all along. */
static int quick(void)
{
    play(100, 1, 1800);
    if (worst_step > STEP) {
        fprintf(stderr, "a sound device 100 millionths fast: %.0f s in, the time from a write to its sound changed by up to %.2f ms from one write to the next\n",
                (lost_at - t0) / 1e6, worst_step / 1e3);
        return 1;
    }
    return 0;
}

/* A device 100 millionths slow, half an hour: the music falls behind, and skips ahead before it
 * is more than two latencies and a buffer behind (that guard was always there). */
static int slow(void)
{
    play(-100, 1, 1800);
    int64_t buffer_us = card_frames * 1000000ull / rate + 1;
    if (most > 2 * first + buffer_us + STEP) {
        fprintf(stderr, "a sound device 100 millionths slow: a write sounded %.2f ms after it was made (the first: %.2f ms)\n", most / 1e3, first / 1e3);
        return 1;
    }
    return 0;
}

/* A device that takes four buffers at a time (82 ms: more than the latency), exactly at its rate,
 * ten minutes: the clock is held at the PC's the first time, and every write keeps its place. */
static int four_at_once(void)
{
    play(0, 4, 600);
    if (worst_step > STEP) {
        fprintf(stderr, "a sound device that takes four buffers at a time: %.0f s in, the time from a write to its sound changed by up to %.2f ms from one write to the next\n",
                (lost_at - t0) / 1e6, worst_step / 1e3);
        return 1;
    }
    return 0;
}

/* The program's own start, one minute: the sound starts when the program's clock is 25 ms old, so
 * the rendering is 25 ms behind it and not the 60 ms it is meant to be (there is no earlier moment
 * to start from), and the device takes two buffers at a time, 41 ms, as many do. The clock is held
 * at the PC's at the first buffers, and every write keeps its place. */
static int at_the_start(void)
{
    t0 = 25000;
    play(0, 2, 60);
    if (worst_step > STEP) {
        fprintf(stderr, "the program's start, a sound device that takes two buffers at a time: %.0f s in, the time from a write to its sound changed by up to %.2f ms from one write to the next\n",
                (lost_at - t0) / 1e6, worst_step / 1e3);
        return 1;
    }
    return 0;
}

/* No sound device, half an hour: the program's own loop renders (the cards' samples are clocked by
 * the frames: the Sound Blaster's DMA, the CD's position), as many frames as time has passed. */
static int no_card(void)
{
    have_card = 0;
    pc_us = t0 - t0 / 10;
    assert(!audio_init());
    uint64_t now = t0;
    pc_us = now; audio_pump();                              /* the first pass starts the clock */
    assert(!frames);
    for (unsigned k = 0; now < t0 + 1800 * 1000000ull; k++) {
        now += 16000 + k * 7919 % 2000;                     /* a pass every 16 to 18 ms */
        pc_us = now; audio_pump();
    }
    uint64_t due = (now - t0) * rate / 1000000;
    if (frames + 1 < due || frames > due + 1) {
        fprintf(stderr, "no sound device, half an hour: %llu frames rendered in the time of %llu\n", (unsigned long long)frames, (unsigned long long)due);
        return 1;
    }
    return 0;
}

/* No sound device, half an hour, and the program's loop stalls now and then (a window dragged, a slow disk, a
 * busy machine): 150 ms to 1.5 s. Every frame of the stall is rendered when the loop comes back: the cards'
 * samples are clocked by them (the Sound Blaster's DMA, which the game waits on, and the CD's position), and a
 * stall that skipped ahead lost most of its time from that clock (every stall over about 140 ms). */
static int no_card_stalls(void)
{
    have_card = 0;
    pc_us = t0 - t0 / 10;
    assert(!audio_init());
    uint64_t now = t0;
    pc_us = now; audio_pump();
    for (unsigned k = 0; now < t0 + 1800 * 1000000ull; k++) {
        now += k % 97 == 50 ? 150000 + k * 7919 % 1350000 : 16000 + k * 7919 % 2000;
        pc_us = now; audio_pump();
    }
    uint64_t due = (now - t0) * rate / 1000000;
    if (frames + 1 < due || frames > due + 1) {
        fprintf(stderr, "no sound device, stalls of 150 ms to 1.5 s: %llu frames rendered in the time of %llu\n", (unsigned long long)frames, (unsigned long long)due);
        return 1;
    }
    return 0;
}

/* --wav FILE with a sound device: the file gets what the device plays (it got only its header: the frames were
 * written from the program's loop, which renders only with no device). One minute, exactly at its rate. */
static int wav_with_card(void)
{
    char path[] = "/tmp/audio_clock_wav.XXXXXX";
    int fd = mkstemp(path); assert(fd >= 0); close(fd);
    wav_path = path;
    play(0, 1, 60);
    audio_close();
    FILE *f = fopen(path, "rb"); assert(f);
    uint8_t h[44]; assert(fread(h, 1, 44, f) == 44);
    fseek(f, 0, SEEK_END); long size = ftell(f); fclose(f); unlink(path);
    uint32_t data; memcpy(&data, h + 40, 4);
    if (size != 44 + (long)frames * 4 || data != frames * 4 || frames < 60ull * rate) {
        fprintf(stderr, "--wav with a sound device, one minute: a file of %ld bytes, its header says %u of sound, %llu frames played\n",
                size, data, (unsigned long long)frames);
        return 1;
    }
    return 0;
}

int main(void)
{
    /* each case in a process of its own (audio.c's clock starts once), all at the same time */
    int (*const cases[])(void) = { exact, quick, slow, four_at_once, at_the_start, no_card, no_card_stalls, wav_with_card };
    enum { N = sizeof cases / sizeof *cases };
    pid_t pid[N];
    int bad = 0;
    for (int i = 0; i < N; i++) {
        pid[i] = fork();
        assert(pid[i] >= 0);
        if (!pid[i]) _exit(cases[i]());
    }
    for (int i = 0; i < N; i++) {
        int st;
        assert(waitpid(pid[i], &st, 0) == pid[i]);
        if (!WIFEXITED(st) || WEXITSTATUS(st)) bad = 1;
    }
    if (bad) return 1;
    puts("sound clock tests passed");
    return 0;
}
