/*
 * dos.c - INT 21h: files, memory, the clock, and the rest of what DOS does
 * for a game.
 *
 * Files are the game folder's (g_game_dir), found without regard to case so
 * the same build runs on Windows and Linux. Memory is real MCB chains in guest
 * memory, as DOS keeps them, because Borland's start-up and heap read them.
 */
#include "wide.h"
#include "ivt.h"
#include "safe_names.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#ifdef _WIN32
#include <io.h>
#include <windows.h>
#endif
#ifndef O_BINARY
#define O_BINARY 0      /* Windows (MinGW) opens files in text mode unless told: a Ctrl-Z ends a read, LF becomes CR LF */
#endif
#include <strings.h>

#define MAXF 64
static int g_files[MAXF];          /* host descriptors, -1 = free */
static char g_dta_seg_off_set;
static uint16_t g_dta_seg, g_dta_off;
static uint16_t g_psp;
void dos_set_psp(uint16_t psp) { g_psp = psp; }

/* Upper memory for the mod's helper: it links the upper memory blocks in,
 * asks for "high only, best fit", and allocates its ring and its panel
 * there. The blocks are the game's (GameDesc.umb, from the image's layout:
 * what the overlays leave below the BIOS area, and the HMA); each is given
 * out from its start, and nothing is ever given back (the helper keeps
 * what it takes). The strategy and link are remembered as DOS would. */
static uint8_t g_strategy, g_umb_link;
static uint16_t g_umb_used[8];

static int umb_block(uint16_t seg)              /* the block a segment is in, or -1 */
{
    for (int i = 0; i < g_game->numb && i < 8; i++)
        if (seg >= g_game->umb[i][0] && seg < g_game->umb[i][0] + g_game->umb[i][1]) return i;
    return -1;
}
static uint8_t g_last_error;

/* What the helper has not taken of the first upper block (not the HMA): from now on it is the game's
 * big far-heap blocks' (code_names.c), and the helper gets no more there. 0: none. */
int dos_umb_rest(uint16_t *start, uint16_t *paras)
{
    for (int i = 0; i < g_game->numb && i < 8; i++) {
        if (g_game->umb[i][0] == 0xFFFF) continue;
        if (g_game->umb[i][1] <= g_umb_used[i]) return 0;
        *start = (uint16_t)(g_game->umb[i][0] + g_umb_used[i]);
        *paras = (uint16_t)(g_game->umb[i][1] - g_umb_used[i]);
        g_umb_used[i] = g_game->umb[i][1];
        return 1;
    }
    return 0;
}

/* The date and time the game sees (it seeds its dice from them): the
 * computer's, or, with DS_CLOCK=<seconds since 1970>, that moment plus the
 * time the program has run, in UTC, so two runs with the same script roll
 * the same dice (the regression tests and the DOSBox comparison). */
static void dos_clock(struct tm *out, unsigned *hundredths)
{
    static int fixed = -1; static long long base;
    if (fixed < 0) { const char *c = getenv("DS_CLOCK"); fixed = c && *c; if (fixed) base = atoll(c); }
    uint64_t us = host_us();
    if (fixed) {
        time_t t = (time_t)(base + (long long)(us / 1000000));
        struct tm *tm = gmtime(&t); *out = *tm;
    } else {
        time_t t = time(NULL);
        struct tm *tm = localtime(&t); *out = *tm;
    }
    if (hundredths) *hundredths = (unsigned)((us / 10000) % 100);
}

static void set_cf(CPU *cpu, int on)
{
    if (on) cpu->flags |= FLAG_CF; else cpu->flags &= ~FLAG_CF;
}

static void fail(CPU *cpu, uint16_t err)
{
    cpu->ax = err;
    g_last_error = (uint8_t)err;
    set_cf(cpu, 1);
}

/* ---- memory control blocks -------------------------------------------------- */
static uint16_t g_first_mcb;   /* the environment's MCB, the chain's first: 21h paragraphs below the game's PSP */

static void mcb_set(CPU *cpu, uint16_t seg, char sig, uint16_t owner, uint16_t paras)
{
    cpu->mem[seg * 16] = (uint8_t)sig;
    mem_write16(cpu, seg, 1, owner);
    mem_write16(cpu, seg, 3, paras);
}

/* 1 if the chain is whole: from the first block's header, each one's mark is 'M' and its size leads
 * to the next header, higher up and still below the video memory (the chain is conventional memory's:
 * dos_init), until the one marked 'Z'. A program that writes past the end of its block writes over
 * the next header; DOS then answers the memory calls with error 7, "memory control blocks
 * destroyed", and so do the calls here, rather than walk on wherever the sizes lead: round and round
 * for ever (a size that leads past FFFFh, where the sum comes round), or over the game's own data
 * taken for headers. */
static int mcb_whole(CPU *cpu)
{
    uint32_t s = g_first_mcb;
    for (;;) {
        uint8_t mark = cpu->mem[s * 16];
        uint32_t next = s + (cpu->mem[s * 16 + 3] | (uint32_t)cpu->mem[s * 16 + 4] << 8) + 1;
        if (mark == 'Z') return 1;
        if (mark != 'M' || next >= 0xA000) {
            trace("[dos] the memory control blocks are destroyed: the header at %04X has the mark %02X and %u paragraphs\n",
                  (unsigned)s, mark, (unsigned)(next - s - 1));
            return 0;
        }
        s = next;
    }
}

/* Free blocks that lie one after the other become one. 0, and nothing done, if the chain is destroyed. */
static int mcb_merge(CPU *cpu)
{
    if (!mcb_whole(cpu)) return 0;
    uint16_t s = g_first_mcb;
    for (;;) {
        char sig = (char)cpu->mem[s * 16];
        uint16_t own = mem_read16(cpu, s, 1), sz = mem_read16(cpu, s, 3);
        if (sig == 'Z') return 1;
        uint16_t n = (uint16_t)(s + sz + 1);
        if (own == 0 && mem_read16(cpu, n, 1) == 0) {
            char nsig = (char)cpu->mem[n * 16];
            mcb_set(cpu, s, nsig, 0, (uint16_t)(sz + 1 + mem_read16(cpu, n, 3)));
            continue;
        }
        s = n;
    }
}

static void mem_alloc(CPU *cpu)
{
    uint16_t want = cpu->bx, best = 0, s = g_first_mcb, biggest = 0;
    if (!mcb_merge(cpu)) { fail(cpu, 7); return; }
    for (;;) {
        char sig = (char)cpu->mem[s * 16];
        uint16_t own = mem_read16(cpu, s, 1), sz = mem_read16(cpu, s, 3);
        if (own == 0) {
            if (sz >= want && !best) best = s;
            if (sz > biggest) biggest = sz;
        }
        if (sig == 'Z') break;
        s = (uint16_t)(s + sz + 1);
    }
    if (!best) { cpu->bx = biggest; fail(cpu, 8); return; }
    char sig = (char)cpu->mem[best * 16];
    uint16_t sz = mem_read16(cpu, best, 3);
    if (sz > want) {
        mcb_set(cpu, best, 'M', g_psp, want);
        mcb_set(cpu, (uint16_t)(best + want + 1), sig, 0, (uint16_t)(sz - want - 1));
    } else mcb_set(cpu, best, sig, g_psp, sz);
    cpu->ax = (uint16_t)(best + 1);
    set_cf(cpu, 0);
}

static void mem_free(CPU *cpu, uint16_t seg)
{
    mem_write16(cpu, (uint16_t)(seg - 1), 1, 0);
    mcb_merge(cpu);                             /* (DOS frees a block by its own header alone: free it is, chain whole or not) */
    set_cf(cpu, 0);
}

static void mem_resize(CPU *cpu)
{
    uint16_t seg = cpu->es, mcb = (uint16_t)(seg - 1), want = cpu->bx;
    if (!mcb_merge(cpu)) { fail(cpu, 7); return; }
    char sig = (char)cpu->mem[mcb * 16];
    uint16_t sz = mem_read16(cpu, mcb, 3);
    if (want <= sz) {
        if (want < sz) {
            mcb_set(cpu, mcb, 'M', mem_read16(cpu, mcb, 1), want);
            mcb_set(cpu, (uint16_t)(mcb + want + 1), sig, 0, (uint16_t)(sz - want - 1));
            mcb_merge(cpu);
        }
        set_cf(cpu, 0);
        return;
    }
    uint16_t n = (uint16_t)(mcb + sz + 1);
    uint16_t avail = sz;
    if (sig != 'Z' && mem_read16(cpu, n, 1) == 0) avail = (uint16_t)(sz + 1 + mem_read16(cpu, n, 3));
    /* Not room enough: DOS (and DOSBox) still grows the block as far as it can go, and says so with
     * carry set, AX=8 and that size in BX; the block's header says the same. */
    int short_of = avail < want;
    if (short_of) want = avail;
    char nsig = sig == 'Z' ? 'Z' : (char)cpu->mem[n * 16];
    if (avail > want) {
        mcb_set(cpu, mcb, 'M', mem_read16(cpu, mcb, 1), want);
        mcb_set(cpu, (uint16_t)(mcb + want + 1), nsig, 0, (uint16_t)(avail - want - 1));
    } else if (avail > sz) mcb_set(cpu, mcb, nsig, mem_read16(cpu, mcb, 1), avail);
    if (short_of) { cpu->bx = avail; fail(cpu, 8); return; }
    set_cf(cpu, 0);
}

