/*
 * new_file.h - a new file among the player's, known by its handle until it is whole (dos.c's saves).
 *
 * Whatever program runs beside this one can put another file under a name between a look and the next step. So a new file
 * has no name that another program could use: on Linux none at all (O_TMPFILE; it gets its own from the handle, linkat),
 * on Windows one that nobody else can open, rename or remove while it is held, and it gets its own by the handle too. A stop
 * leaves nothing of it, but between two of these steps, or on a drive that fails from there on, a file whose name ends in
 * ".new" beside a whole one.
 * tools/new_file.py does the same for the tools, and has what is left on drives that can't do that.
 */
#ifndef DS_NEW_FILE_H
#define DS_NEW_FILE_H
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <sys/syscall.h>
#endif
#ifndef O_BINARY
#define O_BINARY 0
#endif
#if defined __linux__ && !defined O_TMPFILE
#error "_GNU_SOURCE has to be defined before the first #include: without it a new file has a name others can use"
#endif


/* What is called AT: 1, and what in ST (that of what a link leads to); 0, nothing; -1, it can't be told: errno. An error is no
 * proof that a file is gone. A drive that fails once is asked again for a while. */
static inline int look(const char *at, struct stat *st)
{
    struct stat own;
    if (!st) st = &own;
    for (int left = 10; ; left--) {
        if (stat(at, st) == 0) return 1;
#ifndef _WIN32
        if ((errno == ENOENT || errno == ENOTDIR) && lstat(at, &own) == 0) { errno = EIO; return -1; }   /* (a link to nothing: a drive that is off) */
#endif
        if (errno == ENOENT || errno == ENOTDIR) return 0;
        if (!left) return -1;
        usleep(20000);
    }
}

/* A file and how it is now: the same Mark later, the same file and nobody wrote to it. */
typedef struct { unsigned long long disk, id, size, time; unsigned links; } Mark;
/* AT: its name until it has the right one; "" where it has none. IS: the file, as it got that (name_file). */
typedef struct { int fd; char at[1600]; Mark is; } NewFile;
static inline int same_file(const Mark *a, const Mark *b) { return a->disk == b->disk && a->id == b->id && a->size == b->size && a->time == b->time; }

