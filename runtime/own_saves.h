/*
 * own_saves.h - the games' saves and rosters, as dos.c opens, writes, deletes and renames them. (A part of dos.c.)
 *
 * What holds, in the saves folder and, without one, in the game folder:
 *  A. A save on the disk is always a whole one. What the game writes in it is kept in memory. When the game closes the handle
 *     it wrote by, or a duplicate of it, all of it goes to a new file (new_file.h), which takes the save's place in one step
 *     once it is on the disk, whoever else has the save open. If that fails, as on a full disk, or as the save is read-only,
 *     the player is asked to try again (g_save_refused), each time from the bytes in memory; if they give up, or the program
 *     ends first, the save is as it was before. Whoever was not asked, the game is told. (DOS wrote over the old one. One made
 *     and closed with nothing in it, as the games do first, is not on the disk before it is written. The games take a failed
 *     close for none, "GAME SAVED", or end with an error. Asked in between to have it on the disk, AH=68h, the program says
 *     yes and waits for the close: a game asks with the roster half made.) A window that is shut ends the program after that:
 *     also after the player's answer, and once a save they were asked about and want to try again is made (dos_ends, owed).
 *     And a save whose own list of pieces can't be read back takes no save's place unless the player says so (reads_back).
 *  B. An error is no answer. A save is not there only when the system says so. When it can't tell, the call fails with
 *     error 5, "access denied", rather than take the save for gone, or fill its place with an older one.
 *  C. A save that another program put there since the game opened its own is not lost: it is kept as "SAVE01.SAV.other".
 *     Also where that one came under another spelling, or in the place of a link: the game's goes where DOS's name leads as it
 *     is put there.
 *     The game folder's own saves, under a saves folder, are only read.
 *     And a save that is a link to the one the game writes, or to one on the way that its link leads, in whatever folder, gets a
 *     file of its own first (way_apart). For one in the game folder, under a saves folder, that is one in the saves folder (read_apart).
 *  D. The note that the game folder's save is deleted (SAVE01.SAV.deleted) is only ever written where there is none, or
 *     another such note. It holds the save's size, time and checksum.
 *  E. DARKRUN.GFF, the game as it runs, from which every save is made, is no save itself: the mod reads it meanwhile, so it
 *     is written in place too, as DOS does (docs/DESIGN.md's table). But the game reads its own bytes, from memory, whatever
 *     the disk made of them and whoever else writes there, such as the same game started twice. If the file isn't as the last
 *     write left it, all of it is written again at the next: to a new file, if it is one with another
 *     by now. (Just after a save it has the same bytes as that, and there are programs that make one file of two such.)
 * What no program can rule out: on Windows, and on the few drives of Linux that can't swap two files, one that another
 * program puts under a save's name in the instant between the last look at it (C) and the next step, the one that takes its
 * place; a file that another program makes one with DARKRUN.GFF (E) in the instant between the last look at that and the
 * write, which goes to both; one that is written over the save itself in the instant between the last look at its bytes (C) and
 * the swap, just as long and with its date put back; and a folder for saves whose drive is off, which is there and empty, as a new
 * one is.
 */
#include "new_file.h"

#define SAVE_PATH 1500
#define MOST_BYTES ((size_t)256 << 20)                      /* (far more than a save; a game gone wrong gets an error) */
typedef struct { unsigned char *b; size_t size, room; } Bytes;
typedef struct {                                            /* a file that the game writes, or has made */
    int used, refs, wrote, created;
    int dirty, broken, failed, told;                        /* written, and not on the disk yet; not all of it is here; it won't be; the player knows */
    int had; Mark was;                                      /* the save in its place as the game opened it, or as it was last put there, if it HAD one */
    int summed; uint32_t sum;                               /* (and the checksum of its bytes; SUMMED 0: they couldn't be read) */
    int runs, fd, behind; time_t tried; Mark now, folder;   /* (E: in place too, by FD; BEHIND: the disk hasn't got it all; the file as the last write left it, and its folder as links_apart saw it) */
    Bytes all;
    char at[SAVE_PATH], dos[260];                           /* (and DOS's name for it, whole; "", it has none) */
} OwnSave;                                                  /* (with no handle on it: made, and closed with nothing in it; one that FAILED; or E) */
static OwnSave g_own[MAXF];
/* A handle on a save: its place in the file, shared with a second one of the same (AH=45h), as is that it wrote since the save
 * was last on the disk; and the save's path. */
static struct { int used, wrote; off_t at; } g_spot[MAXF];
static struct { int spot, own, writes; char at[SAVE_PATH]; } g_save_of[MAXF];   /* (SPOT and OWN: from 1; 0, none) */
enum { IN_MEMORY = 0x10000000 };                            /* g_files of a handle on an OwnSave: no descriptor */

static OwnSave *own_of(int h) { return g_save_of[h].own ? &g_own[g_save_of[h].own - 1] : NULL; }

static OwnSave *own_at(const char *at)
{
    for (int i = 0; i < MAXF; i++) if (g_own[i].used && !strcmp(g_own[i].at, at)) return &g_own[i];
    return NULL;
}

static void own_forget(OwnSave *p)
{
    if (p->fd >= 0) close(p->fd);
    free(p->all.b);
    memset(p, 0, sizeof *p);
}
/* DOS's name with its drive, however it was written: "C:DARKRUN.GFF". */
static int whole_name(const char *dos, char out[260])
{
    int drive = dos[0] && dos[1] == ':';
    snprintf(out, 260, "%c:", drive ? toupper((unsigned char)dos[0]) : 'C');
    return dos_canonical(dos + 2 * drive, out + 2, 256);
}
/* The one that DOS names, or in the place AT. (Another program can change where that name leads.) */
static OwnSave *own_called(const char *dos, const char *at)
{
    char whole[260];
    if (whole_name(dos, whole)) for (int i = 0; i < MAXF; i++) if (g_own[i].used && !strcasecmp(g_own[i].dos, whole)) return &g_own[i];
    return own_at(at);
}
static OwnSave *own_whole(const char *dos, const char *at)  /* ... and one that could not be written is none */
{
    OwnSave *p = own_called(dos, at);
    if (p && p->failed && !p->refs) { own_forget(p); p = NULL; }
    return p;
}

/* The program ends from its other thread, as the player closes the window: what is on its way to the disk gets there first, and
 * nothing new begins. */
