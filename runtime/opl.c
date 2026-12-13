/*
 * opl.c - the FM chip (YM3812 / YMF262) as the AIL drivers see it.
 *
 * Address and data ports at 388h-38Bh (AdLib) and 220h-223h / 228h-229h
 * (Sound Blaster Pro: left, right, both). The drivers find the chip by its
 * timers: reset the flags, start timer 1, wait, and expect the status register
 * to read C0h. The wait is a loop of port reads, each of which took about a
 * microsecond on the ISA bus, so the chip keeps its own clock: real time, plus
 * a microsecond for every access. Both timers and the status register are modelled; every
 * register write is kept (and counted) for the synthesiser that will turn
 * them into sound.
 */
#include "runtime.h"
#include <stdlib.h>
#include <string.h>
int opl_port_in_(uint16_t port, uint8_t *v);

static uint8_t g_reg[2][256];
static uint8_t g_index[2];
static uint64_t g_t1_start, g_t2_start;
static int g_t1_run, g_t2_run;
static uint8_t g_status_flags;
unsigned long g_opl_writes;

static uint64_t g_io_us;
static uint64_t now_us(void) { return host_us() + g_io_us; }

static uint8_t status(void)
{
    uint64_t now = now_us();
    if (g_t1_run && !(g_reg[0][4] & 0x40)) {
        unsigned period = (256 - g_reg[0][2]) * 80;
        if (now - g_t1_start >= period) g_status_flags |= 0x40;
    }
    if (g_t2_run && !(g_reg[0][4] & 0x20)) {
        unsigned period = (256 - g_reg[0][3]) * 320;
        if (now - g_t2_start >= period) g_status_flags |= 0x20;
    }
    uint8_t s = g_status_flags;
    if (s & 0x60) s |= 0x80;
    return s;                         /* low bits 0: an OPL3, as on a SB Pro 2 */
}

void audio_opl_write(int bank, uint8_t reg, uint8_t val);

static unsigned long g_count[2][256];

void opl_report(void)
{
    unsigned long keyon = 0, freq = 0, op = 0;
    for (int b = 0; b < 2; b++)
        for (int r = 0; r < 256; r++) {
            if (r >= 0xB0 && r <= 0xB8) keyon += g_count[b][r];
            else if (r >= 0xA0 && r <= 0xA8) freq += g_count[b][r];
            else if (r >= 0x20 && r < 0xA0) op += g_count[b][r];
        }
    fprintf(stderr, "[opl] %lu register writes: %lu key-on/off, %lu frequency, %lu operator\n",
            g_opl_writes, keyon, freq, op);
}

static void write_reg(int bank, uint8_t idx, uint8_t val)
{
    g_reg[bank][idx] = val;
    g_opl_writes++;
    g_count[bank][idx]++;
    { static FILE *lf; static int tried;             /* DS_OPL_LOG=file: "t_us reg val" lines */
      if (!tried) { tried = 1; const char *e = getenv("DS_OPL_LOG"); if (e) lf = fopen(e, "w"); }
      if (lf) fprintf(lf, "%llu %03X %02X\n", (unsigned long long)host_us(), (bank << 8) | idx, val); }
    audio_opl_write(bank, idx, val);
    if (bank == 0 && idx == 4) {
        if (val & 0x80) { g_status_flags = 0; return; }
        if ((val & 1) && !g_t1_run) g_t1_start = now_us();
        if ((val & 2) && !g_t2_run) g_t2_start = now_us();
        g_t1_run = val & 1; g_t2_run = (val >> 1) & 1;
    }
}

static int g_log = -1;
static void logio(const char *d, uint16_t port, uint8_t v)
{
    if (g_log < 0) g_log = getenv("DS_TRACE_OPL") ? 5000 : 0;
    if (g_log > 0) { g_log--; trace("[opl] %s %03X %02X\n", d, port, v); }
}

int opl_port_in(uint16_t port, uint8_t *v)
{
    int r = opl_port_in_(port, v);
    if (r) logio("in ", port, *v);
    return r;
}

