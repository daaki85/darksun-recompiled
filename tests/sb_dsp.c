/* sb.c: the Sound Blaster's DSP takes a command at port 22Ch and then that command's data bytes,
 * as many as the command has; a data byte is never a command. E0h (identification: one data byte,
 * answered with its complement; detection code sends AAh and wants 55h) answered at once and then
 * ran its data byte as the next command, and so did 24h, 38h and E2h with theirs. E3h's copyright text, 45
 * bytes, comes back whole and in order. Both games' speech
 * and effects go through this DSP. */
#include "../runtime/runtime.h"
#include <assert.h>
#include <string.h>

int sb_port_in(uint16_t port, uint8_t *v);
int sb_port_out(uint16_t port, uint8_t v);
int16_t sb_sample(unsigned out_rate);

/* what sb.c needs of the rest of the program */
static int device_runs;                              /* the sound device's thread takes its samples while a play is being started */
void sound_place_start(void) { if (device_runs) for (int i = 0; i < 64; i++) sb_sample(40000); }   /* (sound_place.c has a test of its own) */
static CPU cpu;
CPU *g_cpu = &cpu;
static uint32_t code_base[DS_CODE_N];
uint32_t *ds_code_base = code_base;
static int irqs;                                    /* interrupts the DSP asked for (IRQ 5) */
static int next_block;                              /* the handler starts another block of four at once */
static void play_four(void);
void irq_raise(int irq) { assert(irq == 5); irqs++; if (next_block) { next_block = 0; play_four(); } }
void trace(const char *fmt, ...) { (void)fmt; }

static void dsp(uint8_t v) { assert(sb_port_out(0x22C, v)); }
static int waiting(void) { uint8_t v; assert(sb_port_in(0x22E, &v)); return v >> 7; }   /* a byte to read at 22Ah? */
static uint8_t answer(void) { uint8_t v; assert(waiting() && sb_port_in(0x22A, &v)); return v; }
static void reset(void)
{
    sb_port_out(0x226, 1); sb_port_out(0x226, 0);
    assert(answer() == 0xAA && !waiting());
    irqs = 0;
}

/* A Sound Blaster Pro's commands (DSP 3.xx, the version this one answers) and the data bytes each
 * takes, from Creative's hardware programming guide; E0h, E2h, E4h, E8h and F2h are not in the
 * guide but in every card. (34h to 37h are left out: they turn the port into a MIDI port.) */
static const struct { uint8_t cmd, data; } cmds[] = {
    { 0x10, 1 }, { 0x14, 2 }, { 0x16, 2 }, { 0x17, 2 }, { 0x1C, 0 }, { 0x1F, 0 }, { 0x20, 0 }, { 0x24, 2 }, { 0x2C, 0 },
    { 0x30, 0 }, { 0x31, 0 }, { 0x38, 1 }, { 0x40, 1 }, { 0x48, 2 }, { 0x74, 2 }, { 0x75, 2 }, { 0x76, 2 }, { 0x77, 2 },
    { 0x7D, 0 }, { 0x7F, 0 }, { 0x80, 2 }, { 0x90, 0 }, { 0x91, 0 }, { 0x98, 0 }, { 0x99, 0 }, { 0xA0, 0 }, { 0xA8, 0 },
    { 0xD0, 0 }, { 0xD1, 0 }, { 0xD3, 0 }, { 0xD4, 0 }, { 0xD8, 0 }, { 0xDA, 0 }, { 0xE0, 1 }, { 0xE1, 0 }, { 0xE2, 1 },
    { 0xE4, 1 }, { 0xE8, 0 }, { 0xF2, 0 } };

/* A DMA stream goes out along a straight line from each sample to the next, as DOSBox's mixer
 * plays it: a sample's level is reached as the next one is taken. Held at each sample's level
 * instead, a hissing sound came out up to 2.7 dB louder than in DOSBox with the same loudest
 * sample (Shattered Lands' sounds 53 and 96, recorded on both). 10,000 Hz played at 40,000 is
 * four frames to a sample; the block's last byte ends the play, and the output is silence. */
static int dma_line(void)
{
    static const uint8_t pcm[] = { 228, 28, 128, 228 };              /* +100, -100, 0 and +100, 256 times each */
    static const int want[] = { 0, 0, 0, 0,                          /* silence until the first sample is taken, */
                                6400, 12800, 19200, 25600,           /* up to it, */
                                12800, 0, -12800, -25600,            /* down to the second, */
                                -19200, -12800, -6400, 0,            /* up to the third as the last is taken: the end, */
                                0, 0 };                              /* and silence */
    static uint8_t memory[0x100000];
    cpu.mem = memory;
    reset();
    memcpy(cpu.mem + 0x21000, pcm, sizeof pcm);
    sb_port_out(0x0A, 5);                                            /* DMA channel 1 masked, */
    sb_port_out(0x0C, 0); sb_port_out(0x0B, 0x49);                   /* a single cycle from memory, */
    sb_port_out(0x02, 0x00); sb_port_out(0x02, 0x10); sb_port_out(0x83, 0x02);      /* at 2000:1000, */
    sb_port_out(0x03, sizeof pcm - 1); sb_port_out(0x03, 0);         /* its four bytes, */
    sb_port_out(0x0A, 1);                                            /* and let go */
    dsp(0xD1);                                                       /* the speaker on */
    dsp(0x40); dsp(156);                                             /* 1,000,000 / (256 - 156) = 10,000 Hz */
    dsp(0x14); dsp(sizeof pcm - 1); dsp(0);                          /* play the four bytes once */
    for (unsigned i = 0; i < sizeof want / sizeof *want; i++) {
        int got = sb_sample(40000);
        if (got != want[i]) {
            fprintf(stderr, "a DMA stream, frame %u: the output is %d, a straight line between its samples gives %d\n", i + 1, got, want[i]);
            return 1;
        }
    }
    if (irqs != 1) { fprintf(stderr, "a DMA block of four bytes asked for %d interrupts at its end, not 1\n", irqs); return 1; }
    return 0;
}