/* ---- paths -------------------------------------------------------------------------- */
/* A guest's ASCIIZ name into out (n bytes). 0 when it does not end within them: the name cut short
 * would be another file's (a create of a long ...\SAVE1.SAV emptied ...\SAVE1, #239), so the caller
 * refuses it ("path not found", as DOS refuses a path past its limit). */
static int guest_str(CPU *cpu, uint16_t seg, uint16_t off, char *out, int n)
{
    for (int i = 0; i < n; i++) {
        char c = (char)mem_read8(cpu, seg, (uint16_t)(off + i));
        if (i == n - 1 && c) { out[i] = 0; return 0; }
        out[i] = c;
        if (!c) return 1;
    }
    return 0;
}

/* "C:\\DIR\\File.ext" -> a host path inside the game folder, matching case. */
const char *g_cd_dir;          /* --cd: the folder D: shows (the CD-ROM's files; the mod's dos folder for the mod's builds) */
/* Wake of the Ravager with the mod (ds2o): D: is the mod's dos folder, as for Shattered Lands', and
 * the CD is another drive (F:, as the mod's Loader mounts it in DOSBox: dsloader/ravager.py's
 * CD_DRIVE), whose files are g_disc_dir. Without g_disc_dir the CD is D: (g_cd_dir). */
const char *g_disc_dir;
int g_disc_drive = 3;          /* the CD's drive, 0 = A: */

/* Folders of C:\ that stand for host folders elsewhere: the character
 * transfer utility expects both games, as C:\DSUN and C:\RAVAGER. */
static struct { char name[32]; const char *dir; char saves[1400]; } g_mounts[4];   /* (SAVES: its saves' folder, "" for none) */
static int g_nmounts;
void dos_mount(const char *name, const char *dir)
{
    if (g_nmounts < 4) { snprintf(g_mounts[g_nmounts].name, 32, "%s", name); g_mounts[g_nmounts++].dir = dir; }
}

void dos_mount_saves(const char *name, const char *dir)
{
    for (int m = 0; m < g_nmounts; m++)
        if (!strcasecmp(g_mounts[m].name, name)) snprintf(g_mounts[m].saves, sizeof g_mounts[m].saves, "%s", dir);
}

/* FOLDER's entry for the DOS name NAME, case ignored, in FOUND (empty if there is none). Where names differ only in
 * case (SAVE01.SAV and save01.sav, a Linux folder), the spelling in capitals wins whatever the folder's order: the
 * Loader restores a slot to that one, and every spelling the game uses must reach it (#255); else the first that
 * matches. A search lists only this entry of such names (#259), so what it finds is what an open reads. */
static void host_spelling(const char *folder, const char *name, char *found, size_t n)
{
    char upper[256];
    int u;
    for (u = 0; name[u] && u < 255; u++) upper[u] = (char)toupper((unsigned char)name[u]);
    upper[u] = 0;
    found[0] = 0;
    DIR *d = opendir(folder);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (strcasecmp(e->d_name, name)) continue;
        if (!found[0] || !strcmp(e->d_name, upper)) snprintf(found, n, "%s", e->d_name);
        if (!strcmp(e->d_name, upper)) break;
    }
    closedir(d);
}

int dos_host_path(const char *dos, char *out, size_t n, int must_exist);
#define host_path dos_host_path
/* Why dos_host_path last answered 0, as INT 21h says it: 2, no such file; 3, no such path (one DOS has
 * no place for, whatever is on the disk). */
static int g_path_error;

/* DOS takes "." and ".." out of a path before it looks at the disk: ".." drops the folder named before
 * it, there or not. Above a drive's root there is nothing, "path not found"; on the host that would be
 * the folder the game's is in, and from there the rest of the player's disk. A name's spaces and dots
 * at its end are no part of it (SAVE01.SAV. is SAVE01.SAV): Windows drops them too, but only as it opens
 * the file, after the saves folder and the folder's spelling were asked for the longer name. The path's
 * folders and file with a backslash between them, in CANON; 0 for a path that climbs out of its root (or
 * is longer than a name DOS is given), or with a name of dots and spaces alone. */
static int dos_canonical(const char *p, char *canon, size_t n)
{
    size_t len = 0;
    while (*p) {
        size_t k = 0;
        while (p[k] && p[k] != '\\' && p[k] != '/') k++;
        if (k == 2 && p[0] == '.' && p[1] == '.') {
            if (!len) return 0;
            while (len && canon[--len] != '\\') ;
        } else if (k && !(k == 1 && p[0] == '.')) {
            size_t name = k;
            while (name && (p[name - 1] == ' ' || p[name - 1] == '.')) name--;
            if (!name || len + name + 2 > n) return 0;
            if (len) canon[len++] = '\\';
            memcpy(canon + len, p, name); len += name;
        }
        p += k;
        while (*p == '\\' || *p == '/') p++;
    }
    canon[len] = 0;
    return 1;
}

int dos_host_path(const char *dos, char *out, size_t n, int must_exist)
{
    const char *p = dos;
    const char *root = g_game_dir;
    char canon[256];
    if (p[0] && p[1] == ':') {
        if (g_disc_dir && toupper((unsigned char)p[0]) - 'A' == g_disc_drive) root = g_disc_dir;
        else if ((p[0] == 'D' || p[0] == 'd') && g_cd_dir) root = g_cd_dir;
        p += 2;
    }
    g_path_error = 3;
    if (!dos_canonical(p, canon, sizeof canon)) { if (n) out[0] = 0; return 0; }   /* (no host path at all: nothing to open by mistake) */
    g_path_error = 2;
    p = canon;
    /* (a host path longer than OUT is no path at all: cut short, it would name another file, and a create
     * would empty that one. "Path not found", and nothing is touched) */
#define PUT_PATH(at, ...) do { size_t room_ = n > (at) ? n - (at) : 0; int len_ = snprintf(out + (at), room_, __VA_ARGS__); \
                               if (len_ < 0 || (size_t)len_ >= room_) { g_path_error = 3; if (n) out[0] = 0; return 0; } } while (0)
    if (!n) { g_path_error = 3; return 0; }
    PUT_PATH(0, "%s", root);
    int first = 1;
    while (*p) {
        char part[256]; int k = 0;              /* (as long as CANON, so no part is cut in two) */
        while (*p && *p != '\\') part[k++] = *p++;
        part[k] = 0;
        if (*p) p++;
        if (strchr(part, ':') || device_name(part)) {   /* (no file, whatever Windows would open: safe_names.h) */
            g_path_error = *p || !must_exist ? 3 : 2;
            out[0] = 0;
            return 0;
        }
        if (first && root == g_game_dir) {
            int m;
            for (m = 0; m < g_nmounts; m++) if (!strcasecmp(part, g_mounts[m].name)) break;
            first = 0;
            if (m < g_nmounts) { PUT_PATH(0, "%s", g_mounts[m].dir); continue; }
        }
        char found[256] = {0};
        host_spelling(out, part, found, sizeof found);
        if (!found[0]) {
            /* a folder on the way that is not there: "path not found" for every call, whatever MUST_EXIST
             * says of the last part (a create, a rename's new name, a search's folder) */
            if (*p) { g_path_error = 3; return 0; }
            if (must_exist) return 0;
            for (char *c = part; *c; c++) *c = (char)toupper((unsigned char)*c);
            snprintf(found, sizeof found, "%s", part);
        }
        PUT_PATH(strlen(out), "/%s", found);
    }
#undef PUT_PATH
    struct stat st;
    return !must_exist || stat(out, &st) == 0;
}

/* ---- the saves folder -------------------------------------------------------------------
 * With --data (or RECOMPLAUNCHER_DATA) the games' saves and rosters live under the data
 * folder instead of the player's game folder, so RecompLauncher can back them up and their
 * copy stays untouched. A save there is read first; one only in the game folder is still read,
 * and is copied there before it is opened to be written. The game folder's own save is never
 * deleted or renamed: the saves folder notes that it is gone (gone_note). Everything else is the
 * game folder's. The party transfer has two games' folders (dos_mount), each with its own saves. */
static char g_saves_dir[1400];
void dos_saves_dir(const char *dir)
{
    snprintf(g_saves_dir, sizeof g_saves_dir, "%s", dir ? dir : "");
}

/* SAVE01.SAV to SAVE10.SAV (the mod's pages SAVB, SAVC, SAVD and SAVQ too, any two digits) and
 * the games' rosters (CHARSAVE.GFF, DARKSAVE.GFF, DARKRUN.GFF). */