enum { ENDS = 1, ENDED };                                   /* g_ending: the player can still be asked; nobody any more */
static int g_at_disk, g_ending;
static const char *g_placing;                               /* the save that is on its way */
/* A save that the player was asked about and wants to try again, "Nothing is lost": the game may need some calls yet to make it. */
static struct { int is; char at[SAVE_PATH], dos[260]; } g_owed;
static void owed(const char *dos, const char *at)
{
    snprintf(g_owed.dos, sizeof g_owed.dos, "%s", dos);
    snprintf(g_owed.at, sizeof g_owed.at, "%s", at);
    __atomic_store_n(&g_owed.is, 1, __ATOMIC_SEQ_CST);
}
static void owed_no_more(const char *dos) { if (!strcasecmp(g_owed.dos, dos)) __atomic_store_n(&g_owed.is, 0, __ATOMIC_SEQ_CST); }
/* Is the program to wait yet (host.c)? 1, and AT is the save on its way, or NULL for another file. */
int dos_ends(const char **at)
{
    __atomic_store_n(&g_ending, ENDS, __ATOMIC_SEQ_CST);
    int more = __atomic_load_n(&g_owed.is, __ATOMIC_SEQ_CST);
    *at = __atomic_load_n(&g_placing, __ATOMIC_SEQ_CST);
    if (!*at && more) *at = g_owed.at;
    return more || __atomic_load_n(&g_at_disk, __ATOMIC_SEQ_CST);
}
static void exit_end(void)
{
    if (__atomic_exchange_n(&g_ending, ENDED, __ATOMIC_SEQ_CST)) return;       /* (dos_ends has waited) */
    for (int left = 3000; left && __atomic_load_n(&g_at_disk, __ATOMIC_SEQ_CST); left--) usleep(10000);
}

/* The one asked about is whole, but its list of pieces doesn't read back (reads_back): 1, and yes means "save it all the same". */
int g_save_unreadable;
/* The save AT can't be written: does the player want to try again (host.c's box)? 1; 0, no, and they know; -1, there is nobody to
 * ask, and the game alone is told. NULL is the same. */
int (*g_save_refused)(const char *at);
static int ask(const char *at) { return g_save_refused && __atomic_load_n(&g_ending, __ATOMIC_SEQ_CST) != ENDED ? g_save_refused(at) : -1; }
static int ask_about(OwnSave *p)
{
    int again = ask(p->at);
    p->told |= again >= 0;
    if (again > 0) owed(p->dos, p->at);
    return again > 0;
}

static void disk_ends(void) { __atomic_store_n(&g_at_disk, 0, __ATOMIC_SEQ_CST); }
static void disk_begins(void)
{
    __atomic_store_n(&g_at_disk, 1, __ATOMIC_SEQ_CST);
    for (int end; (end = __atomic_load_n(&g_ending, __ATOMIC_SEQ_CST)) != 0; usleep(10000)) {
        if (end == ENDS && __atomic_load_n(&g_owed.is, __ATOMIC_SEQ_CST)) return;
        disk_ends();                             /* (too late: the program is ending) */
    }
}

/* ---- bytes in memory, and on the disk ---- */
static int room_for(Bytes *a, size_t size)                  /* (what is new in it is 0) */
{
    if (size > MOST_BYTES) { errno = EFBIG; return -1; }
    if (size > a->room) {
        size_t room = size + size / 2 + 65536;
        unsigned char *b = realloc(a->b, room);
        if (!b) return -1;
        memset(b + a->room, 0, room - a->room);
        a->b = b; a->room = room;
    }
    return 0;
}
static int put_bytes(Bytes *a, size_t at, const void *from, size_t n)
{
    if (room_for(a, at > MOST_BYTES ? at : at + n)) return -1;
    if (at > a->size) memset(a->b + a->size, 0, at - a->size);
    memcpy(a->b + at, from, n);
    if (at + n > a->size) a->size = at + n;
    return 0;
}

/* Every byte of the file FD, one that nobody was writing meanwhile, as M has it: 0, and in A, to be freed; or -1. */
static int load(int fd, Bytes *a, Mark *m)
{
    Mark now;
    memset(a, 0, sizeof *a);
    for (int left = 5; ; left--) {
        ssize_t n = -1;
        a->size = 0;
        if (mark_fd(fd, m) || lseek(fd, 0, SEEK_SET) < 0) break;
        while (!room_for(a, a->size + 65536) && (n = read(fd, a->b + a->size, 65536)) > 0) { a->size += (size_t)n; n = -1; }
        if (n || mark_fd(fd, &now)) break;
        if (same_file(m, &now) && a->size == now.size) return 0;
        if (!left) { errno = EBUSY; break; }
        usleep(200000);
    }
    int why = errno;
    free(a->b);
    memset(a, 0, sizeof *a);
    errno = why;
    return -1;
}

/* CRC-32, as the mod's zlib has it: of the bytes A, and of the file AT. */
static uint32_t crc_on(uint32_t c, const unsigned char *b, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        c ^= b[i];
        for (int k = 0; k < 8; k++) c = c >> 1 ^ (0xEDB88320u & -(c & 1));
    }
    return c;
}
static uint32_t sum_of(const Bytes *a) { return ~crc_on(0xFFFFFFFFu, a->b, a->size); }
static uint32_t checksum(const char *at, int *ok)
{
    unsigned char buf[65536];
    uint32_t c = 0xFFFFFFFFu;
    ssize_t n = -1;
    int fd = open(at, O_RDONLY | O_BINARY);
    if (fd >= 0) {
        while ((n = read(fd, buf, sizeof buf)) > 0) c = crc_on(c, buf, (size_t)n);
        close(fd);
    }
    *ok = n == 0;
    return ~c;
}
/* Has the file AT the checksum SUM? (No, if that can't be told.) */
static int has_sum(const char *at, uint32_t sum) { int ok; uint32_t is = checksum(at, &ok); return ok && is == sum; }

static int write_all(int fd, const unsigned char *b, size_t size)
{
    for (size_t done = 0; done < size; ) {
        ssize_t n = write(fd, b + done, (unsigned)(size - done));
        if (n <= 0) { if (!n) errno = ENOSPC; return -1; }
        done += (size_t)n;
    }
    return 0;
}

/* The file FD is dated TIME, a Mark's, or 0: now. (On Windows that is said too: the date of what was written there changes once
 * more as its handle is closed, and the Mark of the file would be another program's.) */
static void keep_time(int fd, unsigned long long time)
{
#ifdef _WIN32
    FILETIME t = { (DWORD)time, (DWORD)(time >> 32) };
    if (!time) GetSystemTimeAsFileTime(&t);
    SetFileTime((HANDLE)_get_osfhandle(fd), NULL, NULL, &t);
#else
    if (!time) return;
    long long at = (long long)time, ns = at % 1000000000;            /* (before 1970 too) */
    if (ns < 0) ns += 1000000000;
    struct timespec t[2] = { { 0, UTIME_NOW }, { (time_t)((at - ns) / 1000000000), (long)ns } };
    futimens(fd, t);
#endif
}

