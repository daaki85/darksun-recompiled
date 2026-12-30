/* own_saves.c: the games' saves (runtime/own_saves.h) keep their promises whatever fails. Every call that dos.c makes to the
 * system goes through `at_call` below, and each one of them, for everything a game does with a save, in turn
 *   - fails, once or from there on (an error of the drive, a full disk);
 *   - is where the program is stopped;
 *   - is where another program saves the same slot, or one that plays from the game folder saves there;
 * and the same again with a player who is asked, and tries three times (g_save_refused).
 * After each, every save is on the disk, whole, what the game was told is so, and the game folder is as it was.
 * On Windows too: x86_64-w64-mingw32-gcc -w -I runtime -I third_party/pcrecomp/runtime/recomp16 -o own_saves.exe tests/own_saves.c
 * Run by tests/dos_units.sh. No game needed. */
#define _GNU_SOURCE
#include "runtime.h"
#include <assert.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <utime.h>
#ifdef _WIN32
#include <direct.h>
#include <io.h>
#include <windows.h>
#define mkdir(at, mode) _mkdir(at)
#else
#include <sys/statvfs.h>
#include <sys/syscall.h>
#endif

/* ---- a fault at the Nth call ---- */
enum { NONE, ONCE, FROM_THERE, STOP, OTHER, DOSBOX };
static const char *MODE[] = { "no fault", "fails once", "fails from there on", "the program is stopped", "another program saves the slot", "the game folder's save changes" };
static int mode, nth, also, calls, code, steps_done, done;    /* (DONE: the steps of the game that were done when it happened) */
static const char *hit, *only;                       /* the call it happened at; the only ones it is to happen at */
static jmp_buf stopped;
static void other_program(void);
static void (*before_swap)(void);                    /* another program, in the instant before a file takes another's place (Linux) */
static void (*at_nth)(void);                         /* another program, at the NTHth call from here: before what */
static int nth_left; static const char *nth_was;
static int at_call(const char *what)
{
    if (at_nth && !--nth_left) { void (*now)(void) = at_nth; at_nth = NULL; nth_was = what; now(); }
    if (before_swap && !strcmp(what, "renameat2")) { void (*now)(void) = before_swap; int m = mode; before_swap = NULL; mode = NONE; now(); mode = m; }
    if (!mode || (only && !strstr(only, what)) || (++calls != nth && calls != also && !(mode == FROM_THERE && calls > nth))) return 0;
    if (!hit) { hit = what; done = steps_done; }
    if (mode == STOP) { mode = NONE; longjmp(stopped, 1); }
    if (mode >= OTHER) { int m = mode; mode = NONE; other_program(); mode = m; return 0; }
    errno = code;
#ifdef _WIN32
    SetLastError(code == ENOSPC ? ERROR_DISK_FULL : ERROR_IO_DEVICE);
#endif
    return 1;
}
/* What the program has open: a stop closes it (Windows removes no file that is open). */
static int fds[64];
static int opened(int fd) { for (int i = 0; fd >= 0 && i < 64; i++) if (!fds[i]) { fds[i] = fd; break; } return fd; }
static int closed(int fd) { for (int i = 0; i < 64; i++) if (fds[i] == fd) fds[i] = 0; return fd; }
#ifdef _WIN32
static HANDLE handles[64];
static HANDLE got(HANDLE h) { for (int i = 0; h != INVALID_HANDLE_VALUE && i < 64; i++) if (!handles[i]) { handles[i] = h; break; } return h; }
static HANDLE gave(HANDLE h) { for (int i = 0; i < 64; i++) if (handles[i] == h) handles[i] = 0; return h; }
#endif
static void stop_closes(void)
{
    for (int i = 0; i < 64; i++) if (fds[i]) { close(fds[i]); fds[i] = 0; }
#ifdef _WIN32
    for (int i = 0; i < 64; i++) if (handles[i]) { CloseHandle(handles[i]); handles[i] = 0; }
#endif
}
#define stat(a, b) (at_call("stat") ? -1 : stat(a, b))
#define fstat(a, b) (at_call("fstat") ? -1 : fstat(a, b))
#define remove(a) (at_call("remove") ? -1 : remove(a))
#define access(a, b) (at_call("access") ? -1 : access(a, b))
#define chmod(a, b) (at_call("chmod") ? -1 : chmod(a, b))
#define ftruncate(a, b) (at_call("ftruncate") ? -1 : ftruncate(a, b))
#define lseek(a, b, c) (at_call("lseek") ? -1 : lseek(a, b, c))
#define read(a, b, c) (at_call("read") ? -1 : read(a, b, c))
#define write(a, b, c) (at_call("write") ? -1 : write(a, b, c))
#define open(...) (at_call("open") ? -1 : opened(open(__VA_ARGS__)))
#define close(a) (at_call("close") ? (close(closed(a)), errno = code, -1) : close(closed(a)))
#define opendir(a) (at_call("opendir") ? NULL : opendir(a))
#define readdir(a) (at_call("readdir") ? NULL : readdir(a))
#define usleep(a) ((void)(a))
#define realloc(a, b) (at_call("realloc") ? NULL : realloc(a, b))
#ifdef _WIN32
#define TO_DISK "_commit"
#define RENAMING "MoveFileEx"
#define _commit(a) (at_call("_commit") ? -1 : _commit(a))
#define CreateFileA(...) (at_call("CreateFile") ? INVALID_HANDLE_VALUE : got(CreateFileA(__VA_ARGS__)))
#define CloseHandle(a) CloseHandle(gave(a))
#define _open_osfhandle(a, b) opened(_open_osfhandle((intptr_t)gave((HANDLE)(a)), b))
#define MoveFileExA(a, b, c) (at_call("MoveFileEx") ? 0 : MoveFileExA(a, b, c))
#define SetFileInformationByHandle(a, b, c, d) (at_call("SetFileInformationByHandle") ? 0 : SetFileInformationByHandle(a, b, c, d))
#define GetFileInformationByHandle(a, b) (at_call("GetFileInformationByHandle") ? 0 : GetFileInformationByHandle(a, b))
#define Sleep(a) ((void)(a))
#else
#define TO_DISK "fsync"
#define RENAMING "renameat2"
#define lstat(a, b) (at_call("lstat") ? -1 : lstat(a, b))
#define link(a, b) (at_call("link") ? -1 : link(a, b))
#define linkat(a, b, c, d, e) (at_call("linkat") ? -1 : linkat(a, b, c, d, e))
#define unlink(a) (at_call("unlink") ? -1 : unlink(a))
#define rename(a, b) (at_call("rename") ? -1 : rename(a, b))
#define syscall(...) (at_call("renameat2") ? -1 : syscall(__VA_ARGS__))
#define realpath(a, b) (at_call("realpath") ? NULL : realpath(a, b))
#define fsync(a) (at_call("fsync") ? -1 : fsync(a))
#define fchmod(a, b) (at_call("fchmod") ? -1 : fchmod(a, b))
#endif
#define fprintf(...) ((void)0)                       /* (it tells the log of every fault) */
#include "../runtime/dos.c"
#undef fprintf
#include "ini_file.h"

/* ---- what dos.c needs of the rest of the program ---- */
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
int host_key_pop(uint16_t *word, int peek) { (void)word; (void)peek; return 0; }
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
void host_exit(int c) { longjmp(stopped, c + 1); }
int mpu_available(void) { return 0; }
int gus_available(void) { return 0; }

/* ---- the folders ---- */
static CPU cpu;
static char top[600], G[700], S[700];                /* the game folder, and the saves' own */
#define PATH(out, ...) char out[1500]; snprintf(out, sizeof out, __VA_ARGS__)

static void put(const char *folder, const char *name, const char *text)
{
    PATH(at, "%s/%s", folder, name);
    FILE *f = fopen(at, "wb"); assert(f); fputs(text, f); fclose(f);
    struct utimbuf old = { 1000000000, 1000000000 };
    assert(!utime(at, &old));
}
static const char *get(const char *folder, const char *name)     /* its text; NULL, it isn't there */
{
    static char text[8][200]; static int k;
    PATH(at, "%s/%s", folder, name);
    FILE *f = fopen(at, "rb"); if (!f) return NULL;
    char *t = text[k = (k + 1) % 8];
    t[fread(t, 1, 199, f)] = 0; fclose(f);
    return t;
}
static void empty(const char *folder)
{
    DIR *d = opendir(folder); assert(d);
    for (struct dirent *e; (e = readdir(d)); ) if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) {
        PATH(at, "%s/%s", folder, e->d_name);
        chmod(at, 0666);
        if (remove(at)) assert(!rmdir(at));
    }
    closedir(d);
}
/* Is there a file in FOLDER with TEXT in it (NULL: any), whose name ends in END (NULL: any)? */
static int has(const char *folder, const char *text, const char *end)
{
    int n = 0;
    DIR *d = opendir(folder); assert(d);
    for (struct dirent *e; (e = readdir(d)); ) {
        if (e->d_name[0] == '.' || (end && (strlen(e->d_name) < strlen(end) || strcmp(e->d_name + strlen(e->d_name) - strlen(end), end)))) continue;
        const char *t = get(folder, e->d_name);
        n += !text || (t && !strcmp(t, text));
    }
    closedir(d);
    return n;
}

/* ---- the game ---- */
static int handle;
static void restart(void)                            /* the program ended (as it was: a stop closes what it has open), and starts again */
{
    stop_closes();
    for (int i = 0; i < MAXF; i++) if (g_own[i].used) { g_own[i].fd = -1; own_forget(&g_own[i]); } memset(g_spot, 0, sizeof g_spot); memset(g_save_of, 0, sizeof g_save_of);
    for (int i = 5; i < MAXF; i++) g_files[i] = -1;
    handle = g_owed.is = 0;
}
static int dos(int ah, int al)                       /* 1 if it set carry */
{
    cpu.ah = (uint8_t)ah; cpu.al = (uint8_t)al; cpu.ds = cpu.es = 0x2000; cpu.dx = 0x100; cpu.di = 0x400;
    dos_service(&cpu);
    return (cpu.flags & FLAG_CF) != 0;
}
static void name_at(int off, const char *name) { snprintf((char *)cpu.mem + 0x20000 + off, 100, "C:\\%s", name); }

