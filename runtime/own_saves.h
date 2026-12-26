/*
 * own_saves.h - the games' saves and rosters, as dos.c opens, writes, deletes and renames them. (A part of dos.c.)
 *
 * What holds, in the saves folder and, without one, in the game folder:
 *  A. A save on the disk is always a whole one. What the game writes goes to a new file (new_file.h), which takes the save's
 *     place in one step when the game closes it, all of it on the disk. If a write failed, as on a full disk, or the program
 *     ends first, the save is as it was before. (DOS wrote over the old one.) The player is asked to try again first
 *     (g_save_refused): the games take a failed close for none, "GAME SAVED", or end with an error.
 *  B. An error is no answer. A save is not there only when the system says so. When it can't tell, the call fails with
 *     error 5, "access denied", rather than take the save for gone, or fill its place with an older one.
 *  C. A save that another program put there since the game opened its own is not written over: it is moved aside,
 *     "SAVE01.SAV.other". The game folder's own saves, under a saves folder, are only read.
 *     DARKRUN.GFF and DARKSAVE.GFF are no saves: they are written in place, as DOS does (is_running, docs/DESIGN.md's table).
 *  D. The note that the game folder's save is deleted (SAVE01.SAV.deleted) is only ever written where there is none, or
 *     another such note. It holds the save's size, time and checksum.
 * What no program can rule out: on Windows, and on the few drives of Linux that can't swap two files, one that another
 * program puts under a save's name in the instant between the last look at it (C) and the next step, the one that takes its
 * place; and a folder for saves whose drive is off, which is there and empty, as a new one is.
 */
#include "new_file.h"

#define SAVE_PATH 1500
typedef struct {
    int used, refs, wrote, failed, created, waits;
    int old;                                                /* there is a save to be read until it takes its place ... */
    int had; Mark was;                                      /* ... and this one is in its very place, if it HAD one */
    NewFile f;
    char at[SAVE_PATH];
} OwnSave;
enum { NOT_WAITING, WAITS_EMPTY, WAITS_FAILED };            /* (once no handle has it) */
static OwnSave g_own[MAXF];
/* A handle on a save: its place in the file, shared with a second one of the same (AH=45h), and the save's path. */
static struct { int used; off_t at; } g_spot[MAXF];
static struct { int spot, own, writes, failed, had; Mark was; char at[SAVE_PATH]; } g_save_of[MAXF];   /* (SPOT and OWN: from 1; 0, none.
     WAS: what it reads, as it was opened; HAD: that is the save in its place, not the game folder's; FAILED: its first write did,
     before there was a new file, so no later one makes a save of its own part) */

static OwnSave *own_of(int h) { return g_save_of[h].own ? &g_own[g_save_of[h].own - 1] : NULL; }

static OwnSave *own_at(const char *at)
{
    for (int i = 0; i < MAXF; i++) if (g_own[i].used && !strcmp(g_own[i].at, at)) return &g_own[i];
    return NULL;
}
static OwnSave *own_live(const char *at) { OwnSave *p = own_at(at); return p && p->waits != WAITS_FAILED ? p : NULL; }

static void own_forget(OwnSave *p) { drop_file(&p->f); p->used = 0; }

/* The save AT can't be written: does the player want to try again (host.c's box)? 0: no, and they know. NULL: there is nobody to
 * ask, and the game alone is told. */
int (*g_save_refused)(const char *at);
static int try_again(const char *at) { return g_save_refused && g_save_refused(at); }

/* The program ends: a save that is not whole is not kept. */
static void own_end(void) { for (int i = 0; i < MAXF; i++) if (g_own[i].used) own_forget(&g_own[i]); }
/* ... from its other thread, as the player closes the window: what is on its way to the disk gets there first. */
static int g_at_disk, g_ending;
static void exit_end(void)
{
    __atomic_store_n(&g_ending, 1, __ATOMIC_SEQ_CST);
    for (int left = 500; left && __atomic_load_n(&g_at_disk, __ATOMIC_SEQ_CST); left--) usleep(10000);
    own_end();
}
static void disk_ends(void) { __atomic_store_n(&g_at_disk, 0, __ATOMIC_SEQ_CST); }
static void disk_begins(void)
{
    __atomic_store_n(&g_at_disk, 1, __ATOMIC_SEQ_CST);
    while (__atomic_load_n(&g_ending, __ATOMIC_SEQ_CST)) { disk_ends(); usleep(10000); }         /* (too late: the program is ending) */
}