/* F is a new file in AT's folder with the bytes A in it, all of them on the disk, dated as M is (NULL: now): 0; or -1, and there is none. */
static int whole_file(NewFile *f, const char *at, const Bytes *a, const Mark *m)
{
    if (new_file(f, at, 0644)) return -1;
    int bad = write_all(f->fd, a->b, a->size);
    if (!bad) keep_time(f->fd, m ? m->time : 0);
    if (bad || to_disk(f->fd)) { int why = errno; drop_file(f); errno = why; return -1; }
    return 0;
}

/* ---- a save takes its place ---- */
/* Another program's save, FROM, gets the name TO, one nobody has, for the slot AT: a second name (AS WELL), or this one alone. */
static int aside_to(const char *from, const char *at, char to[SAVE_PATH + 32], int as_well)
{
    for (int n = 1; n < 1000; n++) {
        if (n == 1) snprintf(to, SAVE_PATH + 32, "%s.other", at); else snprintf(to, SAVE_PATH + 32, "%s.other%d", at, n);
        if ((as_well ? second_name(from, to) : take_name(from, to)) == 0) return 0;
        if (errno != EEXIST) return -1;
    }
    return -1;
}
static void told_aside(const char *at, const char *to) { fprintf(stderr, "[dos] another program saved %s meanwhile: that one is %s now\n", at, to); }
static int aside_from(const char *from, const char *at)
{
    char to[SAVE_PATH + 32];
    if (aside_to(from, at, to, 0)) return -1;
    told_aside(at, to);
    return 0;
}

/* F, which is whole, is the save AT from now on, instead of the one that was there as WAS (HAD). Another one that is there is kept. SUM:
 * the checksum of that one's bytes, or NULL. (A program that brings a save from elsewhere can write over the file and give it back
 * its date: only the bytes tell.) */
static int own_place(NewFile *f, const char *at, int had, const Mark *was, const uint32_t *sum)
{
    struct stat st;
    char other[1700], to[SAVE_PATH + 32];
    for (int i = 0; i < 100; i++) {
        Mark now, kept;
        int there = look(at, &st), linked = 0, moved = 0;
        if (there < 0 || (there && mark(at, &now))) return -1;
        if (there && S_ISDIR(st.st_mode)) { errno = EISDIR; return -1; }
        int same = there && had && same_file(&now, was) && (!sum || has_sum(at, *sum));
        if (there && !same) {
            linked = aside_to(at, at, to, 1) == 0;             /* (two names for a moment, never none) */
            if (linked && (mark(to, &kept) || !same_file(&now, &kept))) { take_away(to, &now); continue; }
            if (!linked && !(moved = !aside_to(at, at, to, 0)) && errno != ENOENT) return -1;
        }
        int over = there && !moved && (linked || same);
        if (name_file(f, at, over ? &now : NULL, other) == 0) {
            if (over && other[0]) aside_from(other, at);
            if (linked || moved) told_aside(at, to);
            return 0;
        }
        int why = errno;
        if (linked) take_away(to, &now);
        if (moved && why != EEXIST) take_name(to, at);         /* (back: it is the save, as ours isn't) */
        errno = why;
        if (why != EEXIST) return -1;
    }
    return -1;
}

/* Is the file AT, as ST has it, one that can't be written? 1: read-only, or another account's; 0; -1: it can't be told. */
static int is_locked(const char *at, const struct stat *st)
{
    if (dos_attr(st) & 1) return 1;
    if (access(at, W_OK) == 0) return 0;
    return errno == EACCES || errno == EPERM || errno == EROFS ? 1 : -1;
}

static int place_of(const char *dos, char *at, struct stat *st, int *own);
static int real_place(const char *dos, char *at);
static int is_running(const char *at);
static int links_apart(const char *at);
static int way_apart(const char *dos, char *at);

static int own_placed(OwnSave *p)                /* P's bytes are the save in its place: 0, or -1 */
{
    NewFile f;
    struct stat st;
    char at[SAVE_PATH];
    Mark now;
    int own, there = place_of(p->dos[0] ? p->dos : p->at, at, &st, &own);
    int ours = there == 1 && p->had && p->summed && mark(at, &now) == 0 && same_file(&now, &p->was);
    if (there < 0 || (there && way_apart(p->dos, at))) return -1;
    /* (what a link of the slot's led to got a file of its own just now: it is still the save that was there, and no other program's) */
    if (ours && mark(at, &now) == 0 && !same_file(&now, &p->was) && has_sum(at, p->sum)) p->was = now;
    if (strcmp(p->at, at)) strcpy(p->at, at);    /* (where the game will look for it: that can be another place by now) */
    int locked = there == 1 ? is_locked(p->at, &st) : 0;
    if (locked < 0) return -1;
    if (locked) { errno = EACCES; return -1; }
    if (whole_file(&f, p->at, &p->all, NULL)) return -1;
#ifndef _WIN32
    if (p->had && there) fchmod(f.fd, st.st_mode & 0777);
#endif
    if (own_place(&f, p->at, p->had && p->summed, &p->was, &p->sum) == 0) { p->had = p->summed = 1; p->was = f.is; p->sum = sum_of(&p->all); return 0; }
    int why = errno;
    drop_file(&f);
    errno = why;
    return -1;
}

/* A new file for the save AT, HAD there as WAS, called DOS. NULL: errno. */
static OwnSave *own_new(const char *dos, const char *at, int had, const Mark *was)
{
    static int ends;
    if (!ends++) atexit(exit_end);
    OwnSave *p = own_at(at);
    for (int i = 0; i < MAXF && !p; i++) if (!g_own[i].used) p = &g_own[i];
    for (int i = 0; i < MAXF && !p; i++) if (!g_own[i].refs && !g_own[i].runs) p = &g_own[i];
    if (!p) { errno = EMFILE; return NULL; }
    if (p->used) own_forget(p);                  /* (one that waited) */
    p->used = 1; p->fd = -1;
    snprintf(p->at, sizeof p->at, "%s", at);
    snprintf(p->dos, sizeof p->dos, "%s", dos);
    p->had = had;
    if (had) p->was = *was;
    return p;
}

/* Is AT a link? Yes too, if that can't be told: then it is taken care of as one. */
static int is_link(const char *at)
{
#ifdef _WIN32
    WIN32_FIND_DATAA is;
    DWORD a = GetFileAttributesA(at);
    if (a == INVALID_FILE_ATTRIBUTES) return look(at, NULL) != 0;
    if (!(a & FILE_ATTRIBUTE_REPARSE_POINT)) return 0;
    HANDLE h = FindFirstFileA(at, &is);
    if (h != INVALID_HANDLE_VALUE) FindClose(h);
    return h == INVALID_HANDLE_VALUE || is.dwReserved0 == IO_REPARSE_TAG_SYMLINK;
#else
    struct stat st;
    return lstat(at, &st) ? errno != ENOENT && errno != ENOTDIR : S_ISLNK(st.st_mode);
#endif
}