/* One step of a game: "create N", "new N", "read N" and "write N" (opened), "put TEXT", "get", "top", "close", "delete N",
 * "rename N N", "lock N", "list". 1, or 0 if it failed. What it read is in LAST. */
static char last[400];
static int said;                                     /* the error that a step failed with */
static int step(const char *what)
{
    char w[4][40] = { "", "", "", "" };
    sscanf(what, "%39s %39s %39s", w[0], w[1], w[2]);
    name_at(0x100, w[1]); name_at(0x400, w[2]);
    int bad = 0, opens = 0;
    if (!strcmp(w[0], "create") || !strcmp(w[0], "new")) { cpu.cx = 0; bad = dos(w[0][0] == 'n' ? 0x5B : 0x3C, 0); opens = 1; }
    else if (!strcmp(w[0], "read") || !strcmp(w[0], "write")) { bad = dos(0x3D, w[0][0] == 'w' ? 2 : 0); opens = 1; }
    else if (!strcmp(w[0], "put")) {
        strcpy((char *)cpu.mem + 0x20100, w[1]);
        cpu.bx = (uint16_t)handle; cpu.cx = (uint16_t)strlen(w[1]);
        bad = dos(0x40, 0) || cpu.ax != strlen(w[1]);
    } else if (!strcmp(w[0], "get")) {
        cpu.bx = (uint16_t)handle; cpu.cx = 300; bad = dos(0x3F, 0);
        snprintf(last, sizeof last, "%.*s", bad ? 0 : cpu.ax, (char *)cpu.mem + 0x20100);
    } else if (!strcmp(w[0], "top")) {
        cpu.ah = 0x42; cpu.al = 0; cpu.bx = (uint16_t)handle; cpu.cx = cpu.dx = 0;
        dos_service(&cpu); bad = (cpu.flags & FLAG_CF) != 0;
    } else if (!strcmp(w[0], "close")) { cpu.bx = (uint16_t)handle; bad = dos(0x3E, 0); handle = 0; }
    else if (!strcmp(w[0], "delete")) bad = dos(0x41, 0);
    else if (!strcmp(w[0], "rename")) bad = dos(0x56, 0);
    else if (!strcmp(w[0], "lock")) { cpu.cx = 1; bad = dos(0x43, 1); }
    else if (!strcmp(w[0], "list")) {
        last[0] = 0; name_at(0x100, "SAV*.*"); cpu.cx = 0;
        for (bad = dos(0x4E, 0); !bad; bad = dos(0x4F, 0)) { strcat(last, (char *)cpu.mem + 0x1009E); strcat(last, " "); }
        bad = cpu.ax != 18;
    } else assert(!"a step");
    if (opens) handle = bad ? 0 : cpu.ax;
    return !bad;
}
/* STEPS with commas between them, up to the first that fails (and what is open is closed then) or the UPTOth. */
static int play(const char *steps, int upto)
{
    char s[300]; snprintf(s, sizeof s, "%s", steps);
    int n = 0;
    steps_done = 0;
    for (char *p = strtok(s, ","); p && n < upto; p = strtok(NULL, ","), n++)
        if (step(p)) steps_done++; else { said = cpu.ax; if (handle) step("close"); return 0; }
    return 1;
}
static void slots(char *out)                         /* what a game reads in the slots, after a start of its own */
{
    restart();
    out[0] = 0;
    for (int i = 1; i <= 3; i++) {
        char s[20]; snprintf(s, sizeof s, "read SAVE0%d.SAV", i);
        if (step(s)) { step("get"); strcat(out, "["); strcat(out, last); strcat(out, "] "); step("close"); }
        else strcat(out, cpu.ax == 2 ? "- " : "! ");
    }
}

/* ---- every fault ---- */
#define ANOTHERS "ANOTHER-program's"
#define DOSBOXS "CHANGED-by-DOSBox"
typedef struct { const char *what; struct { int in_s; const char *name, *text; } file[4]; int no_s; } World;
static const World WORLDS[] = {
    { "nothing", { { 0 } } },
    { "saves in both", { { 0, "SAVE01.SAV", "OLD1" }, { 1, "SAVE01.SAV", "NEW1" }, { 1, "SAVE02.SAV", "NEW2" } } },
    { "saves in the game folder", { { 0, "SAVE01.SAV", "OLD1" }, { 0, "SAVE02.SAV", "OLD2" } } },
    { "saves in the saves folder", { { 1, "SAVE01.SAV", "NEW1" }, { 1, "SAVE02.SAV", "NEW2" } } },
    { "a save that was deleted", { { 0, "SAVE01.SAV", "OLD1" }, { 1, "SAVE01.SAV.deleted", "4 1000000000 5e7869e8\n" }, { 1, "SAVE02.SAV", "NEW2" } } },
#ifndef _WIN32
    { "names in small letters", { { 0, "SAVE01.SAV", "OLD1" }, { 1, "save01.sav", "NEW1" }, { 1, "save02.sav", "NEW2" } } },
    { "a link to the game folder's", { { 0, "SAVE01.SAV", "OLD1" }, { 2, "SAVE01.SAV", "../G/SAVE01.SAV" } } },
    { "a hard link of the game folder's", { { 0, "SAVE01.SAV", "OLD1" }, { 3, "SAVE01.SAV", NULL } } },
#endif
    { "no saves folder", { { 0, "SAVE01.SAV", "OLD1" }, { 0, "SAVE02.SAV", "OLD2" } }, 1 },
};
#define SAVING "create SAVE01.SAV,close,write SAVE01.SAV,put Gam,put e_1,close"
static const char *PLAYS[] = { SAVING, "create SAVE01.SAV,put Gam,put e_1,close", "write SAVE01.SAV,get,top,put Gam,put e_1,close",
    "write SAVE01.SAV,get,close", "read SAVE01.SAV,get,close", "delete SAVE01.SAV", "rename SAVE01.SAV SAVE03.SAV", "rename SAVE01.SAV SAVE02.SAV",
    "rename SAVE01.SAV KEEP.DAT", "lock SAVE01.SAV", "list", SAVING ",delete SAVE01.SAV" };
#define N(a) (int)(sizeof a / sizeof *a)
static const World *world;

static void make(const World *w)
{
    restart();                                       /* (Windows removes no file that is open) */
    empty(G); empty(S);
    for (int i = 0; i < 4 && w->file[i].name; i++) {
#ifndef _WIN32
        PATH(at, "%s/%s", S, w->file[i].name);
        if (w->file[i].in_s == 2) { assert(!symlink(w->file[i].text, at)); continue; }
        if (w->file[i].in_s == 3) { PATH(old, "%s/%s", G, w->file[i].name); assert(!link(old, at)); continue; }
#endif
        put(w->file[i].in_s ? S : G, w->file[i].name, w->file[i].text);
    }
    dos_saves_dir(w->no_s ? NULL : S);
    world = w;
}
static int fault;                                    /* (the mode, for other_program) */
static int theirs;                                   /* (it could save: Windows refuses it while the game has the file open, and it knows) */
static void other_program(void)
{
    if (fault == DOSBOX) { put(G, "SAVE01.SAV", DOSBOXS); return; }
    const char *folder = world->no_s ? G : S;
    PATH(temp, "%s/another.tmp", folder);
    PATH(at, "%s/%s", folder, world->file[1].name && islower((unsigned char)world->file[1].name[0]) ? "save01.sav" : "SAVE01.SAV");
    FILE *f = fopen(temp, "wb"); assert(f); fputs(ANOTHERS, f); fclose(f);
#ifdef _WIN32
    theirs = MoveFileExA(temp, at, MOVEFILE_REPLACE_EXISTING);
    remove(temp);
#else
    assert(!rename(temp, at));
    theirs = 1;
#endif
}

static int tried, faults, asks, asked;               /* (ASKS: there is a player; ASKED: how often they were) */
static int player(const char *at) { (void)at; return ++asked <= 3; }
static void broke(const char *play, const char *why, const char *now)
{
    fprintf(stderr, "own_saves: %s; %s; %s at call %d, %s: %s (%s)\n", world->what, play, MODE[fault], nth, hit, why, now);
    if (asks) fprintf(stderr, "           (with a player who was asked %d times)\n", asked);
    faults++;
}
/* Is every save in FOLDER one that somebody saved, whole? */
static int whole_ones(const char *folder)
{
    int ok = 1;
    DIR *d = opendir(folder); assert(d);
    for (struct dirent *e; (e = readdir(d)); ) {
        const char *t = e->d_name[0] == '.' || strstr(e->d_name, "deleted") ? NULL : get(folder, e->d_name);
        int known = !t || !*t || !strcmp(t, ANOTHERS) || !strcmp(t, DOSBOXS) || !strcmp(t, "Game_1");
        for (int k = 0; k < 4 && !known; k++) known = world->file[k].text && !strcmp(t, world->file[k].text);
        ok &= known;
    }
    closedir(d);
    return ok;
}
static int anywhere(const char *text) { return has(G, text, NULL) || has(S, text, NULL); }