/* The save AT, another program's, moved aside, to TO; FROM is the name it has now. */
static int aside_to(const char *from, const char *at, char to[SAVE_PATH + 32])
{
    for (int n = 1; n < 1000; n++) {
        if (n == 1) snprintf(to, SAVE_PATH + 32, "%s.other", at); else snprintf(to, SAVE_PATH + 32, "%s.other%d", at, n);
        if (take_name(from, to) == 0) { fprintf(stderr, "[dos] another program saved %s meanwhile: that one is %s now\n", at, to); return 0; }
        if (errno != EEXIST) return -1;
    }
    return -1;
}
static int aside_from(const char *from, const char *at) { char to[SAVE_PATH + 32]; return aside_to(from, at, to); }
static int aside(const char *at) { return aside_from(at, at); }

/* P is whole: it takes its save's place. */
static int own_place(OwnSave *p)
{
    struct stat st;
    char other[1700], to[SAVE_PATH + 32];
    if (to_disk(p->f.fd)) return -1;             /* (before anything is moved for it) */
    for (int i = 0; i < 100; i++) {
        int there = look(p->at, &st), moved = 0;
        Mark now;
        if (there < 0 || (there && mark(p->at, &now))) return -1;
        if (there && p->had && same_file(&now, &p->was)) {
            if (name_file(&p->f, p->at, &p->was, other) == 0) { if (other[0]) aside_from(other, p->at); return 0; }
            if (errno != EEXIST) return -1;
            continue;
        }
        if (there && S_ISDIR(st.st_mode)) { errno = EISDIR; return -1; }
        if (there && !(moved = !aside_to(p->at, p->at, to)) && errno != ENOENT) return -1;
        if (name_file(&p->f, p->at, NULL, NULL) == 0) return 0;
        int why = errno;
        if (moved && why != EEXIST) take_name(to, p->at);            /* (back: it is the save, as ours isn't) */
        errno = why;
        if (why != EEXIST) return -1;
    }
    return -1;
}

static int own_file(OwnSave *p)                  /* P's new file: 0, or -1 */
{
    if (new_file(&p->f, p->at, 0644)) return -1;
#ifndef _WIN32
    struct stat st;
    if (p->had && stat(p->at, &st) == 0) fchmod(p->f.fd, st.st_mode & 0777);
#endif
    return 0;
}

/* All that is in F, in memory to be freed; NULL: it can't be read. */
static unsigned char *all_of(const NewFile *f, size_t *size)
{
    struct stat st;
    if (fstat(f->fd, &st) || lseek(f->fd, 0, SEEK_SET) < 0) return NULL;
    unsigned char *all = malloc((size_t)st.st_size + 1);
    size_t have = 0;
    ssize_t n = 0;
    while (all && have < (size_t)st.st_size && (n = read(f->fd, all + have, (size_t)st.st_size - have)) > 0) have += (size_t)n;
    if (all && have != (size_t)st.st_size) { free(all); all = NULL; }
    *size = have;
    return all;
}

/* P takes its save's place, tried as often as the player wants, each time with a new file (a disk that failed once may have
 * dropped a part of the old one, and not say so again): 0, or -1. */
static int own_placed(OwnSave *p)
{
    size_t size = 0, done;
    unsigned char *all = g_save_refused ? all_of(&p->f, &size) : NULL;
    int bad = own_place(p);
    while (bad && try_again(p->at)) {
        drop_file(&p->f);
        if (!all || own_file(p)) continue;
        for (done = 0; done < size; ) {
            ssize_t n = write(p->f.fd, all + done, (unsigned)(size - done));
            if (n <= 0) break;
            done += (size_t)n;
        }
        if (done == size) bad = own_place(p);
    }
    free(all);
    return bad ? -1 : 0;
}

/* A new file for the save AT, HAD there as WAS. NULL: errno. */
static OwnSave *own_new(const char *at, int had, const Mark *was)
{
    static int ends;
    if (!ends++) atexit(exit_end);
    OwnSave *p = own_at(at);
    if (p) own_forget(p);                        /* (one that waited) */
    for (int i = 0; i < MAXF && !p; i++) if (!g_own[i].used) p = &g_own[i];
    if (!p) { errno = EMFILE; return NULL; }
    memset(p, 0, sizeof *p);
    p->f.fd = -1;
    snprintf(p->at, sizeof p->at, "%s", at);
    p->had = had;
    if (had) p->was = *was;
    if (own_file(p)) return NULL;
    p->used = 1;
    return p;
}

