/* INT 21h's file calls and console input (runtime/dos.c) against what DOS does, in a folder of the test's own: both
 * games and the character transfer utility go through the same service.
 *   AH=5Bh (create new file): an existing file is left alone, CF set, AX=50h (file exists).
 *   AH=56h (rename): onto an existing name fails with AX=5 (access denied) and loses nothing.
 *   AH=3Dh (open): a folder's name fails with AX=5 (access denied), on Linux as on Windows.
 *   AH=3Eh (close): a handle that is not open fails with AX=6 (invalid handle).
 *   AH=42h (seek): a method above 2 fails with AX=1 (invalid function) and moves nothing.
 *   AH=06h, DL=FFh (direct console input): a waiting key comes back in AL with ZF clear. */
#include "../runtime/wide.h"
#include <assert.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* what dos.c needs of the rest of the program */
static const GameDesc game = { .psp = 0x1000 };
const GameDesc *g_game = &game;
const char *g_game_dir;
int g_hma_owner;
static uint32_t code_base[DS_CODE_N];
uint32_t *ds_code_base = code_base;
int recomp_mem_write8(CPU *cpu, uint32_t addr, uint8_t val) { (void)cpu; (void)addr; (void)val; return 0; }
int recomp_mem_read8(CPU *cpu, uint32_t addr, uint8_t *out) { (void)cpu; (void)addr; (void)out; return 0; }
uint64_t host_us(void) { return 0; }
void host_sleep_us(unsigned us) { (void)us; }
static uint16_t key_waiting;                         /* the BIOS keyboard buffer: one key, or none (0) */
int host_key_pop(uint16_t *word, int peek) { if (!key_waiting) return 0; *word = key_waiting; if (!peek) key_waiting = 0; return 1; }
void irq_poll(CPU *cpu) { (void)cpu; }
int vga_text_mode(void) { return 0; }
void bios_teletype(CPU *cpu, uint8_t ch) { (void)cpu; (void)ch; }
void wide_abort(const char *service) { (void)service; abort(); }
void fatal(const char *fmt, ...) { (void)fmt; abort(); }
void trace(const char *fmt, ...) { (void)fmt; }
void dispatch_backtrace(void) {}
void recomp_trace_last(int n) { (void)n; }
void host_tsr_done(void) {}
void host_exit(int code) { exit(code); }
int mpu_available(void) { return 0; }
int gus_available(void) { return 0; }

static CPU cpu;
static char dir[] = "/tmp/dos_files.XXXXXX";

static void put_file(const char *name, const char *text)
{
    char path[256]; snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "wb"); assert(f); fputs(text, f); fclose(f);
}
static const char *get_file(const char *name)         /* its text, or NULL if it is not there */
{
    static char text[64]; char path[256]; snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "rb"); if (!f) return NULL;
    size_t n = fread(text, 1, sizeof text - 1, f); text[n] = 0; fclose(f);
    return text;
}
static void name_at(uint16_t seg, uint16_t off, const char *name) { strcpy((char *)cpu.mem + seg * 16 + off, name); }
static int dos(uint8_t ah, uint8_t al)                /* the call: 1 if it set carry */
{
    cpu.ah = ah; cpu.al = al; cpu.ds = cpu.es = 0x2000; cpu.dx = 0x100; cpu.di = 0x200;
    dos_service(&cpu);
    return (cpu.flags & FLAG_CF) != 0;
}

static int seek(uint16_t h, uint8_t method, uint16_t to)   /* AH=42h: 1 if it set carry */
{
    cpu.ah = 0x42; cpu.al = method; cpu.bx = h; cpu.cx = 0; cpu.dx = to;
    dos_service(&cpu);
    return (cpu.flags & FLAG_CF) != 0;
}

