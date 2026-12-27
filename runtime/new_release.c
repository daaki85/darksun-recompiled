/* Is a newer Dark Sun Recompiled out? For the picker's line (Daaki, 2026-12-27), which has a button to its page and
 * downloads nothing. The question is asked by the release's own Python, in a program with no window: this one looks
 * now and then at what it has written, so no start waits for the net, and closing the picker ends it.
 *
 * What it writes is taken for a version only when it is three numbers (tools/release_check.py lets nothing else by
 * either); the page opened is always NEW_RELEASE_PAGE, never an address from the net. */
#include <SDL.h>
#include <stdio.h>
#include <string.h>
#include "new_release.h"
#include "win_quote.h"
#ifdef _WIN32
#include <windows.h>
static HANDLE g_child, g_pipe;
#else
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
static pid_t g_child;
static int g_pipe = -1;
#endif

static char g_answer[24];
static int g_got, g_over;                       /* what is written so far; 1: all of it, or no more wanted */

void new_release_ask(const char *python, const char *script, const char *mine)
{
    if (g_child) return;
#ifdef _WIN32
    char cmd[8000], py[3000], tool[3000];
    win_quote(py, sizeof py, python);
    win_quote(tool, sizeof tool, script);
    /* (-I: neither the player's own Python settings nor the folder the program was started in change it) */
    if (snprintf(cmd, sizeof cmd, "%s -I %s darksun-recompiled %s", py, tool, mine) >= (int)sizeof cmd) return;
    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
    HANDLE out;
    if (!CreatePipe(&g_pipe, &out, &sa, 0)) return;
    SetHandleInformation(g_pipe, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOA si = { sizeof si };
    PROCESS_INFORMATION pi;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = out;
    BOOL ok = CreateProcessA(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
    CloseHandle(out);
    if (!ok) { CloseHandle(g_pipe); return; }
    CloseHandle(pi.hThread);
    g_child = pi.hProcess;
#else
    int fd[2];
    if (pipe(fd)) return;
    fcntl(fd[0], F_SETFD, FD_CLOEXEC);
    fcntl(fd[0], F_SETFL, O_NONBLOCK);
    char *args[] = { (char *)python, "-I", (char *)script, "darksun-recompiled", (char *)mine, NULL };
    posix_spawn_file_actions_t to;
    posix_spawn_file_actions_init(&to);
    posix_spawn_file_actions_adddup2(&to, fd[1], STDOUT_FILENO);
    posix_spawn_file_actions_addclose(&to, fd[1]);
    posix_spawn_file_actions_addopen(&to, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
    pid_t pid;
    int failed = posix_spawnp(&pid, python, &to, NULL, args, environ);
    posix_spawn_file_actions_destroy(&to);
    close(fd[1]);
    if (failed) { close(fd[0]); return; }
    g_pipe = fd[0];
    g_child = pid;
#endif
}

void new_release_forget(void)
{
    g_over = 1;
    if (!g_child) return;
#ifdef _WIN32
    TerminateProcess(g_child, 0);
    CloseHandle(g_child);
    CloseHandle(g_pipe);
#else
    kill(g_child, SIGKILL);
    while (waitpid(g_child, NULL, 0) < 0 && errno == EINTR) {}
    close(g_pipe);
#endif
    g_child = 0;
}

static int more(char *to, int room)             /* what is there to read: its length, 0 for nothing yet, -1 at the end */
{
#ifdef _WIN32
    DWORD there = 0, n = 0;
    if (!PeekNamedPipe(g_pipe, NULL, 0, NULL, &there, NULL)) return -1;
    if (!there) return 0;
    return ReadFile(g_pipe, to, SDL_min(there, (DWORD)room), &n, NULL) && n ? (int)n : -1;
#else
    ssize_t n = read(g_pipe, to, room);
    return n > 0 ? (int)n : n < 0 && (errno == EAGAIN || errno == EINTR) ? 0 : -1;
#endif
}

/* The helper prints one canonical number, optionally followed by LF or CRLF.
 * Check the byte count too, so even a zero byte cannot hide a suffix. */
int release_version_length(const char *s, int length)
{
    if (length && s[length-1] == '\n') {
        length--;
        if (length && s[length-1] == '\r') length--;
    }
    int at = 0;
    for (int part = 0; part < 3; part++) {
        if (part && (at == length || s[at++] != '.')) return 0;
        int start = at;
        while (at < length && s[at] >= '0' && s[at] <= '9') at++;
        int digits = at - start;
        if (!digits || digits > 4 || (digits > 1 && s[start] == '0')) return 0;
    }
    return at == length ? length : 0;
}

const char *new_release_known(void)
{
    static char version[16];
    while (g_child && !g_over) {
        int n = more(g_answer + g_got, (int)sizeof g_answer - 1 - g_got);
        if (!n) return NULL;
        if (n > 0) g_got += n;
        if (n > 0 && g_got < (int)sizeof g_answer - 1) continue;
        new_release_forget();
        int length = n < 0 ? release_version_length(g_answer, g_got) : 0;
        if (length) {
            memcpy(version, g_answer, length);
            version[length] = 0;
            fprintf(stderr, "[main] a newer version is out: %s\n", version);
        }
    }
    return version[0] ? version : NULL;
}

int new_release_open(void)
{
    if (!SDL_OpenURL(NEW_RELEASE_PAGE)) return 1;
    fprintf(stderr, "[main] no browser opened for %s: %s\n", NEW_RELEASE_PAGE, SDL_GetError());
    return 0;
}