static void every_fault(const World *w, const char *steps)
{
    char before[300], after[300], states[10][300], now[300], listed[400], as_told[400];
    int n = 1, keeps[4], told_ok;
    for (const char *c = steps; *c; c++) n += *c == ',';
    make(w); slots(before);
    for (int i = 1; i <= n; i++) { make(w); restart(); told_ok = play(steps, i); if (i == n) { snprintf(as_told, sizeof as_told, "%s", last); dos_close_all(0); for (int k = 0; k < 4; k++) keeps[k] = w->file[k].text && !strstr(w->file[k].name, "deleted") && w->file[k].in_s < 2 && anywhere(w->file[k].text); } slots(states[i - 1]); }
    snprintf(after, sizeof after, "%s", states[n - 1]);
    int saves = strstr(steps, "put") != NULL && !strstr(steps, "delete"), reads = strstr(steps, "get") != NULL, lists = !strcmp(steps, "list");
    for (fault = ONCE; fault <= DOSBOX; fault++) for (int full = 0; full < (fault <= FROM_THERE ? 2 : 1); full++) {
        if (fault == DOSBOX && (w->no_s || !w->file[0].name || w->file[0].in_s || (w->file[1].name && w->file[1].in_s > 1))) continue;
        for (nth = 1; nth < 2000; nth++) {
            make(w); restart();
            calls = 0; hit = NULL; code = full ? ENOSPC : EIO; last[0] = 0; asked = 0;
            int told = 0;
            mode = fault;
            if (!setjmp(stopped)) { told = play(steps, n); dos_close_all(0); }
            mode = NONE;
            if (!hit) break;
            tried++;
            snprintf(listed, sizeof listed, "%s", last);
            slots(now);
            int another = !strcmp(listed, DOSBOXS) || !strcmp(listed, ANOTHERS), known = !strcmp(now, before);
            for (int k = 0; k < 4; k++)                   /* no save's bytes are gone but those of one that was replaced or deleted */
                if (keeps[k] && !anywhere(w->file[k].text) && !(fault == OTHER && !strcmp(w->file[k].name, "SAVE01.SAV")) && !(fault == OTHER && !strcmp(w->file[k].name, "save01.sav"))
                    && !(fault == DOSBOX && !k)) broke(steps, w->file[k].text, "is lost");
            if (!w->no_s && fault != DOSBOX) for (int k = 0; k < 4; k++) if (w->file[k].name && !w->file[k].in_s) {
                const char *t = get(G, w->file[k].name);
                if (!t || strcmp(t, w->file[k].text)) broke(steps, "the game folder's save changed", t ? t : "gone");
                PATH(at, "%s/%s", G, w->file[k].name);
                struct stat st;
                if (t && !stat(at, &st) && !(st.st_mode & S_IWUSR)) broke(steps, "the game folder's save changed", "read-only");
            }
            if (fault != STOP && fault != FROM_THERE && (has(S, NULL, ".new") || has(G, NULL, ".new"))) broke(steps, "a file is left", ".new");
            if (fault >= OTHER) {
                if (saves && told && told_ok && !another && !anywhere("Game_1") && !strstr(now, ANOTHERS)) broke(steps, "what the game saved is gone", now);
                if (!another && (!whole_ones(G) || !whole_ones(S))) broke(steps, "a mixture", now);
#ifdef _WIN32
                if (!strcmp(hit, "SetFileInformationByHandle")) continue;       /* (the one instant that own_saves.h names) */
#endif
                if (fault == OTHER && theirs && saves && done && !anywhere(ANOTHERS)) broke(steps, "what another program saved is gone", now);
                continue;
            }
            for (int i = 0; i < n; i++) known |= !strcmp(now, states[i]);
            /* (a rename of the game folder's save is a copy and a note: a stop between them leaves both) */
            if (!known && strstr(steps, "rename") && fault != ONCE && strstr(now, "[OLD1] ") == now && has(S, "OLD1", NULL)) known = 1;
            if (fault != STOP && !told && told_ok && said == 2) broke(steps, "the game was told that the save isn't there", now);
            if (!known) broke(steps, "a slot is neither as before nor as after", now);
            if (fault == STOP) continue;
            if (asked > 3) continue;                          /* (they know that it isn't saved) */
            if (asked && fault == ONCE && told_ok && !told && said == 5) broke(steps, "trying again was no help", now);
            if (told && strcmp(now, after)) broke(steps, "the game was told that it is done", now);
            if (told && (reads || lists) && !strcmp(before, after) && strcmp(listed, as_told)) broke(steps, "the game read something else", listed);
            if (fault == ONCE && !told && told_ok && !strcmp(now, after) && strcmp(before, after)) broke(steps, "the game was told that it failed", now);
        }
    }
}

/* ---- one by one ---- */
#define IS(folder, name, text) do { const char *t_ = get(folder, name); if (!t_ || strcmp(t_, text)) { fprintf(stderr, "own_saves.c:%d: %s is %s, not %s\n", __LINE__, name, t_ ? t_ : "not there", text); exit(1); } } while (0)
#define GONE(folder, name) assert(!get(folder, name))
static void afresh(int saves_folder) { restart(); empty(G); empty(S); dos_saves_dir(saves_folder ? S : NULL); }
static int all(const char *steps) { return play(steps, 99); }
static void from_here(int how, int what, const char *where) { mode = how; nth = 1; calls = asked = 0; hit = NULL; code = what; only = where; }
static void no_more(void) { mode = NONE; only = NULL; }
#ifdef _WIN32
#define AT_THE_FOLDER "opendir"
static int one_file(const char *a, const char *b) { return CreateHardLinkA(b, a, NULL) ? 0 : -1; }
static int a_link(const char *to, const char *at) { return CreateSymbolicLinkA(at, to, 2) ? 0 : -1; }      /* (2: also without an administrator's rights, where Windows allows it) */
#else
#define AT_THE_FOLDER "stat"
static int one_file(const char *a, const char *b) { return link(a, b); }
static int a_link(const char *to, const char *at) { return symlink(to, at); }
#endif
static void one_of_two(void)                         /* a program that makes one file of two equal ones: the slot becomes the running game's */
{
    PATH(runs, "%s/DARKRUN.GFF", S); PATH(slot, "%s/SAVE01.SAV", S);
    const char *one = get(S, "DARKRUN.GFF"), *two = get(S, "SAVE01.SAV");
    if (one && two && !strcmp(one, two) && !remove(slot)) assert(!one_file(runs, slot));
}
static int gives_up(const char *at) { (void)at; asked++; return 0; }
static int nobody(const char *at) { (void)at; return -1; }
static int leaving(const char *at)                   /* the player shuts the window as the box comes up, and tries again */
{
    const char *which;
    assert(!asked++ && dos_ends(&which) && !strcmp(which, at));
    return 1;
}
static int leaves(const char *at) { const char *which; (void)at; asked++; dos_ends(&which); mode = NONE; return 1; }     /* (the same; and by then it can be done) */
static int gone(const char *at) { (void)at; asked++; exit_end(); return 1; }       /* the program ends, and nobody can be asked any more */
static int unlocks(const char *at) { asked++; assert(!strcmp(get(S, "SAVE01.SAV"), "LOCKED")); return !chmod(at, 0644); }
static char off[700];
static int comes_back(const char *at) { asked++; assert(strstr(at, "SAVE01.SAV") && !rename(off, S)); return 1; }
static void other_game_zooms(void) { PATH(at, "%s/dsun.ini", G); assert(ini_set(at, "zoom", "4")); }

/* a save whose own list of pieces can't be read back takes the older one's place only when the player says so; a sound one, and a file
 * that has no such list, always (reads_back) */
static int damaged_asked;
static int keeps(const char *at) { damaged_asked += g_save_unreadable; return 0; }
static int anyway(const char *at) { damaged_asked += g_save_unreadable; return g_save_unreadable; }
static void read_back(void)
{
    static unsigned char gff[96];
    struct { int at; uint32_t is; int sound; } CHANGES[] = {
        { 0, 0x49464647, 1 }, { 12, 200, 0 }, { 16, 99, 0 }, { 40, 60, 0 }, { 40, 0, 0 }, { 44, 0, 1 }, { 44, 31, 0 }, { 48, 0, 0 }, { 54, 3, 0 }, { 54, 0x7FFFFFFF, 0 }, { 54, 0x80000001, 0 },
        { 62, 95, 0 }, { 62, 38, 0 }, { 62, 0xFFFFFFFE, 0 }, { 66, 13, 0 }, { 66, 0, 1 }, { 0, 0x20534150, 1 } };
    for (size_t i = 0; i < sizeof CHANGES / sizeof *CHANGES; i++) for (int who = 0; who < 3; who++) {
        uint32_t words[] = { 0x49464647, 0, 0, 40, 38 }, list[] = { 8, 30 }, piece[] = { 0x45564153, 1, 1, 28, 12 };
        memset(gff, 0, sizeof gff); memcpy(gff, words, sizeof words); memcpy(gff + 40, list, sizeof list); gff[48] = 1; memcpy(gff + 50, piece, sizeof piece);
        memcpy(gff + CHANGES[i].at, &CHANGES[i].is, 4);
        afresh(1); put(S, "SAVE01.SAV", "BEFORE"); assert(all("create SAVE01.SAV"));
        damaged_asked = 0; g_save_refused = who == 0 ? NULL : who == 1 ? keeps : anyway;
        memcpy(cpu.mem + 0x20100, gff, 78);
        cpu.bx = (uint16_t)handle; cpu.cx = 78; assert(!dos(0x40, 0) && cpu.ax == 78);
        int told = step("close"), made = CHANGES[i].sound || who == 2;
        g_save_refused = NULL;
        assert(told == (made || who == 1));      /* (nobody was asked: the game is told) */
        assert(damaged_asked == (!CHANGES[i].sound && who));
        PATH(at, "%s/SAVE01.SAV", S); struct stat st; assert(!stat(at, &st) && st.st_size == (made ? 78 : 6));
    }
}

