/* INT 21h's file calls and console input (runtime/dos.c) against what DOS does, in a folder of the test's own: both
 * games and the character transfer utility go through the same service.
 *   AH=5Bh (create new file): an existing file is left alone, CF set, AX=50h (file exists).
 *   AH=56h (rename): onto an existing name fails with AX=5 (access denied) and loses nothing.
 *   AH=3Dh (open): a folder's name fails with AX=5 (access denied), on Linux as on Windows.
 *   AH=3Eh (close): a handle that is not open fails with AX=6 (invalid handle).
 *   AH=42h (seek): a method above 2 fails with AX=1 (invalid function) and moves nothing.
 *   AH=06h, DL=FFh (direct console input): a waiting key comes back in AL with ZF clear.
 *   A path's "..": taken out of the path as DOS does, and above a drive's root "path not found" (AX=3), for every
 *   call that takes a name: the host's folder above the game's is never reached.
 *   AH=4Eh (find first): the folder searched is the one an open of the same path reads, with a drive and no
 *   backslash (D:*.* is the CD) and with slashes of either kind. */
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
static char top[] = "/tmp/dos_files.XXXXXX";          /* the test's own folder */
static char dir[64];                                  /* the game's folder in it (C:), so the host has a folder above the drive's root */
extern const char *g_cd_dir, *g_disc_dir;             /* dos.c: the folder D: shows, and the CD's when it is another drive (g_disc_drive, 0 = A:) */
extern int g_disc_drive;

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

static int open_file(const char *name)                 /* AH=3Dh, to read: 1 if it set carry (AX: the handle, or the error) */
{
    name_at(0x2000, 0x100, name);
    return dos(0x3D, 0);
}
static int find_first(const char *spec, uint8_t attr)  /* AH=4Eh: 1 if it set carry (AX: the error) */
{
    name_at(0x2000, 0x100, spec); cpu.cx = attr;
    return dos(0x4E, 0);
}
static const char *found(void) { return (const char *)cpu.mem + 0x10000 + 0x80 + 0x1E; }   /* the name in the DTA (PSP:0080h) */
static void put_in(const char *folder, const char *name, const char *text)   /* a file in another of the test's folders */
{
    char path[256]; snprintf(path, sizeof path, "%s/%s", folder, name);
    FILE *f = fopen(path, "wb"); assert(f); fputs(text, f); fclose(f);
}

static int seek(uint16_t h, uint8_t method, uint16_t to)   /* AH=42h: 1 if it set carry */
{
    cpu.ah = 0x42; cpu.al = method; cpu.bx = h; cpu.cx = 0; cpu.dx = to;
    dos_service(&cpu);
    return (cpu.flags & FLAG_CF) != 0;
}