/* The game's interrupt handler starts the next block as soon as one ends, and on another thread than
 * the one that plays: the end of the first block (its playing flag cleared after the interrupt was
 * asked for) stopped the second, which never played or asked for its own interrupt. */
static void play_four(void)
{
    sb_port_out(0x0A, 5); sb_port_out(0x0C, 0); sb_port_out(0x0B, 0x49);
    sb_port_out(0x02, 0x00); sb_port_out(0x02, 0x10); sb_port_out(0x83, 0x02);
    sb_port_out(0x03, 3); sb_port_out(0x03, 0);
    sb_port_out(0x0A, 1);
    dsp(0x14); dsp(3); dsp(0);
}

static int block_after_block(void)
{
    reset();
    dsp(0xD1);
    dsp(0x40); dsp(156);
    next_block = 1;
    play_four();
    for (int i = 0; i < 64; i++) sb_sample(40000);
    if (irqs != 2) { fprintf(stderr, "a DMA block started by the interrupt of the one before: %d interrupts, not 2\n", irqs); return 1; }
    return 0;
}

/* The sound device plays on another thread, also while the game's is still starting a block. It took the bytes before
 * their count was set, so the block ended without its interrupt: Wake of the Ravager plays four bytes to look for the
 * card, and ended with "DSP Detect Fail" (exit code 26) on a busy machine (2027-01-02). */
static int device_during_start(void)
{
    reset();
    dsp(0xD1);
    dsp(0x40); dsp(156);
    device_runs = 1;
    play_four();
    device_runs = 0;
    for (int i = 0; i < 64; i++) sb_sample(40000);
    if (irqs != 1) { fprintf(stderr, "a DMA block that the device met as it was being started: %d interrupts, not 1\n", irqs); return 1; }
    return 0;
}

int main(void)
{
    /* the version: 3.02, a Sound Blaster Pro 2 */
    reset();
    dsp(0xE1);
    assert(answer() == 3 && answer() == 2 && !waiting());

    /* the copyright text (E3h): all of it in order and one zero, read after the command (its 45 bytes went through
     * an 8-byte ring: the first read gave "9", and a zero came after "992.") */
    dsp(0xE3);
    char text[80] = {0}; int n = 0;
    while (waiting() && n < 79) text[n++] = (char)answer();
    if (n != 45 || strcmp(text, "COPYRIGHT (C) CREATIVE TECHNOLOGY LTD, 1992.")) {
        fprintf(stderr, "DSP copyright: E3h answered %d bytes, \"%s\"\n", n, text); return 1;
    }
    dsp(0xE1);                                       /* (and nothing of it left for the next command's answer) */
    assert(answer() == 3 && answer() == 2 && !waiting());

    /* identification: the complement of the byte after the command, and one answer only */
    dsp(0xE0); dsp(0xAA);
    uint8_t id = answer();
    if (id != 0x55) { fprintf(stderr, "DSP identification: E0h AAh answered %02Xh, a Sound Blaster answers 55h\n", id); return 1; }
    assert(!waiting());
    dsp(0xE0); dsp(0x55);
    assert(answer() == 0xAA && !waiting());

    /* F2h as a command asks for an interrupt. As a data byte it asks for nothing, and after a
     * command's last data byte it is a command again: so each command takes its own bytes, no
     * more and no fewer. */
    for (unsigned i = 0; i < sizeof cmds / sizeof *cmds; i++) {
        int own = cmds[i].cmd == 0xF2;
        reset();
        dsp(cmds[i].cmd);
        for (int k = 0; k < cmds[i].data; k++) dsp(0xF2);
        if (irqs != own) { fprintf(stderr, "DSP command %02Xh: a data byte of its %d was run as a command\n", cmds[i].cmd, cmds[i].data); return 1; }
        dsp(0xF2);
        if (irqs != own + 1) { fprintf(stderr, "DSP command %02Xh took more than its %d data bytes\n", cmds[i].cmd, cmds[i].data); return 1; }
    }
    if (dma_line()) return 1;
    if (block_after_block()) return 1;
    if (device_during_start()) return 1;
    puts("Sound Blaster DSP tests passed");
    return 0;
}