/* The Sound Blaster Pro's mixer (CT1345) at 224h/225h. The FM driver checks
 * the card is a Pro by writing the microphone level (register 0Ah), of which
 * only bits 1-2 exist, and reading it back.
 *
 * Three registers say how loud the card plays: 04h the digital sound (the "voice"), 26h the FM
 * music, 22h the master volume over both; each holds the left volume in its high four bits and the
 * right in its low four. What a volume takes off the sound is DOSBox 0.74's rule, the emulator GOG
 * sells both games in (set up as a Sound Blaster 16), so that a sound is as loud here as there: the
 * four bits are the top four of a volume of five with the fifth set (the nibble 7 is 15 of 31), each
 * step under 31 takes 1.3 dB off the voice or the FM, and the master volume is linear (n/31).
 * AIL's digital driver (SBPDIG) writes 04h for every sound it starts, from the sound volume the game
 * gives it (0-127; both nibbles (127 x volume) >> 10): 77h at both games' own 63, 20.8 dB under a
 * full sample; FFh, nothing off, at 127. No write to 22h or 26h was seen from either game (its
 * start, a load, sounds and music traced); they act all the same. A mixer reset (register 00h)
 * puts the three back to full; the registers read back as written, as before. The table's numbers
 * are the ones DOSBox 0.74-3 played, to the sample (tests/sb_mixer.c). */
static uint8_t g_mix_i, g_mix[256];
static uint8_t g_voice = 0xFF, g_fm = 0xFF, g_master = 0xFF;   /* registers 04h, 26h and 22h as they act */

/* A voice or FM nibble's gain in 8192ths: 8192 x 10^(-1.3 x (30 - 2n) / 20), cut to a whole number. */
static const uint16_t g_step[16] = { 91, 123, 167, 225, 304, 410, 553, 747, 1007, 1359, 1833, 2473, 3337, 4501, 6072, 8192 };

void audio_volumes(int voice_l, int voice_r, int fm_l, int fm_r);

/* One side's gain in 8192ths: the volume's nibble by the table, under the master's nibble. */
static int gain(uint8_t volume, int right)
{
    int n = right ? volume & 0x0F : volume >> 4, m = right ? g_master & 0x0F : g_master >> 4;
    return g_step[n] * (2 * m + 1) / 31;
}

static void mixer_write(uint8_t v)
{
    g_mix[g_mix_i] = v;
    switch (g_mix_i) {
    case 0x00: memset(g_mix, 0, sizeof g_mix); g_voice = g_fm = g_master = 0xFF; break;
    case 0x04: g_voice = v; break;
    case 0x22: g_master = v; break;
    case 0x26: g_fm = v; break;
    default: return;
    }
    audio_volumes(gain(g_voice, 0), gain(g_voice, 1), gain(g_fm, 0), gain(g_fm, 1));
}

static uint8_t mixer_read(void)
{
    if (g_mix_i == 0x0A) return g_mix[0x0A] & 0x06;
    return g_mix[g_mix_i];
}

int opl_port_in_(uint16_t port, uint8_t *v)
{
    g_io_us++;
    if (port == 0x224) { *v = g_mix_i; return 1; }
    if (port == 0x225) { *v = mixer_read(); return 1; }
    switch (port) {
    case 0x388: case 0x220: case 0x222: case 0x228: *v = status(); return 1;
    case 0x389: case 0x38B: case 0x221: case 0x223: case 0x229: *v = 0xFF; return 1;
    case 0x38A: *v = 0; return 1;
    }
    return 0;
}

static int opl_port_out_(uint16_t port, uint8_t v);
int opl_port_out(uint16_t port, uint8_t v)
{
    int r = opl_port_out_(port, v);
    if (r) logio("out", port, v);
    return r;
}

static int opl_port_out_(uint16_t port, uint8_t v)
{
    g_io_us++;
    if (port == 0x224) { g_mix_i = v; return 1; }
    if (port == 0x225) { mixer_write(v); return 1; }
    switch (port) {
    case 0x388: case 0x220: case 0x228: g_index[0] = v; return 1;
    case 0x38A: case 0x222: g_index[1] = v; return 1;
    case 0x389: case 0x221: case 0x229: write_reg(0, g_index[0], v); return 1;
    case 0x38B: case 0x223: write_reg(1, g_index[1], v); return 1;
    }
    return 0;
}
