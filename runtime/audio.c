/*
 * audio.c - the sound card's output: an OPL3 (Nuked OPL3) behind the FM
 * registers the translated music driver writes, mixed to the host through
 * SDL.
 *
 * The driver writes registers from the game's 120 Hz timer; each write is
 * queued with its time, and the audio callback renders the chip up to each
 * write's moment before applying it, so what is heard keeps the timing the
 * driver gave it. The render clock runs a little behind real time (the
 * latency below), which is what makes that possible.
 */
#include "runtime.h"
#include "opl3.h"
#include "sound_place.h"
#include <SDL.h>
#include <string.h>

#define RATE 49716                 /* the OPL3's own sample rate */
#define LATENCY_US 60000
#define CATCH_UP_US 5000000        /* with no device, the most of a stall of the host loop rendered afterwards */
#define QUEUE 8192

typedef struct { uint64_t t; uint16_t reg; uint8_t val; } RegWrite;
static RegWrite g_q[QUEUE];
static volatile unsigned g_qr, g_qw;
static opl3_chip g_chip;
static SDL_AudioDeviceID g_dev;
static uint64_t g_render_t;        /* host time the rendering has reached: whole microseconds, */
static uint32_t g_render_part;     /* and the rest of it in RATEths of one */
static int g_on;

/* How loud the Sound Blaster plays, as its mixer says (opl.c, where the rule is): what the digital
 * sound and the FM chip's samples are multiplied by, in 8192ths, left and right. They are DOSBox
 * 0.74's levels, and there the FM chip's samples count twice besides (its FM channel's scale). The
 * game's thread sets them as a driver writes the mixer, and the sound device's thread reads them for
 * every frame: so the four cross as one number, 16 bits each, stored and loaded whole. A frame has
 * the volumes of one write, never the left of one with the right of the next, or the new voice
 * volume with the old FM volume (four plain numbers gave such frames, and two threads at plain
 * numbers is a data race whatever `volatile` says: Codex's review of #195; tests/audio_gains.c). */
#define FM_SCALE 2
#define GAINS(voice_l, voice_r, fm_l, fm_r) \
    ((uint64_t)(voice_l) | (uint64_t)(voice_r) << 16 | (uint64_t)(fm_l) << 32 | (uint64_t)(fm_r) << 48)
static uint64_t g_gains = GAINS(8192, 8192, 8192, 8192);

void audio_volumes(int voice_l, int voice_r, int fm_l, int fm_r)
{
    __atomic_store_n(&g_gains, GAINS(voice_l, voice_r, fm_l, fm_r), __ATOMIC_RELAXED);
}

void audio_opl_write(int bank, uint8_t reg, uint8_t val)
{
    unsigned w = g_qw, n = (w + 1) % QUEUE;
    if (n == g_qr) return;                      /* no listener: drop */
    g_q[w].t = host_us();
    g_q[w].reg = (uint16_t)((bank << 8) | reg);
    g_q[w].val = val;
    g_qw = n;
}

