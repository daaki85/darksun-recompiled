/* A window doesn't open with an item grabbed (event_taken, mouse_told, runtime/wide.c): the release of the click that
 * opened it is kept from the slot under it; every other release is the game's, in both games. */
#define main ravager_wide_main
#include "ravager_wide.c"
#undef main
#include "../runtime/wide.c"
int recomp_mem_write8(CPU *c, uint32_t addr, uint8_t val) { (void)c; (void)addr; (void)val; return 0; }

enum { DATA = 0x5000, STACK = 0x6000, EVENT = 0x7000, DOWN = 2, UP = 4, RIGHT_UP = 0x10 };
static void windows(int n) { mem_write16(&cpu, DATA, ravager ? 0xA103 : 0xA12D, n); }

/* An event taken off the queue: KIND 2 the mouse's. */
static void taken(int kind, int what)
{
    cpu.sp = 0x100; cpu.ax = kind;
    mem_write16(&cpu, STACK, 0x100, 0x20); mem_write16(&cpu, STACK, 0x102, EVENT);
    mem_write16(&cpu, EVENT, 0x2C, what);
    event_taken(&cpu);
    assert(cpu.ax == kind && mem_read16(&cpu, EVENT, 0x2C) == what);
}

/* What a part of a window is told when the game says WHAT. */
static int told(int what)
{
    cpu.sp = 0x100;
    mem_write16(&cpu, STACK, 0x110, what);
    mouse_told(&cpu);
    return mem_read16(&cpu, STACK, 0x110);
}

int main(void)
{
    memory = calloc(1, 0x110000); cpu.mem = memory; g_cpu = &cpu;
    cpu.ss = STACK; ds = DATA;
    for (ravager = 0; ravager < 2; ravager++) {
        press_windows = -1; release_kept = 0;
        /* a click in an open window, and on the map with nothing opening */
        windows(1); taken(2, DOWN); taken(2, UP); assert(told(0x20) == 0x20);
        /* the click that opens a window: its release takes nothing, whatever else the window is told of it */
        taken(2, DOWN); windows(2); taken(2, 1); assert(told(8) == 8);
        taken(2, UP); assert(told(0x20) == 0 && told(8) == 8 && told(0x80) == 0x80);
        /* the next click, in that window, takes the item */
        taken(2, DOWN); assert(told(0x40) == 0x40); taken(2, UP); assert(told(0x20) == 0x20);
        /* one that closes it again */
        taken(2, DOWN); windows(1); taken(2, UP); assert(told(0x20) == 0x20);
        /* a release alone (its press went elsewhere) is the game's, with a window more or not */
        windows(3); taken(2, UP); assert(told(0x20) == 0x20);
        /* a key between the two, and an empty queue, change nothing */
        windows(1); taken(2, DOWN); windows(2); taken(1, UP); taken(0, DOWN); taken(2, UP); assert(told(0x20) == 0);
        taken(2, RIGHT_UP); assert(told(0x80) == 0x80);
    }
    puts("window release: ok");
    return 0;
}
