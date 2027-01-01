/*
 * loader_start.c - the picker's Obsidian Edition handed to the mod's Loader (out of main.c, 2026-12-08).
 *
 * The Loader starts this program itself (--game <game> --cd <mod>/dos) and stays with it, with its dice
 * log and Options tab (Daaki's choice, 2026-12-01). Its Python is looked for as the mod's own
 * find-python.bat does on Windows (python3 on Linux), what it says goes to loader.log beside the
 * program, and one that stops within a few seconds is told to the player: a game already running, or
 * no Python that can run it (the game then starts without the Loader).
 *
 * The picker's party transfer with the Obsidian Edition goes to the Loader too (loader_transfer, its
 * `dsloader transfer`): SSI's own (CHARTRAN) knows only the original game's items, and turns the
 * mod's into money bags (Daaki, 2026-12-16: "a pretty big issue").
 */
#include "runtime.h"
#include "build.h"
#include "loader_start.h"
#include "game_files.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifndef _WIN32
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#else
#include <windows.h>
#include "win_quote.h"
#endif

static long size_of(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 ? (long)st.st_size : -1;
}

/* What to do about a Loader that doesn't start. A release brings the Loader's Python, so a part of it is missing or broken;
 * OTHERWISE is for a developer's checkout, or a $PYTHON of the player's. */
static const char *loader_fix(const char *otherwise)
{
    return checkout_root() || getenv("PYTHON") ? otherwise : "unzip the release again, whole, into a new folder.";
}

/* A Loader that didn't start: TITLE, LEAD (what happened), then what the game lacks without it, and
 * FIX (what to do); LOG, what it said. */
static void tell_no_loader(const GameDesc *og, const char *title, const char *lead, const char *fix, const char *log)
{
    char body[600];
    snprintf(body, sizeof body, "%s\n* Without the Loader the game has no kits, shadows, dust or scrolling.\n* To fix it, %s", lead, fix);
    tell_player(0, og, title, body, log);
}

/* The Loader's party transfer that didn't run: LOG, what it said (NULL: no Python found); FIX, what to do. */
static void tell_no_transfer(const char *log, const char *fix)
{
    char body[600];
    snprintf(body, sizeof body, "%s\n* Nothing was taken across: the roster is as it was.\n* To fix it, %s",
             log ? "The mod's Loader stopped before the party was taken across." : "The Loader needs Python 3.8 or later (64-bit).", fix);
    tell_player(0, NULL, "The party transfer didn't start", body, log);
}

#ifdef _WIN32
/* find-python.bat's :try, without cmd.exe: does this Python run, and is it 3.8 or later, 64-bit, with
 * tkinter (the Loader's window)? Run with no window; an answer within 20 seconds, or it is passed over. */
static int loader_python_ok(const char *py, const char *root)
{
    char cmd[MAX_PATH * 2];
    snprintf(cmd, sizeof cmd, "%s -c \"import sys, struct, tkinter; "
             "sys.exit(sys.version_info < (3, 8) or struct.calcsize('P') != 8)\"", py);
    STARTUPINFOA si = { sizeof si }; PROCESS_INFORMATION pi;
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, root, &si, &pi)) return 0;
    DWORD code = 1;
    if (WaitForSingleObject(pi.hProcess, 20000) != WAIT_OBJECT_0 || !GetExitCodeProcess(pi.hProcess, &code))
        code = 1;
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return code == 0;
}
#endif

/* Did the Loader stop because a game is already running (the Loader's GameBusy: another Loader, or
 * a game it started, holds this mod folder's game)? Its words in LOG past FROM say so. Starting a
 * second game was said as "the Loader stopped (code 1)", blaming Python (2026-12-08). */
static int loader_said_busy(const char *log, long from)
{
    FILE *f = fopen(log, "rb");
    if (!f) return 0;
    static char buf[16384];
    if (from > 0) fseek(f, from, SEEK_SET);
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = 0;
    return strstr(buf, "is already started or followed by") || strstr(buf, "though the Loader that started it has closed")
           || strstr(buf, "Only one program can do that at a time")      /* (a Loader that runs: launch.py's busy_line) */
           || strstr(buf, "since, is still running (process");            /* (another mod folder's game: folderlock.py's _running) */
}

static void tell_game_busy(const GameDesc *og, const char *log)
{
    fprintf(stderr, "[main] the Loader stopped: a game from this mod folder is already running (see %s)\n", log);
    tell_player(0, og, "A game is already running",
                "A game started from this Obsidian Edition is still open.\n"
                "* Close it, or go back to it, before starting another.", NULL);
}

