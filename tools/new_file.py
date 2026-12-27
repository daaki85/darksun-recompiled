#!/usr/bin/env python3
"""new_file.py: how the tools that put files among the player's (carry_mod.py, start_mod.py) make, read and name one.

A name says little: whatever program runs beside this one can put another file under it between a look and the next step
(#438). So a new file is known by its handle, and has no name that another program could use until it is whole:
 - On Linux it has none at all (O_TMPFILE), and gets its own from the handle (linkat). A stop leaves nothing of it.
 - On Windows nobody else can open, change, rename or remove it while it is held, and it goes by itself if this is stopped
   (but between the two calls that make it, or that name it); it gets its name by the handle too.
 - On a drive that Linux can't do that on (a memory card's FAT, some network drives) it needs a name of its own, one that
   nobody else has. Where the drive has second names it still gets its real one from the handle (a stop just then leaves
   the file with both). Two steps are left that
   Linux has for names only, never for handles: to remove that name, and, on FAT, to rename. Both look first. A program that
   puts its own file under that name in the instant between, the first with it removed and the second with it renamed, can't
   be ruled out by any program there.
"""
import contextlib
import errno
import hashlib
import os
import stat
import time

WINDOWS = os.name == 'nt'
CANNOT = (errno.EINVAL, errno.ENOSYS, errno.ENOTSUP, errno.EOPNOTSUPP, errno.EISDIR, errno.EPERM, errno.EMLINK)


def there(at):
    """Is anything called AT? An error is one (os.path.lexists takes a drive that fails for a file that is gone)."""
    try:
        os.lstat(at)
        return True
    except (FileNotFoundError, NotADirectoryError):
        return False


def kind(at):
    """What AT is, or what a link there leads to: S_IFREG, S_IFDIR or another of os.stat's; 0, nothing. An error is one: for
    os.path's isfile, isdir, exists and the like, and for glob, a drive that fails is a file that isn't there."""
    try:
        return stat.S_IFMT(os.stat(at).st_mode)
    except (FileNotFoundError, NotADirectoryError):
        return 0


def patiently(do, *args):
    """DO(*ARGS), tried for two seconds on Windows, where a virus scanner holds a file just written for a moment."""
    for left in range(20 if WINDOWS else 0, -1, -1):
        try:
            return do(*args)
        except PermissionError:
            if not left:
                raise
            time.sleep(0.1)


def digest(at):
    """AT is a path, or a handle, read from its start."""
    held = hashlib.sha256()
    with open(at, 'rb', closefd=not isinstance(at, int)) as f:
        f.seek(0)
        while part := f.read(1 << 20):
            held.update(part)
    return held.hexdigest()


def rename(at, to):
    """In one step, and never over another file: Windows' own does that, and Linux where it is asked to."""
    if WINDOWS:
        return os.rename(at, to)
    import ctypes
    do = getattr(ctypes.CDLL(None, use_errno=True), 'renameat2', None)
    if not do or do(-100, os.fsencode(at), -100, os.fsencode(to), 1):    # (AT_FDCWD, RENAME_NOREPLACE)
        error = ctypes.get_errno() if do else errno.ENOSYS
        raise OSError(error, os.strerror(error), to)


def move(at, to):
    """The same, where a drive has no such step with a look just before."""
    try:
        return rename(at, to)
    except OSError as e:
        if WINDOWS or e.errno not in CANNOT:
            raise
    if there(to):
        raise FileExistsError(errno.EEXIST, 'there already', to)
    os.rename(at, to)


def windows():
    """kernel32, with the calls that Python has none of its own for."""
    import ctypes
    from ctypes import wintypes as w
    k32 = ctypes.WinDLL('kernel32', use_last_error=True)
    k32.CreateFileW.restype = w.HANDLE
    k32.CreateFileW.argtypes = (w.LPCWSTR, w.DWORD, w.DWORD, w.LPVOID, w.DWORD, w.DWORD, w.HANDLE)
    k32.CloseHandle.argtypes = (w.HANDLE,)
    k32.SetFileInformationByHandle.argtypes = (w.HANDLE, ctypes.c_int, w.LPVOID, w.DWORD)
    k32.SetFileTime.argtypes = (w.HANDLE, w.LPVOID, w.LPVOID, w.LPVOID)
    return k32


def nameless(folder):
    """A handle of a new file in FOLDER that has no name, or None."""
    if not hasattr(os, 'O_TMPFILE') or not os.path.isdir('/proc/self/fd'):
        return None
    try:
        return os.open(folder, os.O_TMPFILE | os.O_RDWR, 0o666)
    except OSError as e:
        if e.errno not in CANNOT:
            raise
        return None


def held_alone(at):
    """A handle of the new file AT that no other program can open, on Windows, and that goes when it is closed."""
    import ctypes
    import msvcrt
    k32 = windows()
    handle = k32.CreateFileW(at, 0xC0010000, 1, None, 1, 0x80, None)    # (to read, write, rename and remove; others only read; a new one)
    if handle == ctypes.c_void_p(-1).value:
        raise ctypes.WinError(ctypes.get_last_error())
    going(handle, True)
    return msvcrt.open_osfhandle(handle, os.O_RDWR | os.O_BINARY | os.O_NOINHERIT)


def told(handle, kind, what):
    import ctypes
    if not windows().SetFileInformationByHandle(handle, kind, ctypes.byref(what), ctypes.sizeof(what)):
        raise ctypes.WinError(ctypes.get_last_error())