/* No handle has P any more: 0, or -1 if what was written isn't the save now, and only the game can be told. (A player who was
 * asked knows, and the game goes on: it would end with an error, or say "GAME SAVED" all the same.) */
static int own_done(OwnSave *p)
{
    if (!p->failed) {
        if (!p->wrote && !p->created) { own_forget(p); return 0; }
        /* (the games make a save, close it empty, and open it again to write it: the old one stays until then) */
        if (!p->wrote && p->old) { p->waits = WAITS_EMPTY; return 0; }
        if (own_placed(p) == 0) {
            int empty = !p->wrote;
            Mark now;
            p->used = 0;
            /* (one made, closed empty and opened again: what is written next takes this one's place, not another program's) */
            if (empty && mark(p->at, &now) == 0) {
                if (now.size) memset(&now, 0, sizeof now);       /* (another's already) */
                char at[SAVE_PATH];
                snprintf(at, sizeof at, "%s", p->at);
                if ((p = own_new(at, 1, &now))) { p->created = p->old = 1; p->waits = WAITS_EMPTY; }
            }
            return 0;
        }
    }
    fprintf(stderr, "[dos] %s could not be written (%s): it is as it was before\n", p->at, p->failed ? "a write failed" : strerror(errno));
    drop_file(&p->f);
    p->waits = WAITS_FAILED;                     /* (what the game deletes next is its own broken file, not the save before it) */
    if (p->had && !p->was.size) take_away(p->at, &p->was);             /* (the empty one it made first) */
    errno = ENOSPC;
    return g_save_refused ? 0 : -1;
}

static int new_spot(void)
{
    for (int i = 0; i < MAXF; i++) if (!g_spot[i].used) { g_spot[i].used = 1; g_spot[i].at = 0; return i + 1; }
    return 0;
}

/* Handle H is on the save AT: on the new file P, or for now on the file it reads (its own descriptor), until it writes. */
static void save_handle(int h, const char *at, OwnSave *p, int writes, int had, const Mark *was)
{
    memset(&g_save_of[h], 0, sizeof g_save_of[h]);
    g_save_of[h].spot = new_spot();              /* (as many as there are handles) */
    g_save_of[h].writes = writes;
    snprintf(g_save_of[h].at, SAVE_PATH, "%s", at);
    g_save_of[h].had = had;
    g_save_of[h].was = *was;
    if (p) { g_save_of[h].own = (int)(p - g_own) + 1; p->refs++; p->waits = NOT_WAITING; }
}

/* Every byte of FD in the new file F, one that nobody was writing meanwhile. */
static int copy_whole(int fd, NewFile *f)
{
    unsigned char buf[65536];
    Mark a, b;
    for (int left = 5; ; left--) {
        ssize_t got = 0, n = 0;
        if (mark_fd(fd, &a) || lseek(fd, 0, SEEK_SET) < 0 || lseek(f->fd, 0, SEEK_SET) < 0 || ftruncate(f->fd, 0)) return -1;
        unsigned long long all = 0;
        while (n == got && (got = read(fd, buf, sizeof buf)) > 0) if ((n = write(f->fd, buf, (size_t)got)) == got) all += (unsigned long long)n;
        if (got < 0) return -1;
        if (got) { if (n >= 0) errno = ENOSPC; return -1; }
        if (mark_fd(fd, &b)) return -1;
        if (same_file(&a, &b) && all == a.size) return 0;
        if (!left) { errno = EBUSY; return -1; }
        usleep(200000);
    }
}

/* Every handle on P's save is on P, the new file. */
static void all_on(OwnSave *p)
{
    for (int i = 5; i < MAXF; i++) {
        if (g_files[i] < 0 || !g_save_of[i].spot || g_save_of[i].own || strcmp(g_save_of[i].at, p->at)) continue;
        close(g_files[i]);
        g_files[i] = p->f.fd;
        g_save_of[i].own = (int)(p - g_own) + 1; p->refs++;
    }
}