/* Is the file AT, as M has it, one with another: by a second name, or as a link? */
static int is_shared(const char *at, const Mark *m) { return m->links > 1 || is_link(at); }

/* The file AT, as WAS has it, is one by itself from now on, with the bytes ALL (dated as WAS, if SAME): 0, or -1. */
static int alone(const char *at, const Bytes *all, const Mark *was, int same)
{
    NewFile f;
    if (whole_file(&f, at, all, same ? was : NULL)) return -1;
#ifndef _WIN32
    struct stat st;
    if (stat(at, &st) == 0) fchmod(f.fd, st.st_mode & 0777);
#endif
    if (own_place(&f, at, 1, was, NULL) == 0) return 0;
    int why = errno;
    drop_file(&f);
    errno = why;
    return -1;
}

/* The saves in the folder of the file AT that are links to it get files of their own, with the bytes they have now: how many did; or -1. */
static int links_split(const char *at)
{
    char folder[SAVE_PATH], other[SAVE_PATH + 256];
    Mark is, one, was;
    if (mark(at, &is)) return look(at, NULL) ? -1 : 0;
    snprintf(folder, sizeof folder, "%s", at);
    char *name = strrchr(folder, '/');
    if (!name) return 0;
    *name++ = 0;
    DIR *d = open_folder(folder);
    if (!d) return -1;
    int bad = 0, split = 0;
    for (struct dirent *e; !bad && (errno = 0, (e = readdir(d))); ) {
        if (!strcmp(e->d_name, name) || !is_save_name(e->d_name)) continue;
        snprintf(other, sizeof other, "%s/%s", folder, e->d_name);
        if (!is_link(other)) continue;
        if (mark(other, &one)) {                            /* (one that leads nowhere, as its drive is off, doesn't lead to AT; or it can't be told) */
            bad = errno != ENOENT && errno != ENOTDIR && look(other, NULL) != 0;
            continue;
        }
        if (one.disk != is.disk || one.id != is.id) continue;
        Bytes all = { 0 };
        int fd = open(other, O_RDONLY | O_BINARY);
        bad = fd < 0 || load(fd, &all, &was);
        if (fd >= 0) close(fd);
        bad = bad || alone(other, &all, &was, 1);
        split += !bad;
        free(all.b);
    }
    int why = errno;
    closedir(d);
    errno = why;
    return bad || why ? -1 : split;
}

static int copy_save(const char *from, const char *to, Mark *m, Mark *made);
static int noted_gone(const char *save, const char *copy, const struct stat *st);

/* The slots that the game reads from GAME, its own folder, as SAVES has none of theirs, by a link to the file that IS has: SAVES gets
 * each with the bytes it has now, and GAME stays as it is, only read (#454). 0, or -1. */
static int read_apart_in(const char *game, const char *saves, const Mark *is)
{
    char from[SAVE_PATH + 256], to[SAVE_PATH + 256], found[256];
    struct stat st;
    Mark one, made;
    DIR *d = open_folder(game);
    if (!d) return look(game, NULL) ? -1 : 0;
    int bad = 0;
    for (struct dirent *e; !bad && (errno = 0, (e = readdir(d))); ) {
        if (!is_save_name(e->d_name)) continue;
        snprintf(from, sizeof from, "%s/%s", game, e->d_name);
        if (!is_link(from)) continue;
        if (mark(from, &one)) {                             /* (as in links_split) */
            bad = errno != ENOENT && errno != ENOTDIR && look(from, NULL) != 0;
            continue;
        }
        if (one.disk != is->disk || one.id != is->id) continue;
        if (host_spelling(game, e->d_name, found, sizeof found) < 0) { bad = 1; continue; }
        if (strcmp(found, e->d_name)) continue;             /* (the game reads another spelling of it) */
        int there = host_spelling(saves, e->d_name, found, sizeof found);
        if (there) { bad = there < 0; continue; }
        snprintf(to, sizeof to, "%s/%s", saves, e->d_name);
        for (char *c = strrchr(to, '/'); *c; c++) *c = (char)toupper((unsigned char)*c);
        int gone = look(from, &st) == 1 ? noted_gone(to, from, &st) : -1;
        bad = gone < 0 || (!gone && copy_save(from, to, &one, &made));
    }
    int why = errno;
    closedir(d);
    errno = why;
    return bad || why ? -1 : 0;
}
static int read_apart(const char *at)
{
    Mark is;
    if (mark(at, &is)) return look(at, NULL) ? -1 : 0;
    if (g_saves_dir[0] && g_game_dir && read_apart_in(g_game_dir, g_saves_dir, &is)) return -1;
    for (int m = 0; m < g_nmounts; m++) if (g_mounts[m].saves[0] && read_apart_in(g_mounts[m].dir, g_mounts[m].saves, &is)) return -1;
    return 0;
}

/* The file AT is about to change, or to go. Another save in its folder that is a link to it (some programs make that of two files
 * alike) gets a file of its own first. Until there is none: where AT is a link itself, what it leads to can have got a new file, and then
 * a link to AT leads there too. 0, or -1. */
static int links_apart(const char *at)
{
    int split = 0;
    if (read_apart(at)) return -1;
    for (int left = 40; left && (split = links_split(at)) > 0; left--) {}
    if (split > 0) errno = ELOOP;
    return split ? -1 : 0;
}

/* Has the place TO, where a link AT leads, the name of another save, or of the game as it runs? */
static int is_anothers(const char *to, const char *at)
{
    const char *name = strrchr(at, '/'), *other = strrchr(to, '/');
    return !name || !other || (strcasecmp(other, name) && (is_save_name(other + 1) || is_running(other)));
}

/* AT is a link: it is the place that it leads to, one step on: 1; 0, it is none; -1. */
static int next_place(char at[SAVE_PATH])
{
#ifndef _WIN32
    char to[SAVE_PATH], next[2 * SAVE_PATH];
    struct stat st;
    if (lstat(at, &st)) return -1;
    if (!S_ISLNK(st.st_mode)) return 0;
    ssize_t n = readlink(at, to, sizeof to);
    if (n < 0) return -1;
    if (n == sizeof to) { errno = ENAMETOOLONG; return -1; }
    char *name = strrchr(at, '/');
    int len = snprintf(next, sizeof next, "%.*s%.*s", to[0] == '/' || !name ? 0 : (int)(name + 1 - at), at, (int)n, to);
    if (len >= SAVE_PATH) { errno = ENAMETOOLONG; return -1; }
    strcpy(at, next);
    return 1;
#else
    (void)at;
    return 0;
#endif
}