static void one_by_one(void)
{
    /* the note that a save is deleted is never written over a file of the player's */
    afresh(1); put(G, "SAVE01.SAV", "OLD"); put(S, "SAVE01.SAV.deleted", "my only copy");
    assert(!all("delete SAVE01.SAV") && cpu.ax == 5);
    IS(S, "SAVE01.SAV.deleted", "my only copy"); IS(G, "SAVE01.SAV", "OLD");
    /* it is about that save's bytes: another date changes nothing, another save of the same size and date is seen */
    afresh(1); put(G, "SAVE01.SAV", "OLD"); assert(all("delete SAVE01.SAV,delete SAVE01.SAV") == 0 && cpu.ax == 2);
    { PATH(at, "%s/SAVE01.SAV", G); struct utimbuf later = { 1000003600, 1000003600 }; assert(!utime(at, &later)); }
    assert(!step("read SAVE01.SAV") && cpu.ax == 2);
    put(G, "SAVE01.SAV", "ABC"); assert(all("read SAVE01.SAV,get,close") && !strcmp(last, "ABC"));
    /* one written before there were checksums still counts, by the date */
    afresh(1); put(G, "SAVE01.SAV", "OLD"); put(S, "SAVE01.SAV.deleted", "3 1000000000\n");
    assert(!step("read SAVE01.SAV") && cpu.ax == 2);
    /* another program's save, made while the game has the slot open, is kept beside */
    afresh(1); put(S, "SAVE01.SAV", "BEFORE");
    assert(all("create SAVE01.SAV,put MINE")); put(S, "SAVE01.SAV", "THEIR OWN"); assert(all("close"));
    IS(S, "SAVE01.SAV", "MINE"); IS(S, "SAVE01.SAV.other", "THEIR OWN");
    put(S, "SAVE01.SAV", "4"); assert(all("create SAVE01.SAV,put 5")); put(S, "SAVE01.SAV", "THIRD"); assert(all("close"));
    IS(S, "SAVE01.SAV.other", "THEIR OWN"); IS(S, "SAVE01.SAV.other2", "THIRD");
    /* ... also one that is written over the same file, just as long, and gets its date back (#445): as the game makes its save, between two
     * closes of one, or before it reads one that it made with nothing in it. An untouched one is not kept beside */
    static const struct { const char *first, *then, *now; } SYNCED[] = {
        { "create SAVE01.SAV,close,write SAVE01.SAV,put MINE", "close", "MINE" }, { "create SAVE01.SAV,put MINE", "close", "MINE" },
        { "create SAVE01.SAV,close", "write SAVE01.SAV,put MINE,close", "MINE" }, { "write SAVE01.SAV,put MINE", "close", "MINERE" },
        { "create SAVE01.SAV,close", "read SAVE01.SAV,get,close", "THEIRS" } };
    for (size_t i = 0; i < 2 * sizeof SYNCED / sizeof *SYNCED; i++) {
        PATH(at, "%s/SAVE01.SAV", S); struct utimbuf date = { 1700000000, 1700000000 }; int theirs = i & 1;
        afresh(1); put(S, "SAVE01.SAV", "BEFORE"); assert(!utime(at, &date) && all(SYNCED[i / 2].first));
        if (theirs) { put(S, "SAVE01.SAV", "THEIRS"); assert(!utime(at, &date)); }
        assert(all(SYNCED[i / 2].then));
        if (i / 2 == 4) { if (theirs) assert(!strcmp(last, "THEIRS")); continue; }
        IS(S, "SAVE01.SAV", SYNCED[i / 2].now);
        if (theirs) IS(S, "SAVE01.SAV.other", "THEIRS"); else GONE(S, "SAVE01.SAV.other");
    }
#ifndef _WIN32
    { PATH(at, "%s/SAVE01.SAV", S); struct stat st; afresh(1); assert(all("create SAVE01.SAV,put MINE")); int first = handle;
        cpu.bx = (uint16_t)first; assert(!dos(0x45, 0)); int second = cpu.ax; assert(all("close") && !stat(at, &st)); IS(S, "SAVE01.SAV", "MINE");
        put(S, "SAVE01.SAV", "YOUR"); struct timespec date[2] = { st.st_atim, st.st_mtim }; assert(!utimensat(AT_FDCWD, at, date, 0));
        handle = second; assert(all("put S,close")); IS(S, "SAVE01.SAV", "MINES"); IS(S, "SAVE01.SAV.other", "YOUR"); }
#endif
    /* the save the game reads and then writes in is never one half and another's other half */
    afresh(1); put(G, "SAVE01.SAV", "OLD-ONE"); assert(all("write SAVE01.SAV,get,top")); put(G, "SAVE01.SAV", "ANOTHER ONE");
    assert(all("put NEW,close")); IS(G, "SAVE01.SAV", "ANOTHER ONE"); IS(S, "SAVE01.SAV", "NEW-ONE");
    /* a save that the drive doesn't take is not there, and the one before it stays: the game is told, and may delete that one */
    for (int in_s = 0; in_s < 2; in_s++) {
        afresh(1); put(in_s ? S : G, "SAVE01.SAV", "BEFORE");
        assert(all("create SAVE01.SAV,close,write SAVE01.SAV,put 12,put 34"));
        mode = ONCE; nth = 1; calls = 0; code = ENOSPC; only = "write"; assert(!step("close") && cpu.ax == 5); mode = NONE; only = NULL;
        IS(in_s ? S : G, "SAVE01.SAV", "BEFORE"); assert(all("read SAVE01.SAV,get,close") && !strcmp(last, "BEFORE"));
        assert(all("delete SAVE01.SAV") && !step("read SAVE01.SAV"));
    }
    afresh(1); put(S, "SAVE01.SAV", "BEFORE"); assert(all("create SAVE01.SAV,close")); GONE(S, "SAVE01.SAV.other"); IS(S, "SAVE01.SAV", "BEFORE");
    afresh(1); assert(all("create SAVE01.SAV,close,read SAVE01.SAV,close")); GONE(S, "SAVE01.SAV"); assert(step("delete SAVE01.SAV") && !step("read SAVE01.SAV"));
    /* ... and one of which the drive says at its close that it isn't on it */
    afresh(1); put(S, "SAVE01.SAV", "BEFORE"); assert(all("create SAVE01.SAV,put NEW"));
    world = &WORLDS[0]; mode = ONCE; nth = 1; calls = 0; code = ENOSPC; only = TO_DISK;
    assert(!step("close") && cpu.ax == 5); mode = NONE; only = NULL; IS(S, "SAVE01.SAV", "BEFORE");
    /* A player who is asked, and wants to try again: it is saved, and all of it. One who doesn't knows, and the game goes on. */
    g_save_refused = player;
    for (int no = 0; no < 2; no++) for (int at = 0; at < 2; at++) {
        afresh(1); put(S, "SAVE01.SAV", "BEFORE"); assert(all("create SAVE01.SAV,put MINE"));
        mode = no ? FROM_THERE : ONCE; nth = 1; calls = asked = 0; code = ENOSPC; only = at ? "write" : TO_DISK;
        assert(step("put _AND_ALL_OF_IT"));
        assert(step("close")); mode = NONE; only = NULL;
        assert(asked == (no ? 4 : 1)); IS(S, "SAVE01.SAV", no ? "BEFORE" : "MINE_AND_ALL_OF_IT");
        if (no) { assert(all("delete SAVE01.SAV")); IS(S, "SAVE01.SAV", "BEFORE"); assert(all("read SAVE01.SAV,close,delete SAVE01.SAV") && !step("read SAVE01.SAV")); }   /* (clears its own away, then the player's delete) */
    }
    g_save_refused = NULL;
    /* two faults of the drive, wherever they are, and a player who tries again: nothing of it is lost. One who gives up isn't asked again. */
    for (int two = 1; two < 60; two++) for (int first = 1; first < two; first++) {
        afresh(1); put(S, "CHARSAVE.GFF", "hero1hero2hero3"); assert(all("write CHARSAVE.GFF,put HERO1,put HERO2"));
        g_save_refused = player; asked = 0; mode = ONCE; nth = first; also = two; calls = 0; code = EIO;
        int closed = step("close"); mode = NONE; also = 0;
        if (!closed || asked > 2 || strcmp(get(S, "CHARSAVE.GFF"), "HERO1HERO2hero3")) { fprintf(stderr, "own_saves: faults at %d and %d: asked %d times, and it is %s\n", first, two, asked, get(S, "CHARSAVE.GFF")); exit(1); }
    }
    afresh(1); put(S, "CHARSAVE.GFF", "hero1hero2"); asked = 3; mode = FROM_THERE; nth = 1; calls = 0; only = "write";
    assert(all("write CHARSAVE.GFF,put HERO1,put HERO2,close") && asked == 4); mode = NONE; only = NULL; IS(S, "CHARSAVE.GFF", "hero1hero2");
    /* a write by a handle that only reads fails, and does nothing to the others */
    afresh(1); put(S, "SAVE01.SAV", "BEFORE"); assert(all("create SAVE01.SAV,put MINE")); { int mine = handle;
        assert(all("read SAVE01.SAV") && !step("put NO") && cpu.ax == 5 && step("close")); handle = mine; assert(all("put -TOO,close") && asked == 4); } IS(S, "SAVE01.SAV", "MINE-TOO");
    g_save_refused = NULL;
    /* the game as it runs: whatever the disk does with it, and whoever writes there too, a save made from it holds what the game wrote */
    #define SAVE_THAT(what) do { assert(all("top,get") && !strcmp(last, what)); int runs_ = handle; assert(all("create SAVE01.SAV,close,write SAVE01.SAV")); \
        strcpy((char *)cpu.mem + 0x20100, last); cpu.bx = (uint16_t)handle; cpu.cx = (uint16_t)strlen(last); assert(!dos(0x40, 0)); assert(step("close")); handle = runs_; IS(S, "SAVE01.SAV", what); } while (0)
    for (fault = ONCE; fault <= FROM_THERE; fault++) for (nth = 1; nth < 99; nth++) {
        afresh(1); put(G, "DARKRUN.GFF", "as-loaded"); assert(all("create DARKRUN.GFF,put area-1"));
        calls = 0; hit = NULL; code = ENOSPC; mode = fault; assert(all("put +area-2,top,put AREA,put -1+")); mode = NONE;
        if (!hit) break;
        SAVE_THAT("AREA-1+area-2"); g_own[0].tried = 0; assert(all("top,put a,close")); IS(S, "DARKRUN.GFF", "aREA-1+area-2");
    }
    afresh(1); assert(all("create DARKRUN.GFF,put MY-GAME")); put(S, "DARKRUN.GFF", "the-other-game-s"); SAVE_THAT("MY-GAME");
    { int runs = handle; assert(all("read DARKRUN.GFF,get,close") && !strcmp(last, "MY-GAME")); handle = runs; }
    assert(step("close")); put(S, "DARKRUN.GFF", "the-other-game-s"); assert(all("write DARKRUN.GFF")); SAVE_THAT("MY-GAME"); assert(step("close"));
    assert(all("create DARKRUN.GFF,put NEXT")); SAVE_THAT("NEXT"); assert(step("close"));
    /* another program's save stays in the slot if ours can't take it */
    static const char *const LAST[] = { TO_DISK,
#ifndef _WIN32
        "linkat open",
#endif
    };
    for (int i = 0; i < N(LAST); i++) for (int g = 0; g < 2; g++) {
        afresh(1); if (g) put(G, "SAVE01.SAV", "OLD");
        put(S, "SAVE01.SAV", "BEFORE"); assert(all("create SAVE01.SAV,put MINE")); put(S, "SAVE01.SAV", "THEIR OWN");
        mode = FROM_THERE; nth = 1; calls = 0; hit = NULL; code = ENOSPC; only = LAST[i];
        assert(!step("close") && hit); mode = NONE; only = NULL; IS(S, "SAVE01.SAV", "THEIR OWN"); GONE(S, "SAVE01.SAV.other");
    }
    /* made, closed empty, read, and only then written: nothing of the save before it is in it */
    for (int in_s = 0; in_s < 2; in_s++) {
        afresh(1); put(in_s ? S : G, "SAVE01.SAV", "aaaabbbbcccc");
        assert(all("create SAVE01.SAV,close,read SAVE01.SAV,get,close,write SAVE01.SAV,put NEW,close") && !*last); IS(S, "SAVE01.SAV", "NEW");
    }
    /* a save that the game closed is on the disk, though another handle has it open: one that reads, or that wrote before */
    afresh(1); put(S, "SAVE01.SAV", "BEFORE"); assert(all("read SAVE01.SAV")); { int reads = handle; assert(all(SAVING)); IS(S, "SAVE01.SAV", "Game_1");
        assert(all("create SAVE01.SAV,put HALF")); IS(S, "SAVE01.SAV", "Game_1"); restart(); IS(S, "SAVE01.SAV", "Game_1"); (void)reads; }
    afresh(1); assert(all("create SAVE01.SAV,put ONE")); { int first = handle; assert(all("write SAVE01.SAV,put TWO!,close")); IS(S, "SAVE01.SAV", "TWO!");
        handle = first; assert(all("put _AND,close")); IS(S, "SAVE01.SAV", "TWO_AND"); GONE(S, "SAVE01.SAV.other"); }
    afresh(1); assert(all("create SAVE01.SAV,put ONE")); assert(all("write SAVE01.SAV,put TWO!,close")); dos_close_all(1); IS(S, "SAVE01.SAV", "TWO!");
    /* ... and one whose duplicate it closes; not one that a handle which only read is closed on, nor one it only asks to be there (AH=68h): it may be half made */
    afresh(1); put(S, "SAVE01.SAV", "BEFORE"); assert(all("create SAVE01.SAV,put MINE")); { int mine = handle;
        assert(all("write SAVE01.SAV,get,close")); IS(S, "SAVE01.SAV", "BEFORE");
        cpu.bx = (uint16_t)mine; assert(!dos(0x68, 0)); IS(S, "SAVE01.SAV", "BEFORE"); handle = mine; assert(all("put -TOO"));
        cpu.bx = (uint16_t)mine; assert(!dos(0x45, 0)); handle = cpu.ax; assert(all("close")); IS(S, "SAVE01.SAV", "MINE-TOO"); handle = mine;
        from_here(FROM_THERE, ENOSPC, "write"); assert(step("put -NOT")); cpu.bx = (uint16_t)mine; assert(!dos(0x68, 0)); no_more();
        assert(all("put -YET,close")); IS(S, "SAVE01.SAV", "MINE-TOO-NOT-YET"); GONE(S, "SAVE01.SAV.other"); }
    afresh(1); assert(all("create DARKRUN.GFF,put RUNS")); from_here(FROM_THERE, ENOSPC, "write"); assert(step("put -ON")); cpu.bx = (uint16_t)handle;
    no_more(); assert(!dos(0x68, 0)); IS(S, "DARKRUN.GFF", "RUNS-ON");
    cpu.bx = 40; assert(dos(0x68, 0) && cpu.ax == 6);
    /* no memory for what the game writes: nobody to ask, and the write and the close both say so; a player tries again; or gives up */
    for (int who = 0; who < 3; who++) {
        afresh(1); put(S, "SAVE01.SAV", "BEFORE"); assert(all("create SAVE01.SAV")); g_save_refused = who == 1 ? player : who ? gives_up : NULL;
        from_here(who == 1 ? ONCE : FROM_THERE, ENOMEM, "realloc"); int wrote = step("put MINE"), shut = step("close"); no_more();
        assert(hit && wrote == (who == 1) && shut == (who > 0) && asked == (who > 0)); IS(S, "SAVE01.SAV", who == 1 ? "MINE" : "BEFORE");
        g_save_refused = NULL; assert(all(SAVING)); IS(S, "SAVE01.SAV", "Game_1");
    }
    /* ... nor is a player asked about a file that is no save's size, or where none can be: the game is told */
    afresh(1); put(S, "SAVE01.SAV", "BEFORE"); assert(all("create SAVE01.SAV,put MINE")); g_save_refused = player; asked = 0;
    cpu.ah = 0x42; cpu.al = 0; cpu.bx = (uint16_t)handle; cpu.cx = 0x4000; cpu.dx = 0; dos_service(&cpu); assert(!step("put FAR") && !step("close") && !asked); IS(S, "SAVE01.SAV", "BEFORE");
    assert(all("create SAVE01.SAV,put MINE")); g_save_refused = nobody; from_here(ONCE, ENOSPC, TO_DISK); assert(!step("close")); no_more(); IS(S, "SAVE01.SAV", "BEFORE"); g_save_refused = NULL;
    /* the window is shut while a save is refused: the player's answer counts, and once nobody can be asked the program waits for none */
    afresh(1); put(S, "SAVE01.SAV", "BEFORE"); assert(all("create SAVE01.SAV,put MINE")); g_save_refused = leaving; from_here(ONCE, ENOSPC, TO_DISK);
    assert(step("close") && asked == 1); no_more(); IS(S, "SAVE01.SAV", "MINE"); { const char *which; assert(!dos_ends(&which)); } g_ending = 0;
    /* ... and one who tries again gets the save, though the game needs some calls yet to make it: the program waits for those, no longer */
    for (int memory = 0; memory < 2; memory++) {
        const char *which; int waits = 0;
        afresh(1); put(S, "SAVE01.SAV", "BEFORE"); g_save_refused = leaves; asked = 0;
        if (memory) assert(step("create SAVE01.SAV"));
        from_here(FROM_THERE, memory ? ENOMEM : EIO, memory ? "realloc" : AT_THE_FOLDER);
        for (int i = memory; i < 5; i++) { static const char *const S1[] = { "create SAVE01.SAV", "close", "write SAVE01.SAV", "put MINE", "close" };
            if (memory && (i == 1 || i == 2)) continue;
            assert(step(S1[i]) && asked == 1); if (i < 4) { assert(dos_ends(&which) && strstr(which, "SAVE01.SAV")); waits++; } }
        assert(waits && !dos_ends(&which)); no_more(); IS(S, "SAVE01.SAV", "MINE"); g_ending = 0;
    }
    assert(all("create SAVE01.SAV,put LATER")); g_save_refused = gone; from_here(FROM_THERE, ENOSPC, TO_DISK);
    assert(!step("close") || asked == 1); no_more(); IS(S, "SAVE01.SAV", "MINE"); g_ending = 0; g_save_refused = NULL;
    /* the game as it runs, deleted, replaced or written by another program: all of it is there again at the game's next write, at its
     * close and at a rename; and a write by itself is one write (Windows' dates too) */
    static const char *const THEN[] = { "top,put a", "close", "close,write DARKRUN.GFF,put a", "close,rename DARKRUN.GFF SAVE02.SAV" };
    for (int how = 0; how < 3; how++) for (int then = 0; then < N(THEN); then++) {
        afresh(1); assert(all("create DARKRUN.GFF,put AAAAABBBBB")); PATH(at, "%s/DARKRUN.GFF", S);
        if (then > 1) assert(step("close"));
        if (how == 1) put(S, "DARKRUN.GFF", "the-other-game-s"); else if (remove(at)) continue;      /* (Windows: it is open) */
        if (how == 2) put(S, "DARKRUN.GFF", "the-other-game-s");
        assert(all(then > 1 ? THEN[then] + 6 : THEN[then])); IS(S, then == 3 ? "SAVE02.SAV" : "DARKRUN.GFF", then % 2 ? "AAAAABBBBB" : "aAAAABBBBB");
    }
    afresh(1); assert(all("create DARKRUN.GFF,put AAAAABBBBB,close,write DARKRUN.GFF")); mode = ONCE; nth = 9999; calls = 0; only = "write";
    assert(all("put 1,put 2,put 3,close,write DARKRUN.GFF,put 4")); assert(calls == 4); no_more(); IS(S, "DARKRUN.GFF", "423AABBBBB");
    /* ... and it is opened from memory, whatever the disk says of it */
    for (int ways = 0; ways < 3; ways++) for (fault = ONCE; fault <= FROM_THERE; fault++) for (nth = 1; nth < 99; nth++) {
        afresh(1); assert(all("create DARKRUN.GFF,put RUNNING,close"));
        calls = 0; hit = NULL; code = EIO; mode = fault; assert(all(ways == 0 ? "read DARKRUN.GFF,get" : ways == 1 ? "write DARKRUN.GFF,get" : "create DARKRUN.GFF,put RUNNING,top,get") && !strcmp(last, "RUNNING"));
        mode = NONE; if (!hit) break;
    }
    /* ... and made anew for a handle that read the file before the game first wrote there, too */
    afresh(1); put(G, "DARKRUN.GFF", "as-loaded"); assert(all("read DARKRUN.GFF")); { int reads = handle; assert(all("write DARKRUN.GFF,create DARKRUN.GFF,put NEW")); handle = reads; assert(all("get") && !strcmp(last, "NEW")); }
    /* a save made and still empty, renamed: the older one goes only once the new one is there */
    for (fault = ONCE; fault <= FROM_THERE; fault++) for (nth = 1; nth < 200; nth++) {
        afresh(1); put(S, "SAVE01.SAV", "OLDER"); assert(all("create SAVE01.SAV,close"));
        calls = 0; hit = NULL; code = EIO; mode = fault; int moved = step("rename SAVE01.SAV SAVE02.SAV"); mode = NONE;
        assert(moved ? !get(S, "SAVE01.SAV") && get(S, "SAVE02.SAV") : has(S, "OLDER", NULL) && (fault == FROM_THERE || !get(S, "SAVE02.SAV")));
        if (!hit) { assert(moved); break; }
    }
    /* the game ends with an error in the middle of a save: that is none */
    afresh(1); put(S, "SAVE01.SAV", "BEFORE"); assert(all("create SAVE01.SAV,close,write SAVE01.SAV,put 11")); dos_close_all(1); IS(S, "SAVE01.SAV", "BEFORE");
    /* the game as it runs is there to be read as the game writes it, and it is no save of the game folder's */
    for (int in_s = 0; in_s < 2; in_s++) for (int made = 0; made < 2; made++) {
        afresh(1); put(G, "DARKRUN.GFF", "as-loaded"); if (in_s) put(S, "DARKRUN.GFF", "as-loaded");
        assert(all(made ? "create DARKRUN.GFF,put NOW-PLAYED" : "write DARKRUN.GFF,put NOW-PLAYED"));
        { PATH(at, "%s/DARKRUN.GFF", S); assert(!utime(at, NULL)); }
        IS(S, "DARKRUN.GFF", "NOW-PLAYED"); IS(G, "DARKRUN.GFF", "as-loaded");
        int playing = handle; assert(all("read DARKRUN.GFF,get,close") && !strcmp(last, "NOW-PLAYED")); handle = playing;
        assert(all("put -ON,close")); IS(S, "DARKRUN.GFF", "NOW-PLAYED-ON");
    }
    afresh(0); put(G, "DARKRUN.GFF", "as-loaded"); assert(all("write DARKRUN.GFF,put NOW-PLAYED")); IS(G, "DARKRUN.GFF", "NOW-PLAYED"); assert(step("close"));