static void render(int16_t *out, int frames)
{
    uint64_t now = host_us();
    if (!g_render_t) g_render_t = now > LATENCY_US ? now - LATENCY_US : 0;
    for (int i = 0; i < frames; i++) {
        uint64_t t = g_render_t + ((uint64_t)i * 1000000u + g_render_part) / RATE;
        while (g_qr != g_qw && g_q[g_qr].t <= t) {
            OPL3_WriteRegBuffered(&g_chip, g_q[g_qr].reg, g_q[g_qr].val);
            g_qr = (g_qr + 1) % QUEUE;
        }
        OPL3_Generate(&g_chip, out + 2 * i);
        { extern int16_t sb_sample(unsigned); int d = sb_sample(RATE);
          extern void cd_sample(unsigned, int *, int *); int cl, cr; cd_sample(RATE, &cl, &cr);
          extern void mpu_sample(unsigned, int *, int *); int ml, mr; mpu_sample(RATE, &ml, &mr);
          extern void gus_sample(uint64_t, int *, int *); int gl, gr; gus_sample(t, &gl, &gr);
          /* (the card's own two sources under its mixer's volumes; the CD, the MT-32 and the
           * UltraSound are not behind that mixer, here as in DOSBox) */
          uint64_t gains = __atomic_load_n(&g_gains, __ATOMIC_RELAXED);
          int voice_l = (int)(gains & 0xFFFF), voice_r = (int)(gains >> 16 & 0xFFFF),
              fm_l = (int)(gains >> 32 & 0xFFFF), fm_r = (int)(gains >> 48);
          int dl, dr; sound_place_mix(d * voice_l / 8192, d * voice_r / 8192, &dl, &dr);     /* (from its place on the map, and its echo) */
          int l = out[2 * i] * FM_SCALE * fm_l / 8192 + dl + cl + ml + gl,
              r = out[2 * i + 1] * FM_SCALE * fm_r / 8192 + dr + cr + mr + gr;
          out[2 * i] = (int16_t)(l > 32767 ? 32767 : l < -32768 ? -32768 : l);
          out[2 * i + 1] = (int16_t)(r > 32767 ? 32767 : r < -32768 ? -32768 : r); }
    }
    /* A buffer is not a whole number of microseconds long (1024 frames: 20596.99), and the part
     * under one is kept for the next. Dropped, the clock lost 48 millionths of the time with a
     * device (the music 60 ms further behind after 21 minutes, then skipped ahead by the line
     * below, and so on); with none, audio_pump rendered half a microsecond too much at each pass. */
    uint64_t us = (uint64_t)frames * 1000000u + g_render_part;
    g_render_t += us / RATE;
    g_render_part = (uint32_t)(us % RATE);
    /* A device never falls further behind than two latencies: skip ahead. (Not with no device: the
     * program's loop renders all the time that has passed, audio_pump, as the cards' clock.) */
    if (g_on == 1 && now > g_render_t + 2 * LATENCY_US) { g_render_t = now - LATENCY_US; g_render_part = 0; }
}

/* --wav FILE: the output goes to a file as well: what the device plays, from its callback, or with no
 * device what the host loop renders. The WAV header is finished on exit. */
static FILE *g_wav;
static uint32_t g_wav_bytes;

static void callback(void *ud, Uint8 *stream, int len)
{
    (void)ud;
    uint64_t now = host_us();
    render((int16_t *)stream, len / 4);
    /* The device asks for its frames at its own pace, and that can be more than time has passed:
     * a device a little faster than the PC's clock, or one that takes several buffers at a time.
     * The rendering must not pass the PC's clock for it: the writes of the time ahead are not made
     * yet, and from then on each would be applied only at the start of the next buffer (nothing
     * else brings the clock back). Held at the PC's clock, the buffer to come renders those moments
     * again, with their writes: the music waits for as long as the device was ahead, once. */
    if (g_render_t > now) { g_render_t = now; g_render_part = 0; }
    if (g_wav) { fwrite(stream, 1, (size_t)len, g_wav); g_wav_bytes += (uint32_t)len; }   /* (--wav: what the device plays) */
}


static void wav_header(FILE *f, uint32_t bytes)
{
    uint8_t h[44] = "RIFF\0\0\0\0WAVEfmt \x10\0\0\0\x01\0\x02\0";
    uint32_t v;
    v = 36 + bytes; memcpy(h + 4, &v, 4);
    v = RATE; memcpy(h + 24, &v, 4);
    v = RATE * 4; memcpy(h + 28, &v, 4);
    h[32] = 4; h[34] = 16; memcpy(h + 36, "data", 4); memcpy(h + 40, &bytes, 4);
    fseek(f, 0, SEEK_SET); fwrite(h, 1, 44, f);
}