/* The save DOS names, in the place AT, is about to be written: AT is where (real_place), and no other save is a link to what changes there,
 * neither in AT's own folder nor in any that its link leads through (#446). 0, or -1. */
static int way_apart(const char *dos, char *at)
{
    char real[SAVE_PATH], step[SAVE_PATH];
    for (int left = 40; left; left--) {
        if (links_apart(at)) return -1;
        strcpy(real, at);
        if (!real_place(dos, real)) return -1;
        if (!strcmp(real, at)) return 0;                    /* (it is no link, or it gets a file of its own in the link's place, and what that led to stays) */
        strcpy(step, at);
        int split = 0, more = 0;
        for (int steps = 40; steps && !split && (more = next_place(step)) > 0; steps--) split = links_split(step);
        if (split < 0 || more < 0) return -1;
        if (!split) { strcpy(at, real); return 0; }         /* (else a part of the way itself can be what got a new file) */
    }
    errno = ELOOP;
    return -1;
}

static int open_alone(const char *at)            /* AT, there or not, to be written in place: -1 if it is one with another */
{
    Mark is;
    int fd = is_link(at) ? (errno = EACCES, -1) : open(at, O_RDWR | O_CREAT | O_BINARY, 0644);
    if (fd < 0 || (mark_fd(fd, &is) == 0 && is.links < 2)) return fd;
    close(fd);
    errno = EACCES;
    return -1;
}

/* What the game wrote in P, N bytes at AT (or nothing new), on the disk too, in place (E). If it can't be, or if the file isn't as
 * the last write left it (another program deleted, replaced or wrote it), all of it is written, now or later. */
static void in_place(OwnSave *p, size_t at, size_t n, int now)
{
    time_t t = time(NULL);
    int late = p->behind;
    Mark is;
    if (late && !now && t == p->tried) return;   /* (a drive that is off can take long to say so) */
    char folder[SAVE_PATH];
    Mark as = { 0 };
    snprintf(folder, sizeof folder, "%s", p->at);
    char *name = strrchr(folder, '/');
    if (name) *name = 0;
    int there = mark(p->at, &is) == 0, shared = there && is_shared(p->at, &is), known = name && mark(folder, &as) == 0;
    if (there && !(known && same_file(&as, &p->folder))) {              /* (a link that is made changes the folder's date) */
        if (links_apart(p->at)) { p->behind = 1; p->tried = t; return; }
        if (known) p->folder = as;
    }
    if (!there || shared || !same_file(&is, &p->now)) p->behind = 1;
    if (p->behind) {
        if (p->fd >= 0) close(p->fd);
        p->fd = -1; at = 0; n = p->all.size;
    } else if (!n) return;
    if (p->fd < 0 && !(shared && alone(p->at, &p->all, &is, 0))) p->fd = open_alone(p->at);
    if (p->fd >= 0 && mark_fd(p->fd, &is) == 0 && is.links > 1) {       /* (made one with another since that look: the last one before the write) */
        close(p->fd);
        p->behind = 1; at = 0; n = p->all.size;
        p->fd = mark(p->at, &is) || alone(p->at, &p->all, &is, 0) ? -1 : open_alone(p->at);
    }
    int bad = p->fd < 0 || (p->behind && ftruncate(p->fd, (off_t)n)) || lseek(p->fd, (off_t)at, SEEK_SET) < 0 || write_all(p->fd, p->all.b + at, n);
    if (!bad) { keep_time(p->fd, 0); bad = mark_fd(p->fd, &p->now) != 0; }
    if (bad && !late) fprintf(stderr, "[dos] %s could not be written (%s): the game goes on with what it has in memory\n", p->at, strerror(errno));
    p->behind = bad; p->tried = t;
}

/* Can the game's file of pieces A (GFF) be read again: is its list inside it, whole, every piece of it inside too, and none over the list?
 * (A file that is no such one is not looked at.) The games write that list only as they close DARKRUN.GFF, and after a save that failed
 * they left it open: the copies made from it had a list that a longer piece was written over, with no error (ElWardoLoco's find; the mod
 * mends it). Pieces are not held against each other, nor a list that is odd but reads: a good save must never be refused here. */
static uint32_t le32(const unsigned char *b) { return b[0] | b[1] << 8 | b[2] << 16 | (uint32_t)b[3] << 24; }
static int reads_back(const Bytes *a)
{
    if (a->size < 28 || memcmp(a->b, "GFFI", 4)) return 1;
    uint64_t list = le32(a->b + 12), end = list + le32(a->b + 16), at;
    if (end > a->size || list + 8 > end || le32(a->b + list) < 8 || (at = list + le32(a->b + list)) + 2 > end) return 0;
    int kinds = a->b[at] | a->b[at + 1] << 8;
    for (at += 2; kinds--; ) {
        if (at + 8 > end) return 0;
        uint32_t count = le32(a->b + at + 4);
        at += 8;
        if (count & 0x80000000u) {                          /* (its pieces are in a table of their own: only the runs of their numbers here) */
            if (at + 12 > end) return 0;
            at += 12 + 8 * (uint64_t)le32(a->b + at + 8);
            if (at > end) return 0;
            continue;
        }
        if (at + 12 * (uint64_t)count > end) return 0;
        for (; count--; at += 12) {
            uint64_t from = le32(a->b + at + 4), to = from + le32(a->b + at + 8);
            if (to > a->size || (to > from && from < end && to > list)) return 0;
        }
    }
    /* (the list of free room follows the last kind at once, in every save and file of both games: further on, kinds are missing) */
    return list + le32(a->b + list + 4) <= at;
}

/* What the game wrote in P is the save now: 0, or -1 if it isn't and only the game can be told. (A player who was asked knows, and
 * the game goes on: it would end with an error, or say "GAME SAVED" all the same.) */