#ifndef _WIN32
    /* a save through a link is one, whoever reads it */
    afresh(1); put(G, "FAR.SAV", "BEFORE"); { PATH(at, "%s/SAVE01.SAV", S); assert(!symlink("../G/FAR.SAV", at)); }
    assert(all("create SAVE01.SAV,close,read SAVE01.SAV,get,close") && !*last); assert(all("write SAVE01.SAV,put NEW,read SAVE01.SAV,get,close") && !strcmp(last, "NEW"));
    /* the running game in the file that a link leads to, but for the game folder's */
    for (int games = 0; games < 2; games++) {
        afresh(1); put(G, games ? "DARKRUN.GFF" : "FAR.GFF", "as-loaded");
        { PATH(at, "%s/DARKRUN.GFF", S); assert(!symlink(games ? "../G/DARKRUN.GFF" : "../G/FAR.GFF", at)); }
        assert(all("write DARKRUN.GFF,put NOW-PLAYED")); IS(S, "DARKRUN.GFF", "NOW-PLAYED"); IS(G, games ? "DARKRUN.GFF" : "FAR.GFF", games ? "as-loaded" : "NOW-PLAYED");
        assert(step("close"));
    }
#endif
    /* another program saves in the slot in the moment it is deleted: that one isn't */
    afresh(1); put(S, "SAVE01.SAV", "BEFORE"); mode = fault = OTHER; nth = 1; calls = 0; only = RENAMING; hit = NULL;
    assert(!all("delete SAVE01.SAV") && hit); mode = NONE; only = NULL; IS(S, "SAVE01.SAV", ANOTHERS);
    /* ... or writes in the very file, as long as it was */
    afresh(1); put(S, "SAVE01.SAV", "BEFORE"); assert(all("create SAVE01.SAV,put MINE"));
    { PATH(at, "%s/SAVE01.SAV", S); FILE *f = fopen(at, "r+b"); assert(f); fputs("AFTER!", f); fclose(f); }
    assert(all("close")); IS(S, "SAVE01.SAV", "MINE"); IS(S, "SAVE01.SAV.other", "AFTER!");
    /* a save that is new and fails leaves nothing */
    afresh(1); assert(all("create SAVE01.SAV,close,write SAVE01.SAV,put 12"));
    own_of(handle)->broken = 1; assert(!all("close")); GONE(S, "SAVE01.SAV"); assert(!has(S, NULL, NULL));
    /* two handles on one save are one file: its place is each handle's own but for a duplicate's, and both see what is written */
    afresh(1); put(S, "SAVE01.SAV", "abcdef");
    assert(all("write SAVE01.SAV")); int a = handle; assert(all("write SAVE01.SAV,put XY")); int b = handle;
    handle = a; assert(all("get") && !strcmp(last, "XYcdef"));
    cpu.bx = (uint16_t)b; assert(!dos(0x45, 0)); int c = cpu.ax; handle = c; assert(all("put Z,close"));
    IS(S, "SAVE01.SAV", "XYZdef"); handle = b; assert(all("put W,close")); handle = a; assert(all("close")); IS(S, "SAVE01.SAV", "XYZWef");
    /* a save made anew while another handle has it is emptied for both */
    afresh(1); put(S, "SAVE01.SAV", "abcdef"); assert(all("read SAVE01.SAV")); a = handle; assert(all("create SAVE01.SAV,put xy")); b = handle;
    handle = a; assert(all("get") && !strcmp(last, "xy") && all("close")); handle = b; assert(all("close")); IS(S, "SAVE01.SAV", "xy");
    /* a save made empty, and another program's there since: that one is what is read, and what is written is kept beside it */
    afresh(1); assert(all("create SAVE01.SAV,close")); put(S, "SAVE01.SAV", "THEIR OWN"); assert(all("read SAVE01.SAV,get,close") && !strcmp(last, "THEIR OWN"));
    afresh(1); assert(all("create SAVE01.SAV,close")); put(S, "SAVE01.SAV", "THEIR OWN"); assert(all("write SAVE01.SAV,put MINE,close"));
    IS(S, "SAVE01.SAV", "MINE"); IS(S, "SAVE01.SAV.other", "THEIR OWN");
    /* ... also if the game reads theirs in between, which is there or not: what it writes is a save it began empty */
    for (int before = 0; before < 2; before++) {
        afresh(1); if (before) put(S, "SAVE01.SAV", "BEFORE"); assert(all("create SAVE01.SAV,close")); put(S, "SAVE01.SAV", "THEIR OWN");
        assert(all("read SAVE01.SAV,get,close") && !strcmp(last, "THEIR OWN") && all("read SAVE01.SAV,get,close") && !strcmp(last, "THEIR OWN") && all("write SAVE01.SAV,put MINE,close"));
        IS(S, "SAVE01.SAV", "MINE"); IS(S, "SAVE01.SAV.other", "THEIR OWN");
    }
    afresh(1); put(S, "SAVE01.SAV", "BEFORE"); assert(all("create SAVE01.SAV,close")); { PATH(at, "%s/SAVE01.SAV", S); assert(!remove(at)); }
    assert(!step("read SAVE01.SAV") && cpu.ax == 2 && all("write SAVE01.SAV,put MINE,close")); IS(S, "SAVE01.SAV", "MINE");
    /* a program that makes one file of two equal ones finds the save and the running game, just after a save: the save stays as it is */
    for (int way = 0; way < 5; way++) for (int then = 0; then < 4; then++) {
        static const char *const NEXT[] = { "put -ON", "put -ON,close", "close,write DARKRUN.GFF,put LATER", "close,create DARKRUN.GFF,put LATER" };
        PATH(runs, "%s/DARKRUN.GFF", S); PATH(slot, "%s/SAVE01.SAV", S); PATH(third, "%s/BACKUP.GFF", S);
        afresh(1); assert(all("create DARKRUN.GFF,put PLAYING")); int playing = handle; assert(all("create SAVE01.SAV,put PLAYING,close")); handle = playing;
        if (way == 3) { if (one_file(runs, third)) continue; }                   /* (a second name of the running game's own) */
        else if (way == 2) { if (remove(runs) || a_link("SAVE01.SAV", runs)) continue; }        /* (Windows: it is open, or there are none) */
        else if (way == 4) { if (remove(slot) || a_link("DARKRUN.GFF", slot)) continue; }
        else { if (remove(way ? runs : slot) || one_file(way ? slot : runs, way ? runs : slot)) continue; }
        assert(all(NEXT[then])); if (way != 3) IS(S, "SAVE01.SAV", "PLAYING"); else IS(S, "BACKUP.GFF", "PLAYING");
        IS(S, "DARKRUN.GFF", then < 2 ? "PLAYING-ON" : then == 2 ? "LATERNG" : "LATER"); GONE(S, "DARKRUN.GFF.other");
        if (then != 1) assert(all("put !,close")); IS(S, "DARKRUN.GFF", then == 0 ? "PLAYING-ON!" : then == 1 ? "PLAYING-ON" : then == 2 ? "LATER!G" : "LATER!");
    }
    /* ... or at any moment inside a write of the running game: only in the instant between the last look and the write is it both's */
    for (int n = 1, end = 0; !end; n++) {
        afresh(1); assert(all("create DARKRUN.GFF,put PLAYING")); int playing = handle; assert(all("create SAVE01.SAV,put PLAYING,close")); handle = playing;
        at_nth = one_of_two; nth_left = n; nth_was = "";
        assert(all("put -ON")); end = at_nth != NULL; at_nth = NULL;
        if (!strstr("lseek ftruncate write", nth_was) || !nth_was[0]) IS(S, "SAVE01.SAV", "PLAYING");
        assert(all("put !,close")); IS(S, "DARKRUN.GFF", "PLAYING-ON!"); assert(end || n < 40);
    }
    /* such a link among the saves that was there before the game opened either (9O1): each is a file of its own from the first change of one */
    static const struct { const char *at, *to, *steps, *keeps; } LINKS[] = {
        { "DARKRUN.GFF", "SAVE01.SAV", "create DARKRUN.GFF,put LATER,close", "SAVE01.SAV" }, { "DARKRUN.GFF", "SAVE01.SAV", "write DARKRUN.GFF,put LATER,close", "SAVE01.SAV" },
        { "SAVE01.SAV", "DARKRUN.GFF", "create DARKRUN.GFF,put LATER,close", "SAVE01.SAV" }, { "SAVE01.SAV", "DARKRUN.GFF", "write DARKRUN.GFF,put LATER,close", "SAVE01.SAV" },
        { "SAVE02.SAV", "SAVE01.SAV", "create SAVE02.SAV,put LATER,close", "SAVE01.SAV" }, { "SAVE02.SAV", "SAVE01.SAV", "write SAVE02.SAV,put LATER,close", "SAVE01.SAV" },
        { "SAVE02.SAV", "SAVE01.SAV", "create SAVE01.SAV,put LATER,close", "SAVE02.SAV" }, { "SAVE02.SAV", "SAVE01.SAV", "delete SAVE01.SAV", "SAVE02.SAV" },
        { "SAVE02.SAV", "SAVE01.SAV", "rename SAVE01.SAV SAVE03.SAV", "SAVE02.SAV" }, { "SAVE02.SAV", "SAVE01.SAV", "delete SAVE02.SAV", "SAVE01.SAV" },
        { "SAVE02.SAV", "SAVE01.SAV", "lock SAVE02.SAV,create SAVE01.SAV,put LATER,close", "SAVE02.SAV" } };
    for (size_t i = 0; i < 2 * sizeof LINKS / sizeof *LINKS; i++) {
        int k = (int)(i / 2), saves = i & 1;
        const char *where = saves ? S : G;
        afresh(saves); put(where, LINKS[k].to, "SAVED"); { PATH(at, "%s/%s", where, LINKS[k].at); if (a_link(LINKS[k].to, at)) continue; }
        assert(all(LINKS[k].steps)); IS(where, LINKS[k].keeps, "SAVED");
        for (int fault = ONCE; fault <= FROM_THERE; fault++) for (int n = 1; ; n++) {     /* (whatever call fails meanwhile) */
            afresh(saves); put(where, LINKS[k].to, "SAVED"); { PATH(at, "%s/%s", where, LINKS[k].at); assert(!a_link(LINKS[k].to, at)); }
            from_here(fault, EIO, NULL); nth = n; all(LINKS[k].steps); no_more();
            IS(where, LINKS[k].keeps, "SAVED");
            if (!hit) break;
        }
    }
    /* what is open when the game ends is closed as DOS does it; when the program is only shut, a save half written is not kept */
    afresh(1); put(S, "SAVE01.SAV", "BEFORE"); assert(all("create SAVE01.SAV,put WHOLE")); if (!setjmp(stopped)) dos(0x4C, 0); IS(S, "SAVE01.SAV", "WHOLE");
    assert(all("create SAVE01.SAV,put HALF")); restart(); IS(S, "SAVE01.SAV", "WHOLE"); assert(has(S, NULL, NULL) == 1);
    /* a read-only save can be loaded, by a game that opens it to write too, and not written, replaced or deleted */
    afresh(1); put(S, "SAVE01.SAV", "LOCKED"); assert(all("lock SAVE01.SAV,write SAVE01.SAV,get") && !strcmp(last, "LOCKED"));
    assert(!step("put NO")); step("close"); assert(!step("create SAVE01.SAV") && !step("delete SAVE01.SAV")); IS(S, "SAVE01.SAV", "LOCKED");
    /* ... but a player is asked, and may unlock it: at the close, as the games take a write or a create that fails in their own ways */
    for (int i = 0; i < 4; i++) {
        afresh(1); put(S, "SAVE01.SAV", "LOCKED"); assert(step("lock SAVE01.SAV")); g_save_refused = i & 1 ? unlocks : gives_up; asked = 0;
        assert(all("write SAVE01.SAV,get,close") && !asked && all(i & 2 ? "create SAVE01.SAV,put NEWER!,close" : "write SAVE01.SAV,put NEWER!,close") && asked == 1);
        IS(S, "SAVE01.SAV", i & 1 ? "NEWER!" : "LOCKED"); g_save_refused = NULL;
    }
    /* the saves folder is gone (its drive went off): nothing is read from the game folder in its place, and nothing is lost */
    afresh(1); put(G, "SAVE01.SAV", "OLDER"); { PATH(off, "%s/off", top); assert(!rename(S, off));
        assert(!step("read SAVE01.SAV") && cpu.ax == 5 && !step("create SAVE01.SAV") && !step("delete SAVE01.SAV") && !step("list"));
        assert(!rename(off, S)); }
    assert(all("read SAVE01.SAV,get,close") && !strcmp(last, "OLDER"));
    snprintf(off, sizeof off, "%s/off", top); assert(!rename(S, off)); g_save_refused = comes_back; asked = 0;
    assert(all(SAVING) && asked == 1); g_save_refused = NULL; IS(S, "SAVE01.SAV", "Game_1");
    /* the room the game is told of is the drive's */
    cpu.dx = 0; cpu.ah = 0x36; dos_service(&cpu); assert(cpu.bx <= 0x7FFF);