/* H is about to write: its save gets a new file with the bytes it has now, and so has every handle on it. 0, or -1. */
static int save_writes(int h)
{
    if (!g_save_of[h].spot) return 0;
    if (!g_save_of[h].writes || g_save_of[h].failed) return -1;
    if (!g_save_of[h].own) {
        OwnSave *p = own_new(g_save_of[h].at, g_save_of[h].had, &g_save_of[h].was);
        if (!p) return -1;
        Mark now;                                /* (not on what another program changed since the game read it) */
        if (copy_whole(g_files[h], &p->f) || mark_fd(g_files[h], &now) || !same_file(&now, &g_save_of[h].was)) { own_forget(p); return -1; }
        all_on(p);
    }
    own_of(h)->wrote = 1;
    return 0;
}

/* H's descriptor stands where H is, before it is read, written or moved; where H is after. */
static int save_begin(int h)                     /* 0, or -1: it doesn't */
{
    if (!g_save_of[h].spot || lseek(g_files[h], g_spot[g_save_of[h].spot - 1].at, SEEK_SET) >= 0) return 0;
    return -1;
}
static int write_again(int h) { return g_save_of[h].writes && try_again(g_save_of[h].at); }
static int write_failed(int h)                   /* (the file won't take its save's place) */
{
    if (own_of(h) && g_save_of[h].writes) own_of(h)->failed = 1;
    for (int i = 5; i < MAXF; i++) if (!own_of(h) && g_save_of[h].spot && g_save_of[i].spot && !strcmp(g_save_of[i].at, g_save_of[h].at)) g_save_of[i].failed = 1;
    return 5;
}
static void save_at(int h, off_t at) { if (g_save_of[h].spot) g_spot[g_save_of[h].spot - 1].at = at; }
static void save_end(int h, off_t moved) { if (g_save_of[h].spot && moved > 0) g_spot[g_save_of[h].spot - 1].at += moved; }

static int close_handle(int h)                   /* 0, or -1: what was written isn't on the disk */
{
    int spot = g_save_of[h].spot, fd = g_files[h], failed = g_save_of[h].failed && g_save_of[h].writes;
    OwnSave *p = own_of(h);
    g_files[h] = -1;
    memset(&g_save_of[h], 0, sizeof g_save_of[h]);
    if (spot) {
        int shared = 0;
        for (int i = 5; i < MAXF; i++) shared |= g_save_of[i].spot == spot;
        if (!shared) g_spot[spot - 1].used = 0;
    }
    if (p) return --p->refs ? 0 : own_done(p);
    int bad = close(fd);
    return bad || (failed && !g_save_refused) ? -1 : 0;
}

/* The game ends as DOS ends a program: what it has open is closed. With an error, CODE, a save it was writing is not whole. */
static void dos_close_all(int code)
{
    for (int h = 5; h < MAXF; h++) if (g_files[h] >= 0) { if (code && own_of(h)) own_of(h)->failed = 1; close_handle(h); }
    own_end();
}

/* ---- the note that the game folder's save is gone ---- */
static uint32_t checksum(const char *at, int *ok)          /* (CRC-32, as the mod's zlib has it) */
{
    unsigned char buf[65536];
    uint32_t c = 0xFFFFFFFFu;
    ssize_t n = -1;
    int fd = open(at, O_RDONLY | O_BINARY);
    if (fd >= 0) {
        while ((n = read(fd, buf, sizeof buf)) > 0)
            for (ssize_t i = 0; i < n; i++) {
                c ^= buf[i];
                for (int k = 0; k < 8; k++) c = c >> 1 ^ (0xEDB88320u & -(c & 1));
            }
        close(fd);
    }
    *ok = n == 0;
    return ~c;
}

/* The note's name: SAVE01.SAV.deleted beside the save SAVE (its host path in the saves folder), a name no DOS file has. */
static int gone_note(const char *save, char *note, size_t n)
{
    int len = snprintf(note, n, "%s.deleted", save);
    if (len < 0 || (size_t)len >= n) return 0;
    char *name = strrchr(note, '/');
    for (char *c = name ? name + 1 : note; c < note + strlen(save); c++) *c = (char)toupper((unsigned char)*c);
    return 1;
}