int main(void)
{
    assert(mkdtemp(dir)); g_game_dir = dir;
    cpu.mem = calloc(1, MEM_SIZE); assert(cpu.mem);
    for (unsigned i = 0; i < DS_CODE_N; i++) code_base[i] = (DS_CODE_LO + i) << 4;
    dos_init(&cpu);

    /* AH=5Bh: a new file is made ... */
    name_at(0x2000, 0x100, "C:\\NEW.DAT");
    assert(!dos(0x5B, 0) && cpu.ax >= 5);
    cpu.bx = cpu.ax; assert(!dos(0x3E, 0));
    assert(get_file("NEW.DAT"));
    /* ... and an existing one is not emptied: "file exists" */
    put_file("KEEP.SAV", "a saved game");
    name_at(0x2000, 0x100, "C:\\keep.sav");
    assert(dos(0x5B, 0) && cpu.ax == 0x50);
    assert(!strcmp(get_file("KEEP.SAV"), "a saved game"));
    /* AH=3Ch still empties it */
    assert(!dos(0x3C, 0));
    cpu.bx = cpu.ax; assert(!dos(0x3E, 0));
    assert(!strcmp(get_file("KEEP.SAV"), ""));

    /* AH=56h: a rename to a free name ... */
    put_file("ONE.TXT", "one"); put_file("TWO.TXT", "two");
    name_at(0x2000, 0x100, "C:\\ONE.TXT"); name_at(0x2000, 0x200, "C:\\THREE.TXT");
    assert(!dos(0x56, 0));
    assert(!get_file("ONE.TXT") && !strcmp(get_file("THREE.TXT"), "one"));
    /* ... and onto an existing file (in any case): access denied, both kept */
    name_at(0x2000, 0x100, "C:\\THREE.TXT"); name_at(0x2000, 0x200, "C:\\two.txt");
    assert(dos(0x56, 0) && cpu.ax == 5);
    assert(!strcmp(get_file("THREE.TXT"), "one") && !strcmp(get_file("TWO.TXT"), "two"));

    /* AH=3Dh: a folder is not a file to open (Linux's open() takes one for reading): access denied */
    char sub[256]; snprintf(sub, sizeof sub, "%s/SAVES", dir); assert(!mkdir(sub, 0755));
    name_at(0x2000, 0x100, "C:\\saves");
    assert(dos(0x3D, 0) && cpu.ax == 5);
    name_at(0x2000, 0x100, "C:\\three.txt");               /* (a file opens as before) */
    assert(!dos(0x3D, 0) && cpu.ax >= 5);
    cpu.bx = cpu.ax; assert(!dos(0x3E, 0));

    /* AH=3Eh: a handle that is not open (closed twice, never given) is an error: invalid handle */
    name_at(0x2000, 0x100, "C:\\three.txt");
    assert(!dos(0x3D, 0));
    uint16_t h = cpu.ax;
    cpu.bx = h; assert(!dos(0x3E, 0));
    cpu.bx = h; assert(dos(0x3E, 0) && cpu.ax == 6);
    cpu.bx = 0x1234; assert(dos(0x3E, 0) && cpu.ax == 6);

    /* AH=42h: AL is 0, 1 or 2 (from the start, from here, from the end); any other is "invalid function",
     * and the place in the file stays */
    name_at(0x2000, 0x100, "C:\\three.txt");
    assert(!dos(0x3D, 0));
    h = cpu.ax;
    assert(!seek(h, 0, 1) && cpu.ax == 1 && cpu.dx == 0);
    assert(seek(h, 3, 0) && cpu.ax == 1);
    assert(!seek(h, 1, 0) && cpu.ax == 1 && cpu.dx == 0);                /* still at byte 1 */
    assert(!seek(h, 2, 0) && cpu.ax == 3 && cpu.dx == 0);                /* ("one": 3 bytes) */
    cpu.bx = h; assert(!dos(0x3E, 0));

    /* AH=06h with DL=FFh reads the keyboard without waiting: no key, ZF set and AL=0; a key, ZF clear and AL the key, taken */
    cpu.dl = 0xFF; cpu.flags &= ~FLAG_ZF; cpu.ah = 0x06; dos_service(&cpu);
    assert((cpu.flags & FLAG_ZF) && cpu.al == 0);
    key_waiting = 0x1C0D;                                   /* Enter */
    cpu.dl = 0xFF; cpu.ah = 0x06; dos_service(&cpu);
    assert(!(cpu.flags & FLAG_ZF) && cpu.al == 0x0D && !key_waiting);

    char cmd[300]; snprintf(cmd, sizeof cmd, "rm -rf '%s'", dir);
    if (system(cmd)) return 1;
    puts("DOS file tests passed");
    return 0;
}