int main(void)
{
    assert(mkdtemp(top));
    snprintf(dir, sizeof dir, "%s/GAME", top); assert(!mkdir(dir, 0755)); g_game_dir = dir;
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

    /* ".." in a path. DOS takes it out of the path's text before it looks at the disk (the folder named before it
     * goes with it, there or not), so one that stays on the drive names what is left ... */
    static const char *const inside[] = { "C:\\SAVES\\..\\three.txt", "C:/SAVES/./..\\SAVES/../THREE.TXT", "C:\\NOSUCH\\..\\THREE.TXT",
                                          "saves\\..\\three.txt", "C:\\DSUN\\..\\THREE.TXT" };
    static char ds1[64], cd[64];                            /* (the transfer utility's C:\DSUN, a folder elsewhere on the host; and D:) */
    snprintf(ds1, sizeof ds1, "%s/DS1", top); assert(!mkdir(ds1, 0755)); dos_mount("DSUN", ds1);
    snprintf(cd, sizeof cd, "%s/CD", top); assert(!mkdir(cd, 0755)); g_cd_dir = cd;
    for (unsigned i = 0; i < sizeof inside / sizeof *inside; i++) {
        assert(!open_file(inside[i]) && cpu.ax >= 5);
        cpu.bx = cpu.ax; assert(!dos(0x3E, 0));
    }
    /* ... and above a drive's root there is nothing: "path not found", whatever the host has there (the folder the
     * game's is in, and the rest of the player's disk), for a file opened, asked about, made, deleted, renamed
     * or searched for */
    static const char *const above[] = { "C:\\..\\BESIDE.TXT", "C:../BESIDE.TXT", "..\\BESIDE.TXT", "C:\\SAVES\\..\\..\\BESIDE.TXT",
                                         "C:/SAVES/..\\../BESIDE.TXT", "C:\\.\\..\\BESIDE.TXT", "D:\\..\\BESIDE.TXT", "C:\\DSUN\\..\\..\\BESIDE.TXT" };
    put_file("../BESIDE.TXT", "not the game's");
    for (unsigned i = 0; i < sizeof above / sizeof *above; i++) {
        assert(open_file(above[i]) && cpu.ax == 3);         /* AH=3Dh */
        assert(dos(0x43, 0) && cpu.ax == 3);                /* AH=43h, its attributes */
        assert(dos(0x3C, 0) && cpu.ax == 3);                /* AH=3Ch would empty it */
        assert(dos(0x5B, 0) && cpu.ax == 3);
        assert(dos(0x41, 0) && cpu.ax == 3);                /* AH=41h would delete it */
        name_at(0x2000, 0x200, "C:\\MINE.TXT");
        assert(dos(0x56, 0) && cpu.ax == 3);                /* AH=56h would take it into the game's folder ... */
        assert(!get_file("MINE.TXT") && !strcmp(get_file("../BESIDE.TXT"), "not the game's"));
        name_at(0x2000, 0x200, above[i]);                   /* ... or put a file of the game's over it */
        name_at(0x2000, 0x100, "C:\\THREE.TXT");
        assert(dos(0x56, 0) && cpu.ax == 3);
        assert(!strcmp(get_file("THREE.TXT"), "one") && !strcmp(get_file("../BESIDE.TXT"), "not the game's"));
    }
    name_at(0x2000, 0x100, "C:\\..\\MADE.TXT");               /* (nor is a new file made there) */
    assert(dos(0x3C, 0) && cpu.ax == 3 && !get_file("../MADE.TXT"));
    assert(find_first("C:\\..\\*.*", 0x10) && cpu.ax == 3);  /* AH=4Eh would list it */
    assert(find_first("C:\\SAVES\\..\\..\\*.TXT", 0) && cpu.ax == 3);

    /* AH=4Eh searches the folder an open of the same path would read: the drive's, also when no backslash follows
     * the drive (D:*.* is the CD's root, as D:FILE is a file there), and behind slashes of either kind */
    static char disc[64];
    snprintf(disc, sizeof disc, "%s/DISC", top); assert(!mkdir(disc, 0755));
    put_file("GAME.GFF", "the game's"); put_file("SAVES/ONE.SAV", "a save");
    put_in(cd, "CDONLY.GFF", "the CD's"); put_in(ds1, "PARTY.GFF", "the first game's"); put_in(disc, "DISC.GFF", "the disc's");
    static const struct { const char *spec, *name; } finds[] = {
        { "D:*.GFF", "CDONLY.GFF" }, { "d:cdonly.gff", "CDONLY.GFF" }, { "D:\\*.GFF", "CDONLY.GFF" }, { "D:/*.GFF", "CDONLY.GFF" },
        { "C:*.GFF", "GAME.GFF" }, { "*.GFF", "GAME.GFF" }, { "C:\\*.GFF", "GAME.GFF" },
        { "C:/SAVES/*.SAV", "ONE.SAV" }, { "C:\\SAVES/*.SAV", "ONE.SAV" }, { "SAVES/*.*", "ONE.SAV" }, { "C:SAVES\\ONE.*", "ONE.SAV" },
        { "C:\\DSUN\\*.GFF", "PARTY.GFF" }, { "C:DSUN/*.GFF", "PARTY.GFF" },
    };
    for (unsigned i = 0; i < sizeof finds / sizeof *finds; i++)
        assert(!find_first(finds[i].spec, 0) && !strcmp(found(), finds[i].name));
    assert(find_first("D:GAME.GFF", 0) && cpu.ax == 18);    /* (the game's folder is not the CD: "no more files") */
    assert(find_first("C:CDONLY.GFF", 0) && cpu.ax == 18);
    assert(!open_file("D:CDONLY.GFF"));                     /* (as an open has it) */
    cpu.bx = cpu.ax; assert(!dos(0x3E, 0));
    assert(open_file("D:GAME.GFF") && cpu.ax == 2);
    g_disc_dir = disc; g_disc_drive = 5;                    /* the CD as F: beside the mod's D: (Wake of the Ravager with the mod) */
    assert(!find_first("F:*.GFF", 0) && !strcmp(found(), "DISC.GFF"));
    assert(!find_first("F:\\*.*", 0) && !strcmp(found(), "DISC.GFF"));
    assert(!find_first("D:*.GFF", 0) && !strcmp(found(), "CDONLY.GFF"));
    g_disc_dir = NULL;

    char cmd[300]; snprintf(cmd, sizeof cmd, "rm -rf '%s'", top);
    if (system(cmd)) return 1;
    puts("DOS file tests passed");
    return 0;
}
