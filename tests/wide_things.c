/* Which picture a figure shows: its walking one, and through an attack the game's other one (HD-2D drew the walking one, facing down: 1 January 2027). */
#include <stdio.h>
#include "wide_things.h"

static uint32_t code_base[0x10000];
uint32_t *ds_code_base = code_base;
int recomp_mem_read8(CPU *c, uint32_t at, uint8_t *v) { (void)c; (void)at; (void)v; return 0; }
int recomp_mem_write8(CPU *c, uint32_t at, uint8_t v) { (void)c; (void)at; (void)v; return 0; }

static CPU cpu;
static uint8_t memory[1 << 20];

int main(void)
{
    enum { DS = 0x1000, ID = 7, PICTURE = 2464 };
    int wrong = 0;
    cpu.mem = memory;
    for (int ravager = 0; ravager < 2; ravager++) {
        Things g = {&cpu, DS, ravager};
        unsigned at = DS*16 + thing_at(g, ID), number = at + (ravager ? 0x19 : 0x18);
        memory[number] = PICTURE & 0xFF; memory[number+1] = PICTURE >> 8;
        static const struct { uint8_t how; int attacks; } what[] = {{0x18, 0}, {0x10, 0}, {0x39, 0}, {0x1D, 1}, {0x1C, 1}};
        for (unsigned i = 0; i < sizeof what/sizeof *what; i++) {
            memory[at] = what[i].how;
            unsigned want = !what[i].attacks ? PICTURE : ravager ? PICTURE | COMBAT_PICTURE : PICTURE + 1;
            if (thing_shown(g, ID) != want || thing_picture(g, ID) != PICTURE) { printf("game %d, %02Xh: picture %u, not %u\n", ravager + 1, what[i].how, thing_shown(g, ID), want); wrong++; }
        }
    }
    printf("the picture a figure shows: %s\n", wrong ? "WRONG" : "right");
    return wrong != 0;
}