static int own_saved(OwnSave *p)
{
    if (p->runs) in_place(p, 0, 0, 1);
    if (p->runs || !p->dirty) return 0;
    __atomic_store_n(&g_placing, p->at, __ATOMIC_SEQ_CST);
    int unreadable = 0;
    if (!p->broken && !reads_back(&p->all)) {    /* (nobody to ask: it is not made, and the game is told) */
        g_save_unreadable = 1;
        int all_the_same = ask(p->at);
        g_save_unreadable = 0;
        p->told |= all_the_same >= 0;
        unreadable = all_the_same <= 0;
    }
    int bad = p->broken || unreadable || own_placed(p);
    while (bad && !p->broken && !unreadable && ask_about(p)) bad = own_placed(p);
    __atomic_store_n(&g_placing, NULL, __ATOMIC_SEQ_CST);
    if (bad) fprintf(stderr, "[dos] %s could not be written (%s): it is as it was before\n", p->at, p->broken ? "the game didn't finish it" : unreadable ? "its list of pieces doesn't read back" : strerror(errno));
    owed_no_more(p->dos);
    p->dirty = 0; p->failed = bad != 0;
    if (!bad) p->created = 0;
    errno = ENOSPC;
    return bad && !p->told ? -1 : 0;
}

/* No handle has P any more. */
static void own_done(OwnSave *p)
{
    if (p->runs) {                               /* (the game goes on with it when it opens it again) */
        in_place(p, 0, 0, 1);
        if (p->fd >= 0 && close(p->fd)) p->behind = 1;
        p->fd = -1;
    } else if (p->failed) {                      /* (kept for delete_save) */
        free(p->all.b);
        memset(&p->all, 0, sizeof p->all);
    } else if (!p->created) own_forget(p);       /* (the games make a save, close it empty, and open it again to write it) */
}

/* ---- a handle on a save ---- */
static int new_spot(void)
{
    for (int i = 0; i < MAXF; i++) if (!g_spot[i].used) { memset(&g_spot[i], 0, sizeof g_spot[i]); g_spot[i].used = 1; return i + 1; }
    return 0;
}

/* Handle H is on the save AT: on P, or on the file it reads, until the game writes there by another one. */
static void save_handle(int h, const char *at, OwnSave *p, int fd, int writes)
{
    memset(&g_save_of[h], 0, sizeof g_save_of[h]);
    g_save_of[h].spot = new_spot();              /* (as many as there are handles) */
    g_save_of[h].writes = writes;
    snprintf(g_save_of[h].at, SAVE_PATH, "%s", at);
    g_files[h] = p ? IN_MEMORY : fd;
    if (p) { g_save_of[h].own = (int)(p - g_own) + 1; p->refs++; }
}

/* Every handle on P's save is on P: they are one file, as in DOS. */
static void all_on(OwnSave *p)
{
    for (int i = 5; i < MAXF; i++) {
        if (g_files[i] < 0 || !g_save_of[i].spot || g_save_of[i].own || strcmp(g_save_of[i].at, p->at)) continue;
        close(g_files[i]);
        g_files[i] = IN_MEMORY;
        g_save_of[i].own = (int)(p - g_own) + 1; p->refs++;
    }
}

/* The handle H, on a save or any other file: where it is, after a move by OFF as WHENCE says; or -1. */
static off_t h_seek(int h, off_t off, int whence)
{
    if (!g_save_of[h].spot) return lseek(g_files[h], off, whence);
    OwnSave *p = own_of(h);
    off_t *at = &g_spot[g_save_of[h].spot - 1].at;
    off_t end = whence != SEEK_END ? 0 : p ? (off_t)p->all.size : lseek(g_files[h], 0, SEEK_END);
    if (end < 0) return -1;
    off += whence == SEEK_CUR ? *at : end;
    if (off < 0) { errno = EINVAL; return -1; }
    return *at = off;
}
static ssize_t h_read(int h, void *to, size_t n)
{
    if (!g_save_of[h].spot) return read(g_files[h], to, (unsigned)n);
    OwnSave *p = own_of(h);
    off_t *at = &g_spot[g_save_of[h].spot - 1].at;
    ssize_t got;
    if (p) {
        size_t left = (size_t)*at < p->all.size ? p->all.size - (size_t)*at : 0;
        got = (ssize_t)(n < left ? n : left);
        if (got) memcpy(to, p->all.b + *at, (size_t)got);
    } else got = lseek(g_files[h], *at, SEEK_SET) < 0 ? -1 : read(g_files[h], to, (unsigned)n);
    if (got > 0) *at += got;
    return got;
}
/* N bytes FROM memory written, or with NULL the file cut off where H is: N, or less; or -1. */
static ssize_t h_write(int h, const void *from, size_t n)
{
    if (!g_save_of[h].spot) {
        off_t at;
        return from ? write(g_files[h], from, (unsigned)n) : (at = lseek(g_files[h], 0, SEEK_CUR)) < 0 ? -1 : ftruncate(g_files[h], at);
    }
    OwnSave *p = own_of(h);
    off_t *at = &g_spot[g_save_of[h].spot - 1].at;
    if (!p || !g_save_of[h].writes) { errno = EACCES; return -1; }
    size_t start = p->all.size < (size_t)*at ? p->all.size : (size_t)*at;
    if (!p->dirty && !p->broken) p->failed = p->told = 0;       /* (what is written after one that was given up is another try) */
    if (!p->wrote) { p->wrote = 1; all_on(p); }
    p->dirty = g_spot[g_save_of[h].spot - 1].wrote = 1;
    while (put_bytes(&p->all, (size_t)*at, from ? from : "", from ? n : 0)) {
        int why = errno;                         /* (no memory, or a file that is no save) */
        if (why != EFBIG && !p->runs && ask_about(p)) continue;
        p->broken = !p->runs;
        errno = why;
        return -1;
    }
    if (!from) p->all.size = (size_t)*at;
    if (p->runs && !from) p->behind = 1;         /* (cut: all of it, and its length) */
    if (p->runs) in_place(p, start, (size_t)*at + n - start, !from);
    if (from) *at += (off_t)n;
    return from ? (ssize_t)n : 0;
}

/* What was written by the handle H, or a duplicate of it, is on the disk now: 0; or -1. */
static int h_saved(int h)
{
    int spot = g_save_of[h].spot;
    if (!spot || !g_spot[spot - 1].wrote) return 0;
    g_spot[spot - 1].wrote = 0;
    return own_saved(own_of(h));
}

/* The game asks for it (AH=68h). A save waits for its close: Wake commits the roster four times as it saves, twice of them with a
 * part of it, such as the preferences, taken out and not yet put back. */
static void h_commit(int h) { if (own_of(h) && own_of(h)->runs) h_saved(h); }

static int close_handle(int h)                   /* 0, or -1: what was written isn't on the disk */
{
    int bad = h_saved(h), spot = g_save_of[h].spot, fd = g_files[h];
    OwnSave *p = own_of(h);
    g_files[h] = -1;
    memset(&g_save_of[h], 0, sizeof g_save_of[h]);
    if (spot) {
        int shared = 0;
        for (int i = 5; i < MAXF; i++) shared |= g_save_of[i].spot == spot;
        if (!shared) g_spot[spot - 1].used = 0;
    }
    if (!p) return close(fd) ? -1 : 0;
    if (!--p->refs) own_done(p);
    return bad;
}