/* What the note NOTE holds: 3, or 2 without a checksum (before 0.3.0); 0, there is none; -1, not to be read, or no note. */
static int read_note(const char *note, long long *size, long long *when, unsigned *sum)
{
    struct stat st;
    char text[128], more;
    int there = look(note, &st);
    if (there <= 0) return there;
#ifndef _WIN32
    if (lstat(note, &st)) return -1;
#endif
    if (!S_ISREG(st.st_mode)) { errno = EEXIST; return -1; }
    int fd = open(note, O_RDONLY | O_BINARY);
    if (fd < 0) return -1;
    ssize_t n = read(fd, text, sizeof text - 1);
    close(fd);
    if (n < 0) { errno = EIO; return -1; }
    text[n] = 0;
    int got = sscanf(text, "%lld %lld %x %c", size, when, sum, &more);
    if (got != 2 && got != 3) { errno = EEXIST; return -1; }        /* (another's file) */
    return got;
}

/* Is the game folder's COPY, as ST has it, the one the note for SAVE is about? 1, 0, or -1: not to be told. The time isn't
 * asked for where there is a checksum: it moves with a copy of the folder, and by an hour in summer on some drives. */
static int noted_gone_now(const char *save, const char *copy, const struct stat *st)
{
    char note[1600];
    long long size = -1, when = -1;
    unsigned sum = 0;
    if (!gone_note(save, note, sizeof note)) return 0;
    int got = read_note(note, &size, &when, &sum);
    if (got <= 0) return got && errno == EEXIST ? 0 : got;          /* (what is no note says nothing) */
    if (size != (long long)st->st_size) return 0;
    if (got == 2) return when == (long long)st->st_mtime;
    int ok;
    uint32_t c = checksum(copy, &ok);
    return ok ? c == sum : -1;
}

static int noted_gone(const char *save, const char *copy, const struct stat *st)
{
    int gone = -1;
    for (int left = 10; (gone = noted_gone_now(save, copy, st)) < 0 && left; left--) usleep(20000);
    return gone;
}

static int note_gone(const char *save, const char *copy, const struct stat *st)     /* 0: it could not be written */
{
    char note[1600], text[128];
    long long size, when;
    unsigned sum;
    int ok;
    uint32_t c = checksum(copy, &ok);
    if (!ok || !gone_note(save, note, sizeof note)) return 0;
    int there = read_note(note, &size, &when, &sum);
    char other[1700];
    Mark was;
    NewFile f;
    if (there < 0 || (there && mark(note, &was)) || new_file(&f, note, 0644)) return 0;
    int n = snprintf(text, sizeof text, "%lld %lld %08x\n", (long long)st->st_size, (long long)st->st_mtime, (unsigned)c);
    if (write(f.fd, text, (size_t)n) != n || name_file(&f, note, there ? &was : NULL, other)) { drop_file(&f); return 0; }
    return 1;
}

static void unnote_gone(const char *save)
{
    char note[1600];
    if (gone_note(save, note, sizeof note)) remove(note);
}

/* ---- where a save is ---- */
/* The game folder's own copy of the save DOS names, in PATH and ST, unless the game deleted it (SAVE: its host path in the
 * saves folder): 1; 0, there is none; -1, it can't be told. Why, in g_path_error. */
static int game_copy(const char *dos, const char *save, char *path, size_t n, struct stat *st)
{
    if (!dos_host_path(dos, path, n, 1)) return g_path_error == 5 ? -1 : 0;
    g_path_error = 5;
    int there = look(path, st);
    if (there < 0) return -1;
    int gone = there ? noted_gone(save, path, st) : 0;
    if (gone < 0) return -1;
    g_path_error = 2;
    return there && !gone;
}

/* The save DOS names: its place, in AT (in the saves folder, or without one in the game folder), and what is read, in FROM
 * and ST: the one in its place (HAD), or the game folder's copy. 1 if there is one; 0, there is none; -1, an error, for
 * g_path_error; -2, DOS's name is no save's. */
