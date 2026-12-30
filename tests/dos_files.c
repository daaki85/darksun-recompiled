/* INT 21h's file calls and console input (runtime/dos.c) against what DOS does, in a folder of the test's own: both
 * games and the character transfer utility go through the same service.
 *   AH=5Bh (create new file): an existing file is left alone, CF set, AX=50h (file exists).
 *   AH=56h (rename): onto an existing name fails with AX=5 (access denied) and loses nothing.
 *   AH=3Dh (open): a folder's name fails with AX=5 (access denied), on Linux as on Windows.
 *   AH=41h (delete): a folder's name fails with AX=5 (access denied) and the folder stays, on Linux as on Windows.
 *   AH=3Eh (close): a handle that is not open fails with AX=6 (invalid handle).
 *   AH=42h (seek): a method above 2 fails with AX=1 (invalid function) and moves nothing.
 *   AH=06h, DL=FFh (direct console input): a waiting key comes back in AL with ZF clear.
 *   A path's "..": taken out of the path as DOS does, and above a drive's root "path not found" (AX=3), for every
 *   call that takes a name: the host's folder above the game's is never reached.
 *   AH=4Eh (find first): the folder searched is the one an open of the same path reads, with a drive and no
 *   backslash (D:*.* is the CD) and with slashes of either kind.
 *   AH=4Eh, 4Fh (find first, find next): a search is its DTA's, as DOS keeps it in the DTA's first 21 bytes, so
 *   searches in DTAs of their own run side by side, and a DTA moved or copied goes on with its search; names
 *   match a template as DOS matches them.
 *   AH=4Eh, 4Fh: the time of a file found is one DOS's calendar has (1980 to 2107).
 *   AH=3Fh (read) with its buffer in video memory: the bytes go through the VGA, as a program's own writes there.
 *   AH=40h (write) from video memory: the bytes the VGA gives a program that reads there.
 *   AH=48h, 49h, 4Ah (allocate, free, resize) on a chain of memory control blocks that is no longer whole: AX=7
 *   (memory control blocks destroyed) from the calls that walk it, at once and with nothing written.
 *   AH=4Ah (resize) past what there is: AX=8, the most there is in BX, and the block grown to it, as DOS grows it.
 *   AH=41h (delete): a read-only file fails with AX=5 (access denied) and stays.
 *   AH=4Eh, 4Fh: a file found has AH=43h's attributes, read-only bit and all.
 *   AH=40h with CX=0 (cut the file here): a handle opened to read fails with AX=5 and cuts nothing.
 *   AH=3Ch, 5Bh (create) with no handle left: AX=4 (too many open files), and no file is emptied or made.
 *   A host path too long for the runtime's room: AX=3 (path not found), never a path cut short to another file's.
 *   AH=3Fh, 40h with a buffer that runs past the end of the guest's memory (FFFF:FFF0h and up): the bytes that fit,
 *   and never one of the runtime's own behind it. A search's DTA there: "no more files", with nothing written.
 *   AH=09h with no '$' in the segment: the segment once, then back to the game (it went round for ever).
 *   A name's spaces and dots at its end are no part of it (SAVE01.SAV. is SAVE01.SAV, in the saves folder too), and
 *   Windows' device names (NUL, CON.SAV, COM1), a name with a colon in it and one with a control character are no file: nothing is opened or made.
 *   Names that differ only in case (SAVE01.SAV and save01.sav, a Linux folder): every spelling opens the one in
 *   capitals, the slot the Loader restores, whatever the folder's order (#255); a lone other spelling still opens.
 *   AH=4Eh, 4Fh lists such a name once, with the size of the file an open reads (#259).
 *   A saves folder (dos_saves_dir): creates, writes, deletes and renames of the games' saves and rosters go there,
 *   a save only in the game folder is read there and copied into the saves folder when opened to be written, and a
 *   search of C:\ lists both folders' saves with the game folder's hidden copies left out. */
#include "../runtime/wide.h"
#include <assert.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <utime.h>

/* what dos.c needs of the rest of the program */
static const GameDesc game = { .psp = 0x1000 };
const GameDesc *g_game = &game;
const char *g_game_dir;
int g_hma_owner;
static uint32_t code_base[DS_CODE_N];
uint32_t *ds_code_base = code_base;
/* The VGA is behind A000h-AFFFh (vga.c): a byte stored there goes to its planes, not into the memory array, and
 * is read back from them. Here the planes are one array. */
static uint8_t video[0x10000];
int recomp_mem_write8(CPU *cpu, uint32_t addr, uint8_t val)
{
    (void)cpu;
    if (addr < 0xA0000 || addr >= 0xB0000) return 0;
    video[addr - 0xA0000] = val;
    return 1;
}
int recomp_mem_read8(CPU *cpu, uint32_t addr, uint8_t *out)
{
    (void)cpu;
    if (addr < 0xA0000 || addr >= 0xB0000) return 0;
    *out = video[addr - 0xA0000];
    return 1;
}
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
void rich_opened(const char *name, const char *path) { (void)name; (void)path; }
void wide_file_made(const char *name) { (void)name; }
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
static int find_next(void) { return dos(0x4F, 0); }    /* AH=4Fh: 1 if it set carry (AX: the error) */
static uint8_t *dta_at(uint16_t off) { return cpu.mem + 0x30000 + off; }                    /* a DTA of the test's own, at 3000h:OFF */
static void set_dta(uint16_t seg, uint16_t off) { cpu.ah = 0x1A; cpu.ds = seg; cpu.dx = off; dos_service(&cpu); }   /* AH=1Ah */
static const char *name_in(uint16_t off) { return (const char *)dta_at(off) + 0x1E; }
/* every name a search in the DTA at PSP:0080h finds, each between spaces, in LIST; how many there are */
static int find_all(const char *spec, uint8_t attr, char *list)
{
    int n = 0;
    strcpy(list, " ");
    for (int cf = find_first(spec, attr); !cf; cf = find_next()) { strcat(list, found()); strcat(list, " "); assert(++n < 20); }
    assert(cpu.ax == 18);
    return n;
}
static void put_in(const char *folder, const char *name, const char *text)   /* a file in another of the test's folders */
{
    char path[256]; snprintf(path, sizeof path, "%s/%s", folder, name);
    FILE *f = fopen(path, "wb"); assert(f); fputs(text, f); fclose(f);
}

/* Gives a file of the game's folder this time (the computer's own time, as DOS's is); 0 if the computer's clock
 * does not reach it (a time_t of 32 bits ends in 2038) or the folder's disk cannot keep it */
static int file_time(const char *name, int year, int month, int day, int hour, int minute, int second)
{
    char path[256]; snprintf(path, sizeof path, "%s/%s", dir, name);
    struct tm tm = { .tm_year = year - 1900, .tm_mon = month - 1, .tm_mday = day, .tm_hour = hour, .tm_min = minute, .tm_sec = second, .tm_isdst = -1 };
    struct utimbuf times; struct stat st;
    times.actime = times.modtime = mktime(&tm);
    if (times.modtime == (time_t)-1) return 0;
    return !utime(path, &times) && !stat(path, &st) && st.st_mtime == times.modtime;
}
static unsigned found16(int at) { return cpu.mem[0x10080 + at] | cpu.mem[0x10080 + at + 1] << 8; }   /* a word of the DTA at PSP:0080h */

static int read_file(uint16_t h, uint16_t seg, uint16_t off, uint16_t count)   /* AH=3Fh: 1 if it set carry (AX: the bytes read) */
{
    cpu.ah = 0x3F; cpu.bx = h; cpu.cx = count; cpu.ds = seg; cpu.dx = off;
    dos_service(&cpu);
    return (cpu.flags & FLAG_CF) != 0;
}