#ifndef _WIN32
    struct statvfs v; assert(!statvfs(S, &v));
    unsigned long long left = (unsigned long long)v.f_bavail * v.f_frsize / 32768;
    assert(left > 0x7FFF ? cpu.bx == 0x7FFF : cpu.bx <= left + 64 && cpu.bx + 64 >= left);
    /* the player's save01.sav, or a link; and another program puts a SAVE01.SAV there as the game saves: DOS's name leads to that one,
     * and there the game's save goes. Theirs is kept beside it, and what the name led to before stays */
    for (int is_link = 0; is_link < 2; is_link++) for (int then = 0; then < 3; then++) {
        afresh(1); PATH(at, "%s/SAVE01.SAV", S);
        if (is_link) { put(G, "FAR.SAV", "BEFORE"); assert(!symlink("../G/FAR.SAV", at)); } else put(S, "save01.sav", "BEFORE");
        assert(all(then == 1 ? "create SAVE01.SAV,put MI" : "create SAVE01.SAV,close")); if (is_link) assert(!unlink(at)); put(S, "SAVE01.SAV", "THEIR OWN");
        if (then == 2) assert(all("read SAVE01.SAV,get,close") && !strcmp(last, "THEIR OWN"));
        assert(all(then == 1 ? "put NE,close" : "write SAVE01.SAV,put MINE,close")); IS(S, "SAVE01.SAV", "MINE"); IS(S, "SAVE01.SAV.other", "THEIR OWN");
        IS(is_link ? G : S, is_link ? "FAR.SAV" : "save01.sav", "BEFORE"); assert(all("read SAVE01.SAV,get,close") && !strcmp(last, "MINE"));
    }
    /* another program saves in the slot in the instant before ours takes its place, and that step fails: theirs stays */
    afresh(1); put(S, "SAVE01.SAV", "BEFORE"); world = &WORLDS[3]; fault = OTHER; assert(all("create SAVE01.SAV,put MINE")); before_swap = other_program;
    from_here(ONCE, EIO, RENAMING); assert(!step("close") && hit); no_more(); IS(S, "SAVE01.SAV", ANOTHERS); assert(has(S, NULL, NULL) == 1);
    /* dsun.ini, where a second game writes its line in that instant: both lines are there */
    { PATH(at, "%s/dsun.ini", G); afresh(1); put(G, "dsun.ini", "ds1=/games/one\n# mine\n"); before_swap = other_game_zooms;
      assert(ini_set(at, "window", "960x720")); const char *t = strchr(get(G, "dsun.ini"), '\n'); assert(!before_swap && !strcmp(t, "\nds1=/games/one\n# mine\nzoom=4\nwindow=960x720\n")); assert(has(G, NULL, NULL) == 1); }
    /* a note that is a link: what it leads to stays as it is */
    afresh(1); put(G, "SAVE01.SAV", "OLD"); put(S, "SAVE03.SAV", "3 1000000000\n"); { PATH(at, "%s/SAVE01.SAV.deleted", S); assert(!symlink("SAVE03.SAV", at)); }
    assert(!all("delete SAVE01.SAV")); IS(S, "SAVE03.SAV", "3 1000000000\n");
    /* names that differ only in case: one deleted or renamed, the other isn't in its place */
    for (int i = 0; i < 2; i++) {
        afresh(1); put(S, "SAVE01.SAV", "BIG"); put(S, "save01.sav", "small");
        assert(all(i ? "rename SAVE01.SAV SAVE02.SAV" : "delete SAVE01.SAV") && !step("read SAVE01.SAV") && cpu.ax == 2);
        IS(S, "save01.sav.other", "small");
    }
    /* a save that is one file with another (a backup made of links, a program that looks for duplicates) */
    static const char *WAYS[] = { "create SAVE01.SAV,put NEW,close", "write SAVE01.SAV,put NEW,close", "lock SAVE01.SAV" };
    for (int i = 0; i < 3; i++) {
        struct stat st;
        afresh(1); put(S, "SAVE01.SAV", "SAME"); { PATH(at, "%s/SAVE01.SAV", S); PATH(copy, "%s/BACKUP", G); assert(!link(at, copy)); }
        assert(all(WAYS[i])); IS(G, "BACKUP", "SAME"); { PATH(copy, "%s/BACKUP", G); assert(!stat(copy, &st) && (st.st_mode & S_IWUSR)); }
        IS(S, "SAVE01.SAV", i == 0 ? "NEW" : i == 1 ? "NEWE" : "SAME");
    }
    /* a save only its owner may read stays so */
    afresh(1); put(S, "SAVE01.SAV", "MINE"); { PATH(at, "%s/SAVE01.SAV", S); struct stat st; assert(!chmod(at, 0600));
        assert(all(SAVING) && !stat(at, &st) && (st.st_mode & 0777) == 0600); }
    /* saves that are links in a row: the game saves in one of them, and the others stay, however they stand in the folder */
    static const char *ROW[] = { "SAVE01.SAV", "SAVE02.SAV", "SAVE03.SAV", "SAVE04.SAV" };
    static const int ORDERS[][3] = { { 1, 2, 3 }, { 1, 3, 2 }, { 2, 1, 3 }, { 2, 3, 1 }, { 3, 1, 2 }, { 3, 2, 1 } };
    for (int order = 0; order < N(ORDERS); order++) for (int k = 0; k < 4; k++) {
        char steps[80];
        afresh(1); put(S, ROW[0], "MONTHS");
        for (int i = 0; i < 3; i++) { PATH(at, "%s/%s", S, ROW[ORDERS[order][i]]); assert(!symlink(ROW[ORDERS[order][i] - 1], at)); }
        snprintf(steps, sizeof steps, "create %s,put NEW,close", ROW[k]);
        assert(all(steps) && has(S, NULL, NULL) == 4);
        for (int i = 0; i < 4; i++) IS(S, ROW[i], i == k ? "NEW" : "MONTHS");
    }
    /* a slot leads to another folder, straight or by a second one, and there the next slot is a link to the same file (#446): with every
     * call failing in turn, too, that one stays */
    { PATH(far, "%s/far", top); PATH(mid, "%s/mid", top); assert(!mkdir(far, 0755) && !mkdir(mid, 0755));
      static const char *WAY[][3] = { { "", "../far/SAVE01.SAV", "SAVE01.SAV" }, { "../far/SAVE01.SAV", "../mid/SAVE01.SAV", "SAVE01.SAV" },
                                      { "../far/SAVE01.SAV", "../mid/SAVE01.SAV", "../far/SAVE01.SAV" } };
      for (int w = 0; w < N(WAY); w++) for (int runs = 0; runs < 2; runs++) for (int n = 0; ; n++) {
        const char *name = runs ? "DARKRUN.GFF" : "SAVE01.SAV", *second = w ? mid : far;
        char to[100], steps[80];
        restart(); empty(far); empty(mid); afresh(1); put(far, name, "MONTHS");
#define LINK(folder, slot, leads) do { snprintf(to, sizeof to, "%s", leads); char *is = strstr(to, "SAVE01.SAV"); if (runs && is) strcpy(is, name); PATH(at, "%s/%s", folder, slot); assert(!symlink(to, at)); } while (0)
        if (w) LINK(mid, name, WAY[w][0]);
        LINK(S, name, WAY[w][1]); LINK(second, "SAVE02.SAV", WAY[w][2]);
        snprintf(steps, sizeof steps, "create %s,put LATER,close", name);
        if (n) { from_here(ONCE, EIO, NULL); nth = n; }
        int told = all(steps); no_more();
        if (n && !hit) break;
        IS(second, "SAVE02.SAV", "MONTHS");
        if (told && !(runs && n)) IS(far, name, "LATER");
        if (!n) assert(told && has(far, NULL, NULL) == 1 + !w);
      }
      restart(); empty(far); empty(mid); assert(!rmdir(far) && !rmdir(mid)); }
    /* a slot that only the game folder has is a link to the save that is written, deleted or renamed, or to where that one leads (#454): it
     * stays, with every call failing in turn too, and the game folder isn't written. One the saves folder has, or notes as deleted, gets none */
    { PATH(far, "%s/far", top); assert(!mkdir(far, 0755));
      static const char *CHANGE[] = { "create SAVE01.SAV,put LATER,close", "delete SAVE01.SAV", "rename SAVE01.SAV SAVE05.SAV", "create DARKRUN.GFF,put LATER,close" };
      for (int way = 0; way < 3; way++) for (int c = 0; c < N(CHANGE); c++) for (int n = 0; ; n++) {
        const char *name = c == 3 ? "DARKRUN.GFF" : "SAVE01.SAV"; char to[100]; struct stat st;
        restart(); empty(far); afresh(1); put(way ? far : S, name, "MONTHS");
        PATH(one, "%s/%s", S, name); PATH(two, "%s/save02.sav", G);
        if (way) { snprintf(to, sizeof to, "../far/%s", name); assert(!symlink(to, one)); }
        snprintf(to, sizeof to, "../%s/%s", way == 1 ? "far" : "S", name); assert(!symlink(to, two));
        if (n) { from_here(ONCE, EIO, NULL); nth = n; }
        int told = all(CHANGE[c]); no_more();
        if (n && !hit) break;
        if (n) restart();
        assert(!lstat(two, &st) && S_ISLNK(st.st_mode));
        assert(all("read SAVE02.SAV,get,close") && !strcmp(last, "MONTHS"));
        if (!n) { assert(told); IS(S, "SAVE02.SAV", "MONTHS"); }
      }
      restart(); empty(far); assert(!rmdir(far));
      afresh(1); put(S, "SAVE01.SAV", "MONTHS"); put(S, "SAVE02.SAV", "WEEKS"); { PATH(two, "%s/SAVE02.SAV", G); assert(!symlink("../S/SAVE01.SAV", two)); }
      assert(all("create SAVE01.SAV,put LATER,close")); IS(S, "SAVE02.SAV", "WEEKS");
      assert(all("delete SAVE02.SAV,create SAVE01.SAV,put LATER,close") && !step("read SAVE02.SAV")); }
    /* a slot leads to a file by way of another slot of that folder: both stay */
    { PATH(far, "%s/far", top); assert(!mkdir(far, 0755)); afresh(1); put(far, "MINE.SAV", "MONTHS");
      PATH(second, "%s/SAVE02.SAV", far); PATH(at, "%s/SAVE01.SAV", S); assert(!symlink("MINE.SAV", second) && !symlink("../far/SAVE02.SAV", at));
      assert(all("create SAVE01.SAV,put LATER,close")); IS(S, "SAVE01.SAV", "LATER"); IS(far, "SAVE02.SAV", "MONTHS"); IS(far, "MINE.SAV", "MONTHS");
      restart(); empty(far); assert(!rmdir(far)); }
    /* one slot leads to a drive that is off: the game starts, loads, saves and deletes the others all the same */
    static const char *GOES_ON[] = { "create DARKRUN.GFF,put NOW-PLAYED,close", "create SAVE01.SAV,close,write SAVE01.SAV,put NEW,close", "create SAVE05.SAV,put NEW,close",
                                     "rename SAVE02.SAV SAVE04.SAV", "delete SAVE01.SAV" };
    for (int own = 0; own < 2; own++) for (int i = 0; i < N(GOES_ON); i++) {
        afresh(own); put(own ? S : G, "SAVE01.SAV", "MONTHS"); put(own ? S : G, "SAVE02.SAV", "WEEKS"); put(own ? S : G, "DARKRUN.GFF", "as-loaded");
        PATH(at, "%s/SAVE03.SAV", own ? S : G); struct stat st; assert(!symlink("../off/SAVE03.SAV", at)); assert(all(GOES_ON[i]) && !lstat(at, &st));
    }
    /* the game as it runs, by way of a save, or a save by way of it, in a file outside: that stays the save */
    for (int i = 0; i < 2; i++) {
        afresh(1); put(G, i ? "DARKRUN.GFF" : "FAR.BIN", "MONTHS"); PATH(run, "%s/DARKRUN.GFF", S); PATH(save, "%s/SAVE01.SAV", S);
        assert(!symlink(i ? "DARKRUN.GFF" : "../G/FAR.BIN", save) && !symlink(i ? "../G/DARKRUN.GFF" : "SAVE01.SAV", run));
        assert(all("create DARKRUN.GFF,put NOW-PLAYED,close")); IS(S, "SAVE01.SAV", "MONTHS"); IS(S, "DARKRUN.GFF", "NOW-PLAYED");
    }
    /* a save that is a link to a drive of the player's is written there */
    afresh(1); { PATH(far, "%s/far", top); mkdir(far, 0755); put(far, "MINE.SAV", "FAR"); PATH(at, "%s/SAVE01.SAV", S); assert(!symlink("../far/MINE.SAV", at));
        assert(all(SAVING)); IS(far, "MINE.SAV", "Game_1"); struct stat st; assert(!lstat(at, &st) && S_ISLNK(st.st_mode));
        PATH(off, "%s/off", top); assert(!rename(far, off)); assert(!step("read SAVE01.SAV") && cpu.ax == 5 && !step("create SAVE01.SAV") && cpu.ax == 5);
        assert(!rename(off, far)); empty(far); assert(!rmdir(far)); }