static int find_save(const char *dos, char *at, char *from, struct stat *st, int *had)
{
    int own = save_name_of(dos, at, SAVE_PATH);
    if (own < 0) { g_path_error = 5; return -1; }
    if (!own) {
        const char *name = dos;
        for (const char *c = dos; *c; c++) if (*c == '\\' || *c == '/' || *c == ':') name = c + 1;
        char bare[16];
        snprintf(bare, sizeof bare, "%.15s", name);
        for (size_t k = strlen(bare); k && (bare[k - 1] == ' ' || bare[k - 1] == '.'); ) bare[--k] = 0;
        if (!is_save_name(bare)) return -2;
        if (!dos_host_path(dos, at, SAVE_PATH, 0)) return -1;
    }
    int there = look(at, st);
    *had = there == 1;
    snprintf(from, SAVE_PATH, "%s", at);
    g_path_error = there ? 5 : 2;
    return there || !own ? there : game_copy(dos, at, from, SAVE_PATH, st);
}

/* Where a save in the place AT is written: what a link there leads to, unless that is the game folder's own copy of the save
 * DOS names, which stays. 0 if it leads nowhere. (On Windows a link's own place: what it leads to stays as it is.) */
static int real_place(const char *dos, char *at)
{
#ifndef _WIN32
    char real[4097], game[SAVE_PATH];
    struct stat link, st, other;
    if (lstat(at, &link)) return 0;
    if (!S_ISLNK(link.st_mode)) return 1;
    if (!realpath(at, real) || strlen(real) >= SAVE_PATH || look(real, &st) != 1) return 0;
    if (dos_host_path(dos, game, sizeof game, 1)) {
        if (look(game, &other) != 1) return 0;
        if (strcmp(game, at) && other.st_dev == st.st_dev && other.st_ino == st.st_ino) return 1;
    } else if (g_path_error == 5) return 0;
    strcpy(at, real);
#else
    (void)dos; (void)at;
#endif
    return 1;
}

/* Of the save called AT, deleted or renamed: its names that differ only in case, moved aside. The next would come up in its
 * place. */
static void other_spellings(const char *at)
{
    char folder[SAVE_PATH], found[256], other[SAVE_PATH + 256];
    snprintf(folder, sizeof folder, "%s", at);
    char *name = strrchr(folder, '/');
    if (!name) return;
    *name++ = 0;
    while (host_spelling(folder, name, found, sizeof found) > 0) {
        snprintf(other, sizeof other, "%s/%s", folder, found);
        if (aside(other)) return;
    }
}

/* DARKRUN.GFF is the game as it runs, no save: the games make it anew at each load and keep it open, and the mod reads it
 * meanwhile (what its world map shows). DARKSAVE.GFF, what a new game starts from, is one the games only read. Both are written
 * in place; only where they are is a save's. */
static int is_running(const char *at)
{
    const char *name = strrchr(at, '/');
    return name && (!strcasecmp(name + 1, "DARKRUN.GFF") || !strcasecmp(name + 1, "DARKSAVE.GFF"));
}

static int copy_save(const char *from, const char *to, Mark *m, Mark *made);
static int own_bytes(const char *dos, char *at);

/* The save DOS names, opened (MODE 0 to read), or CREATED: a handle; 0, and why in g_path_error; -1, it is no save. */
static int open_save(const char *dos, int mode, int created, int only_new)
{
    char at[SAVE_PATH], from[SAVE_PATH];
    struct stat st;
    Mark was = { 0 };
    int had = 0, there = find_save(dos, at, from, &st, &had);
    if (there == -2) return -1;
    if (there < 0) return 0;
    int write_it = created || mode, running = is_running(at);
    if (had) {
        char real[SAVE_PATH];
        snprintf(real, sizeof real, "%s", at);
        if (real_place(dos, real)) strcpy(at, real); else if (write_it) { g_path_error = 5; return 0; }
    }
    OwnSave *p = own_live(at);
    if (p && p->waits == WAITS_EMPTY && !mode && !created && (p->had ? mark(at, &was) || !same_file(&was, &p->was) : had)) {
        own_forget(p);                           /* (another program saved there since) */
        p = NULL;
    }
    if (!there && !p && !created) { g_path_error = 2; return 0; }
    if (only_new && (there || p)) { g_path_error = 0x50; return 0; }
    int h = handle_free();
    if (!h) { g_path_error = 4; return 0; }
    g_path_error = 5;
    if (there && S_ISDIR(st.st_mode)) return 0;
    int locked = had && ((dos_attr(&st) & 1) || access(at, W_OK));     /* (or another account's) */
    if (running && write_it && !locked) {
        Mark made;
        if (had ? own_bytes(dos, at) : there && !created && copy_save(from, at, &was, &made)) { g_path_error = 5; return 0; }
        g_files[h] = open(at, O_RDWR | O_BINARY | (created ? O_CREAT | O_TRUNC : 0), 0644);
        g_path_error = 5;                        /* (looking there may have told another) */
        return g_files[h] < 0 ? 0 : h;
    }
    if (created) {
        if (locked || (had && mark(at, &was))) return 0;
        if (p && p->refs) {                      /* (one handle has it still: it is emptied for both) */
            if (ftruncate(p->f.fd, 0)) return 0;
            p->wrote = 1;
        } else if (!(p = own_new(at, had, &was))) return 0;
        p->created = 1; p->old = there;
        all_on(p);
    }
    if (p) g_files[h] = p->f.fd;
    else {
        g_files[h] = open(from, O_RDONLY | O_BINARY);
        if (g_files[h] < 0) return 0;
        if (mark_fd(g_files[h], &was)) { close(g_files[h]); g_files[h] = -1; return 0; }
    }
    /* (a save that is read-only opens, as the games open one to load it for writing too; a write to it fails) */
    save_handle(h, at, p, write_it && !locked, had, &was);
    return h;
}

