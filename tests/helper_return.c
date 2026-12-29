/* helper_return.c [inside.txt]...: a handler of the mod's helper that comes back to the function its INT is in goes back
 * to that INT, even with an entry of the lists' at the address (runtime/dispatch.c, helper_site_enter).
 * Recompiled 0.3.2 took such an entry for a call and ran the rest of the function twice: picking up a two-handed
 * weapon with the main hand full closed the game. The lists given (entries/) are read whole: every address they
 * hold in a function with an INT is tried as that INT's return address. */
#include "../runtime/dispatch.c"

static int fails, entered;
#define CHECK(what) do { if (!(what)) { printf("helper_return: line %d: %s\n", __LINE__, #what); fails++; } } while (0)

static void entry(CPU *cpu) { (void)cpu; entered++; }
static void part_two(CPU *cpu) { recomp_return(cpu, 0x9000, 0x0150); }           /* the helper's code past its iret */

static DispEntry table[4096];
static unsigned ranges[4][2];
static GameDesc game = {.tsr_cs = 0xB010, .tsr_code = 0xB010, .tsr_end = 0xC0000, .dispatch = table, .ranges = ranges};
static CPU guest;
const GameDesc *g_game = &game;
CPU *g_cpu = &guest;

/* the rest of the program */
int g_in_int, g_irq_held, wide_drawing;
static uint32_t bases[DS_CODE_N];                     /* (every segment where it says it is) */
uint32_t *ds_code_base = bases;
unsigned code_key(unsigned seg, unsigned off) { return seg * 16 + off; }
void trace(const char *fmt, ...) { (void)fmt; }
void fatal(const char *fmt, ...) { printf("helper_return: %s\n", fmt); exit(1); }
void bios_service(CPU *cpu, int vec) { (void)cpu; (void)vec; }
void xms_service(CPU *cpu) { (void)cpu; }
void run_guest_interrupt(CPU *cpu, int vec) { (void)cpu; (void)vec; }
void irq_if_on(CPU *cpu) { (void)cpu; }
void recomp_tick_timed(CPU *cpu) { (void)cpu; }
void wide_interrupt(CPU *cpu, int vec) { (void)cpu; (void)vec; }
void wide_abort(const char *service) { fatal(service); }
int recomp_mem_read8(CPU *cpu, uint32_t addr, uint8_t *out) { (void)cpu; (void)addr; (void)out; return 0; }
int recomp_mem_write8(CPU *cpu, uint32_t addr, uint8_t val) { (void)cpu; (void)addr; (void)val; return 0; }
int ail_driver_call(CPU *cpu, unsigned seg, unsigned off) { (void)cpu; (void)seg; (void)off; return 0; }
int gus_call(CPU *cpu, unsigned seg, unsigned off) { (void)cpu; (void)seg; (void)off; return 0; }

static void at(uint16_t cs, uint16_t ip) { guest.cs = cs; guest.ip = ip; }
/* an INT at SITE whose handler goes to TO by a far return, the stack UP bytes over where it stood before the INT:
 * 1 if that is taken for the INT's return, with TO in CS:IP */
static int back_at(unsigned site, unsigned to, int up)
{
    entered = 0;
    at((uint16_t)(site >> 4), site & 15);
    guest.sp = 0xFD58 - 6;
    helper_site_enter(&guest);
    at(0xB010, 0);
    guest.sp = (uint16_t)(0xFD58 + up);
    recomp_return(&guest, to >> 4, to & 15);
    helper_site_leave(&guest);
    return !entered && guest.cs == to >> 4 && guest.ip == (to & 15);
}

static int back(unsigned site, unsigned to) { return back_at(site, to, 0); }

int main(int argc, char **argv)
{
    static uint8_t mem[0x110000];
    guest.mem = mem;
    for (unsigned i = 0; i < DS_CODE_N; i++) bases[i] = (DS_CODE_LO + i) * 16;
    ranges[0][0] = 0x90000; ranges[0][1] = 0x90200;         /* the INT's function, */
    ranges[1][0] = 0x90300; ranges[1][1] = 0x90400;         /* and another */
    game.nranges = 2;
    table[0] = (DispEntry){0x90000, entry};
    table[1] = (DispEntry){0x90102, entry};                 /* (in the middle of the first: after its INT) */
    table[2] = (DispEntry){0x90150, entry};
    table[3] = (DispEntry){0x90350, entry};
    table[4] = (DispEntry){0xB0200, part_two};
    game.ndispatch = 5;

    CHECK(back(0x90101, 0x90102));                          /* straight after the INT */
    CHECK(back(0x90101, 0x90150));                          /* elsewhere in its function */
    CHECK(!back(0x90101, 0x90350) && entered == 1);         /* the middle of another function: its entry runs */
    CHECK(!back(0x90101, 0x90000) && entered == 1);         /* a function's start: a call */
    CHECK(back_at(0x90101, 0x90102, 12));                   /* (a handler that takes the caller's arguments off) */
    /* the handler calls the INT's own function past the INT (its return address, and what it saved, on the stack):
     * the game's count of spell slots, asked again at a rest */
    CHECK(!back_at(0x90101, 0x90102, -10) && entered == 1);
    entered = 0; at(0xB010, 0);
    recomp_return(&guest, 0x9010, 2);
    CHECK(entered == 1);                                    /* no INT running: the entry runs */

    /* the handler goes on in the helper past its iret: the INT's resume block runs that, which returns the same way */
    entered = 0; at(0x9010, 1); guest.sp = 0xFD58 - 6;
    helper_site_enter(&guest);
    at(0xB000, 0x0200); guest.sp = 0xFD58;
    helper_site_leave(&guest);
    recomp_return(&guest, 0xB000, 0x0200);
    CHECK(!entered && guest.cs == 0x9000 && guest.ip == 0x0150);
    recomp_return(&guest, 0x9000, 0x0150);                  /* (that INT is over) */
    CHECK(entered == 1);

    for (int f = 1; f < argc; f++) {
        FILE *in = fopen(argv[f], "r");
        char line[512];
        int tried = 0, bad = 0;
        if (!in) { printf("helper_return: no %s\n", argv[f]); return 1; }
        while (fgets(line, sizeof line, in)) {
            unsigned lin = (unsigned)strtoul(line, NULL, 16);
            if (lin < 0x100 || !game_code(lin)) continue;
            ranges[0][0] = lin - 0x20; ranges[0][1] = lin + 0x20;
            game.nranges = 1; game.ndispatch = 1;
            table[0] = (DispEntry){lin, entry};
            tried++;
            if (!back(lin - 1, lin)) bad++;
        }
        fclose(in);
        if (bad || !tried) { printf("helper_return: %s: %d of %d addresses run as a call\n", argv[f], bad, tried); fails++; }
    }
    return fails != 0;
}