#ifdef _WIN32
static inline int mark_of(HANDLE h, Mark *m)
{
    BY_HANDLE_FILE_INFORMATION i;
    int ok = h != INVALID_HANDLE_VALUE && GetFileInformationByHandle(h, &i);
    if (!ok) { errno = EACCES; return -1; }
    m->disk = i.dwVolumeSerialNumber; m->id = (unsigned long long)i.nFileIndexHigh << 32 | i.nFileIndexLow;
    m->size = (unsigned long long)i.nFileSizeHigh << 32 | i.nFileSizeLow; m->links = i.nNumberOfLinks;
    m->time = (unsigned long long)i.ftLastWriteTime.dwHighDateTime << 32 | i.ftLastWriteTime.dwLowDateTime;
    return 0;
}
static inline int mark_fd(int fd, Mark *m) { return mark_of((HANDLE)_get_osfhandle(fd), m); }
static inline int mark(const char *at, Mark *m)
{
    HANDLE h = CreateFileA(at, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    int r = mark_of(h, m);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    return r;
}
#else
static inline int mark_of(int bad, const struct stat *st, Mark *m)
{
    if (bad) return -1;
    m->disk = st->st_dev; m->id = st->st_ino; m->size = (unsigned long long)st->st_size; m->links = (unsigned)st->st_nlink;
    m->time = (unsigned long long)st->st_mtime * 1000000000u;
#ifdef __linux__
    m->time += (unsigned long long)st->st_mtim.tv_nsec;
#endif
    return 0;
}
static inline int mark_fd(int fd, Mark *m) { struct stat st; int bad = fstat(fd, &st); return mark_of(bad, &st, m); }
static inline int mark(const char *at, Mark *m) { struct stat st; int bad = stat(at, &st); return mark_of(bad, &st, m); }
#endif

static inline void beside(char *out, size_t n, const char *to)             /* a name nobody else has, in TO's folder */
{
    static unsigned count;
#ifdef _WIN32
    unsigned long long now = GetTickCount64() ^ (unsigned long long)GetCurrentProcessId() << 32;
#else
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    unsigned long long now = (unsigned long long)ts.tv_nsec ^ (unsigned long long)ts.tv_sec << 30 ^ (unsigned long long)getpid() << 44;
#endif
    if ((size_t)snprintf(out, n, "%s.%012llx%u.new", to, now & 0xFFFFFFFFFFFFull, count++) >= n) out[0] = 0;
}

/* FROM is called TO from now on: in one step, and never over another file (errno EEXIST). */
static inline int take_name(const char *from, const char *to)
{
#ifdef _WIN32
    for (int left = 20; ; left--) {                                 /* (a virus scanner holds a file just written for a moment) */
        if (MoveFileExA(from, to, 0)) return 0;
        DWORD e = GetLastError();
        errno = e == ERROR_ALREADY_EXISTS || e == ERROR_FILE_EXISTS ? EEXIST : e == ERROR_FILE_NOT_FOUND ? ENOENT
              : e == ERROR_NOT_SAME_DEVICE ? EXDEV : EACCES;
        if (errno != EACCES || !left) return -1;
        Sleep(100);
    }
#else
#ifdef SYS_renameat2
    if (syscall(SYS_renameat2, AT_FDCWD, from, AT_FDCWD, to, 1) == 0) return 0;    /* (RENAME_NOREPLACE) */
    if (errno != EINVAL && errno != ENOSYS && errno != ENOTSUP) return -1;
#endif
    if (link(from, to) == 0) return unlink(from);                   /* (a drive that has no such step) */
    if (errno != EPERM && errno != ENOTSUP && errno != ENOSYS && errno != EMLINK) return -1;
    struct stat st;
    if (lstat(to, &st) == 0) { errno = EEXIST; return -1; }
    return rename(from, to);
#endif
}

/* FROM is called TO too, never over another file (errno EEXIST): 0; or -1, as on a drive that has no second names. */
static inline int second_name(const char *from, const char *to)
{
#ifdef _WIN32
    if (CreateHardLinkA(to, from, NULL)) return 0;
    DWORD e = GetLastError();
    errno = e == ERROR_ALREADY_EXISTS || e == ERROR_FILE_EXISTS ? EEXIST : EACCES;
    return -1;
#else
    return link(from, to);
#endif
}

#ifdef _WIN32
static inline int file_goes(HANDLE h, int yes)                              /* it is removed when it is closed */
{
    FILE_DISPOSITION_INFO info = { (BOOLEAN)yes };
    return SetFileInformationByHandle(h, FileDispositionInfo, &info, sizeof info) != 0;
}
#endif

static inline int new_file(NewFile *f, const char *to, int mode)           /* one in TO's folder: 0, or -1 */
{
    f->at[0] = 0;
#ifdef _WIN32
    char at[1600];
    beside(at, sizeof at, to);
    HANDLE h = CreateFileA(at, GENERIC_READ | GENERIC_WRITE | DELETE, FILE_SHARE_READ, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    f->fd = -1;
    if (h == INVALID_HANDLE_VALUE) { DWORD e = GetLastError(); errno = e == ERROR_DISK_FULL ? ENOSPC : EACCES; return -1; }
    file_goes(h, 1);
    f->fd = _open_osfhandle((intptr_t)h, O_RDWR | O_BINARY);
    if (f->fd < 0) CloseHandle(h);
    (void)mode;
#else
#ifdef O_TMPFILE
    char folder[1600];
    snprintf(folder, sizeof folder, "%s", to);
    char *slash = strrchr(folder, '/');
    if (slash) slash[slash == folder] = 0; else snprintf(folder, sizeof folder, ".");
    if (access("/proc/self/fd", X_OK) == 0 && (f->fd = open(folder, O_TMPFILE | O_RDWR | O_CLOEXEC, mode)) >= 0) return 0;
#endif
    beside(f->at, sizeof f->at, to);
    f->fd = f->at[0] ? open(f->at, O_RDWR | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, mode) : -1;
    if (f->fd < 0) f->at[0] = 0;
#endif
    return f->fd < 0 ? -1 : 0;
}

#ifndef _WIN32
static inline int still_ours(const NewFile *f)                       /* is the name it has for now its own? 0: no, or it can't be told: errno */
{
    struct stat a, b;
    for (int left = 10; f->at[0]; left--) {
        if (lstat(f->at, &a) == 0 && fstat(f->fd, &b) == 0) {
            if (a.st_dev == b.st_dev && a.st_ino == b.st_ino) return 1;
            break;
        }
        if (errno == ENOENT || !left) return 0;
        usleep(20000);
    }
    errno = ENOENT;
    return 0;
}
#endif

static inline void drop_file(NewFile *f)                                    /* closed, and gone if it has no other name */
{
    if (f->fd < 0) return;
#ifndef _WIN32
    if (still_ours(f)) unlink(f->at);
#endif
    close(f->fd);
    f->fd = -1; f->at[0] = 0;
}

static inline int to_disk(int fd)                                    /* what was written is on the disk: 0, or -1 (a full one may say so only now) */
{
#ifdef _WIN32
    return _commit(fd);
#else
    return fsync(fd) && errno != EINVAL && errno != ENOTSUP ? -1 : 0;     /* (a drive that has no such call) */
#endif
}

#ifndef _WIN32
/* A file without a name that can't be given one after all: its bytes in one that has a name in TO's folder. 0, or -1. */
static inline int name_by_copy(NewFile *f, const char *to)
{
    char buf[65536];
    struct stat st;
    NewFile g = { .fd = -1 };
    beside(g.at, sizeof g.at, to);
    if (fstat(f->fd, &st) || !g.at[0]) return -1;
    if ((g.fd = open(g.at, O_RDWR | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, st.st_mode & 0777)) < 0) return -1;
    off_t at = 0;
    ssize_t n;
    while ((n = pread(f->fd, buf, sizeof buf, at)) > 0 && write(g.fd, buf, (size_t)n) == n) at += n;
    if (n || at != st.st_size || to_disk(g.fd) || mark_fd(g.fd, &g.is)) { drop_file(&g); errno = EIO; return -1; }
    close(f->fd);
    *f = g;
    return 0;
}
#endif

/* The file called AT, as M has it, is no more: 0. -1, it is there, or another by now: that one stays, under its name or, if
 * a third took it, as "AT.<random>.new". */
static inline int take_away(const char *at, const Mark *m)
{
    char hidden[1700];
    Mark now;
    beside(hidden, sizeof hidden, at);
    if (!hidden[0] || take_name(at, hidden)) return -1;
    if (mark(hidden, &now) == 0 && same_file(&now, m) && remove(hidden) == 0) return 0;
    int why = errno;
    take_name(hidden, at);
    errno = why;
    return -1;
}

/* It is on the disk and called TO, and closed: 0. -1 if it can't be, and all is as it was: EEXIST if another file has the
 * name. OVER: it takes the place of the file that is called TO now, as OVER has it. If yet another one came there
 * meanwhile, that is called OTHER now (room for 1700; "", there was none). */
static inline int name_file(NewFile *f, const char *to, const Mark *over, char *other)
{
    if (over) other[0] = 0;
    if (to_disk(f->fd) || mark_fd(f->fd, &f->is)) return -1;         /* (first, it can take long) */
#ifdef _WIN32
    HANDLE h = (HANDLE)_get_osfhandle(f->fd);
    char full[1600];
    if (!GetFullPathNameA(to, sizeof full, full, NULL)) { errno = EINVAL; return -1; }
    static union { FILE_RENAME_INFO info; char room[sizeof(FILE_RENAME_INFO) + 1600 * sizeof(WCHAR)]; } name;
    int n = MultiByteToWideChar(CP_ACP, 0, full, -1, name.info.FileName, 1600);
    if (!n) { errno = EINVAL; return -1; }
    name.info.ReplaceIfExists = over != NULL; name.info.RootDirectory = NULL; name.info.FileNameLength = (DWORD)(n - 1) * sizeof(WCHAR);
    file_goes(h, 0);
    for (int left = 20; ; left--) {
        Mark now;
        if (over && (mark(to, &now) || !same_file(&now, over))) { file_goes(h, 1); errno = EEXIST; return -1; }
        if (SetFileInformationByHandle(h, FileRenameInfo, &name, sizeof name)) break;
        DWORD e = GetLastError();
        errno = e == ERROR_ALREADY_EXISTS || e == ERROR_FILE_EXISTS ? EEXIST : EACCES;
        if (errno == EEXIST || !left) { int why = errno; file_goes(h, 1); errno = why; return -1; }
        Sleep(100);
    }
    close(f->fd);
    f->fd = -1;
#else
    char fd_name[64], as[1600] = "";
    snprintf(fd_name, sizeof fd_name, "/proc/self/fd/%d", f->fd);
    if (over && !f->at[0]) beside(as, sizeof as, to);
    if (!over || as[0]) {
        const char *want = over ? as : to;
        if (linkat(AT_FDCWD, fd_name, AT_FDCWD, want, AT_SYMLINK_FOLLOW)) {
            if (errno == EEXIST) return -1;
            if (!f->at[0] && name_by_copy(f, to)) return -1;
            if (!still_ours(f)) return -1;
            if (take_name(f->at, want)) return -1;
        }
        if (over) snprintf(f->at, sizeof f->at, "%s", as);
    }
    if (over) {
        Mark now;
        if (!still_ours(f)) return -1;
        if (mark(to, &now) || !same_file(&now, over)) { errno = EEXIST; return -1; }
        int swapped = 0;
#ifdef SYS_renameat2
        swapped = syscall(SYS_renameat2, AT_FDCWD, f->at, AT_FDCWD, to, 2) == 0;       /* (RENAME_EXCHANGE: the old one gets this one's name) */
        if (!swapped && errno != EINVAL && errno != ENOSYS && errno != ENOTSUP) return -1;      /* (an error is no drive that can't swap) */
#endif
        if (!swapped && rename(f->at, to)) return -1;
        if (swapped && (mark(f->at, &now) || !same_file(&now, over) || unlink(f->at))) snprintf(other, 1700, "%s", f->at);
        f->at[0] = 0;
    }
    drop_file(f);
    char folder[1600];                                               /* (and its name on the disk) */
    snprintf(folder, sizeof folder, "%s", to);
    char *slash = strrchr(folder, '/');
    if (slash) slash[slash == folder] = 0; else snprintf(folder, sizeof folder, ".");
    int d = open(folder, O_RDONLY | O_CLOEXEC);
    if (d >= 0) { fsync(d); close(d); }
#endif
    return 0;
}
#endif