/* The save DOS names, deleted: 1; 0, and why in g_path_error; -1, it is no save's name. The game folder's own stays, under a
 * saves folder, noted as gone, or the next open would fall back to it. (It went too once, and with it the save of a DOSBox or
 * another program that plays from that folder: #343.) */
static int delete_save(const char *dos)
{
    char at[SAVE_PATH], from[SAVE_PATH], game[SAVE_PATH], real[SAVE_PATH];
    struct stat st, own;
    Mark was;
    int had = 0, there = find_save(dos, at, from, &st, &had);
    if (there == -2) return -1;
    if (there < 0) return 0;
    snprintf(real, sizeof real, "%s", at);
    if (had) real_place(dos, real);
    OwnSave *p = own_at(real);
    g_path_error = 5;
    if ((p && p->refs) || (had && mark(at, &was))) return 0;
    if (p) {
        int failed = p->waits == WAITS_FAILED;
        own_forget(p);
        if (failed) return 1;                    /* (a game that clears away what it could not write: that is gone already) */
    }
    if (!there) { g_path_error = 2; return p != NULL; }
    if (S_ISDIR(st.st_mode) || (dos_attr(&st) & 1)) return 0;
    int in_game = strcmp(at, from) != 0;
    if (!in_game) {
        char save[SAVE_PATH];
        if (save_name_of(dos, save, sizeof save) > 0 && (in_game = game_copy(dos, at, game, sizeof game, &own)) < 0) return 0;
    } else { strcpy(game, from); own = st; }
    g_path_error = 5;
    if (in_game && !note_gone(at, game, &own)) return 0;
    if (had && take_away(at, &was)) return 0;
    other_spellings(at);
    return 1;
}

static void keep_time(NewFile *f, unsigned long long time)       /* TIME: a Mark's */
{
#ifdef _WIN32
    FILETIME t = { (DWORD)time, (DWORD)(time >> 32) };
    SetFileTime((HANDLE)_get_osfhandle(f->fd), NULL, NULL, &t);
#else
    long long at = (long long)time, ns = at % 1000000000;            /* (before 1970 too) */
    if (ns < 0) ns += 1000000000;
    struct timespec t[2] = { { 0, UTIME_NOW }, { (time_t)((at - ns) / 1000000000), (long)ns } };
    futimens(f->fd, t);
#endif
}

/* FROM's bytes and date in a new file called TO, never in the place of another: 0, and both as they are; or -1. */
static int copy_save(const char *from, const char *to, Mark *m, Mark *made)
{
    NewFile f;
    int fd = open(from, O_RDONLY | O_BINARY);
    if (fd < 0) return -1;
    int ok = !mark_fd(fd, m) && !new_file(&f, to, 0644);
    if (ok) {
        ok = !copy_whole(fd, &f);
        if (ok) keep_time(&f, m->time);
        if (!ok || mark_fd(f.fd, made) || name_file(&f, to, NULL, NULL)) { int why = errno; drop_file(&f); errno = why; ok = 0; }
    }
    int why = errno;
    close(fd);
    errno = why;
    return ok ? 0 : -1;
}