/* The game ends as DOS ends a program: what it has open is closed. With an error, CODE, a save it was writing is not whole. */
static void dos_close_all(int code)
{
    for (int h = 5; h < MAXF; h++) if (g_files[h] >= 0) { if (code && own_of(h)) own_of(h)->broken |= own_of(h)->dirty; close_handle(h); }
}

/* ---- the note that the game folder's save is gone ---- */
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

/* The place of the save DOS names, AT: in the saves folder (OWN), or without one in the game folder; and what is there, ST. 1; 0, nothing;
 * -1, an error, for g_path_error; -2, DOS's name is no save's. */
static int place_of(const char *dos, char *at, struct stat *st, int *own)
{
    *own = save_name_of(dos, at, SAVE_PATH);
    if (*own < 0) { g_path_error = 5; return -1; }
    if (!*own) {
        const char *name = dos;
        for (const char *c = dos; *c; c++) if (*c == '\\' || *c == '/' || *c == ':') name = c + 1;
        char bare[16];
        snprintf(bare, sizeof bare, "%.15s", name);
        for (size_t k = strlen(bare); k && (bare[k - 1] == ' ' || bare[k - 1] == '.'); ) bare[--k] = 0;
        if (!is_save_name(bare)) return -2;
        if (!dos_host_path(dos, at, SAVE_PATH, 0)) return -1;
    }
    int there = look(at, st);
    g_path_error = there ? 5 : 2;
    return there;
}

/* The save DOS names: its place, AT, and what is read, in FROM and ST: the one in its place (HAD), or the game folder's copy.
 * 1 if there is one; 0, there is none; -1 and -2 as above. */
static int find_save(const char *dos, char *at, char *from, struct stat *st, int *had)
{
    int own, there = place_of(dos, at, st, &own);
    if (there < 0) return there;
    *had = there == 1;
    snprintf(from, SAVE_PATH, "%s", at);
    return there || !own ? there : game_copy(dos, at, from, SAVE_PATH, st);
}

static int denied(void) { g_path_error = 5; return 0; }

/* Where a save in the place AT is written: what a link there leads to, unless that is the game folder's own copy of the save
 * DOS names, or it, or a link on the way there, has the name of another save or of the game as it runs (a program that makes one
 * file of two alike did it, say): those stay, and the save gets a file of its own in the link's place. 0 if it leads nowhere. (On
 * Windows a link's own place: what it leads to stays as it is.) */
static int real_place(const char *dos, char *at)
{
#ifndef _WIN32
    char real[4097], game[SAVE_PATH];
    struct stat link, st, other;
    if (lstat(at, &link)) return 0;
    if (!S_ISLNK(link.st_mode)) return 1;
    if (!realpath(at, real) || strlen(real) >= SAVE_PATH || look(real, &st) != 1) return 0;
    char step[SAVE_PATH];
    int more = 0;
    strcpy(step, at);
    for (int steps = 40; steps && (more = next_place(step)) > 0; steps--) if (is_anothers(step, at)) return 1;
    if (more < 0) return 0;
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
        if (aside_from(other, other)) return;
    }
}

/* DARKRUN.GFF is the game as it runs (E): the games make it anew at each load and keep it open. DARKSAVE.GFF, what a new game
 * starts from, is one the games only read; written, it would be in the same way. */
static int is_running(const char *at)
{
    const char *name = strrchr(at, '/');
    return name && (!strcasecmp(name + 1, "DARKRUN.GFF") || !strcasecmp(name + 1, "DARKSAVE.GFF"));
}

static int copy_save(const char *from, const char *to, Mark *m, Mark *made);
static int own_bytes(const char *dos, char *at);

/* The save DOS names, opened (MODE 0 to read), or CREATED: a handle; 0, and why in g_path_error; -1, it is no save. AT: its
 * place, if that can be told. */
static int open_now(const char *dos, int mode, int created, int only_new, char at[SAVE_PATH])
{
    char from[SAVE_PATH], whole[260] = "";
    struct stat st;
    Mark was = { 0 };
    at[0] = 0;
    int named = whole_name(dos, whole);
    for (int i = 0; i < MAXF && named && !only_new; i++) {      /* (E: whatever became of the file) */
        OwnSave *p = &g_own[i];
        if (!p->used || !p->runs || strcasecmp(p->dos, whole)) continue;
        int h = handle_free();
        if (!h) { g_path_error = 4; return 0; }
        if (created) { p->all.size = 0; p->behind = 1; all_on(p); in_place(p, 0, 0, 1); }
        save_handle(h, p->at, p, -1, created || mode);
        return h;
    }
    int had = 0, there = find_save(dos, at, from, &st, &had), locked = 0, fd = -1;
    if (there == -2) return -1;
    if (there < 0) return 0;
    int write_it = created || mode, runs = is_running(at);
    char place[SAVE_PATH];
    strcpy(place, at);
    if (had && !real_place(dos, at)) return denied();
    OwnSave *p = own_whole(dos, at);
    int theirs = 0;
    if (p && !p->runs && strcmp(p->at, at)) strcpy(p->at, at);
    if (p && !p->refs && !p->runs && !write_it) {        /* (made, and closed empty: another program saved there since? Then that is read) */
        if (had && mark(at, &was)) return denied();
        theirs = had != p->had || (had && !(p->summed && same_file(&was, &p->was) && has_sum(at, p->sum)));
    }
    if (!there && (!p || theirs) && !created) { g_path_error = 2; return 0; }
    if (only_new && (there || p)) { g_path_error = 0x50; return 0; }
    int h = handle_free();
    if (!h) { g_path_error = 4; return 0; }
    if (there && S_ISDIR(st.st_mode)) return denied();
    /* (a save that is read-only, or another account's, opens, as the games open one to load it for writing too. Where there is a
     * player to ask, what is written waits in memory, and they are asked at the close; else a write fails, as does a create) */
    if (had && write_it && (locked = is_locked(at, &st)) < 0) return denied();
    if (g_save_refused && !runs) locked = 0;
    if (created && locked) return denied();
    if (write_it && !locked && (created || !p)) {
        Mark copy;
        Bytes all = { 0 };
        if (runs) {
            if (had) strcpy(at, place);
            if (had ? way_apart(dos, at) || own_bytes(dos, at) : there && !created && copy_save(from, at, &was, &copy)) return denied();
            if ((!created && look(at, NULL) != 1) || (fd = open_alone(at)) < 0) return denied();
            if (created && ftruncate(fd, 0)) { close(fd); return denied(); }
        } else if (created ? had && mark(at, &was) : (fd = open(from, O_RDONLY | O_BINARY)) < 0) return denied();
        if (!created && load(fd, &all, &was)) { close(fd); return denied(); }
        if (!runs && fd >= 0) { close(fd); fd = -1; }
        int summed = 1, before = p && p->refs;
        uint32_t sum = !had || runs || before ? 0 : created ? checksum(at, &summed) : sum_of(&all);
        if (!before && !(p = own_new(whole, at, had, &was))) { if (fd >= 0) close(fd); free(all.b); return denied(); }
        if (!before) { p->sum = sum; p->summed = summed; }
        free(p->all.b);
        p->all = all;
        p->created |= created;
        p->dirty = p->broken = p->failed = p->told = 0;
        if (p->fd >= 0) close(p->fd);
        p->fd = fd; p->runs = runs;
        if (runs) { p->behind = mark_fd(fd, &p->now) != 0; }
        if (created) all_on(p);                          /* (one that another handle has is emptied for both) */
    }
    if (!write_it || locked) {
        if (p && (theirs || !(p->runs || p->created || p->wrote))) p = NULL;
        if (!p && (fd = open(from, O_RDONLY | O_BINARY)) < 0) return denied();
    }
    save_handle(h, at, p, fd, write_it && !locked);
    return h;
}

