/* Which picture a figure shows: its walking one, and through an attack the game's other one (HD-2D drew the walking one, facing down: 1 January 2027).
 * And where: a raised thing stands as high as the game put it, not twice as high (HD-2D's banners came apart: 2 January 2027). */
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
        /* the top of a banner as Shattered Lands' area 11 has it: its foot at 868,1478, raised 32, drawn from 852,1399 */
        uint8_t *thing = memory + at;
        unsigned size = ravager ? 0x13 : 0x12;
        thing[3] = 852 & 0xFF; thing[4] = 852 >> 8; thing[5] = 1399 & 0xFF; thing[6] = 1399 >> 8; thing[7] = 16; thing[8] = 47; thing[9] = 0;
        thing[ravager ? 0x0E : 0x0D] = 32; thing[size] = 34; thing[size+1] = 48;
        ThingPlace there = thing_listed(g, ID, 868, 1478, 32, 0x0D), moved = thing_listed(g, ID, 968, 1578, 32, 0x2D);
        if (there.x != 852 || there.y != 1399 || there.w != 34 || there.h != 48) { printf("game %d: raised thing at %d,%d\n", ravager + 1, there.x, there.y); wrong++; }
        if (moved.x != 952 || moved.y != 1499) { printf("game %d: raised thing drawn elsewhere at %d,%d\n", ravager + 1, moved.x, moved.y); wrong++; }
    }
    printf("the picture a figure shows, and where: %s\n", wrong ? "WRONG" : "right");
    return wrong != 0;
}