int whole_path(const char *rel, char *out, size_t size)
{
#ifdef _WIN32
    return _fullpath(out, rel, size) != NULL;
#else
    char *r = realpath(rel, NULL);
    if (!r) return 0;
    snprintf(out, size, "%s", r);
    free(r);
    return 1;
#endif
}

/* The Loader in ROOT_REL run as `dsloader VERB FLAG0 DIR0 [FLAG1 DIR1] [--recompiled <self>]` (DIR1
 * NULL: no second; SELF: naming this program). TRANSFER: the party transfer, told so when it fails,
 * and waited for (the picker comes back after it). 1: the Loader ran; 0: it could not start (said). */
static int loader_run(const char *root_rel, const char *verb, const char *flag0, const char *dir0_rel,
                      const char *flag1, const char *dir1_rel, int self_named, int transfer, const GameDesc *og)
{
    if (!root_rel || !dir0_rel) return 0;
    char root[PATH_ROOM], game[PATH_ROOM], game1[PATH_ROOM] = "";
    if (!whole_path(root_rel, root, sizeof root) || !whole_path(dir0_rel, game, sizeof game)) return 0;
    if (dir1_rel && !whole_path(dir1_rel, game1, sizeof game1)) return 0;
#ifdef _WIN32
    /* The Loader's Python started straight, with no console: as the mod's own find-python.bat looks for
     * it (the Python launcher's 64-bit 3, pythonw on PATH, then python.org's per-user install), and
     * each one first passes find-python.bat's own check (3.8 or later, 64-bit, with tkinter), so an old,
     * 32-bit or tkinter-less Python on PATH is passed over rather than started to fail unseen. No
     * batch file and no cmd.exe: a program that writes a .bat to the temp folder and runs it is what
     * a virus scanner takes for a dropper (Windows Defender flagged the 0.1 alpha's zip, 2026-11-30). */
    char self[MAX_PATH];
    if (!GetModuleFileNameA(NULL, self, sizeof self)) return 0;
    if (!transfer) {
        fprintf(stderr, "[main] the Obsidian Edition goes to its Loader; the game's own log is dsun.log\n");
        log_move_to("dsun-picker.log");
    }
    char userpy[MAX_PATH] = "";
    const char *lad = getenv("LOCALAPPDATA");
    if (lad) snprintf(userpy, sizeof userpy, "\"%s\\Programs\\Python\\Python312\\pythonw.exe\"", lad);
    char ownpy[1500] = "";                           /* the release's own Python first: known to run the Loader */
    { const char *own = bundled_loader_python(); if (own) snprintf(ownpy, sizeof ownpy, "\"%s\" -E -s", own); }
    const char *pys[] = { ownpy, "pyw.exe -3-64", "pythonw.exe", userpy };
    /* What the Loader's Python says goes to loader.log beside dsun.exe (pythonw has no console, so it
     * was lost). A Python that stops within a few seconds with an error (the launcher with no 64-bit
     * Python 3, a Python too old for the Loader) did not start the game: the next one is tried, and
     * when none does, the player is told where to look. Before, the picker closed and nothing came
     * (issue #49). */
    char loader_log[MAX_PATH + 32];
    { char *slash; snprintf(loader_log, sizeof loader_log, "%s", self);
      slash = strrchr(loader_log, '\\'); if (slash) slash[1] = 0; else loader_log[0] = 0;
      strncat(loader_log, "loader.log", sizeof loader_log - strlen(loader_log) - 1); }
    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
    long log_from = size_of(loader_log);          /* (the Loader's words this time start here) */
    HANDLE out = CreateFileA(loader_log, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    int started = 0;
    DWORD code = 0; const char *last = NULL;
    for (size_t i = 0; i < sizeof pys / sizeof *pys && !started; i++) {
        if (!pys[i][0] || !loader_python_ok(pys[i], root)) continue;
        /* (a folder written C:\Games\Dark Sun\ in dsun.ini, or a drive's root, ends in a backslash: win_quote) */
        char cmd[MAX_PATH * 4], q[1400];
        win_quote(q, sizeof q, game);
        int k0 = snprintf(cmd, sizeof cmd, "%s -m dsloader %s %s %s", pys[i], verb, flag0, q);
        if (k0 > 0 && k0 < (int)sizeof cmd && game1[0]) { win_quote(q, sizeof q, game1); k0 += snprintf(cmd + k0, sizeof cmd - k0, " %s %s", flag1, q); }
        if (k0 > 0 && k0 < (int)sizeof cmd && self_named) { win_quote(q, sizeof q, self); snprintf(cmd + k0, sizeof cmd - k0, " --recompiled %s", q); }
        if (out != INVALID_HANDLE_VALUE) {
            SYSTEMTIME t; GetLocalTime(&t);
            char head[MAX_PATH * 4 + 80]; DWORD w;
            int k = snprintf(head, sizeof head, "\r\n%04d-%02d-%02d %02d:%02d:%02d %s (in %s)\r\n",
                             t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, cmd, root);
            if (k > 0) WriteFile(out, head, (DWORD)k, &w, NULL);
        }
        STARTUPINFOA si = { sizeof si }; PROCESS_INFORMATION pi;
        if (out != INVALID_HANDLE_VALUE) {
            si.dwFlags = STARTF_USESTDHANDLES;
            si.hStdInput = NULL; si.hStdOutput = out; si.hStdError = out;
        }
        if (!CreateProcessA(NULL, cmd, NULL, NULL, out != INVALID_HANDLE_VALUE, DETACHED_PROCESS, NULL, root, &si, &pi)) {
            fprintf(stderr, "[main] the Loader not started with %s (error %lu)\n", pys[i], (unsigned long)GetLastError());
            continue;
        }
        CloseHandle(pi.hThread);
        if (transfer) {                              /* (the picker again once the transfer's windows are closed) */
            WaitForSingleObject(pi.hProcess, INFINITE);
            if (!GetExitCodeProcess(pi.hProcess, &code)) code = 0;
            if (code != 0) { fprintf(stderr, "[main] the Loader's transfer stopped with %s (code %lu): see loader.log\n", pys[i], (unsigned long)code); last = pys[i]; }
            else started = 1;
            CloseHandle(pi.hProcess);
            break;                                   /* (it ran: not run again with another Python) */
        }
        if (WaitForSingleObject(pi.hProcess, 6000) == WAIT_OBJECT_0 && GetExitCodeProcess(pi.hProcess, &code) && code != 0) {
            fprintf(stderr, "[main] the Loader stopped at once with %s (code %lu): see loader.log\n", pys[i], (unsigned long)code);
            last = pys[i];
            if (loader_said_busy(loader_log, log_from)) {   /* (not Python's fault: another Python would say the same) */
                CloseHandle(pi.hProcess);
                if (out != INVALID_HANDLE_VALUE) CloseHandle(out);
                tell_game_busy(og, loader_log);
                return 1;
            }
        } else started = 1;
        CloseHandle(pi.hProcess);
    }
    if (out != INVALID_HANDLE_VALUE) CloseHandle(out);
    if (!started && transfer) {
        tell_no_transfer(last ? loader_log : NULL, loader_fix("run Start Obsidian Edition.bat once. It checks Python, and installs it if need be."));
        return 0;
    }
    if (!started) {
        if (last) {
            fprintf(stderr, "[main] the Loader stopped as it started (%s ended with code %lu): see %s\n", last, (unsigned long)code, loader_log);
            tell_no_loader(og, "The mod's Loader didn't start", "Its Python stopped as soon as it started.",
                           loader_fix("run Start Obsidian Edition.bat once. It checks Python."), loader_log);
        } else {
            fprintf(stderr, "[main] no Python for the Loader (3.8 or later, 64-bit, with tkinter: pyw, pythonw, or python.org's in %%LOCALAPPDATA%%)\n");
            tell_no_loader(og, "No Python for the mod's Loader", "The Loader needs Python 3.8 or later (64-bit).",
                           loader_fix("run Start Obsidian Edition.bat once. It installs Python."), NULL);
        }
        return 0;
    }
#else
    char self[1200];
    ssize_t n = readlink("/proc/self/exe", self, sizeof self - 1);
    if (n <= 0) return 0;
    self[n] = 0;
    /* As on Windows: what the Loader says goes to loader.log beside the program, and a Loader that
     * stops within a few seconds with an error (no Python 3, no tkinter) is told to the player, and
     * the game starts without it. Before, the picker closed and nothing came. */
    char loader_log[1300];
    snprintf(loader_log, sizeof loader_log, "%s", self);
    { char *slash = strrchr(loader_log, '/'); if (slash) slash[1] = 0; else loader_log[0] = 0; }
    strncat(loader_log, "loader.log", sizeof loader_log - strlen(loader_log) - 1);
    /* $PYTHON, else the release's own (it has tkinter), else the system's */
    const char *own = getenv("PYTHON") ? NULL : bundled_loader_python();
    const char *py = getenv("PYTHON") ? getenv("PYTHON") : own ? own : "python3";
    long log_from = size_of(loader_log);
    pid_t pid = fork();
    if (pid < 0) return 0;
    if (pid == 0) {
        setsid();
        int fd = open(loader_log, O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); close(fd); }
        if (chdir(root) != 0) _exit(127);
        const char *argv[14]; int k = 0;
        argv[k++] = py;
        if (own) { argv[k++] = "-E"; argv[k++] = "-s"; }
        argv[k++] = "-m"; argv[k++] = "dsloader"; argv[k++] = verb; argv[k++] = flag0; argv[k++] = game;
        if (game1[0]) { argv[k++] = flag1; argv[k++] = game1; }
        if (self_named) { argv[k++] = "--recompiled"; argv[k++] = self; }
        argv[k] = NULL;
        execvp(py, (char *const *)argv);
        _exit(127);
    }
    int status = 0;
    if (transfer) {                                  /* (the picker again once the transfer's windows are closed) */
        if (waitpid(pid, &status, 0) != pid || !(WIFEXITED(status) && WEXITSTATUS(status) == 0)) {
            fprintf(stderr, "[main] the Loader's transfer stopped (%s): see %s\n", py, loader_log);
            tell_no_transfer(loader_log, loader_fix("see \"If a message asks for Python\" in PLAYING.md. The Loader needs Python 3 with tkinter."));
            return 0;
        }
        fprintf(stderr, "[main] the Loader's party transfer is done\n");
        return 1;
    }
    for (int i = 0; i < 60; i++) {                   /* (6 seconds, as Windows' wait) */
        pid_t done = waitpid(pid, &status, WNOHANG);
        if (done == 0) { usleep(100000); continue; }
        if (done == pid && !(WIFEXITED(status) && WEXITSTATUS(status) == 0)) {
            if (loader_said_busy(loader_log, log_from)) { tell_game_busy(og, loader_log); return 1; }
                fprintf(stderr, "[main] the Loader stopped as it started (%s ended with %s %d): see %s\n", py,
                    WIFEXITED(status) ? "code" : "signal", WIFEXITED(status) ? WEXITSTATUS(status) : WTERMSIG(status), loader_log);
            tell_no_loader(og, "The mod's Loader didn't start", "Its Python stopped as soon as it started.",
                           loader_fix("see \"If a message asks for Python\" in PLAYING.md. The Loader needs Python 3 with tkinter."), loader_log);
            return 0;
        }
        break;                                       /* (it ended well: it started the game and went) */
    }
#endif
    fprintf(stderr, "[main] %s handed to its Loader in %s\n", transfer ? "the party transfer" : "the Obsidian Edition", root);
    return 1;
}