static int write_file(uint16_t h, uint16_t seg, uint16_t off, uint16_t count)  /* AH=40h: 1 if it set carry (AX: the bytes written) */
{
    cpu.ah = 0x40; cpu.bx = h; cpu.cx = count; cpu.ds = seg; cpu.dx = off;
    dos_service(&cpu);
    return (cpu.flags & FLAG_CF) != 0;
}

/* AH=48h, 49h, 4Ah: 1 if it set carry (AX: the error; an allocation's segment) */
static int mem_alloc(uint16_t paras) { cpu.ah = 0x48; cpu.bx = paras; dos_service(&cpu); return (cpu.flags & FLAG_CF) != 0; }
static int mem_free(uint16_t seg) { cpu.ah = 0x49; cpu.es = seg; dos_service(&cpu); return (cpu.flags & FLAG_CF) != 0; }
static int mem_resize(uint16_t seg, uint16_t paras) { cpu.ah = 0x4A; cpu.es = seg; cpu.bx = paras; dos_service(&cpu); return (cpu.flags & FLAG_CF) != 0; }
static void put16(uint32_t lin, uint16_t v) { cpu.mem[lin] = (uint8_t)v; cpu.mem[lin + 1] = (uint8_t)(v >> 8); }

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

    /* AH=41h deletes files. A folder is not one (Linux's remove() takes an empty folder): access denied, and it stays */
    char empty[256]; snprintf(empty, sizeof empty, "%s/EMPTY", dir); assert(!mkdir(empty, 0755));
    struct stat still;
    name_at(0x2000, 0x100, "C:\\empty");
    assert(dos(0x41, 0) && cpu.ax == 5);
    assert(!stat(empty, &still) && S_ISDIR(still.st_mode));
    put_file("GONE.TXT", "a file");                         /* (a file goes as before, and one that is not there is "file not found") */
    name_at(0x2000, 0x100, "C:\\gone.txt");
    assert(!dos(0x41, 0) && !get_file("GONE.TXT"));
    assert(dos(0x41, 0) && cpu.ax == 2);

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

    /* AH=4Eh, 4Fh: a search is its DTA's. DOS keeps what find-next goes on from in the DTA's first 21 bytes, so
     * two searches, each in a DTA of its own, do not disturb one another ... */
    enum { DTA1 = 0x300, DTA2 = 0x340, DTA3 = 0x380 };
    char list[300], second[13], third[13];
    put_file("SAVES/TWO.SAV", ""); put_file("SAVES/THREE.SAV", ""); put_file("A.GFF", ""); put_file("B.GFF", "");
    set_dta(0x3000, DTA1); assert(!find_first("C:\\SAVES\\*.SAV", 0)); sprintf(list, " %s ", name_in(DTA1));
    set_dta(0x3000, DTA2); assert(!find_first("C:\\*.GFF", 0)); strcat(list, name_in(DTA2)); strcat(list, " ");
    for (int i = 0; i < 2; i++) {
        set_dta(0x3000, DTA1); assert(!find_next()); assert(strstr(name_in(DTA1), ".SAV")); strcat(list, name_in(DTA1)); strcat(list, " ");
        set_dta(0x3000, DTA2); assert(!find_next()); assert(strstr(name_in(DTA2), ".GFF")); strcat(list, name_in(DTA2)); strcat(list, " ");
    }
    set_dta(0x3000, DTA1); assert(find_next() && cpu.ax == 18);
    set_dta(0x3000, DTA2); assert(find_next() && cpu.ax == 18);
    assert(strstr(list, " ONE.SAV ") && strstr(list, " TWO.SAV ") && strstr(list, " THREE.SAV "));
    assert(strstr(list, " A.GFF ") && strstr(list, " B.GFF ") && strstr(list, " GAME.GFF "));
    /* ... a program may move a DTA with a search under way (its bytes, then AH=1Ah) ... */
    set_dta(0x3000, DTA1); assert(!find_first("C:\\SAVES\\*.SAV", 0)); sprintf(list, " %s ", name_in(DTA1));
    memcpy(dta_at(DTA3), dta_at(DTA1), 43); memset(dta_at(DTA1), 0, 43);
    set_dta(0x3000, DTA3);
    for (int i = 0; i < 2; i++) { assert(!find_next()); strcat(list, name_in(DTA3)); strcat(list, " "); }
    assert(find_next() && cpu.ax == 18);
    assert(strstr(list, " ONE.SAV ") && strstr(list, " TWO.SAV ") && strstr(list, " THREE.SAV "));
    /* ... or copy one: each copy goes on from where the search was when it was made ... */
    set_dta(0x3000, DTA1); assert(!find_first("C:\\SAVES\\*.SAV", 0));
    memcpy(dta_at(DTA3), dta_at(DTA1), 43);
    assert(!find_next()); strcpy(second, name_in(DTA1));
    set_dta(0x3000, DTA3); assert(!find_next() && !strcmp(name_in(DTA3), second));
    assert(!find_next()); strcpy(third, name_in(DTA3)); assert(strcmp(third, second));
    assert(find_next() && cpu.ax == 18);
    set_dta(0x3000, DTA1); assert(!find_next() && !strcmp(name_in(DTA1), third));
    assert(find_next() && cpu.ax == 18);
    /* ... and a DTA no search was started in has none to go on with, whatever another DTA holds: "no more files" */
    assert(!find_first("C:\\SAVES\\*.SAV", 0));
    memset(dta_at(DTA2), 0, 43); set_dta(0x3000, DTA2); assert(find_next() && cpu.ax == 18 && !name_in(DTA2)[0]);
    memset(dta_at(DTA2), 0xFF, 43); assert(find_next() && cpu.ax == 18);
    set_dta(0x3000, DTA1); assert(!find_next());            /* (the one in DTA1 is still under way) */
    /* The bytes are DOS 5's: the drive (1 = A:), the template as a directory holds names, the attributes asked for */
    assert(!find_first("C:\\SAVES\\t*.s?v", 0x10));
    assert(dta_at(DTA1)[0] == 3 && !memcmp(dta_at(DTA1) + 1, "T???????S?V", 11) && dta_at(DTA1)[12] == 0x10);
    /* Searches in 40 folders at once keep their places (a walk down a tree has one a level, and a path DOS takes
     * names no more than 32 folders); one more, and the search least lately used ends: "no more files" */
    for (int i = 0; i <= 40; i++) {
        char folder[80], spec[32];
        snprintf(folder, sizeof folder, "%s/F%02d", dir, i); assert(!mkdir(folder, 0755));
        put_in(folder, "X.DAT", ""); put_in(folder, "Y.DAT", "");
        snprintf(spec, sizeof spec, "C:\\F%02d\\*.DAT", i);
        set_dta(0x3000, (uint16_t)(0x1000 + i * 0x40)); assert(!find_first(spec, 0));
    }
    for (int i = 40; i >= 1; i--) {
        uint16_t at = (uint16_t)(0x1000 + i * 0x40);
        strcpy(second, name_in(at));
        set_dta(0x3000, at); assert(!find_next() && strcmp(name_in(at), second) && strstr(name_in(at), ".DAT"));
        assert(find_next() && cpu.ax == 18);
    }
    set_dta(0x3000, 0x1000); assert(find_next() && cpu.ax == 18);
    /* (a search that finds nothing takes no place: any number of them, and one under way goes on) */
    set_dta(0x3000, DTA1); assert(!find_first("C:\\SAVES\\*.SAV", 0)); strcpy(second, name_in(DTA1));
    set_dta(0x3000, DTA2);
    for (int i = 0; i < 50; i++) {
        char spec[32]; snprintf(spec, sizeof spec, "C:\\NO%02d\\*.*", i);
        assert(find_first(spec, 0x10) && cpu.ax == 3);                 /* (no such folder: path not found) */
        snprintf(spec, sizeof spec, "C:\\F%02d\\*.SAV", i % 41); assert(find_first(spec, 0) && cpu.ax == 18);
    }
    set_dta(0x3000, DTA1); assert(!find_next() && strcmp(name_in(DTA1), second));
    set_dta(0x1000, 0x80);

    /* A template matches as DOS matches it, on names as a directory holds them (8 characters and 3): '?' is any
     * character or none at a part's end, '*' fills the rest of its part, no dot is no extension */
    char pat[80]; snprintf(pat, sizeof pat, "%s/PAT", dir); assert(!mkdir(pat, 0755));
    put_in(pat, "SAVE1.SAV", "12345"); put_in(pat, "save12.sav", ""); put_in(pat, "SAVE.SA", ""); put_in(pat, "NOEXT", "");
    put_in(pat, "A.B", ""); put_in(pat, "LONGNAME.TXT", "");
    put_in(pat, "abcdefghi.tx", ""); put_in(pat, "two.dots.x", ""); put_in(pat, "x.long", "");   /* (no 8.3 names: not files DOS has) */
    snprintf(sub, sizeof sub, "%s/SUB", pat); assert(!mkdir(sub, 0755));
    assert(find_all("C:\\PAT\\*.*", 0, list) == 6 && !strstr(list, " SUB "));
    assert(strstr(list, " SAVE1.SAV ") && strstr(list, " SAVE12.SAV ") && strstr(list, " SAVE.SA ") && strstr(list, " NOEXT ")
           && strstr(list, " A.B ") && strstr(list, " LONGNAME.TXT "));
    assert(find_all("C:\\PAT\\*.*", 0x10, list) == 7 && strstr(list, " SUB "));          /* (folders when asked for) */
    assert(find_all("C:\\PAT\\*.SAV", 0, list) == 2 && strstr(list, " SAVE1.SAV ") && strstr(list, " SAVE12.SAV "));
    assert(find_all("C:\\PAT\\SAVE?.SAV", 0, list) == 1 && strstr(list, " SAVE1.SAV "));
    assert(find_all("C:\\PAT\\save??.sav", 0, list) == 2);
    assert(find_all("C:\\PAT\\SAVE*.*", 0, list) == 3 && strstr(list, " SAVE.SA "));
    assert(find_all("C:\\PAT\\S*E1.SAV", 0, list) == 2);                              /* (what follows a '*' in its part is not looked at) */
    assert(find_all("C:\\PAT\\*.", 0, list) == 1 && strstr(list, " NOEXT "));
    assert(find_all("C:\\PAT\\*", 0, list) == 1 && strstr(list, " NOEXT "));
    assert(find_all("C:\\PAT\\A.B", 0, list) == 1 && find_all("C:\\PAT\\A.?", 0, list) == 1 && find_all("C:\\PAT\\A.BB", 0, list) == 0);
    assert(find_all("C:\\PAT\\SUB", 0x10, list) == 1 && cpu.mem[0x10080 + 0x15] == 0x10);
    assert(!find_first("C:\\PAT\\SAVE1.*", 0) && cpu.mem[0x10080 + 0x15] == 0x20 && cpu.mem[0x10080 + 0x1A] == 5 && !cpu.mem[0x10080 + 0x1B]);

    /* The time of a file found, as DOS writes one: hours, minutes and seconds / 2 at DTA+16h, the year from 1980 in
     * 7 bits, the month and the day at DTA+18h. DOS's calendar runs from 1980 to 2107: a file from before or after
     * it gets the nearest day DOS has, not a date made of the bits that will not fit */
    assert(file_time("PAT/SAVE1.SAV", 1994, 5, 17, 13, 45, 10));
    assert(!find_first("C:\\PAT\\SAVE1.SAV", 0) && found16(0x16) == 0x6DA5 && found16(0x18) == 0x1CB1);
    assert(file_time("PAT/SAVE1.SAV", 1975, 6, 15, 12, 0, 0));
    assert(!find_first("C:\\PAT\\SAVE1.SAV", 0) && found16(0x16) == 0x0000 && found16(0x18) == 0x0021);   /* 1980-01-01, 0:00:00 */
    if (file_time("PAT/SAVE1.SAV", 2200, 6, 15, 12, 0, 0))  /* (where the disk keeps such a year) */
        assert(!find_first("C:\\PAT\\SAVE1.SAV", 0) && found16(0x16) == 0xBF7D && found16(0x18) == 0xFF9F);   /* 2107-12-31, 23:59:58 */

    /* AH=3Fh with its buffer in video memory. The VGA's planes are behind A000h-AFFFh, not the memory array: the
     * bytes read go through the VGA, as the bytes a program stores there itself do (a picture read straight to the
     * screen shows), and the array under the planes is left alone ... */
    put_file("PICTURE.RAW", "0123456789ABCDEFGHIJ");
    assert(!open_file("C:\\PICTURE.RAW"));
    h = cpu.ax;
    assert(!read_file(h, 0xA000, 0x0100, 10) && cpu.ax == 10);
    assert(!memcmp(video + 0x100, "0123456789", 10) && !cpu.mem[0xA0100] && !cpu.mem[0xA0109]);
    /* ... also for a read that starts below A000h and runs into it, or runs out of it at B000h: each byte where
     * the processor would store it ... */
    assert(!seek(h, 0, 0) && !read_file(h, 0x9FFF, 0x0006, 20) && cpu.ax == 20);
    assert(!memcmp(cpu.mem + 0x9FFF6, "0123456789", 10) && !memcmp(video, "ABCDEFGHIJ", 10) && !cpu.mem[0xA0000]);
    assert(!seek(h, 0, 0) && !read_file(h, 0xAFFF, 0x0006, 20) && cpu.ax == 20);
    assert(!memcmp(video + 0xFFF6, "0123456789", 10) && !memcmp(cpu.mem + 0xB0000, "ABCDEFGHIJ", 10) && !cpu.mem[0xAFFF6]);
    /* ... and no more bytes than the file had */
    video[0x2000 + 15] = video[0x2000 + 16] = 0x55;
    assert(!seek(h, 0, 4) && !read_file(h, 0xA000, 0x2000, 100) && cpu.ax == 16);
    assert(!memcmp(video + 0x2000, "456789ABCDEFGHIJ", 16) && video[0x2000 + 16] == 0x55);
    assert(!read_file(h, 0xA000, 0x2000, 100) && cpu.ax == 0 && video[0x2000] == '4');   /* (at the file's end: none) */
    /* (a read elsewhere is as before: straight into the array) */
    assert(!seek(h, 0, 0) && !read_file(h, 0x4000, 0, 20) && cpu.ax == 20 && !memcmp(cpu.mem + 0x40000, "0123456789ABCDEFGHIJ", 20));
    /* A wide pass's read (wide_dos_read, with a place in the file of its own) goes the same way */
    assert(!seek(h, 0, 2));
    wide_dos_reset();
    cpu.ah = 0x3F; cpu.bx = h; cpu.cx = 8; cpu.ds = 0xA000; cpu.dx = 0x3000; wide_dos_read(&cpu);
    assert(cpu.ax == 8 && !memcmp(video + 0x3000, "23456789", 8) && !cpu.mem[0xA3000]);
    assert(!seek(h, 1, 0) && cpu.ax == 2);                  /* (the game's own place in the file is where it was) */
    cpu.bx = h; assert(!dos(0x3E, 0));

    /* AH=40h from video memory writes what the VGA gives a program that reads there (a picture of the screen saved
     * straight from it), not the memory array under the planes; a write that starts below A000h takes each byte
     * from where the processor would read it */
    memcpy(video + 0x4000, "the screen's own", 16); memset(cpu.mem + 0xA4000, '?', 16);
    name_at(0x2000, 0x100, "C:\\SHOT.RAW");
    assert(!dos(0x3C, 0));
    h = cpu.ax;
    assert(!write_file(h, 0xA000, 0x4000, 16) && cpu.ax == 16);
    memcpy(cpu.mem + 0x9FFFC, " and", 4); memcpy(video, " more", 5); memset(cpu.mem + 0xA0000, '?', 5);
    assert(!write_file(h, 0x9FFF, 0x000C, 9) && cpu.ax == 9);
    cpu.bx = h; assert(!dos(0x3E, 0));
    assert(!strcmp(get_file("SHOT.RAW"), "the screen's own and more"));
    memset(cpu.mem + 0xA0000, 0, 5); memset(cpu.mem + 0xA4000, 0, 16);

    /* Memory. The blocks DOS hands out lie one after another, each behind a 16-byte header: its mark ('M', or 'Z'
     * for the last), its owner and its size in paragraphs, which leads to the next header. Three blocks above the
     * program's own (cut back to end at 6000h) ... */
    alarm(20);                                              /* (a walk along a broken chain used never to end) */
    assert(!mem_resize(0x1000, 0x5000));
    assert(!mem_alloc(0x100) && cpu.ax == 0x6001);          /* headers at 6000h, 6101h, 6202h; the rest's, free, at 6303h */
    assert(!mem_alloc(0x100) && cpu.ax == 0x6102);
    assert(!mem_alloc(0x100) && cpu.ax == 0x6203);
    assert(mem_alloc(0x4000) && cpu.ax == 8 && cpu.bx == 0x3CFB);   /* (too much: "insufficient memory", and the most there is) */
    /* ... and the program writes one byte past the first block's end, over the second header's mark. The calls
     * that walk the chain say so, as DOS does, "memory control blocks destroyed" ... */
    cpu.mem[0x61010] = 0;
    assert(mem_alloc(0x10) && cpu.ax == 7);
    assert(mem_resize(0x6001, 0x80) && cpu.ax == 7 && cpu.mem[0x60003] == 0x00 && cpu.mem[0x60004] == 0x01);
    assert(!mem_free(0x6203) && !cpu.mem[0x62021] && !cpu.mem[0x62022]);   /* (DOS frees a block by its own header alone) */
    cpu.mem[0x61010] = 'M';
    assert(!mem_alloc(0x100) && cpu.ax == 0x6203);          /* (whole again: the freed block, joined with the rest) */
    /* ... a size that leads past the end of memory, where a 16-bit sum comes round to the header itself ... */
    put16(0x61013, 0xFFFF);
    assert(mem_alloc(0x10) && cpu.ax == 7);
    assert(mem_resize(0x6001, 0x80) && cpu.ax == 7);
    assert(!mem_free(0x6203));
    put16(0x61013, 0x0100);
    assert(!mem_alloc(0x100) && cpu.ax == 0x6203);
    put16(0x61013, 0x4000); cpu.mem[0xA1020] = 'Z';         /* (or up into the video memory: no header is there) */
    assert(mem_alloc(0x10) && cpu.ax == 7);
    put16(0x61013, 0x0100); cpu.mem[0xA1020] = 0;
    /* ... a last block that is not the last, its size leading round to the chain's first header (a ring) ... */
    cpu.mem[0x63030] = 'M'; put16(0x63033, (uint16_t)(0x0FDF - 0x6303 - 1));
    assert(mem_alloc(0x10) && cpu.ax == 7);
    assert(mem_resize(0x6001, 0x80) && cpu.ax == 7);
    cpu.mem[0x63030] = 'Z'; put16(0x63033, 0x3CFB);
    /* ... and a size that leads into the middle of a block, where no header is: nothing there is taken for one
     * (free blocks to join) and written over */
    put16(0x60003, 0x0080);
    assert(mem_alloc(0x10) && cpu.ax == 7);
    for (unsigned i = 0x60810; i < 0x61010; i++) assert(!cpu.mem[i]);
    put16(0x60003, 0x0100);
    /* Whole again, the calls work as before: freed neighbours join, a block grows into the free one after it */
    assert(!mem_free(0x6102) && !mem_resize(0x6001, 0x201) && cpu.mem[0x60000] == 'M' && cpu.mem[0x60003] == 0x01 && cpu.mem[0x60004] == 0x02);
    /* (a block asked to grow past what there is grows as far as it can, as DOS and DOSBox grow it, and says so: AX=8
     * and that size in BX, and in its header) */
    assert(!mem_resize(0x6001, 0x100) && cpu.mem[0x60003] == 0x00 && cpu.mem[0x60004] == 0x01);
    assert(mem_resize(0x6001, 0x202) && cpu.ax == 8 && cpu.bx == 0x201);
    assert(cpu.mem[0x60000] == 'M' && cpu.mem[0x60003] == 0x01 && cpu.mem[0x60004] == 0x02);
    assert(!mem_free(0x6001) && !mem_free(0x6203));
    assert(!mem_alloc(0x3FFE) && cpu.ax == 0x6001 && cpu.mem[0x60000] == 'Z');
    alarm(0);

    /* A folder that is not there is "path not found" (3), as DOS answers it, for every call that names one;
     * a file that is not there in a folder that is, "file not found" (2) */
    assert(find_first("C:\\NOSUCH\\*.*", 0) && cpu.ax == 3);
    assert(find_first("C:\\THREE.TXT\\*.*", 0) && cpu.ax == 3);       /* (a file is no folder) */
    assert(find_first("C:\\*.XYZ", 0) && cpu.ax == 18);                /* (a folder with nothing that matches: no more files) */
    assert(open_file("C:\\NOSUCH\\THREE.TXT") && cpu.ax == 3);
    assert(open_file("C:\\NOPE.TXT") && cpu.ax == 2);
    name_at(0x2000, 0x100, "C:\\NOSUCH\\NEW.DAT");
    assert(dos(0x3C, 0) && cpu.ax == 3);
    assert(dos(0x5B, 0) && cpu.ax == 3);
    assert(dos(0x41, 0) && cpu.ax == 3);
    assert(dos(0x43, 0) && cpu.ax == 3);
    name_at(0x2000, 0x100, "C:\\THREE.TXT"); name_at(0x2000, 0x200, "C:\\NOSUCH\\FOUR.TXT");
    assert(dos(0x56, 0) && cpu.ax == 3);
    assert(!strcmp(get_file("THREE.TXT"), "one"));

    /* AH=43h: AL=0 reads a file's attributes, AL=1 sets them from CX (read-only is the one the host keeps),
     * any other AL is "invalid function" (1) */
    name_at(0x2000, 0x100, "C:\\THREE.TXT");
    cpu.cx = 0xBEEF; assert(!dos(0x43, 0) && cpu.cx == 0x20);
    cpu.cx = 0x21; assert(!dos(0x43, 1));
    cpu.cx = 0xBEEF; assert(!dos(0x43, 0) && cpu.cx == 0x21);
    name_at(0x2000, 0x100, "C:\\THREE.TXT");
    cpu.cx = 0x20; assert(!dos(0x43, 1));
    cpu.cx = 0xBEEF; assert(!dos(0x43, 0) && cpu.cx == 0x20);
    cpu.cx = 0x10; assert(dos(0x43, 1) && cpu.ax == 5);                  /* (a file cannot be made a folder) */
    cpu.cx = 0xBEEF; assert(dos(0x43, 2) && cpu.ax == 1 && cpu.cx == 0xBEEF);
    name_at(0x2000, 0x100, "C:\\SAVES");
    assert(!dos(0x43, 0) && cpu.cx == 0x10);
    name_at(0x2000, 0x100, "C:\\NOPE.TXT");
    assert(dos(0x43, 0) && cpu.ax == 2);
    assert(dos(0x43, 1) && cpu.ax == 2);

    /* AH=41h: a read-only file is not deleted (Linux's remove() takes it from a folder it may write): access denied */
    put_file("LOCKED.SAV", "keep");
    name_at(0x2000, 0x100, "C:\\locked.sav"); cpu.cx = 0x21;
    assert(!dos(0x43, 1));
    assert(dos(0x41, 0) && cpu.ax == 5 && !strcmp(get_file("LOCKED.SAV"), "keep"));
    /* AH=4Eh: the attribute byte of a file found is AH=43h's, read-only bit and all (the template's attributes
     * choose what is found, they take nothing from what is) */
    assert(!find_first("C:\\LOCKED.SAV", 0) && cpu.mem[0x10080 + 0x15] == 0x21);
    assert(!find_first("C:\\THREE.TXT", 0) && cpu.mem[0x10080 + 0x15] == 0x20);
    cpu.cx = 0x20; name_at(0x2000, 0x100, "C:\\locked.sav"); assert(!dos(0x43, 1));
    assert(!dos(0x41, 0) && !get_file("LOCKED.SAV"));

    /* AH=40h with CX=0 cuts the file at the handle's place; a handle opened to read cannot: access denied, and
     * the file stays as it is */
    put_file("CUT.SAV", "123456");
    for (int mode = 2; mode >= 0; mode -= 2) {
        name_at(0x2000, 0x100, "C:\\cut.sav");
        assert(!dos(0x3D, (uint8_t)mode));
        h = cpu.ax;
        assert(!seek(h, 0, mode ? 4 : 2));
        int cf = write_file(h, 0x2000, 0x200, 0);
        assert(mode ? !cf && cpu.ax == 0 : cf && cpu.ax == 5);
        assert(!strcmp(get_file("CUT.SAV"), "1234"));
        cpu.bx = h; assert(!dos(0x3E, 0));
    }

    /* AH=3Ch, 5Bh with no handle left: "too many open files" (4) before the disk is touched; the old file is not
     * emptied and the new one not made */
    put_file("OLD.SAV", "keep");
    uint16_t held[64]; int nheld = 0;
    while (!open_file("C:\\THREE.TXT")) { assert(nheld < 64); held[nheld++] = cpu.ax; }
    assert(cpu.ax == 4);
    name_at(0x2000, 0x100, "C:\\OLD.SAV"); assert(dos(0x3C, 0) && cpu.ax == 4);
    name_at(0x2000, 0x100, "C:\\NEWER.SAV"); assert(dos(0x5B, 0) && cpu.ax == 4);
    assert(!strcmp(get_file("OLD.SAV"), "keep") && !get_file("NEWER.SAV"));
    cpu.bx = held[--nheld]; assert(!dos(0x3E, 0));          /* (one handle free: the create works) */
    name_at(0x2000, 0x100, "C:\\NEWER.SAV"); assert(!dos(0x5B, 0));
    held[nheld++] = cpu.ax;
    while (nheld) { cpu.bx = held[--nheld]; assert(!dos(0x3E, 0)); }
    assert(get_file("NEWER.SAV"));

    /* A host path longer than the runtime's room for one: "path not found" (3), and no other file is touched (cut
     * short, SAVE1.SAV's path was SAVE1's, and a create emptied that) */
    {
        char deep[1100], keep[1200];
        snprintf(deep, sizeof deep, "%s", dir);
        while (strlen(deep) < 1017) {                    /* (folders of no more than 200 characters, to 1,017 in all) */
            int k = 1017 - (int)strlen(deep); if (k > 201) k = 201;
            size_t at = strlen(deep); deep[at] = '/'; memset(deep + at + 1, 'D', (size_t)k - 1); deep[at + k] = 0;
            assert(!mkdir(deep, 0755));
        }
        snprintf(keep, sizeof keep, "%s/SAVE1", deep);
        FILE *f = fopen(keep, "wb"); assert(f); fputs("keep", f); fclose(f);
        const char *was = g_game_dir; g_game_dir = deep;
        assert(!open_file("C:\\save1")); cpu.bx = cpu.ax; assert(!dos(0x3E, 0));   /* (1,023 characters: there is room) */
        name_at(0x2000, 0x100, "C:\\SAVE1.SAV");
        assert(dos(0x3C, 0) && cpu.ax == 3);
        assert(dos(0x5B, 0) && cpu.ax == 3);
        assert(open_file("C:\\SAVE1.SAV") && cpu.ax == 2);         /* (an open looks for it first: no such file) */
        struct stat kept; assert(!stat(keep, &kept) && kept.st_size == 4);
        g_game_dir = was;
    }

    /* #239: a guest name past the 255 characters the runtime reads was cut short, and the cut name was
     * another file's: a create of ...\SUB\SAVE1.SAV (259 characters) emptied ...\SUB\SAVE1. Every call
     * that takes a name refuses one that does not end within them ("path not found"), the file kept. */
    {
        char guest[300] = "C:\\", host[600];
        snprintf(host, sizeof host, "%s", dir);
        for (int i = 0; i < 28; i++) {
            strcat(guest, i < 27 ? "TESTDATA\\" : "SUB\\");
            strcat(host, i < 27 ? "/TESTDATA" : "/SUB");
            assert(!mkdir(host, 0755));
        }
        strcat(host, "/SAVE1"); strcat(guest, "SAVE1");
        FILE *f = fopen(host, "wb"); assert(f); fputs("keep", f); fclose(f);
        assert(strlen(guest) == 255);
        assert(!open_file(guest)); cpu.bx = cpu.ax; assert(!dos(0x3E, 0));   /* (255 characters: read whole) */
        strcat(guest, ".SAV");
        assert(open_file(guest) && cpu.ax == 3);
        name_at(0x2000, 0x100, guest); cpu.ds = 0x2000; cpu.dx = 0x100; cpu.cx = 0;
        assert(dos(0x3C, 0) && cpu.ax == 3);
        assert(dos(0x5B, 0) && cpu.ax == 3);
        assert(dos(0x41, 0) && cpu.ax == 3);
        assert(dos(0x43, 0) && cpu.ax == 3);
        name_at(0x2000, 0x200, guest); name_at(0x2000, 0x100, "C:\\SHORT");   /* (a rename to it: the new name past 255) */
        assert(dos(0x56, 0) && cpu.ax == 3);
        char spec[300]; snprintf(spec, sizeof spec, "%.*sABCDEFGH\\*.*", (int)strlen(guest) - 9, guest);   /* (...\SUB\ABCDEFGH\*.*) */
        assert(strlen(spec) > 255 && find_first(spec, 0) && cpu.ax == 3);
        struct stat kept; assert(!stat(host, &kept) && kept.st_size == 4);
    }

    /* AH=3Fh, 40h at the end of the guest's memory: FFFF:FFE0h is 32 bytes and FFFFh's 16 short of it. Behind it are
     * the extended memory's blocks (here a mark): a read of more filled them, and a write put them in the file */
    {
        uint8_t *was = cpu.mem;
        cpu.mem = calloc(1, DS_CODE_SHADOW + MEM_SIZE + 0x10000); assert(cpu.mem);
        memcpy(cpu.mem, was, MEM_SIZE);
        const uint32_t end = MEM_SIZE, lin = 0xFFFF0 + 0xFFE0, shadow_end = DS_CODE_SHADOW + MEM_SIZE;
        const unsigned room = end - lin;                     /* (48) */
        put_file("LONG.DAT", "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ");
        memset(cpu.mem + end, 0x5A, 64);
        assert(!open_file("C:\\LONG.DAT")); h = cpu.ax;
        assert(!read_file(h, 0xFFFF, 0xFFE0, 62) && cpu.ax == room);
        assert(!memcmp(cpu.mem + lin, "0123456789", 10) && cpu.mem[end - 1] == 'L' && cpu.mem[end] == 0x5A && cpu.mem[end + 13] == 0x5A);
        assert(!read_file(h, 0x4000, 0, 62) && cpu.ax == 14 && cpu.mem[0x40000] == 'M');      /* (the file goes on from there) */
        assert(!seek(h, 0, 40) && !read_file(h, 0xFFFF, 0xFFE0, 0xFFFF) && cpu.ax == 22);      /* (what fits is read whole, whatever was asked) */
        cpu.bx = h; assert(!dos(0x3E, 0));
        name_at(0x2000, 0x100, "C:\\OUT.DAT"); assert(!dos(0x3C, 0)); h = cpu.ax;
        memset(cpu.mem + lin, 'g', room);
        assert(!write_file(h, 0xFFFF, 0xFFE0, 60) && cpu.ax == room);
        cpu.bx = h; assert(!dos(0x3E, 0));
        assert(strlen(get_file("OUT.DAT")) == room && !strchr(get_file("OUT.DAT"), 0x5A));
        /* ... and at the end of the overlays' code, a module's name standing for the last of it: the end of all there is */
        uint32_t base = code_base[5];
        code_base[5] = shadow_end - 16;
        memset(cpu.mem + shadow_end, 0x5A, 64);
        assert(!open_file("C:\\LONG.DAT")); h = cpu.ax;
        assert(!read_file(h, DS_CODE_LO + 5, 0, 62) && cpu.ax == 16 && cpu.mem[shadow_end - 1] == 'f' && cpu.mem[shadow_end] == 0x5A);
        cpu.bx = h; assert(!dos(0x3E, 0));
        code_base[5] = base;
        /* a search whose DTA (43 bytes) does not fit */
        memset(cpu.mem + lin, 0, room);
        set_dta(0xFFFF, 0xFFF0);
        assert(find_first("C:\\LONG.DAT", 0) && cpu.ax == 18 && cpu.mem[end] == 0x5A);
        assert(find_next() && cpu.ax == 18);
        set_dta(g_game->psp, 0x80);
        /* AH=09h: a segment with no '$' in it */
        memset(cpu.mem + 0x50000, 0, 0x10000);
        alarm(20);                                           /* (it never came back) */
        cpu.ah = 9; cpu.ds = 0x5000; cpu.dx = 0x1234; dos_service(&cpu);
        alarm(0);
        free(cpu.mem); cpu.mem = was;
    }

    /* Names as DOS reads them: spaces and dots at the end are dropped (Windows drops them too, but only as the file is
     * opened: the runtime had looked for the longer name by then); Windows' devices and streams are no files */
    {
        put_file("PLAIN.DAT", "plain");
        assert(!open_file("C:\\PLAIN.DAT. .")); cpu.bx = cpu.ax; assert(!dos(0x3E, 0));
        name_at(0x2000, 0x100, "C:\\plain.dat "); assert(dos(0x5B, 0) && cpu.ax == 0x50);   /* (it is there) */
        name_at(0x2000, 0x100, "C:\\MADE."); assert(!dos(0x3C, 0)); cpu.bx = cpu.ax; assert(!dos(0x3E, 0));
        assert(get_file("MADE") && !get_file("MADE."));
        assert(open_file("C:\\...\\PLAIN.DAT") && cpu.ax == 3);
        assert(open_file("C:\\SAVES\\.. \\PLAIN.DAT") && cpu.ax == 3);
        const char *no_file[] = { "\203X\024", "A\001.DAT", "NUL", "nul.dat", "CON", "CON .SAV", "Aux.x.y", "PRN", "COM1", "LPT9.TXT", "CLOCK$", "CONOUT$",
                                  "PLAIN.DAT:X", "C:PLAIN.DAT" };
        for (size_t i = 0; i < sizeof no_file / sizeof *no_file; i++) {
            char guest[64]; snprintf(guest, sizeof guest, "C:\\%s", no_file[i]);
            name_at(0x2000, 0x100, guest);
            assert(dos(0x3C, 0) && cpu.ax == 3 && dos(0x5B, 0) && cpu.ax == 3);
            assert(!get_file(no_file[i]));
            put_file(no_file[i], "x");                       /* (Linux can have such a file: Windows' answer all the same) */
            assert(open_file(guest) && cpu.ax == 2);
            assert(dos(0x41, 0) && cpu.ax == 2);
            char host[256]; snprintf(host, sizeof host, "%s/%s", dir, no_file[i]); assert(!remove(host));
        }
        const char *files[] = { "CONTROL.DAT", "NULL.DAT", "COM10", "COM", "LPT0", "AUXILIAR.Y", "X.CON" };
        for (size_t i = 0; i < sizeof files / sizeof *files; i++) {
            char guest[64]; snprintf(guest, sizeof guest, "C:\\%s", files[i]);
            name_at(0x2000, 0x100, guest); assert(!dos(0x3C, 0)); cpu.bx = cpu.ax; assert(!dos(0x3E, 0));
            assert(get_file(files[i]));
        }
        /* a save's name with a dot or a space after it is the save's: it goes to the saves folder, not the game's */
        char saves[128]; snprintf(saves, sizeof saves, "%s/OVER", top); assert(!mkdir(saves, 0755));
        put_file("SAVE98.SAV", "the game folder's");
        dos_saves_dir(saves);
        const char *spelt[] = { "C:\\SAVE98.SAV.", "C:\\SAVE98.SAV " };
        for (int i = 0; i < 2; i++) {
            name_at(0x2000, 0x100, spelt[i]); assert(!dos(0x3C, 0));
            uint16_t h = cpu.ax; assert(!write_file(h, 0x2000, 0x100, 8)); cpu.bx = h; assert(!dos(0x3E, 0));
            char host[256]; snprintf(host, sizeof host, "%s/SAVE98.SAV", saves);
            assert(!remove(host));
            assert(!strcmp(get_file("SAVE98.SAV"), "the game folder's"));
        }
        { char host[256]; snprintf(host, sizeof host, "%s/SAVE98.SAV", dir); assert(!remove(host)); }
        dos_saves_dir(NULL);
    }

    /* Two spellings of one save: the capitals win, made first or last; the game's spellings both reach it */
    for (int order = 0; order < 2; order++) {
        char sub[32]; snprintf(sub, sizeof sub, "CASE%d", order);
        char host[256]; snprintf(host, sizeof host, "%s/%s", dir, sub); assert(!mkdir(host, 0755));
        char lower[300], upper[300]; snprintf(lower, sizeof lower, "%s/save01.sav", sub); snprintf(upper, sizeof upper, "%s/SAVE01.SAV", sub);
        put_file(order ? upper : lower, order ? "new save" : "old");
        char spell[3][64];
        snprintf(spell[0], 64, ".\\%s\\SAVE01.SAV", sub); snprintf(spell[1], 64, "c:\\%s\\save01.sav", sub);
        snprintf(spell[2], 64, "C:\\%s\\Save01.Sav", sub);
        if (!order) {                                       /* (the lowercase one alone: found) */
            assert(!open_file(spell[0])); cpu.bx = cpu.ax; assert(!dos(0x3E, 0));
        }
        put_file(order ? lower : upper, order ? "old" : "new save");
        for (int k = 0; k < 3; k++) {
            assert(!open_file(spell[k]));
            uint16_t h = cpu.ax;
            cpu.mem[0x20100] = 0; cpu.bx = h; cpu.cx = 1; assert(!dos(0x3F, 0) && cpu.ax == 1);
            assert(cpu.mem[0x20100] == 'n');
            cpu.bx = h; assert(!dos(0x3E, 0));
        }
        char spec[64]; snprintf(spec, sizeof spec, "C:\\%s\\SAVE??.SAV", sub);   /* (a search lists it once, its size the open's: #259) */
        int listed = 0;
        for (int at = find_first(spec, 0); !at; at = find_next()) {
            uint32_t size; memcpy(&size, cpu.mem + 0x10000 + 0x80 + 0x1A, 4);
            assert(!strcmp(found(), "SAVE01.SAV") && size == 8);
            listed++;
        }
        assert(cpu.ax == 18 && listed == 1);
    }

    /* The saves folder (--data / RECOMPLAUNCHER_DATA): the games' saves and rosters live there, the
     * game folder is read when it has a save the saves folder does not, and one opened to write is
     * copied there first; everything else stays in the game folder. */
    {
        char saves[256]; snprintf(saves, sizeof saves, "%s/SAVES", top); assert(!mkdir(saves, 0755));
        dos_saves_dir(saves);
        char spath[300]; FILE *f; char buf[32]; size_t got;

        /* SAVEnn.SAV is made in the saves folder, in capitals whatever spelling the game uses */
        name_at(0x2000, 0x100, "C:\\SAVE01.SAV");
        assert(!dos(0x3C, 0)); uint16_t h = cpu.ax;
        memcpy(cpu.mem + 0x20100, "new save", 8); assert(!write_file(h, 0x2000, 0x100, 8));
        cpu.bx = h; assert(!dos(0x3E, 0));
        snprintf(spath, sizeof spath, "%s/SAVE01.SAV", saves);
        f = fopen(spath, "rb"); assert(f); got = fread(buf, 1, sizeof buf, f); fclose(f);
        assert(got == 8 && !memcmp(buf, "new save", 8));
        assert(!get_file("SAVE01.SAV"));
        name_at(0x2000, 0x100, "c:\\savq01.sav");                  /* the mod's QUICK page too */
        assert(!dos(0x3C, 0)); h = cpu.ax; assert(!write_file(h, 0x2000, 0x100, 8)); cpu.bx = h; assert(!dos(0x3E, 0));
        snprintf(spath, sizeof spath, "%s/SAVQ01.SAV", saves);
        { struct stat st; assert(!stat(spath, &st)); }
        assert(!get_file("SAVQ01.SAV"));
        /* a file that is no save stays in the game folder */
        name_at(0x2000, 0x100, "C:\\SAVE01.TXT");
        assert(!dos(0x3C, 0)); cpu.bx = cpu.ax; assert(!dos(0x3E, 0));
        assert(get_file("SAVE01.TXT"));
        snprintf(spath, sizeof spath, "%s/SAVE01.TXT", saves);
        { struct stat st; assert(stat(spath, &st)); }

        /* a save only in the game folder is read there ... */
        put_file("SAVE02.SAV", "old save");
        assert(!open_file("C:\\SAVE02.SAV")); h = cpu.ax;
        cpu.mem[0x20100] = 0; assert(!read_file(h, 0x2000, 0x100, 8) && cpu.ax == 8);
        assert(!memcmp(cpu.mem + 0x20100, "old save", 8));
        cpu.bx = h; assert(!dos(0x3E, 0));
        /* ... and written, it is in the saves folder once it is closed, whole; the game folder's stays as it was */
        name_at(0x2000, 0x100, "C:\\SAVE02.SAV");
        assert(!dos(0x3D, 2)); h = cpu.ax;
        snprintf(spath, sizeof spath, "%s/SAVE02.SAV", saves);
        memcpy(cpu.mem + 0x20100, "NEW", 3); assert(!write_file(h, 0x2000, 0x100, 3));
        assert(!fopen(spath, "rb"));
        cpu.bx = h; assert(!dos(0x3E, 0));
        assert(!strcmp(get_file("SAVE02.SAV"), "old save"));
        f = fopen(spath, "rb"); assert(f); got = fread(buf, 1, sizeof buf, f); fclose(f);
        assert(got == 8 && !memcmp(buf, "NEW save", 8));
        /* 5Bh refuses a new save whose old copy is in the game folder */
        put_file("SAVE05.SAV", "old");
        name_at(0x2000, 0x100, "C:\\SAVE05.SAV");
        assert(dos(0x5B, 0) && cpu.ax == 0x50);
        snprintf(spath, sizeof spath, "%s/SAVE05.SAV", saves);
        { struct stat st; assert(stat(spath, &st)); }

        /* the roster and the mod's other save names go there as well */
        name_at(0x2000, 0x100, "C:\\CHARSAVE.GFF");
        assert(!dos(0x3C, 0)); h = cpu.ax;
        memcpy(cpu.mem + 0x20100, "party", 5); assert(!write_file(h, 0x2000, 0x100, 5));
        cpu.bx = h; assert(!dos(0x3E, 0));
        snprintf(spath, sizeof spath, "%s/CHARSAVE.GFF", saves);
        f = fopen(spath, "rb"); assert(f); got = fread(buf, 1, sizeof buf, f); fclose(f);
        assert(got == 5 && !memcmp(buf, "party", 5));
        assert(!get_file("CHARSAVE.GFF"));
        name_at(0x2000, 0x100, "C:\\DARKRUN.GFF");
        assert(!dos(0x3C, 0)); cpu.bx = cpu.ax; assert(!dos(0x3E, 0));
        snprintf(spath, sizeof spath, "%s/DARKRUN.GFF", saves);
        { struct stat st; assert(!stat(spath, &st)); }

        /* rename in the saves folder */
        name_at(0x2000, 0x100, "C:\\SAVE06.SAV");
        assert(!dos(0x3C, 0)); cpu.bx = cpu.ax; assert(!dos(0x3E, 0));
        name_at(0x2000, 0x100, "C:\\SAVE06.SAV"); name_at(0x2000, 0x200, "C:\\SAVE07.SAV");
        assert(!dos(0x56, 0));
        snprintf(spath, sizeof spath, "%s/SAVE06.SAV", saves); { struct stat st; assert(stat(spath, &st)); }
        snprintf(spath, sizeof spath, "%s/SAVE07.SAV", saves); { struct stat st; assert(!stat(spath, &st)); }
        assert(!get_file("SAVE07.SAV"));

        /* a search of C:\ lists the saves folder's saves and the game folder's old ones, once each */
        name_at(0x2000, 0x100, "C:\\SAVE03.SAV");
        assert(!dos(0x3C, 0)); h = cpu.ax;
        memcpy(cpu.mem + 0x20100, "abcde", 5); assert(!write_file(h, 0x2000, 0x100, 5));
        cpu.bx = h; assert(!dos(0x3E, 0));
        put_file("SAVE03.SAV", "old");
        put_file("SAVE04.SAV", "legacy");
        int seen1 = 0, seen2 = 0, seen3 = 0, seen4 = 0, seen5 = 0, seen7 = 0;
        for (int cf = find_first("C:\\SAVE??.SAV", 0); !cf; cf = find_next()) {
            const char *nm = found(); uint32_t size; memcpy(&size, cpu.mem + 0x10000 + 0x80 + 0x1A, 4);
            if (!strcmp(nm, "SAVE01.SAV")) { assert(size == 8); seen1++; }
            else if (!strcmp(nm, "SAVE02.SAV")) { assert(size == 8); seen2++; }
            else if (!strcmp(nm, "SAVE03.SAV")) { assert(size == 5); seen3++; }
            else if (!strcmp(nm, "SAVE04.SAV")) { assert(size == 6); seen4++; }
            else if (!strcmp(nm, "SAVE05.SAV")) { assert(size == 3); seen5++; }
            else if (!strcmp(nm, "SAVE07.SAV")) { assert(size == 0); seen7++; }
            else assert(0);
        }
        assert(cpu.ax == 18 && seen1 == 1 && seen2 == 1 && seen3 == 1 && seen4 == 1 && seen5 == 1 && seen7 == 1);

        /* a save only in the game folder, renamed, is in the saves folder by its new name; a taken name stays refused */
        put_file("SAVE09.SAV", "legacy save");
        name_at(0x2000, 0x100, "C:\\SAVE09.SAV"); name_at(0x2000, 0x200, "C:\\SAVE10.SAV");
        assert(!dos(0x56, 0));
        assert(!strcmp(get_file("SAVE09.SAV"), "legacy save") && !get_file("SAVE10.SAV"));   /* (the game folder's stays: #343) */
        name_at(0x2000, 0x100, "C:\\SAVE09.SAV"); assert(dos(0x3D, 0) && cpu.ax == 2);      /* and the game no longer has it */
        assert(dos(0x43, 0) && cpu.ax == 2);
        assert(find_first("C:\\SAVE09.SAV", 0));
        snprintf(spath, sizeof spath, "%s/SAVE10.SAV", saves);
        f = fopen(spath, "rb"); assert(f); got = fread(buf, 1, sizeof buf, f); fclose(f);
        assert(got == 11 && !memcmp(buf, "legacy save", 11));
        name_at(0x2000, 0x100, "C:\\SAVE10.SAV"); name_at(0x2000, 0x200, "C:\\SAVE04.SAV");
        assert(dos(0x56, 0) && cpu.ax == 5);
        { struct stat st; assert(!stat(spath, &st)); }

        /* setting a save's attributes works on a copy in the saves folder, never on the game folder's */
        put_file("SAVE08.SAV", "locked");
        name_at(0x2000, 0x100, "C:\\save08.sav");
        cpu.cx = 0x21; assert(!dos(0x43, 1));
        char gpath[300]; snprintf(gpath, sizeof gpath, "%s/SAVE08.SAV", dir);
        snprintf(spath, sizeof spath, "%s/SAVE08.SAV", saves);
        struct stat gst, sst;
        assert(!stat(gpath, &gst) && (gst.st_mode & S_IWUSR));
        assert(!stat(spath, &sst) && !(sst.st_mode & S_IWUSR));
        f = fopen(spath, "rb"); assert(f); got = fread(buf, 1, sizeof buf, f); fclose(f);
        assert(got == 6 && !memcmp(buf, "locked", 6));
        name_at(0x2000, 0x100, "C:\\SAVE08.SAV");
        assert(!dos(0x43, 0) && cpu.cx == 0x21);

        /* delete takes the saves folder's copy, never the game folder's own (#343), which the game then no
         * longer has: not to open, find, rename or delete again; what is in neither is not there */
        put_file("SAVE02.SAV", "old save");
        name_at(0x2000, 0x100, "C:\\save02.sav");
        assert(!dos(0x41, 0));
        assert(!strcmp(get_file("SAVE02.SAV"), "old save"));
        snprintf(spath, sizeof spath, "%s/SAVE02.SAV", saves);
        { struct stat st; assert(stat(spath, &st)); }
        assert(dos(0x41, 0) && cpu.ax == 2);
        assert(open_file("C:\\SAVE02.SAV"));
        name_at(0x2000, 0x100, "C:\\SAVE02.SAV"); assert(dos(0x3D, 2) && cpu.ax == 2);
        name_at(0x2000, 0x200, "C:\\SAVE20.SAV"); assert(dos(0x56, 0) && cpu.ax == 2);
        for (int cf = find_first("C:\\*.*", 0); !cf; cf = find_next()) assert(strcmp(found(), "SAVE02.SAV") && !strstr(found(), "DEL"));
        /* one deleted while only the game folder has it, the same */
        name_at(0x2000, 0x100, "C:\\SAVE04.SAV"); assert(!dos(0x41, 0));
        assert(!strcmp(get_file("SAVE04.SAV"), "legacy") && open_file("C:\\SAVE04.SAV"));
        /* the slot can be saved in again, as a new file too, and deleted again */
        name_at(0x2000, 0x100, "C:\\SAVE04.SAV"); assert(!dos(0x5B, 0));
        cpu.bx = cpu.ax; assert(!dos(0x3E, 0));
        assert(!open_file("C:\\SAVE04.SAV")); cpu.bx = cpu.ax; assert(!dos(0x3E, 0));
        name_at(0x2000, 0x100, "C:\\SAVE04.SAV"); assert(!dos(0x41, 0) && open_file("C:\\SAVE04.SAV"));
        assert(!strcmp(get_file("SAVE04.SAV"), "legacy"));
        /* another save the player puts in the game folder is seen */
        put_file("SAVE04.SAV", "from a friend");
        assert(!open_file("C:\\SAVE04.SAV")); cpu.bx = cpu.ax; assert(!dos(0x3E, 0));
        assert(!find_first("C:\\SAVE04.SAV", 0));
        name_at(0x2000, 0x100, "C:\\SAVE01.SAV");
        assert(!dos(0x41, 0));
        snprintf(spath, sizeof spath, "%s/SAVE01.SAV", saves);
        { struct stat st; assert(stat(spath, &st)); }
        assert(dos(0x41, 0) && cpu.ax == 2);
        dos_saves_dir(NULL);
    }

    /* The party transfer's two games (dos_mount), each with its own saves folder (#342): a save made there is
     * found and read through the game's folder, and the roster written goes there, the games' folders as they were. */
    {
        char one[256], two[256], s1[256], s2[256], p[300], buf[32]; FILE *f; size_t got; struct stat st;
        snprintf(one, sizeof one, "%s/one", top); snprintf(two, sizeof two, "%s/two", top);
        snprintf(s1, sizeof s1, "%s/saves1", top); snprintf(s2, sizeof s2, "%s/saves2", top);
        assert(!mkdir(one, 0755) && !mkdir(two, 0755) && !mkdir(s1, 0755) && !mkdir(s2, 0755));
        dos_mount("DSUN", one); dos_mount("RAVAGER", two);
        const char *files[][3] = { { one, "SAVE01.SAV", "old" }, { s1, "SAVE01.SAV", "newer" }, { s1, "SAVE02.SAV", "party" },
                                   { two, "CHARSAVE.GFF", "roster" } };
        for (int i = 0; i < 4; i++) {
            snprintf(p, sizeof p, "%s/%s", files[i][0], files[i][1]);
            f = fopen(p, "wb"); assert(f); fputs(files[i][2], f); fclose(f);
        }
        assert(open_file("C:\\DSUN\\SAVE02.SAV"));           /* (without the saves folders: the games' own) */
        dos_mount_saves("DSUN", s1); dos_mount_saves("RAVAGER", s2);
        int n = 0;
        for (int cf = find_first("C:\\DSUN\\SAVE??.SAV", 0); !cf; cf = find_next(), n++) {
            uint32_t size; memcpy(&size, cpu.mem + 0x10000 + 0x80 + 0x1A, 4);
            assert(size == 5);
        }
        assert(n == 2);
        assert(!open_file("c:\\dsun\\save02.sav")); uint16_t h = cpu.ax;
        assert(!read_file(h, 0x2000, 0x100, 5) && !memcmp(cpu.mem + 0x20100, "party", 5));
        cpu.bx = h; assert(!dos(0x3E, 0));
        assert(open_file("C:\\RAVAGER\\SAVE02.SAV"));        /* (each game has its own) */
        name_at(0x2000, 0x100, "C:\\RAVAGER\\CHARSAVE.GFF");
        assert(!dos(0x3D, 2)); h = cpu.ax;
        memcpy(cpu.mem + 0x20100, "PARTY!", 6); assert(!write_file(h, 0x2000, 0x100, 6));
        cpu.bx = h; assert(!dos(0x3E, 0));
        snprintf(p, sizeof p, "%s/CHARSAVE.GFF", s2);
        f = fopen(p, "rb"); assert(f); got = fread(buf, 1, sizeof buf, f); fclose(f); assert(got == 6 && !memcmp(buf, "PARTY!", 6));
        snprintf(p, sizeof p, "%s/CHARSAVE.GFF", two);
        f = fopen(p, "rb"); assert(f); got = fread(buf, 1, sizeof buf, f); fclose(f); assert(got == 6 && !memcmp(buf, "roster", 6));
        name_at(0x2000, 0x100, "C:\\DSUN\\SAVE01.SAV"); assert(!dos(0x41, 0));
        assert(open_file("C:\\DSUN\\SAVE01.SAV"));
        snprintf(p, sizeof p, "%s/SAVE01.SAV", one); assert(!stat(p, &st));
    }

    /* AH=67h, set the handle count: DOS 3.3 and later take it (the runtime's table is its own size) */
    cpu.bx = 40; assert(!dos(0x67, 0));
    cpu.bx = 255; assert(!dos(0x67, 0));

    char cmd[300]; snprintf(cmd, sizeof cmd, "rm -rf '%s'", top);
    if (system(cmd)) return 1;
    puts("DOS file tests passed");
    return 0;
}
