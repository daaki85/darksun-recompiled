/* sb.c: the Sound Blaster's DSP takes a command at port 22Ch and then that command's data bytes,
 * as many as the command has; a data byte is never a command. E0h (identification: one data byte,
 * answered with its complement; detection code sends AAh and wants 55h) answered at once and then
 * ran its data byte as the next command, and so did 24h, 38h and E2h with theirs. Both games' speech
 * and effects go through this DSP. */
#include "../runtime/runtime.h"
#include <assert.h>

int sb_port_in(uint16_t port, uint8_t *v);
int sb_port_out(uint16_t port, uint8_t v);

/* what sb.c needs of the rest of the program */
static CPU cpu;
CPU *g_cpu = &cpu;
static uint32_t code_base[DS_CODE_N];
uint32_t *ds_code_base = code_base;
static int irqs;                                    /* interrupts the DSP asked for (IRQ 5) */
void irq_raise(int irq) { assert(irq == 5); irqs++; }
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

int main(void)
{
    /* the version: 3.02, a Sound Blaster Pro 2 */
    reset();
    dsp(0xE1);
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
    puts("Sound Blaster DSP tests passed");
    return 0;
}