/* The same; and if a save can't be made, as its folder's drive is off, the player is asked: the games say little. */
static int open_save(const char *dos, int mode, int created, int only_new)
{
    char at[SAVE_PATH], whole[260] = "";
    int h;
    whole_name(dos, whole);
    while (!(h = open_now(dos, mode, created, only_new, at)) && created && at[0] && !is_running(at) && g_path_error == 5 && ask(at) > 0) owed(whole, at);
    if (!h && created) owed_no_more(whole);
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
    if (had && !real_place(dos, real)) return denied();
    OwnSave *p = own_called(dos, real);
    g_path_error = 5;
    if ((p && p->refs) || (had && mark(at, &was))) return 0;
    if (p) {
        int failed = p->failed;
        own_forget(p);
        if (failed) return 1;                    /* (a game that clears away what it could not write: that never was there) */
    }
    if (!there) { g_path_error = 2; return p != NULL; }
    if (S_ISDIR(st.st_mode) || (dos_attr(&st) & 1)) return 0;
    int in_game = strcmp(at, from) != 0;
    if (!in_game) {
        char save[SAVE_PATH];
        if (save_name_of(dos, save, sizeof save) > 0 && (in_game = game_copy(dos, at, game, sizeof game, &own)) < 0) return 0;
    } else { strcpy(game, from); own = st; }
    g_path_error = 5;
    if (had && links_apart(at)) return 0;
    if (in_game && !note_gone(at, game, &own)) return 0;
    if (had && take_away(at, &was)) return 0;
    other_spellings(at);
    return 1;
}

/* FROM's bytes and date in a new file called TO, never in the place of another: 0, and both as they are; or -1. */
static int copy_save(const char *from, const char *to, Mark *m, Mark *made)
{
    NewFile f;
    Bytes all;
    int fd = open(from, O_RDONLY | O_BINARY);
    if (fd < 0) return -1;
    int bad = load(fd, &all, m), why = errno;
    close(fd);
    errno = why;
    if (bad) return -1;
    bad = whole_file(&f, to, &all, m);
    if (!bad && name_file(&f, to, NULL, NULL)) { why = errno; drop_file(&f); errno = why; bad = -1; }
    if (!bad) *made = f.is;
    why = errno;
    free(all.b);
    errno = why;
    return bad;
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
    char real[SAVE_PATH], real_to[SAVE_PATH];
    snprintf(real, sizeof real, "%s", at); snprintf(real_to, sizeof real_to, "%s", dst);
    if ((is != -2 && had && !real_place(name, real)) || (is_to != -2 && had_to && !real_place(to, real_to))) return denied();
    OwnSave *p = is == -2 ? NULL : own_whole(name, real), *q = is_to == -2 ? NULL : own_whole(to, real_to);
    g_path_error = 5;
    if (q || (p && p->refs)) return 0;
    if (p && p->runs) {                          /* (E: it has to be there whole) */
        own_done(p);
        if (p->behind) return 0;
        own_forget(p);
        p = NULL;
        is = find_save(name, at, from, &st, &had);
    }
    if (is == -2) {
        if (!dos_host_path(name, at, sizeof at, 1)) return 0;
        snprintf(from, sizeof from, "%s", at);
        had = is = 1;
    }
    if (is <= 0 && !p) { if (!is) g_path_error = 2; return 0; }
    if (is_to == -2) {
        if (!dos_host_path(to, dst, sizeof dst, 0)) return 0;
        is_to = look(dst, &taken);
    }
    g_path_error = 5;
    if (is_to) return 0;
    if (p) {                                     /* (the game made it, and it has nothing in it yet: so it is made there, and then deleted here) */
        NewFile f;
        if (whole_file(&f, dst, &p->all, NULL)) return 0;
        if (name_file(&f, dst, NULL, NULL)) { drop_file(&f); return 0; }
        if (delete_save(name) > 0) return 1;
        take_away(dst, &f.is);
        return denied();
    }
    if (!had) {                                  /* (the only copy is the game folder's own: copied, not moved, and noted as gone: #343) */
        if (copy_save(from, dst, &was, &made)) return 0;
        if (note_gone(at, from, &st)) return 1;
        take_away(dst, &made);
        return 0;
    }
    int in_game = save_name_of(name, save, sizeof save) > 0 ? game_copy(name, at, game, sizeof game, &own) : 0;
    g_path_error = 5;
    if (links_apart(at)) return 0;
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
    if (!is_shared(at, &m)) return 0;
    Mark was;
    Bytes all;
    int fd = open(at, O_RDONLY | O_BINARY);
    if (fd < 0) return -1;
    int bad = load(fd, &all, &was);
    close(fd);
    if (bad) return -1;
    bad = alone(at, &all, &was, 1);
    free(all.b);
    return bad;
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
    char real[SAVE_PATH];
    snprintf(real, sizeof real, "%s", at);
    if (had && !real_place(dos, real)) return denied();
    OwnSave *p = own_whole(dos, real);
    g_path_error = 5;
    if (folder != (S_ISDIR(st.st_mode) != 0) || (p && !p->runs)) return 0;
    if (!had && copy_save(from, at, &was, &made)) return 0;
    if (had && !folder && own_bytes(dos, at)) there = 0;
    g_path_error = 5;                            /* (looking there may have told another) */
    if (!there) return 0;
    return folder || chmod(at, read_only ? (st.st_mode & ~0222) : (st.st_mode | S_IWUSR)) == 0;
}