int audio_wav_open(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    wav_header(f, 0);
    if (g_dev) SDL_LockAudioDevice(g_dev);       /* (the device's callback writes to it from now on) */
    g_wav = f;
    if (g_dev) SDL_UnlockAudioDevice(g_dev);
    if (!g_on) { OPL3_Reset(&g_chip, RATE); g_on = 2; }
    return 1;
}

void audio_pump(void)
{
    if (g_on == 1) return;                       /* a device renders on its own */
    if (!g_on) { OPL3_Reset(&g_chip, RATE); g_on = 2; }   /* no device: render anyway, for the DMA clock */
    uint64_t now = host_us();
    if (!g_render_t) g_render_t = now > LATENCY_US ? now - LATENCY_US : 0;
    int64_t behind = (int64_t)now - (int64_t)LATENCY_US - (int64_t)g_render_t;
    /* All of a stall of the loop is rendered when it comes back, whatever its length up to CATCH_UP_US (the
     * Sound Blaster's DMA and the CD's place are clocked by these frames: a stall skipped was time lost from
     * them, every stall over two latencies). A longer one (the machine asleep) is left behind past that. */
    if (behind > CATCH_UP_US) { g_render_t = now - LATENCY_US - CATCH_UP_US; g_render_part = 0; behind = CATCH_UP_US; }
    int64_t due = behind > 0 ? behind * RATE / 1000000 : 0;
    static int16_t buf[4096 * 2];
    while (due > 0) {
        int n = due > 4096 ? 4096 : (int)due;
        if (g_dev) SDL_LockAudioDevice(g_dev);
        render(buf, n);
        if (g_dev) SDL_UnlockAudioDevice(g_dev);
        if (g_wav) { fwrite(buf, 4, (size_t)n, g_wav); g_wav_bytes += (uint32_t)n * 4; }
        due -= n;
    }
}

void audio_close(void)
{
    if (!g_wav) return;
    if (g_dev) SDL_LockAudioDevice(g_dev);       /* (the device's callback writes to it) */
    wav_header(g_wav, g_wav_bytes);
    fclose(g_wav);
    g_wav = NULL;
    if (g_dev) SDL_UnlockAudioDevice(g_dev);
}

int audio_init(void)
{
    { extern void mpu_init(const char *, int); extern const char *g_mt32_roms; mpu_init(g_mt32_roms, RATE); }
    { extern void gus_init(const char *, int); extern void gus_install(CPU *); extern int mpu_available(void);
      extern const char *g_gus_patches;
      if (g_gus_patches && mpu_available()) fprintf(stderr, "[gus] the MT-32 plays the music: guspatches= is left unused\n");
      else { gus_init(g_gus_patches, RATE); gus_install(g_cpu); } }
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        trace("[audio] no audio: %s\n", SDL_GetError());
        return 0;
    }
    OPL3_Reset(&g_chip, RATE);
    SDL_AudioSpec want = {0}, have;
    want.freq = RATE; want.format = AUDIO_S16SYS; want.channels = 2;
    want.samples = 1024; want.callback = callback;
    g_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!g_dev) { trace("[audio] cannot open a device: %s\n", SDL_GetError()); return 0; }
    SDL_PauseAudioDevice(g_dev, 0);
    g_on = 1;
    trace("[audio] OPL3 at %d Hz, %d-frame buffer\n", have.freq, have.samples);
    return 1;
}

int audio_on(void) { return g_on; }

/* The Sound Blaster's ports are written on the game's thread while the device's callback plays its DMA
 * stream (sb_sample): a write waits for the callback's buffer, so a block's start or a DMA channel's
 * two-byte address is never seen half made. */
int sb_port_out(uint16_t port, uint8_t v);

int audio_sb_out(uint16_t port, uint8_t v)
{
    if (!g_dev || !((port <= 0x0F) || (port >= 0x81 && port <= 0x87) || (port >= 0x220 && port <= 0x22F)))
        return sb_port_out(port, v);
    SDL_LockAudioDevice(g_dev);
    int done = sb_port_out(port, v);
    SDL_UnlockAudioDevice(g_dev);
    return done;
}