def going(handle, yes):
    import ctypes
    told(handle, 4, ctypes.c_ubyte(yes))      # (FileDispositionInfo)


def named(handle, to, over):
    """HANDLE's file is called TO from now on: in the place of another only if OVER."""
    import ctypes
    from ctypes import wintypes as w
    to = os.path.abspath(to)
    size = len(to.encode('utf-16-le'))

    class Name(ctypes.Structure):             # (FILE_RENAME_INFO)
        _fields_ = [('over', w.DWORD), ('folder', w.HANDLE), ('size', w.DWORD), ('name', w.WCHAR * (size // 2 + 1))]
    going(handle, False)
    try:
        patiently(told, handle, 3, Name(over, None, size, to))
    except OSError:
        going(handle, True)
        raise


def second_name(fd, to):
    os.link(f'/proc/self/fd/{fd}', to, src_dir_fd=fd, follow_symlinks=True)    # (with a src_dir_fd Python calls linkat, which can)


LOCK_AT = 1 << 20                             # (Windows locks bytes: the mod's Loader's own place, far past a file's lines)


def lock(fd, wait, shared=False):
    """FD's file held by this process alone until it is closed, for up to WAIT seconds of another's, who then has it: False.
    On a drive that has no locks, nothing. SHARED: beside others that hold it so, for a file open to be read: a network
    drive gives that no other lock."""
    if WINDOWS:
        import msvcrt
        def take():
            os.lseek(fd, LOCK_AT, os.SEEK_SET)
            msvcrt.locking(fd, msvcrt.LK_NBLCK, 1)
    else:
        import fcntl
        def take():
            fcntl.flock(fd, (fcntl.LOCK_SH if shared else fcntl.LOCK_EX) | fcntl.LOCK_NB)
    until = time.monotonic() + wait
    while True:
        try:
            take()
            return True
        except OSError as e:
            if e.errno not in (errno.EACCES, errno.EAGAIN, errno.EDEADLK):
                if WINDOWS or e.errno in (*CANNOT, errno.ENOLCK):
                    return True
                raise
            if time.monotonic() >= until:
                return False
        time.sleep(0.05)


@contextlib.contextmanager
def locked(at, wait):
    """The lock of the file AT, made if it isn't there, held inside; for up to WAIT seconds of another's, and then without.
    In a folder that can't be written there is none."""
    try:
        fd = os.open(at, os.O_RDWR | os.O_CREAT | getattr(os, 'O_NOINHERIT', 0), 0o644)
    except OSError as e:
        if e.errno not in (errno.EACCES, errno.EPERM, errno.EROFS):
            raise
        yield True
        return
    try:
        yield lock(fd, wait)
    finally:
        os.close(fd)


class NewFile:
    """A new file in AT's folder. AT is its own name until it gets the right one, on a drive where it must have one."""
    def __init__(self, at):
        self.at, self.wrote = at, hashlib.sha256()
        self.fd = held_alone(at) if WINDOWS else nameless(os.path.dirname(at) or '.')
        if WINDOWS or self.fd is not None:
            self.at = None
        else:
            self.fd = os.open(at, os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o666)

    def write(self, part):
        part = memoryview(part)
        while part:
            n = os.write(self.fd, part)
            self.wrote.update(part[:n])
            part = part[n:]

    def whole(self):
        """Has it the bytes that were written, read again?"""
        return digest(self.fd) == self.wrote.hexdigest()

    def flush(self, was=None):
        """Down to the disk, and with the times of WAS, another's os.stat."""
        if was:
            with contextlib.suppress(OSError):    # (a drive that keeps no such time)
                self.times(was.st_atime_ns, was.st_mtime_ns)
        os.fsync(self.fd)

    def times(self, *when):
        if not WINDOWS:
            return os.utime(self.fd, ns=when)
        import ctypes
        import msvcrt
        read, wrote = (ctypes.c_ulonglong(ns // 100 + 116444736000000000) for ns in when)    # (since 1601)
        windows().SetFileTime(msvcrt.get_osfhandle(self.fd), None, ctypes.byref(read), ctypes.byref(wrote))

    def ours(self):
        """Is the name it has for now still its own?"""
        return self.at and there(self.at) and os.path.samestat(os.lstat(self.at), os.fstat(self.fd))

    def name(self, to, over=False):
        """It is called TO, in the same folder, and is closed. FileExistsError if another is called so, unless OVER."""
        if self.at and not self.whole():
            raise FileNotFoundError(errno.ENOENT, 'another program wrote in it', self.at)
        if WINDOWS:
            import msvcrt
            named(msvcrt.get_osfhandle(self.fd), to, over)
        elif not over:
            self.link(to)
        else:
            if not self.at:
                self.link(to_be := f'{to}.{os.urandom(6).hex()}.new')
                self.at = to_be
            if not self.ours():
                raise FileNotFoundError(errno.ENOENT, 'another program took it away', self.at)
            os.replace(self.at, to)
        self.close()

    def link(self, to):
        try:
            return second_name(self.fd, to)
        except OSError as e:
            if not self.at or e.errno not in CANNOT:
                raise
        if not self.ours():
            raise FileNotFoundError(errno.ENOENT, 'another program took it away', self.at)
        move(self.at, to)

    def close(self):
        """It is gone, if it has no name but its own for now. (One that another program has written in is left.)"""
        if self.fd is None:
            return
        try:
            with contextlib.suppress(OSError):    # (then it is left there)
                if self.whole() and self.ours():
                    os.remove(self.at)
        finally:
            os.close(self.fd)
            self.fd = None