static int is_save_name(const char *name)
{
    if (!strcasecmp(name, "CHARSAVE.GFF") || !strcasecmp(name, "DARKSAVE.GFF") || !strcasecmp(name, "DARKRUN.GFF")) return 1;
    if (strlen(name) != 10 || strcasecmp(name + 6, ".SAV")) return 0;
    static const char *pages[] = { "SAVE", "SAVB", "SAVC", "SAVD", "SAVQ" };
    for (size_t i = 0; i < sizeof pages / sizeof *pages; i++)
        if (!strncasecmp(name, pages[i], 4)) return isdigit((unsigned char)name[4]) && isdigit((unsigned char)name[5]);
    return 0;
}

/* The saves folder that stands over the host folder FOLDER, or NULL. */
static const char *saves_over(const char *folder)
{
    if (g_saves_dir[0] && g_game_dir && !strcmp(folder, g_game_dir)) return g_saves_dir;
    for (int m = 0; m < g_nmounts; m++) if (g_mounts[m].saves[0] && !strcmp(folder, g_mounts[m].dir)) return g_mounts[m].saves;
    return NULL;
}

/* If DOS names a save file at C:'s root, or in a mounted game's folder (any spelling), SAVE gets the
 * host path for it in that game's saves folder, matching its spelling there (or in capitals for a new
 * one), and 1 is returned. */
static int save_name_of(const char *dos, char *save, size_t n)
{
    const char *p = dos;
    if (p[0] && p[1] == ':') {
        if (toupper((unsigned char)p[0]) != 'C') return 0;
        p += 2;
    }
    char canon[256];
    if (!dos_canonical(p, canon, sizeof canon)) return 0;
    const char *saves = g_saves_dir, *name = canon;
    char *folder_end = strchr(canon, '\\');
    if (folder_end) {
        *folder_end = 0; name = folder_end + 1; saves = "";
        for (int m = 0; m < g_nmounts; m++) if (!strcasecmp(canon, g_mounts[m].name)) { saves = g_mounts[m].saves; break; }
    }
    if (!saves[0] || !is_save_name(name)) return 0;
    char found[256] = "";
    host_spelling(saves, name, found, sizeof found);
    if (!found[0]) {
        size_t k;
        for (k = 0; name[k] && k + 1 < sizeof found; k++) found[k] = (char)toupper((unsigned char)name[k]);
        found[k] = 0;
    }
    int len = snprintf(save, n, "%s/%s", saves, found);
    return len > 0 && (size_t)len < n;
}

/* The note that the game folder's own copy of the save SAVE (its host path in the saves folder) is gone,
 * as the game deleted or renamed it: SAVE01.SAV.deleted beside it, a name no DOS file has. It holds the
 * size and time of the copy it is about, so another save the player puts there later is seen. (The mod's
 * Loader reads it too: its ownsaves.py.) */
static int gone_note(const char *save, char *note, size_t n)
{
    int len = snprintf(note, n, "%s.deleted", save);
    if (len < 0 || (size_t)len >= n) return 0;
    char *name = strrchr(note, '/');
    for (char *c = name ? name + 1 : note; c < note + strlen(save); c++) *c = (char)toupper((unsigned char)*c);
    return 1;
}

static int noted_gone(const char *save, const struct stat *copy)
{
    char note[1600];
    long long size = -1, when = -1;
    FILE *f = gone_note(save, note, sizeof note) ? fopen(note, "r") : NULL;
    if (!f) return 0;
    int got = fscanf(f, "%lld %lld", &size, &when);
    fclose(f);
    return got == 2 && size == (long long)copy->st_size && when == (long long)copy->st_mtime;
}

static int note_gone(const char *save, const struct stat *copy)      /* 0: it could not be written */
{
    char note[1600];
    FILE *f = gone_note(save, note, sizeof note) ? fopen(note, "w") : NULL;
    if (!f) return 0;
    int ok = fprintf(f, "%lld %lld\n", (long long)copy->st_size, (long long)copy->st_mtime) > 0;
    if (fclose(f)) ok = 0;
    if (!ok) remove(note);
    return ok;
}

/* The game folder's own copy of the save DOS names, in PATH and ST, unless the game deleted it (SAVE: its
 * host path in the saves folder). 0, and why in g_path_error, when there is none. */
static int game_copy(const char *dos, const char *save, char *path, size_t n, struct stat *st)
{
    if (!dos_host_path(dos, path, n, 1)) return 0;
    g_path_error = 2;
    return stat(path, st) == 0 && !noted_gone(save, st);
}

/* A copy of a save, for one the saves folder does not have yet that is opened to be written. */
static int copy_host_file(const char *from, const char *to)
{
    FILE *in = fopen(from, "rb");
    if (!in) return -1;
    FILE *out = fopen(to, "wb");
    if (!out) { fclose(in); return -1; }
    unsigned char buf[65536]; size_t got; int ok = 1;
    while ((got = fread(buf, 1, sizeof buf, in)) > 0)
        if (fwrite(buf, 1, got, out) != got) { ok = 0; break; }
    if (ferror(in)) ok = 0;
    fclose(in);
    if (fclose(out)) ok = 0;
    if (!ok) remove(to);
    return ok ? 0 : -1;
}

/* Does the saves folder SAVES stand in for FOLDER's own copy of the save NAME (in any case)? A search
 * leaves that copy out when it does: with a copy in SAVES, which is what an open reads, or a note that
 * the game deleted it. */
static int save_in_saves(const char *saves, const char *folder, const char *name)
{
    char found[256] = "", copy[1700], save[1700];
    struct stat st;
    if (!is_save_name(name)) return 0;
    host_spelling(saves, name, found, sizeof found);
    if (found[0]) return 1;
    snprintf(save, sizeof save, "%s/%s", saves, name);
    snprintf(copy, sizeof copy, "%s/%s", folder, name);
    return stat(copy, &st) == 0 && noted_gone(save, &st);
}

/* Files the runtime supplies itself, whatever is in the game folder.
 *
 * SOUND.CFG chooses the AIL drivers and their settings. GOG's Shattered Lands
 * copy selects an MT-32, whose instrument file (STDPATCH.MT) GOG does not
 * ship; this is the configuration GOG's Wake of the Ravager comes with (the
 * format is the same): Sound Blaster Pro FM music (ADV chunk 11), Sound
 * Blaster Pro digital sound (ADV 8), port 220h, IRQ 5, DMA 1. Every install
 * then hears the same thing, and the player's own file is never read. */
static const uint8_t SOUND_CFG[] = {
    0x20,0x02,0x05,0x00,0x01,0x00,0x01,0x00,0x7a,0x00,0x20,0x02,0x05,0x00,0x01,0x00,
    0x01,0x00,0x7a,0x00,0x0b,0x00,'s','b','p','2','f','m','.','a','d','v',
    0,0,0,0,'s','b','p','d','i','g','.','a','d','v',0,0,
    0,0,0x01,0x00,0x04,0x00,0x08,0x00,0x0b,0x00,0x00,
};

/* The same with an MT-32 on an MPU-401 at 330h (GOG's Shattered Lands SOUND.CFG
 * as shipped: mt32mpu.adv, ADV 2, with the Sound Blaster Pro digital sound),
 * chosen when the MT-32's ROMs are there (runtime/mpu.c). */
static const uint8_t SOUND_CFG_MT32[] = {
    0x30,0x03,0x02,0x00,0xff,0xff,0xff,0xff,0x78,0x00,0x20,0x02,0x05,0x00,0x01,0x00,
    0x01,0x00,0x7b,0x00,0x01,0x00,'m','t','3','2','m','p','u','.','a','d','v',
    0,0,0,'s','b','p','d','i','g','.','a','d','v',0,0,0,
    0,0x04,0x00,0x03,0x00,0x08,0x00,0x02,0x00,0x00,
};
/* The same with the Gravis UltraSound's music driver (ADV 17), which plays through UltraMID,
 * chosen when the player's GUS patches are there (runtime/gus.c). */
static const uint8_t SOUND_CFG_GUS[] = {
    0x40,0x02,0x0b,0x00,0x01,0x00,0x01,0x00,0x78,0x00,0x20,0x02,0x05,0x00,0x01,0x00,
    0x01,0x00,0x7b,0x00,0x01,0x00,'g','u','s','m','i','d','i','.','a','d','v',
    0,0,0,'s','b','p','d','i','g','.','a','d','v',0,0,0,
    0,0x04,0x00,0x03,0x00,0x08,0x00,0x11,0x00,0x00,
};
extern int mpu_available(void), gus_available(void);
#define SOUND_CFG_BYTES (mpu_available() ? SOUND_CFG_MT32 : gus_available() ? SOUND_CFG_GUS : SOUND_CFG)
#define SOUND_CFG_LEN   (mpu_available() ? sizeof SOUND_CFG_MT32 : gus_available() ? sizeof SOUND_CFG_GUS : sizeof SOUND_CFG)