int bundled_mod_start(const char *what, const char *mod, const char *home, const char *ds1, const char *ds2,
                      const char *log, const GameDesc *og, int headless)
{
    char self[1200];
#ifdef _WIN32
    if (!GetModuleFileNameA(NULL, self, sizeof self)) return 1;
    log_move_to("dsun-picker.log");                  /* (the game the Loader starts writes dsun.log) */
#else
    ssize_t n = readlink("/proc/self/exe", self, sizeof self - 1);
    if (n <= 0) return 1;
    self[n] = 0;
#endif
    const char *args[16]; int k = 0;
    args[k++] = what;
    args[k++] = "--mod"; args[k++] = mod;
    args[k++] = "--home"; args[k++] = home;
    if (ds1) { args[k++] = "--ds1"; args[k++] = ds1; }
    if (ds2) { args[k++] = "--ds2"; args[k++] = ds2; }
    args[k++] = "--program"; args[k++] = self;
    args[k++] = "--log"; args[k++] = log;
    args[k] = NULL;
    long log_from = size_of(log);
    int code = run_loader_tool("start_mod.py", args);
    if (!code) return 0;
    fprintf(stderr, "[main] the Obsidian Edition's Loader stopped (code %d): see %s\n", code, log);
    if (!headless && loader_said_busy(log, log_from)) tell_game_busy(og, log);
    else tell_player(headless, og, "The mod's Loader stopped", "The Obsidian Edition's Loader stopped with an error.\n"
                     "* Start it again. If it stops again, send the log below with a bug report.", log);
    return 1;
}

int loader_start(const char *root, int sequel, const char *game_dir, const GameDesc *og)
{
    return loader_run(root, "launch", sequel ? "--ravager" : "--game-dir", game_dir, NULL, NULL, 1, 0, og);
}

int loader_transfer(const char *root, const char *sl_dir, const char *wotr_dir)
{
    return loader_run(root, "transfer", "--game-dir", sl_dir, "--ravager", wotr_dir, 0, 1, NULL);
}