/* A rename of DOS's NAME to TO, where one of them is a save's: 1; 0, and why in g_path_error; -1, neither is. */
static int rename_save(const char *name, const char *to)
{
    char at[SAVE_PATH], from[SAVE_PATH], dst[SAVE_PATH], other[SAVE_PATH], game[SAVE_PATH], save[SAVE_PATH];
    struct stat st, own, taken;
    int had = 0, had_to = 0;
    Mark was, made;
    int is = find_save(name, at, from, &st, &had), is_to = find_save(to, dst, other, &taken, &had_to);
    if (is == -2 && is_to == -2) return -1;
    if (is == -1) { find_save(name, at, from, &st, &had); return 0; }
    if (is_to == -1) return 0;
    OwnSave *p = is == -2 ? NULL : own_at(at), *q = is_to == -2 ? NULL : own_live(dst);
    g_path_error = 5;
    if (q || (p && p->refs)) return 0;
    if (p && p->waits == WAITS_EMPTY) {          /* (the game made it, and it has nothing in it yet) */
        if (own_place(p)) return 0;
        p->used = 0;
        is = find_save(name, at, from, &st, &had);
    }
    if (is == -2) {
        if (!dos_host_path(name, at, sizeof at, 1)) return 0;
        snprintf(from, sizeof from, "%s", at);
        had = is = 1;
    }
    if (is <= 0) { if (!is) g_path_error = 2; return 0; }
    if (is_to == -2) {
        if (!dos_host_path(to, dst, sizeof dst, 0)) return 0;
        is_to = look(dst, &taken);
    }
    g_path_error = 5;
    if (is_to) return 0;
    if (!had) {                                  /* (the only copy is the game folder's own: copied, not moved, and noted as gone: #343) */
        if (copy_save(from, dst, &was, &made)) return 0;
        if (note_gone(at, from, &st)) return 1;
        take_away(dst, &made);
        return 0;
    }
    int in_game = save_name_of(name, save, sizeof save) > 0 ? game_copy(name, at, game, sizeof game, &own) : 0;
    g_path_error = 5;
    if (in_game < 0 || (in_game && !note_gone(at, game, &own))) return 0;    /* (first: a stop after the move brought the old one up) */
    if (take_name(at, dst) == 0) { other_spellings(at); return 1; }
    if (errno == EXDEV && copy_save(at, dst, &was, &made) == 0) {
        if (take_away(at, &was) == 0) { other_spellings(at); return 1; }
        take_away(dst, &made);
    }
    if (in_game) unnote_gone(at);
    return 0;
}

/* The save AT has bytes that are its own alone: a hard link of another file, or one that leads to the game folder's, becomes a
 * whole copy. What is set on AT was set on that one too. 0, or -1. */
static int own_bytes(const char *dos, char *at)
{
    Mark m;
    if (!real_place(dos, at) || mark(at, &m)) return -1;
#ifndef _WIN32
    struct stat st;
    if (lstat(at, &st)) return -1;
    if (S_ISLNK(st.st_mode)) m.links = 2;
#endif
    if (m.links < 2) return 0;
    OwnSave *p = own_new(at, 1, &m);
    int fd = open(at, O_RDONLY | O_BINARY);
    int ok = p && fd >= 0 && !copy_whole(fd, &p->f);
    if (fd >= 0) close(fd);
    if (ok) keep_time(&p->f, m.time);
    ok = ok && !own_place(p);
    if (p) own_forget(p);
    return ok ? 0 : -1;
}

/* The attributes of the save DOS names are set: on a copy in the saves folder, never the game folder's. 1; 0, and why in
 * g_path_error; -2, it is no save's name. */
static int mark_save(const char *dos, int read_only, int folder)
{
    char at[SAVE_PATH], from[SAVE_PATH];
    struct stat st;
    Mark was, made;
    int had = 0, there = find_save(dos, at, from, &st, &had);
    if (there == -2) return -2;
    if (there <= 0) return 0;
    g_path_error = 5;
    if (folder != (S_ISDIR(st.st_mode) != 0) || own_live(at)) return 0;
    if (!had && copy_save(from, at, &was, &made)) return 0;
    if (had && !folder && own_bytes(dos, at)) there = 0;
    g_path_error = 5;                            /* (looking there may have told another) */
    if (!there) return 0;
    return folder || chmod(at, read_only ? (st.st_mode & ~0222) : (st.st_mode | S_IWUSR)) == 0;
}