static int is_builtin(const char *name)
{
    const char *base = strrchr(name, '\\');
    base = base ? base + 1 : (name[1] == ':' ? name + 2 : name);
    return strcasecmp(base, "SOUND.CFG") == 0;
}

static int builtin_file(const char *name)
{
    if (!is_builtin(name)) return -1;
    int fd;
#ifdef _WIN32
    /* (not tmpfile(): Windows's wants the drive's root, which is not writable) */
    char dir[MAX_PATH], tmp[MAX_PATH];
    if (!GetTempPathA(sizeof dir, dir) || !GetTempFileNameA(dir, "dsn", 0, tmp)) return -1;
    fd = open(tmp, O_RDWR | O_BINARY | O_TRUNC | _O_TEMPORARY, 0600);
    if (fd < 0) return -1;
    if (write(fd, SOUND_CFG_BYTES, SOUND_CFG_LEN) != (int)SOUND_CFG_LEN) { close(fd); return -1; }
#else
    FILE *f = tmpfile();
    if (!f) return -1;
    fwrite(SOUND_CFG_BYTES, 1, SOUND_CFG_LEN, f);
    fflush(f);
    fd = dup(fileno(f));
    fclose(f);
#endif
    lseek(fd, 0, SEEK_SET);
    return fd;
}

static int new_handle(int fd)
{
    for (int h = 5; h < MAXF; h++) if (g_files[h] < 0) { g_files[h] = fd; return h; }
    return -1;
}

static int valid(int h) { return h >= 0 && h < MAXF && g_files[h] >= 0; }
static int handle_free(void) { for (int h = 5; h < MAXF; h++) if (g_files[h] < 0) return 1; return 0; }

/* ---- find first / next ----------------------------------------------------------------
 * A search is its DTA's: DOS keeps what find-next goes on from in the DTA's first 21 bytes, which a
 * program leaves alone between the calls. So several searches can be under way, each in a DTA of its
 * own, and a DTA moved or copied goes on with its search (a copy from where it was when it was made).
 * The bytes are DOS 5's: the drive (1 = A:), the template as a directory holds names (8 characters
 * and 3, '?' for any), the attributes asked for, the number of directory entries read so far and,
 * where DOS has the directory's first cluster, the number of the host folder in the list below. */
enum { DTA_DRIVE = 0, DTA_TEMPLATE = 1, DTA_ATTR = 12, DTA_ENTRY = 13, DTA_FOLDER = 15, DTA_SIZE = 43 };

/* The host folders with a search under way. A folder keeps its number as long as it is in the list;
 * when the list is full, the folder least lately searched gives up its place, and a search still
 * open in it ends ("no more files": its number is nobody's). A walk down a tree of folders has one
 * search a level, and a path DOS takes, 64 characters, names no more than 32 folders below the root. */
#define FIND_FOLDERS 40
static struct { char path[1024]; uint16_t number; unsigned long used; } g_find_folder[FIND_FOLDERS];
static unsigned long g_find_clock;
static uint16_t g_find_numbers;

static int find_folder_at(uint16_t number)          /* where the folder with this number is in the list, or -1 */
{
    for (int i = 0; number && i < FIND_FOLDERS; i++) if (g_find_folder[i].number == number) return i;
    return -1;
}

static uint16_t find_folder(const char *path)       /* PATH's number, put in the list if it is not there */
{
    int at = 0;                                      /* its place, or else a free one, or else the one least lately used */
    for (int i = 0; i < FIND_FOLDERS; i++) {
        if (g_find_folder[i].number && !strcmp(g_find_folder[i].path, path)) { at = i; break; }
        if (g_find_folder[i].used < g_find_folder[at].used) at = i;
    }
    if (!g_find_folder[at].number || strcmp(g_find_folder[at].path, path)) {
        snprintf(g_find_folder[at].path, sizeof g_find_folder[at].path, "%s", path);
        g_find_folder[at].number = 0;
        do { if (!++g_find_numbers) g_find_numbers = 1; } while (find_folder_at(g_find_numbers) >= 0);   /* (0 is no folder: an empty DTA's) */
        g_find_folder[at].number = g_find_numbers;
    }
    g_find_folder[at].used = ++g_find_clock;
    return g_find_folder[at].number;
}

/* NAME as a directory holds one: eight characters and three, in capitals, padded with spaces. In a
 * search's template a '*' fills the rest of its part with '?' and what will not fit is dropped, as
 * DOS reads one. 0 for a file's name that is no such name: DOS has no file like it to find. */
static int fcb_name(const char *name, uint8_t fcb[11], int is_template)
{
    int at = 0, end = 8;                             /* the part being filled is fcb[at..end) */
    memset(fcb, ' ', 11);
    for (; *name; name++) {
        if (*name == '.') {
            if (end == 11) return is_template;       /* (a second dot: a template ends there) */
            at = 8; end = 11;
        } else if (is_template && *name == '*') { while (at < end) fcb[at++] = '?'; }
        else if (at < end) fcb[at++] = (uint8_t)toupper((unsigned char)*name);
        else if (!is_template) return 0;
    }
    return 1;
}

/* A file's time as DOS writes one: the date in *DATE (the year from 1980 in 7 bits, the month, the
 * day), the time returned (hours, minutes, seconds / 2). DOS's calendar runs from 1980 to 2107: a
 * time outside it becomes the nearest day DOS has, and so does one localtime() has no answer for
 * (NULL: on Windows, any time before 1970). */
static uint16_t dos_time(time_t when, uint16_t *date)
{
    struct tm *t = localtime(&when);
    if (!t || t->tm_year < 80) { *date = 0x0021; return 0; }            /* 1980-01-01, 0:00:00 */
    if (t->tm_year > 207) { *date = 0xFF9F; return 0xBF7D; }            /* 2107-12-31, 23:59:58 */
    *date = (uint16_t)(((t->tm_year - 80) << 9) | ((t->tm_mon + 1) << 5) | t->tm_mday);
    return (uint16_t)((t->tm_hour << 11) | (t->tm_min << 5) | (t->tm_sec / 2));
}

/* A file's attributes as DOS gives them (AH=43h's, and a search's in the DTA): a folder; else a file, with the
 * read-only bit the one the host keeps (every file is "archive") */
static uint8_t dos_attr(const struct stat *st)
{
    return S_ISDIR(st->st_mode) ? 0x10 : (st->st_mode & S_IWUSR) ? 0x20 : 0x21;
}

/* Does NAME in FOLDER match the search in the DTA M? If so, describe it in M and return 1. */
static int dta_take(const char *folder, const char *name, uint8_t *m)
{
    uint8_t fcb[11]; int k;
    if (name[0] == '.' || !fcb_name(name, fcb, 0)) return 0;
    for (k = 0; k < 11 && (m[DTA_TEMPLATE + k] == '?' || m[DTA_TEMPLATE + k] == fcb[k]); k++) ;
    if (k < 11) return 0;
    char pick[256];                     /* (of names that differ only in case, the one an open reads: #259) */
    host_spelling(folder, name, pick, sizeof pick);
    if (strcmp(pick, name)) return 0;
    char full[1300]; struct stat st;
    snprintf(full, sizeof full, "%s/%s", folder, name);
    if (stat(full, &st)) return 0;
    int dir = S_ISDIR(st.st_mode);
    if (dir && !(m[DTA_ATTR] & 0x10)) return 0;
    m[0x15] = dos_attr(&st);
    uint16_t fdate, ftime = dos_time(st.st_mtime, &fdate);
    m[0x16] = (uint8_t)ftime; m[0x17] = (uint8_t)(ftime >> 8);
    m[0x18] = (uint8_t)fdate; m[0x19] = (uint8_t)(fdate >> 8);
    uint32_t sz = (uint32_t)st.st_size;
    memcpy(m + 0x1A, &sz, 4);
    memset(m + 0x1E, 0, 13);
    for (k = 0; k < 12 && name[k]; k++) m[0x1E + k] = (uint8_t)toupper((unsigned char)name[k]);
    return 1;
}

/* The next file of the search the DTA at M holds, in the host folder FOLDER; 0 when there is none.
 * With a saves folder, a search of the game folder lists its saves first and the game folder's
 * other files after (its own copies of those saves left out: the saves folder's are what opens). */
