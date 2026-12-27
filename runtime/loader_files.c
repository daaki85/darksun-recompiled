/* loader_files.c - the mod's files, waited for.
 *
 * The Loader makes copies of the game's files at the first start and after an update, which takes from ten seconds to
 * minutes. The build reads none of them but the patched program and the helper, so once those are there the Loader starts
 * this program, which asks its question and builds the game, and makes the rest beside it. DS_LOADER_FILES is then
 * "<the Loader's process>:<a file>", and the file's one byte is '?' while they are being made, 'R' once they are ready and
 * 'F' when they can't be, or the Loader's window was closed. A Loader that ends with '?' still there won't make them
 * either. This program takes the file away once it has its answer. (The Loader looks for the variable's name in this
 * program's file, to know one that waits from an older one: dsloader/earlystart.py.) */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif
#include "loader_files.h"

static int loader_runs(long pid)               /* the Loader, which started this program */
{
#ifdef _WIN32
    static HANDLE loader;
    if (!loader) loader = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)pid);
    if (!loader) return GetLastError() != ERROR_INVALID_PARAMETER;       /* (no such process; else it can't be told) */
    return WaitForSingleObject(loader, 0) != WAIT_OBJECT_0;
#else
    return getppid() == (pid_t)pid;
#endif
}

static int look(void)
{
    const char *given = SDL_getenv("DS_LOADER_FILES");
    if (!given || !*given) return 1;
    char *path;
    long pid = strtol(given, &path, 10);
    if (pid <= 0 || *path++ != ':' || !*path) return 1;
    int runs = loader_runs(pid);               /* (before the file: its last word is written by then) */
    FILE *f = fopen(path, "rb");
    int said = f ? fgetc(f) : EOF;
    if (f) fclose(f);
    if (said != 'R' && said != 'F' && runs) return 0;     /* (a file that can't be read this moment too) */
    remove(path);
    fprintf(stderr, "[main] the Loader's files: %s\n", said == 'R' ? "ready" : said == 'F' ? "not made, or its window was closed"
                                                                                           : "the Loader has ended");
    return said == 'R' ? 1 : -1;
}

int loader_files(void)
{
    static int answer;
    if (!answer) answer = look();
    return answer;
}

int loader_files_wait(void)
{
    if (!loader_files()) fprintf(stderr, "[main] waiting for the Loader's files\n");
    while (!loader_files()) SDL_Delay(50);
    return loader_files();
}