#endif
}

int main(void)
{
#ifdef _WIN32
    char temp[MAX_PATH]; GetTempPathA(sizeof temp, temp);
    snprintf(top, sizeof top, "%sown_saves.%lu", temp, (unsigned long)GetCurrentProcessId());
#else
    const char *temp = getenv("TMPDIR");
    snprintf(top, sizeof top, "%s/own_saves.%d", temp ? temp : "/tmp", (int)getpid());
#endif
    snprintf(G, sizeof G, "%s/G", top); snprintf(S, sizeof S, "%s/S", top);
    assert(!mkdir(top, 0755) && !mkdir(G, 0755) && !mkdir(S, 0755));
    g_game_dir = G;
    cpu.mem = calloc(1, MEM_SIZE); assert(cpu.mem);
    for (unsigned i = 0; i < DS_CODE_N; i++) code_base[i] = (DS_CODE_LO + i) << 4;
    dos_init(&cpu);
    one_by_one();
    read_back();
    for (asks = 0; asks < 2; asks++, g_save_refused = player) for (int w = 0; w < N(WORLDS); w++) for (int p = 0; p < N(PLAYS); p++) every_fault(&WORLDS[w], PLAYS[p]);
    restart(); empty(G); empty(S); rmdir(G); rmdir(S); rmdir(top);
    if (faults) { fprintf(stderr, "own saves: %d of %d faults broke a promise\n", faults, tried); return 1; }
    printf("own saves tests passed (%d faults)\n", tried);
    return 0;
}