static int find_next(const char *folder, uint8_t *m)
{
    unsigned pos = (unsigned)(m[DTA_ENTRY] | m[DTA_ENTRY + 1] << 8), i = 0;
    DIR *d = opendir(folder);
    if (!d) return 0;
    struct dirent *e;
    const char *saves = saves_over(folder);
    if (saves) {
        DIR *s = opendir(saves);
        while (s && i < 0xFFFF && (e = readdir(s))) {         /* (the count is a word, as DOS's own) */
            if (i++ < pos) continue;
            m[DTA_ENTRY] = (uint8_t)i; m[DTA_ENTRY + 1] = (uint8_t)(i >> 8);
            if (!dta_take(saves, e->d_name, m)) continue;
            closedir(s); closedir(d);
            return 1;
        }
        if (s) closedir(s);
    }
    while (i < 0xFFFF && (e = readdir(d))) {
        if (i++ < pos) continue;
        m[DTA_ENTRY] = (uint8_t)i; m[DTA_ENTRY + 1] = (uint8_t)(i >> 8);
        if (saves && save_in_saves(saves, folder, e->d_name)) continue;
        if (!dta_take(folder, e->d_name, m)) continue;
        closedir(d);
        return 1;
    }
    closedir(d);
    return 0;
}

/* ---- the service ------------------------------------------------------------------------ */
void dos_init(CPU *cpu)
{
    for (int h = 0; h < MAXF; h++) g_files[h] = -1;
    g_files[0] = 0; g_files[1] = 2; g_files[2] = 2;      /* DOS's console goes to stderr */
    g_files[3] = 2; g_files[4] = 2;
    g_psp = g_game->psp;                       /* (tools/build_image.py's PSP_SEG: low, where DOS puts a program) */
    g_first_mcb = (uint16_t)(g_psp - 0x21);
    mcb_set(cpu, g_first_mcb, 'M', g_psp, 0x1F);               /* environment (the image's ENV_SEG) */
    /* (the top of the game's memory as the image's PSP says it, the "first segment past ours":
     * A000h, or lower where the image keeps overlay modules below the video memory,
     * tools/build_image.py's low_area for Wake of the Ravager with the mod) */
    uint16_t top = mem_read16(cpu, g_psp, 2);
    if (top <= g_psp || top > 0xA000) top = 0xA000;
    mcb_set(cpu, (uint16_t)(g_psp - 1), 'Z', g_psp, (uint16_t)(top - g_psp - 1));
    g_dta_seg = g_psp; g_dta_off = 0x80;
}

/* ---- the console ----------------------------------------------------------------
 * Output goes to the text screen when the display is in a text mode (the
 * character transfer utility's), and to the log either way; input is the
 * BIOS keyboard, a line at a time for the cooked reads. */
static void con_out(CPU *cpu, uint8_t c)
{
    if (vga_text_mode()) bios_teletype(cpu, c);
    if (c == '\n' || (c >= ' ' && c < 127)) fputc(c, stderr);
}

static uint8_t con_key(CPU *cpu)
{
    uint16_t w;
    while (!host_key_pop(&w, 0)) { irq_poll(cpu); host_sleep_us(2000); }
    return (uint8_t)w;
}

static int con_line(CPU *cpu, char *line, int max)
{
    int len = 0;
    for (;;) {
        uint8_t c = con_key(cpu);
        if (c == '\r') { con_out(cpu, '\r'); con_out(cpu, '\n'); break; }
        if (c == 8) { if (len) { len--; con_out(cpu, 8); con_out(cpu, ' '); con_out(cpu, 8); } continue; }
        if (c >= ' ' && len < max) { line[len++] = (char)c; con_out(cpu, c); }
    }
    line[len] = 0;
    return len;
}

/* Of COUNT bytes at LIN, those before the end of the guest's memory (or, for a segment that names an
 * overlay's code, of the code's shadow: code_names.h). FFFFh's 64 KB ends past it, and behind it are the
 * XMS blocks, or nothing of the program's: a read or a write there moves the bytes that fit, as many as
 * its answer says. */
static unsigned guest_room(uint32_t lin, unsigned count)
{
    uint32_t end = lin < DS_CODE_SHADOW ? MEM_SIZE : DS_CODE_SHADOW + MEM_SIZE;
    unsigned room = lin >= end ? 0 : count < end - lin ? count : end - lin;
    if (room < count) trace("[dos] %u bytes at %05X: %u of them in memory\n", count, lin, room);
    return room;
}

/* COUNT bytes of a file into guest memory at LIN (AH=3Fh): read()'s answer. Video memory is not the
 * memory array: the VGA's planes are behind A000h-AFFFh (vga.c), and what a byte stored there does is
 * the VGA's to say (the map mask, the write mode, the latches). So the bytes of a read that reaches
 * into it go where the processor would store them, one by one; any other read goes straight into
 * the array. */
static ssize_t read_to_guest(CPU *cpu, int fd, uint32_t lin, unsigned count)
{
    if (lin >= 0xB0000 || lin + count <= 0xA0000) return read(fd, cpu->mem + lin, count);
    uint8_t bytes[0x10000];
    ssize_t n = read(fd, bytes, count);
    for (ssize_t i = 0; i < n; i++)
        if (!recomp_mem_write8(cpu, lin + (uint32_t)i, bytes[i])) cpu->mem[lin + i] = bytes[i];
    return n;
}

/* COUNT bytes of guest memory at LIN into a file (AH=40h): write()'s answer. The bytes in video
 * memory are the ones the VGA gives a program that reads there, one by one (the plane the read map
 * names, the latches loaded), not the memory array's under the planes. */
static ssize_t write_from_guest(CPU *cpu, int fd, uint32_t lin, unsigned count)
{
    if (lin >= 0xB0000 || lin + count <= 0xA0000) return write(fd, cpu->mem + lin, count);
    uint8_t bytes[0x10000];
    for (unsigned i = 0; i < count; i++)
        if (!recomp_mem_read8(cpu, lin + i, &bytes[i])) bytes[i] = cpu->mem[lin + i];
    return write(fd, bytes, count);
}

/* Speculative draws can fetch an uncached sprite from an already open resource.
 * Give each pass its own DOS seek positions. Only regular file reads are permitted. */
static off_t wide_pos[MAXF];
static uint8_t wide_positioned[MAXF];
void wide_dos_reset(void) { memset(wide_positioned, 0, sizeof wide_positioned); }

void wide_dos_read(CPU *cpu)
{
    int h = cpu->bx;
    if (h < 5 || !valid(h)) wide_abort("DOS handle");
    int fd = g_files[h];
    off_t live_pos = lseek(fd, 0, SEEK_CUR);
    if (live_pos < 0) wide_abort("nonseekable resource");
    if (!wide_positioned[h]) { wide_pos[h] = live_pos; wide_positioned[h] = 1; }
    if (cpu->ah == 0x42) {
        int32_t offset = (int32_t)(((uint32_t)cpu->cx << 16) | cpu->dx);
        struct stat info;
        if (cpu->al > 2 || (cpu->al == 2 && fstat(fd, &info))) wide_abort("resource size");
        off_t pos = offset + (cpu->al == 0 ? 0 : cpu->al == 1 ? wide_pos[h] : info.st_size);
        if (pos < 0) wide_abort("resource offset");
        wide_pos[h] = pos;
        cpu->ax = (uint16_t)pos; cpu->dx = (uint16_t)((uint32_t)pos >> 16);
    } else {
        if (seg_off(cpu->ds, cpu->dx) + cpu->cx > MEM_SIZE) wide_abort("DOS read range");
        if (lseek(fd, wide_pos[h], SEEK_SET) < 0) wide_abort("resource seek");
        ssize_t n = read_to_guest(cpu, fd, seg_off(cpu->ds, cpu->dx), cpu->cx);
        if (lseek(fd, live_pos, SEEK_SET) < 0) fatal("cannot restore resource position");
        if (n < 0) wide_abort("resource read");
        wide_pos[h] += n; cpu->ax = (uint16_t)n;
    }
    set_cf(cpu, 0);
}

void dos_service(CPU *cpu)
{
    char name[256], path[1024];
    uint8_t ah = cpu->ah;
    switch (ah) {
    case 0x02: con_out(cpu, cpu->dl); break;
    case 0x06: { uint16_t w;                                    /* direct console: a character out, or (DL=FFh) a waiting key in */
        if (cpu->dl != 0xFF) con_out(cpu, cpu->dl);
        else if (host_key_pop(&w, 0)) { cpu->al = (uint8_t)w; cpu->flags &= ~FLAG_ZF; }
        else { cpu->flags |= FLAG_ZF; cpu->al = 0; }
        break; }
    case 0x01: cpu->al = con_key(cpu); con_out(cpu, cpu->al); break;
    case 0x07: case 0x08: cpu->al = con_key(cpu); break;
    case 0x0A: {                                                /* buffered line input */
        uint8_t max = mem_read8(cpu, cpu->ds, cpu->dx);
        char line[256]; int len = con_line(cpu, line, max ? max - 1 : 0);
        mem_write8(cpu, cpu->ds, (uint16_t)(cpu->dx + 1), (uint8_t)len);
        for (int i = 0; i < len; i++) mem_write8(cpu, cpu->ds, (uint16_t)(cpu->dx + 2 + i), (uint8_t)line[i]);
        mem_write8(cpu, cpu->ds, (uint16_t)(cpu->dx + 2 + len), '\r');
        break; }
    case 0x09: {
        char txt[201]; int k = 0;                               /* (a segment with no '$' is said once, not round and round for ever) */
        uint16_t o = cpu->dx;
        for (long left = 0x10000; left; left--, o++) { char c = (char)mem_read8(cpu, cpu->ds, o); if (c == '$') break; con_out(cpu, (uint8_t)c); if (k < 200) txt[k++] = c; }
        txt[k] = 0;
        if (strstr(txt, "overflow") || strstr(txt, "rror")) {
            fprintf(stderr, "[dos] the game says \"%s\" (ss:sp=%04X:%04X ds=%04X)\n", txt, cpu->ss, cpu->sp, cpu->ds);
            extern void dispatch_backtrace(void); dispatch_backtrace();
            extern void recomp_trace_last(int); recomp_trace_last(1500);
        }
        break; }
    case 0x0B: { uint16_t w; cpu->al = host_key_pop(&w, 1) ? 0xFF : 0; break; }
    case 0x0C: { uint8_t f = cpu->al; uint16_t w; while (host_key_pop(&w, 1)) host_key_pop(&w, 0);
                 if (f) { cpu->ah = f; dos_service(cpu); } break; }
    case 0x0D: break;
    case 0x0E: cpu->al = g_disc_dir ? (uint8_t)(g_disc_drive + 1) : 3; break;   /* (the drives there are) */
    case 0x19: cpu->al = 2; break;                              /* C: */
    case 0x1A: g_dta_seg = cpu->ds; g_dta_off = cpu->dx; g_dta_seg_off_set = 1; break;
    case 0x25: mem_write16(cpu, 0, (uint16_t)(cpu->al * 4), cpu->dx);
               mem_write16(cpu, 0, (uint16_t)(cpu->al * 4 + 2), cpu->ds);
               trace("[dos] vector %02X -> %04X:%04X\n", cpu->al, cpu->ds, cpu->dx); break;
    case 0x2A: { struct tm tm; dos_clock(&tm, NULL);
                 cpu->cx = (uint16_t)(tm.tm_year + 1900); cpu->dh = (uint8_t)(tm.tm_mon + 1);
                 cpu->dl = (uint8_t)tm.tm_mday; cpu->al = (uint8_t)tm.tm_wday; break; }
    case 0x2C: { struct tm tm; unsigned hundredths; dos_clock(&tm, &hundredths);
                 trace("[dos] time asked: %02d:%02d:%02d.%02u\n", tm.tm_hour, tm.tm_min, tm.tm_sec, hundredths);
                 cpu->ch = (uint8_t)tm.tm_hour; cpu->cl = (uint8_t)tm.tm_min; cpu->dh = (uint8_t)tm.tm_sec;
                 cpu->dl = (uint8_t)hundredths; break; }
    case 0x2B: case 0x2D: cpu->al = 0; break;                  /* set date/time: accepted, ignored */
    case 0x2F: cpu->es = g_dta_seg; cpu->bx = g_dta_off; break;
    case 0x30: cpu->ax = 0x0005; cpu->bx = 0; cpu->cx = 0; break;   /* DOS 5.0 */
    case 0x33: if (cpu->al == 0 || cpu->al == 2) cpu->dl = 0; else if (cpu->al == 5) cpu->dl = 3; break;
    case 0x35: cpu->bx = mem_read16(cpu, 0, (uint16_t)(cpu->al * 4));
               cpu->es = mem_read16(cpu, 0, (uint16_t)(cpu->al * 4 + 2));
               /* A user vector (60h up) nobody took is free: DOS leaves those
                * null, and the mod's helper refuses to load otherwise. */
               if (cpu->al >= 0x60 && cpu->es == IVT_STUB_SEG(cpu->al) && cpu->bx == IVT_STUB_OFF(cpu->al)) { cpu->es = 0; cpu->bx = 0; }
               break;
    case 0x36: cpu->ax = 64; cpu->bx = 0x7FFF; cpu->cx = 512; cpu->dx = 0xFFFF; break;
    case 0x1B: case 0x1C:                          /* allocation info: 64 sectors a cluster */
        cpu->al = 64; cpu->cx = 512; cpu->dx = 0xFFFF;
        cpu->mem[0x4F0] = 0xF8; cpu->ds = 0x40; cpu->bx = 0xF0; break;
    case 0x3B: set_cf(cpu, 0); break;
    case 0x3C: case 0x5B: {
        if (!guest_str(cpu, cpu->ds, cpu->dx, name, sizeof name)) { trace("[dos] a name past %d bytes: refused\n", (int)sizeof name - 1); fail(cpu, 3); break; }
        char target[1500];
        int save = save_name_of(name, target, sizeof target);
        if (!save) {
            if (!host_path(name, path, sizeof path, 0)) { trace("[dos] create %s: no such path\n", name); fail(cpu, g_path_error); break; }
            snprintf(target, sizeof target, "%s", path);
        }
        /* (no handle left: "too many open files" before the disk is touched, as DOS takes the handle
         * first; else the old file would be emptied, or the new one made, for nothing) */
        if (!handle_free()) { trace("[dos] create %s: no handle left\n", name); fail(cpu, 4); break; }
        /* (5Bh makes a new file only: one that is there stays as it is, "file exists") */
        if (save && ah == 0x5B) {
            struct stat st;
            if (stat(target, &st) == 0 || game_copy(name, target, path, sizeof path, &st)) { fail(cpu, 0x50); break; }
        }
        int fd = open(target, O_RDWR | O_CREAT | (ah == 0x5B ? O_EXCL : O_TRUNC) | O_BINARY, 0644);
        int exists = fd < 0 && errno == EEXIST;
        trace("[dos] create %s -> %s\n", name, fd >= 0 ? "ok" : "failed");
        int h = fd >= 0 ? new_handle(fd) : -1;
        if (h < 0) { if (fd >= 0) close(fd); fail(cpu, fd >= 0 ? 4 : exists ? 0x50 : 3); break; }
        cpu->ax = (uint16_t)h; set_cf(cpu, 0);
        break; }
    case 0x3D: {
        if (!guest_str(cpu, cpu->ds, cpu->dx, name, sizeof name)) { trace("[dos] a name past %d bytes: refused\n", (int)sizeof name - 1); fail(cpu, 3); break; }
        int mode = cpu->al & 3;
        if (!strncasecmp(name, "EMMXXXX0", 8) || !strncasecmp(name, "MSCD", 4)) { fail(cpu, 2); break; }
        int bfd = mode == 0 ? builtin_file(name) : -1;
        if (bfd < 0 && mode == 0 && is_builtin(name))
            fprintf(stderr, "[dos] could not make the runtime's own %s (no temporary file): the game folder's is read\n", name);
        if (bfd >= 0) { int h = new_handle(bfd); trace("[dos] open %s -> the runtime's own\n", name);
                  if (h < 0) { close(bfd); fail(cpu, 4); } else { cpu->ax = (uint16_t)h; set_cf(cpu, 0); } break; }
        char spath[1500], target[1500];
        struct stat what;                        /* (a folder: Linux's open() would take it for reading; DOS, and Windows's open(), refuse) */
        int save = save_name_of(name, spath, sizeof spath);
        if (save && stat(spath, &what) == 0) snprintf(target, sizeof target, "%s", spath);
        else {
            if (save ? !game_copy(name, spath, path, sizeof path, &what) : !host_path(name, path, sizeof path, 1)) { trace("[dos] open %s: not found\n", name); fail(cpu, g_path_error); break; }
            if (save && mode) {                  /* (the game folder's copy, to be written: copy it into the saves folder first) */
                if (copy_host_file(path, spath)) { trace("[dos] open %s: cannot copy the save into the saves folder\n", name); fail(cpu, 5); break; }
                trace("[dos] open %s: the game folder's save copied into the saves folder\n", name);
                snprintf(target, sizeof target, "%s", spath);
            } else snprintf(target, sizeof target, "%s", path);
        }
        if (stat(target, &what) == 0 && S_ISDIR(what.st_mode)) { trace("[dos] open %s: a folder\n", name); fail(cpu, 5); break; }
        int fd = open(target, (mode == 0 ? O_RDONLY : O_RDWR) | O_BINARY);
        if (fd < 0 && mode) fd = open(target, O_RDONLY | O_BINARY);
        trace("[dos] open %s (mode %d) -> %s (ss:sp %04X:%04X)\n", name, mode, fd >= 0 ? "ok" : "failed", cpu->ss, cpu->sp);
        int h = fd >= 0 ? new_handle(fd) : -1;
        if (h < 0) { if (fd >= 0) close(fd); fail(cpu, fd >= 0 ? 4 : 5); break; }
        cpu->ax = (uint16_t)h; set_cf(cpu, 0);
        break; }
    case 0x3E: {
        int h = cpu->bx;
        if (h >= 5 && !valid(h)) { fail(cpu, 6); break; }
        if (h >= 5) { close(g_files[h]); g_files[h] = -1; }
        set_cf(cpu, 0);
        break; }
    case 0x3F: {
        int h = cpu->bx;
        if (h == 0) {                                            /* a line from the keyboard, CR LF ended */
            char line[256]; int len = con_line(cpu, line, cpu->cx > 253 ? 253 : (int)cpu->cx);
            if (len + 2 <= (int)cpu->cx) { line[len++] = '\r'; line[len++] = '\n'; }
            for (int i = 0; i < len; i++) mem_write8(cpu, cpu->ds, (uint16_t)(cpu->dx + i), (uint8_t)line[i]);
            cpu->ax = (uint16_t)len; set_cf(cpu, 0); break;
        }
        if (!valid(h)) { fail(cpu, 6); break; }
        uint32_t lin = SEG_OFF(cpu->ds, cpu->dx);
        ssize_t n = read_to_guest(cpu, g_files[h], lin, guest_room(lin, cpu->cx));
        if (n < 0) { fail(cpu, 5); break; }
        cpu->ax = (uint16_t)n; set_cf(cpu, 0);
        break; }
    case 0x40: {
        int h = cpu->bx;
        if (!valid(h)) { fail(cpu, 6); break; }
        uint32_t lin = SEG_OFF(cpu->ds, cpu->dx);
        if (cpu->cx == 0 && h >= 5) {                    /* truncate here */
            off_t at = lseek(g_files[h], 0, SEEK_CUR);   /* (a handle opened to read cannot: access denied, as a write) */
            if (at < 0 || ftruncate(g_files[h], at)) { fail(cpu, 5); break; }
            cpu->ax = 0; set_cf(cpu, 0); break;
        }
        unsigned count = guest_room(lin, cpu->cx);
        if (h <= 2 && count < 200) {                     /* the game's own last words: say where from */
            char txt[201]; memcpy(txt, cpu->mem + lin, count); txt[count] = 0;
            if (strstr(txt, "overflow") || strstr(txt, "Null pointer") || strstr(txt, "rror")) {
                fprintf(stderr, "[dos] the game writes \"%s\" (ss:sp=%04X:%04X)\n", txt, cpu->ss, cpu->sp);
                extern void dispatch_backtrace(void); dispatch_backtrace();
            }
        }
        if (h <= 2) {                                    /* the console: the text screen, and the log */
            for (unsigned i = 0; i < count; i++) con_out(cpu, cpu->mem[lin + i]);
            cpu->ax = (uint16_t)count; set_cf(cpu, 0); break;
        }
        ssize_t n = write_from_guest(cpu, g_files[h], lin, count);
        if (n < 0) { fail(cpu, 5); break; }
        cpu->ax = (uint16_t)n; set_cf(cpu, 0);
        break; }
    case 0x41: {
        if (!guest_str(cpu, cpu->ds, cpu->dx, name, sizeof name)) { trace("[dos] a name past %d bytes: refused\n", (int)sizeof name - 1); fail(cpu, 3); break; }
        char spath[1500];
        if (save_name_of(name, spath, sizeof spath)) {
            /* The saves folder's copy goes; the game folder's own stays, noted as gone, or the next
             * open would fall back to it. (It went too once, and with it the save of a DOSBox or
             * another program that plays from that folder: #343.) */
            struct stat sw, sg;
            int in_saves = stat(spath, &sw) == 0;
            int in_game = game_copy(name, spath, path, sizeof path, &sg);
            if (!in_saves && !in_game) { fail(cpu, 2); break; }
            const struct stat *seen = in_saves ? &sw : &sg;
            if (S_ISDIR(seen->st_mode) || (dos_attr(seen) & 1)) { fail(cpu, 5); break; }
            if (in_game && !note_gone(spath, &sg)) { fail(cpu, 5); break; }
            if (in_saves && remove(spath)) { fail(cpu, 2); break; }
            set_cf(cpu, 0);
            break;
        }
        if (!host_path(name, path, sizeof path, 1)) { fail(cpu, g_path_error); break; }
        struct stat what;                        /* (a folder: Linux's remove() would take an empty one; DOS, and Windows's remove(), refuse) */
        if (stat(path, &what) == 0 && S_ISDIR(what.st_mode)) { fail(cpu, 5); break; }
        /* (a read-only file: DOS, and Windows's remove(), refuse; Linux's would take it from a folder it may write) */
        if (stat(path, &what) == 0 && (dos_attr(&what) & 1)) { fail(cpu, 5); break; }
        if (remove(path)) { fail(cpu, 2); break; }
        set_cf(cpu, 0);
        break; }
    case 0x42: {
        int h = cpu->bx;
        if (h < 5 || !valid(h)) { if (h < 5) { cpu->ax = cpu->dx = 0; set_cf(cpu, 0); } else fail(cpu, 6); break; }
        if (cpu->al > 2) { fail(cpu, 1); break; }       /* (from the start, from here, from the end: no other) */
        off_t off = (off_t)(int32_t)(((uint32_t)cpu->cx << 16) | cpu->dx);
        if (cpu->al == 0) off = (off_t)(((uint32_t)cpu->cx << 16) | cpu->dx);
        off_t pos = lseek(g_files[h], off, cpu->al == 0 ? SEEK_SET : cpu->al == 1 ? SEEK_CUR : SEEK_END);
        if (pos < 0) { fail(cpu, 0x19); break; }
        cpu->ax = (uint16_t)pos; cpu->dx = (uint16_t)(pos >> 16); set_cf(cpu, 0);
        break; }
    case 0x43: {                                         /* a file's attributes: AL=0 read into CX, AL=1 set from CX */
        if (cpu->al > 1) { fail(cpu, 1); break; }
        if (!guest_str(cpu, cpu->ds, cpu->dx, name, sizeof name)) { trace("[dos] a name past %d bytes: refused\n", (int)sizeof name - 1); fail(cpu, 3); break; }
        struct stat st;
        char spath[1500];
        int save = save_name_of(name, spath, sizeof spath);
        if (save && cpu->al == 1 && stat(spath, &st) != 0) {
            /* setting a save's attributes: work on a copy in the saves folder, never the game folder's */
            if (!game_copy(name, spath, path, sizeof path, &st) || copy_host_file(path, spath)) { fail(cpu, 2); break; }
        }
        const char *target = path;
        if (save && stat(spath, &st) == 0) target = spath;
        else if (save ? !game_copy(name, spath, path, sizeof path, &st) : !host_path(name, path, sizeof path, 1)) { fail(cpu, g_path_error); break; }
        if (stat(target, &st)) { fail(cpu, 2); break; }
        if (cpu->al == 0) {                              /* (read-only is the one the host keeps; every file is "archive") */
            cpu->cx = dos_attr(&st);
        } else {                                         /* (hidden, system and archive: taken, not kept) */
            if (((cpu->cx & 0x10) != 0) != (S_ISDIR(st.st_mode) != 0) || (cpu->cx & 0x08)) { fail(cpu, 5); break; }
            if (!S_ISDIR(st.st_mode) && chmod(target, (cpu->cx & 1) ? (st.st_mode & ~0222) : (st.st_mode | S_IWUSR))) { fail(cpu, 5); break; }
        }
        set_cf(cpu, 0);
        break; }
    case 0x44:
        if (cpu->al == 0x00) {
            int h = cpu->bx;
            cpu->dx = h < 5 ? (h == 0 ? 0x81 : 0x82) | 0x80 : 0x0002;
            if (h >= 5 && !valid(h)) { fail(cpu, 6); break; }
            set_cf(cpu, 0);
        } else if (cpu->al == 0x08) { cpu->ax = 1; set_cf(cpu, 0); }
        else if (cpu->al == 0x09) { cpu->dx = 0; set_cf(cpu, 0); }
        else fail(cpu, 1);
        break;
    case 0x45: {
        int h = cpu->bx;
        if (h < 5) { cpu->ax = (uint16_t)h; set_cf(cpu, 0); break; }
        if (!valid(h)) { fail(cpu, 6); break; }
        int fd = dup(g_files[h]);
        int nh = fd >= 0 ? new_handle(fd) : -1;
        if (nh < 0) { if (fd >= 0) close(fd); fail(cpu, 4); break; }
        cpu->ax = (uint16_t)nh; set_cf(cpu, 0);
        break; }
    case 0x47: mem_write8(cpu, cpu->ds, cpu->si, 0); set_cf(cpu, 0); break;
    case 0x31:                                       /* keep resident: back to the host */
        fprintf(stderr, "[dos] %04X stays resident (%u paragraphs)\n", g_psp, cpu->dx);
        { extern void host_tsr_done(void); host_tsr_done(); }
        break;
    case 0x58:
        if (cpu->al == 0) { cpu->ax = g_strategy; set_cf(cpu, 0); }
        else if (cpu->al == 1) { g_strategy = cpu->bl; set_cf(cpu, 0); }
        else if (cpu->al == 2) { cpu->al = g_umb_link; set_cf(cpu, 0); }
        else if (cpu->al == 3) { g_umb_link = (uint8_t)(cpu->bx != 0); set_cf(cpu, 0); }
        else fail(cpu, 1);
        break;
    case 0x48:
        if ((g_strategy & 0xC0) && g_umb_link) {       /* high only / high first: the upper blocks, best fit */
            int best = -1; uint16_t largest = 0;
            extern int g_hma_owner;
            for (int i = 0; i < g_game->numb && i < 8; i++) {
                uint16_t left = g_game->umb[i][1] - g_umb_used[i];
                if (g_game->umb[i][0] + g_umb_used[i] > 0xFFFF) continue;   /* the HMA: one block, at FFFF, is all a segment can name */
                if (g_game->umb[i][0] == 0xFFFF && g_hma_owner == 1) continue;  /* ... and XMS has given it away */
                if (left > largest) largest = left;
                if (cpu->bx <= left && (best < 0 || left < g_game->umb[best][1] - g_umb_used[best])) best = i;
            }
            if (best >= 0) {
                cpu->ax = g_game->umb[best][0] + g_umb_used[best]; g_umb_used[best] += cpu->bx; set_cf(cpu, 0);
                if (g_game->umb[best][0] == 0xFFFF) g_hma_owner = 2;
                trace("[dos] alloc %04X paragraphs in upper memory -> seg %04X\n", cpu->bx, cpu->ax);
                break;
            }
            if (g_strategy & 0x40) { cpu->bx = largest; trace("[dos] alloc in upper memory: none left (%04X paragraphs at most)\n", largest); fail(cpu, 8); break; }
        }
        { uint16_t want = cpu->bx; mem_alloc(cpu);
        trace("[dos] alloc %04X paragraphs -> %s %04X\n", want, (cpu->flags & FLAG_CF) ? "fail, largest" : "seg",
              (cpu->flags & FLAG_CF) ? cpu->bx : cpu->ax); break; }
    case 0x49: trace("[dos] free %04X\n", cpu->es);
        { char sig = (char)cpu->mem[(uint16_t)(cpu->es - 1) * 16];
          if (umb_block(cpu->es) < 0 && (sig == 'M' || sig == 'Z')) mem_free(cpu, cpu->es); else set_cf(cpu, 0); }   /* not ours (the helper's environment, an upper block) */
        break;
    case 0x4A: { uint16_t want = cpu->bx;
        char sig = (char)cpu->mem[(uint16_t)(cpu->es - 1) * 16];
        if (sig != 'M' && sig != 'Z') { set_cf(cpu, 0); trace("[dos] resize %04X to %04X paragraphs: not a block of ours (the helper's), ok\n", cpu->es, want); break; }
        mem_resize(cpu);
        trace("[dos] resize %04X to %04X paragraphs -> %s %04X\n", cpu->es, want,
              (cpu->flags & FLAG_CF) ? "fail, largest" : "ok", cpu->bx); break; }
    case 0x4C: case 0x00:
        fprintf(stderr, "[dos] the game exited (code %d)\n", cpu->al);
        { extern void host_exit(int); host_exit(cpu->al); }
        break;
    case 0x4E: {
        if (!guest_str(cpu, cpu->ds, cpu->dx, name, sizeof name)) { trace("[dos] a name past %d bytes: refused\n", (int)sizeof name - 1); fail(cpu, 3); break; }
        /* The template is what follows the last backslash or slash, or the drive's colon; before it is the
         * folder, the one an open of the same path reads: D:*.* is the CD's root, as D:FILE is a file there. */
        char *pat = name + strlen(name);
        while (pat > name && pat[-1] != '\\' && pat[-1] != '/' && !(pat[-1] == ':' && pat == name + 2)) pat--;
        uint32_t dta = SEG_OFF(g_dta_seg, g_dta_off);
        if (guest_room(dta, DTA_SIZE) < DTA_SIZE) { fail(cpu, 18); break; }
        uint8_t template[11], *m = cpu->mem + dta;
        fcb_name(pat, template, 1);
        *pat = 0;
        m[DTA_FOLDER] = m[DTA_FOLDER + 1] = 0;          /* (the search that was in this DTA is over, whatever comes of the new one) */
        struct stat folder_st;                          /* (the folder searched must be one: else "path not found") */
        if (!host_path(name, path, sizeof path, 1) || stat(path, &folder_st) || !S_ISDIR(folder_st.st_mode)) { fail(cpu, 3); break; }
        m[DTA_DRIVE] = (uint8_t)(isalpha((unsigned char)name[0]) && name[1] == ':' ? toupper((unsigned char)name[0]) - 'A' + 1 : 3);   /* (C: is the current drive, AH=19h) */
        memcpy(m + DTA_TEMPLATE, template, 11);
        m[DTA_ATTR] = cpu->cl;
        m[DTA_ENTRY] = m[DTA_ENTRY + 1] = 0;
        if (!find_next(path, m)) { fail(cpu, 18); break; }   /* (a search that found nothing has nothing to go on with: no place in the list) */
        uint16_t folder = find_folder(path);
        m[DTA_FOLDER] = (uint8_t)folder; m[DTA_FOLDER + 1] = (uint8_t)(folder >> 8);
        set_cf(cpu, 0);
        break; }
    case 0x4F: {
        uint32_t dta = SEG_OFF(g_dta_seg, g_dta_off);
        if (guest_room(dta, DTA_SIZE) < DTA_SIZE) { fail(cpu, 18); break; }
        uint8_t *m = cpu->mem + dta;
        int at = find_folder_at((uint16_t)(m[DTA_FOLDER] | m[DTA_FOLDER + 1] << 8));
        if (at < 0) { fail(cpu, 18); break; }            /* (no search in this DTA, or its folder's place went to another) */
        g_find_folder[at].used = ++g_find_clock;
        if (find_next(g_find_folder[at].path, m)) set_cf(cpu, 0); else fail(cpu, 18);
        break; }
    case 0x50: g_psp = cpu->bx; break;
    case 0x51: case 0x62: cpu->bx = g_psp; break;
    case 0x56: {
        char to[256], pto[1024];
        if (!guest_str(cpu, cpu->ds, cpu->dx, name, sizeof name) || !guest_str(cpu, cpu->es, cpu->di, to, sizeof to)) { fail(cpu, 3); break; }
        char spath[1500], sdst[1500];
        int ssave = save_name_of(name, spath, sizeof spath);
        int dsave = save_name_of(to, sdst, sizeof sdst);
        if (ssave || dsave) {
            char src[1500], dst[1500];
            struct stat st, own;
            /* (the game folder's own save stays where it is, noted as gone under its old name: #343) */
            int in_saves = ssave && stat(spath, &st) == 0;
            int in_game = ssave && game_copy(name, spath, path, sizeof path, &own);
            if (ssave ? !in_saves && !in_game : !host_path(name, path, sizeof path, 1)) { fail(cpu, g_path_error); break; }
            snprintf(src, sizeof src, "%s", in_saves ? spath : path);
            if (dsave) {
                snprintf(dst, sizeof dst, "%s", sdst);
                if (stat(dst, &st) == 0 || game_copy(to, sdst, pto, sizeof pto, &st)) { fail(cpu, 5); break; }
            } else {
                if (!host_path(to, pto, sizeof pto, 0)) { fail(cpu, g_path_error); break; }
                snprintf(dst, sizeof dst, "%s", pto);
                if (stat(dst, &st) == 0) { fail(cpu, 5); break; }
            }
            int keep = ssave && !in_saves;           /* (the only copy is the game folder's own: copied, not moved) */
            if (keep || rename(src, dst)) {
                if (copy_host_file(src, dst) || (!keep && remove(src))) { remove(dst); fail(cpu, 5); break; }
            }
            if (in_game && !note_gone(spath, &own)) {
                if (keep) remove(dst); else rename(dst, src);
                fail(cpu, 5); break;
            }
            set_cf(cpu, 0);
            break;
        }
        if (!host_path(name, path, sizeof path, 1) || !host_path(to, pto, sizeof pto, 0)) { fail(cpu, g_path_error); break; }
        struct stat taken;                      /* (DOS refuses a name that is taken; Linux's rename() would replace that file) */
        if (stat(pto, &taken) == 0 || rename(path, pto)) fail(cpu, 5); else set_cf(cpu, 0);
        break; }
    case 0x57: if (cpu->al == 0) { cpu->cx = 0; cpu->dx = 0x2121; } set_cf(cpu, 0); break;
    case 0x59: cpu->ax = g_last_error; cpu->bh = 1; cpu->bl = 4; cpu->ch = 1; break;
    case 0x68: set_cf(cpu, 0); break;
    case 0x67: set_cf(cpu, 0); break;                   /* set the handle count: the runtime's table is its own size */
    default:
        trace("[dos] unhandled INT 21h AH=%02X AL=%02X\n", ah, cpu->al);
        fail(cpu, 1);
        break;
    }
}
