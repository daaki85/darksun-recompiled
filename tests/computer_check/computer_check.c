/* computer_check.c: a small program that tries, one at a time, the things Dark Sun Recompiled does on a
 * player's Windows computer, and says which of them the computer allows. For a computer that somebody else
 * looks after (a work computer), before a player copies the games to it.
 *
 * It holds nothing of the games. It needs no administrator rights, installs nothing, sends nothing over the
 * network and writes only in its folder. It only tries each thing the plain way and reports the answer: it
 * never looks for a way round a block. The tools it starts are the ones in Recompiled's release.
 *
 * It is named dsun.exe in the zip (tests/computer_check/make_zip.sh), unsigned as the real one is. */
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shellapi.h>
#include <stdarg.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define ROOM 4096
#define WORK L"test-work"
#define RESULT L"RESULT.txt"
#define WM_REPORT (WM_APP + 1)

enum { NOT_TRIED, WORKED, BLOCKED, FAILED };
static const char *const STATE_WORD[] = { "not tried", "WORKED", "BLOCKED", "FAILED" };
enum { S_START, S_WRITE, S_SDL, S_PYTHON, S_LOADER, S_CHILD, S_GCC, S_DLL, S_TCC, S_TCCDLL, S_NASM, S_UNPACK, STEPS };
static struct { const char *name; int state; char note[700]; double seconds; } g_step[STEPS] = {
    { "This program starts and opens a window" },
    { "Write and read files in its folder" },
    { "Open a game window (SDL2.dll)" },
    { "Start the bundled Python" },
    { "Open the Loader's kind of window (Python's tkinter)" },
    { "Python starts the compiler" },
    { "Compile a small piece of C (GCC)" },
    { "Load the file that GCC just made" },
    { "Compile the same with the spare compiler (TinyCC)" },
    { "Load the file that TinyCC just made" },
    { "Start the assembler (NASM)" },
    { "Unpack a practice installer without running it" },
};

static wchar_t g_dir[ROOM], g_work[ROOM];
static HWND g_window, g_text, g_copy;
static HANDLE g_job;
static char g_report[24000];
static int g_now = -1, g_finished, g_saved;

/* ---- words ---- */

static void add(char *to, size_t room, const char *fmt, ...)
{
    size_t n = strlen(to);
    va_list a;
    if (n + 1 >= room) return;
    va_start(a, fmt);
    vsnprintf(to + n, room - n, fmt, a);
    va_end(a);
}

static void path_in(wchar_t *to, const wchar_t *dir, const wchar_t *name)
{
    _snwprintf(to, ROOM - 1, L"%ls\\%ls", dir, name);
    to[ROOM - 1] = 0;
}

/* The errors Windows gives when a rule or the antivirus stops a file, not the file itself. 5 (access is
 * denied) is among them: a program in a folder just written to and read from is refused by a rule. */
static int is_block(DWORD e)
{
    return e == ERROR_ACCESS_DENIED || e == 225 /* virus infected */ || e == 226 /* virus deleted */ ||
           e == 786 /* disabled by policy, no box */ || e == 1260 /* blocked by group policy */ ||
           e == 4551 /* application control policy */;
}

static void set(int s, int state, const char *fmt, ...)
{
    va_list a;
    g_step[s].state = state;
    va_start(a, fmt);
    vsnprintf(g_step[s].note, sizeof g_step[s].note, fmt, a);
    va_end(a);
}

static void set_error(int s, const char *what, DWORD e)
{
    wchar_t w[400] = L"";
    char m[900] = "";
    FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, e, 0, w, 400, NULL);
    for (wchar_t *p = w; *p; p++) if (*p == '\r' || *p == '\n') *p = ' ';
    WideCharToMultiByte(CP_UTF8, 0, w, -1, m, sizeof m - 1, NULL, NULL);
    for (size_t n = strlen(m); n && m[n - 1] == ' '; ) m[--n] = 0;
    set(s, is_block(e) ? BLOCKED : FAILED, "%s Windows error %lu: %s", what, (unsigned long)e, m);
}

/* What a tool said, on one line and without the folder's path, which may hold a person's name. */
static void tidy(char *said)
{
    char dir[ROOM * 3], *p, *q = said;
    WideCharToMultiByte(CP_UTF8, 0, g_dir, -1, dir, sizeof dir, NULL, NULL);
    size_t n = strlen(dir);
    for (p = said; *p; ) {
        size_t i = 0;
        while (i < n && p[i] && (tolower((unsigned char)p[i]) == tolower((unsigned char)dir[i]) ||
                                 (p[i] == '/' && dir[i] == '\\'))) i++;
        if (n && i == n) { p += n; *q++ = '.'; continue; }
        *q++ = (*p == '\r' || *p == '\n' || *p == '\t') ? ' ' : *p;
        p++;
    }
    *q = 0;
}

/* ---- the report ---- */

static void windows_version(char *to, size_t room)
{
    typedef LONG (WINAPI *Rtl)(OSVERSIONINFOW *);
    OSVERSIONINFOW v = { sizeof v };
    Rtl f = (Rtl)(void *)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
    if (f) f(&v);
    snprintf(to, room, "Windows %lu.%lu build %lu", v.dwMajorVersion, v.dwMinorVersion, v.dwBuildNumber);
}

static int is_admin(void)
{
    HANDLE t;
    TOKEN_ELEVATION e = { 0 };
    DWORD n;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) return 0;
    GetTokenInformation(t, TokenElevation, &e, sizeof e, &n);
    CloseHandle(t);
    return e.TokenIsElevated != 0;
}

#define OK(s) (g_step[s].state == WORKED)
static void verdict(char *to, size_t room)
{
    int build = (OK(S_GCC) && OK(S_DLL)) || (OK(S_TCC) && OK(S_TCCDLL));
    int plays = OK(S_WRITE) && OK(S_SDL) && OK(S_PYTHON) && build;
    add(to, room, "WHAT IT MEANS\r\n");
    if (plays && !(OK(S_GCC) && OK(S_DLL)))
        add(to, room, "- Recompiled should run here with the spare compiler, so the games would run slower.\r\n");
    else if (plays)
        add(to, room, "- Recompiled should run here: everything it needs to build and play the games worked.\r\n");
    else
        add(to, room, "- Recompiled would not run here as it is: a step that it needs did not work (see above).\r\n");
    if (plays && !(OK(S_LOADER) && OK(S_CHILD) && OK(S_NASM)))
        add(to, room, "- Obsidian Edition may not run here: a step that it needs did not work (see above).\r\n");
    add(to, room, OK(S_UNPACK)
        ? "- Unpacking an installer without running it worked.\r\n"
        : "- Unpacking an installer without running it did not work.\r\n");
    if (is_admin()) add(to, room, "- The test was run as administrator. Start it with a plain double-click for the true answer.\r\n");
    add(to, room, "- This test does not start the games themselves.\r\n");
}

static void make_report(void)
{
    static char r[sizeof g_report];
    char v[80];
    SYSTEMTIME t;
    r[0] = 0;
    windows_version(v, sizeof v);
    GetLocalTime(&t);
    add(r, sizeof r, "Dark Sun Recompiled: what this computer allows (test 1)\r\n");
    add(r, sizeof r, "%s, %04d-%02d-%02d %02d:%02d, run as administrator: %s\r\n\r\n", v,
        t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, is_admin() ? "yes" : "no");
    for (int i = 0; i < STEPS; i++) {
        const char *word = i == g_now ? "trying..." : g_step[i].state || g_finished ? STATE_WORD[g_step[i].state] : "waiting";
        add(r, sizeof r, "%2d. %-9s  %s", i + 1, word, g_step[i].name);
        if (g_step[i].seconds >= 0.05) add(r, sizeof r, " (%.1f s)", g_step[i].seconds);
        add(r, sizeof r, "\r\n");
        if (g_step[i].note[0]) add(r, sizeof r, "               %s\r\n", g_step[i].note);
    }
    add(r, sizeof r, "\r\n");
    if (g_finished) verdict(r, sizeof r);
    else add(r, sizeof r, "Not finished yet. This can take a minute.\r\n");
    memcpy(g_report, r, sizeof r);
}

/* The report goes to the window and, once files can be written, to RESULT.txt after every step: if something
 * ends this program part way, the file says how far it came. */
static void show_report(void)
{
    make_report();
    if (OK(S_WRITE)) {
        wchar_t p[ROOM];
        path_in(p, g_dir, RESULT);
        HANDLE f = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
        DWORD n = 0;
        g_saved = f != INVALID_HANDLE_VALUE && WriteFile(f, g_report, (DWORD)strlen(g_report), &n, NULL);
        if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    }
    SendMessageW(g_window, WM_REPORT, 0, 0);
}

/* ---- the steps ---- */

/* Run a program of this folder with no console, its words kept in SAID. 1 when it ended with 0. */
static int run(int s, const wchar_t *exe, const wchar_t *args, const wchar_t *path_first, char *said, size_t room, DWORD limit)
{
    static wchar_t cmd[ROOM * 2], env[32767], full[ROOM], bin[ROOM];
    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
    HANDLE rd, wr;
    STARTUPINFOW si = { sizeof si };
    PROCESS_INFORMATION pi;
    size_t got = 0;
    said[0] = 0;
    path_in(full, g_dir, exe);
    _snwprintf(cmd, ROOM * 2 - 1, L"\"%ls\" %ls", full, args);
    if (GetFileAttributesW(full) == INVALID_FILE_ATTRIBUTES) {
        set(s, FAILED, "The program is missing from the folder. The antivirus may have removed it, or the zip was not fully extracted.");
        return 0;
    }
    if (!CreatePipe(&rd, &wr, &sa, 0)) { set_error(s, "No pipe.", GetLastError()); return 0; }
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = si.hStdError = wr;
    si.hStdInput = CreateFileW(L"NUL", GENERIC_READ, 0, &sa, OPEN_EXISTING, 0, NULL);
    wchar_t *old = NULL;
    if (path_first) {                              /* (GCC finds its as and ld on the PATH) */
        DWORD n = GetEnvironmentVariableW(L"PATH", env, 32767);
        if (n && n < 32767) old = _wcsdup(env);
        path_in(bin, g_dir, path_first);
        _snwprintf(env, 32766, L"%ls;%ls", bin, old ? old : L"");
        env[32766] = 0;
        SetEnvironmentVariableW(L"PATH", env);
    }
    BOOL ok = CreateProcessW(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED, NULL, g_work, &si, &pi);
    DWORD e = GetLastError();
    if (path_first) SetEnvironmentVariableW(L"PATH", old);
    free(old);
    CloseHandle(wr);
    if (si.hStdInput != INVALID_HANDLE_VALUE) CloseHandle(si.hStdInput);
    if (!ok) { CloseHandle(rd); set_error(s, "It would not start.", e); return 0; }
    AssignProcessToJobObject(g_job, pi.hProcess);   /* (what it starts ends with this program) */
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    ULONGLONG t0 = GetTickCount64();
    int ended = 0, late = 0;
    for (;;) {
        char buf[2048];
        DWORD n, avail = 0;
        if (PeekNamedPipe(rd, NULL, 0, NULL, &avail, NULL) && avail && ReadFile(rd, buf, sizeof buf, &n, NULL) && n) {
            if (n > room - 1 - got) n = (DWORD)(room - 1 - got);
            memcpy(said + got, buf, n);
            got += n;
            said[got] = 0;
        } else if (ended) break;
        else if (GetTickCount64() - t0 > limit) { late = 1; TerminateProcess(pi.hProcess, 1); WaitForSingleObject(pi.hProcess, 3000); break; }
        else ended = WaitForSingleObject(pi.hProcess, 30) == WAIT_OBJECT_0;
    }
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(rd);
    if (late) { set(s, FAILED, "It started but had not finished after %lu seconds.", (unsigned long)(limit / 1000)); return 0; }
    if (code) {
        char t[400];
        tidy(said);
        snprintf(t, sizeof t, "%s", said);
        set(s, FAILED, "It started but ended with code 0x%lX. %s", (unsigned long)code, t);
        return 0;
    }
    return 1;
}

static void step_write(void)
{
    static const char words[] = "a line to write and read back";
    wchar_t p[ROOM];
    char back[64] = "";
    DWORD n = 0;
    if (!CreateDirectoryW(g_work, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) {
        set_error(S_WRITE, "No folder could be made here.", GetLastError());
        return;
    }
    path_in(p, g_work, L"line.txt");
    HANDLE f = CreateFileW(p, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) { set_error(S_WRITE, "No file could be written here.", GetLastError()); return; }
    BOOL ok = WriteFile(f, words, sizeof words, &n, NULL) && SetFilePointer(f, 0, NULL, FILE_BEGIN) == 0 &&
              ReadFile(f, back, sizeof back, &n, NULL);
    DWORD e = GetLastError();
    CloseHandle(f);
    if (!ok) set_error(S_WRITE, "A file could not be written and read here.", e);
    else if (n != sizeof words || memcmp(back, words, sizeof words)) set(S_WRITE, FAILED, "The file read back is not what was written.");
    else set(S_WRITE, WORKED, "");
}

static void step_sdl(void)
{
    wchar_t p[ROOM];
    path_in(p, g_dir, L"SDL2.dll");
    HMODULE h = LoadLibraryW(p);
    if (!h) { set_error(S_SDL, "SDL2.dll would not load.", GetLastError()); return; }
    int (*init)(unsigned) = (void *)GetProcAddress(h, "SDL_Init");
    void (*quit)(void) = (void *)GetProcAddress(h, "SDL_Quit");
    const char *(*error)(void) = (void *)GetProcAddress(h, "SDL_GetError");
    void *(*window)(const char *, int, int, int, int, unsigned) = (void *)GetProcAddress(h, "SDL_CreateWindow");
    void *(*renderer)(void *, int, unsigned) = (void *)GetProcAddress(h, "SDL_CreateRenderer");
    int (*color)(void *, unsigned char, unsigned char, unsigned char, unsigned char) = (void *)GetProcAddress(h, "SDL_SetRenderDrawColor");
    int (*clear)(void *) = (void *)GetProcAddress(h, "SDL_RenderClear");
    void (*present)(void *) = (void *)GetProcAddress(h, "SDL_RenderPresent");
    void (*pump)(void) = (void *)GetProcAddress(h, "SDL_PumpEvents");
    if (!init || !quit || !error || !window || !renderer || !color || !clear || !present || !pump) {
        set(S_SDL, FAILED, "SDL2.dll is not the one from the zip.");
        FreeLibrary(h);
        return;
    }
    void *w = NULL, *r = NULL;
    if (init(0x20 /* video */) == 0 &&
        (w = window("Test of a game window", 0x2FFF0000, 0x2FFF0000, 640, 360, 0x4 /* shown */)) != NULL &&
        (r = renderer(w, -1, 0)) != NULL) {
        for (int i = 0; i < 30; i++) { pump(); color(r, 120, 60, 20, 255); clear(r); present(r); Sleep(30); }
        set(S_SDL, WORKED, "");
    } else set(S_SDL, FAILED, "SDL2.dll loaded, but no window opened: %.300s", error());
    quit();
    FreeLibrary(h);
}

static void step_python(void)
{
    char said[4000], *p;
    if (!run(S_PYTHON, L"builder\\python\\python.exe", L"-B ..\\test-files\\check.py", NULL, said, sizeof said, 90000)) return;
    tidy(said);
    if (!strstr(said, "python: ok")) { set(S_PYTHON, FAILED, "It ran, but said: %.300s", said); return; }
    set(S_PYTHON, WORKED, "");
    static const struct { int step; const char *key; } part[] = { { S_LOADER, "window: " }, { S_CHILD, "compiler: " } };
    for (int i = 0; i < 2; i++) {
        char t[400];
        if (!(p = strstr(said, part[i].key))) { set(part[i].step, FAILED, "Python said nothing about it."); continue; }
        snprintf(t, sizeof t, "%s", p + strlen(part[i].key));
        if ((p = strstr(t, " | "))) *p = 0;
        if (!strcmp(t, "ok")) set(part[i].step, WORKED, "");
        else {
            p = strstr(t, "winerror ");
            set(part[i].step, p && is_block((DWORD)strtoul(p + 9, NULL, 10)) ? BLOCKED : FAILED, "%s", t);
        }
    }
}

/* The likeliest to be stopped: a DLL that no other computer has ever seen, made a moment ago. */
static void step_load(int s, const wchar_t *name)
{
    wchar_t p[ROOM];
    path_in(p, g_work, name);
    Sleep(1500);                                   /* (an antivirus that removes a new file needs a moment) */
    if (GetFileAttributesW(p) == INVALID_FILE_ATTRIBUTES) {
        set(s, BLOCKED, "The file was made and then disappeared: most likely the antivirus removed it.");
        return;
    }
    HMODULE h = LoadLibraryW(p);
    if (!h) { set_error(s, "The new file would not load.", GetLastError()); return; }
    int (*answer)(int) = (void *)GetProcAddress(h, "check_answer");
    if (!answer) set(s, FAILED, "The new file loaded, but its function is missing.");
    else if (answer(20) != 210) set(s, FAILED, "The new file loaded, but gave a wrong answer.");
    else set(s, WORKED, "");
    FreeLibrary(h);
}

static void made(int s, const wchar_t *name)
{
    wchar_t p[ROOM];
    path_in(p, g_work, name);
    if (GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES) set(s, WORKED, "");
    else set(s, BLOCKED, "It said that it finished, but the file it made is gone: most likely the antivirus removed it.");
}

static void step_gcc(void)
{
    static const wchar_t bin[] = L"builder\\gcc\\mingw64\\bin", exe[] = L"builder\\gcc\\mingw64\\bin\\gcc.exe";
    char said[2000];
    if (run(S_GCC, exe, L"-w -O1 -c ..\\test-files\\module.c -o module.o", bin, said, sizeof said, 120000) &&
        run(S_GCC, exe, L"-shared -o gcc-module.dll module.o", bin, said, sizeof said, 120000)) made(S_GCC, L"gcc-module.dll");
}

static void step_tcc(void)
{
    char said[2000];
    if (run(S_TCC, L"builder\\tcc\\tcc.exe", L"-shared -w -o tcc-module.dll ..\\test-files\\module.c", NULL, said, sizeof said, 60000))
        made(S_TCC, L"tcc-module.dll");
}

static void step_nasm(void)
{
    char said[2000];
    if (run(S_NASM, L"builder\\nasm\\nasm.exe", L"-f bin -o small.bin ..\\test-files\\small.asm", NULL, said, sizeof said, 60000))
        made(S_NASM, L"small.bin");
}

static void step_unpack(void)
{
    char said[2000], back[80] = "";
    wchar_t p[ROOM];
    DWORD n = 0;
    if (!run(S_UNPACK, L"innoextract\\innoextract.exe", L"-s -d unpacked ..\\test-files\\practice-installer.exe", NULL, said, sizeof said, 60000)) return;
    path_in(p, g_work, L"unpacked\\app\\inside.txt");
    HANDLE f = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f != INVALID_HANDLE_VALUE) { ReadFile(f, back, sizeof back - 1, &n, NULL); CloseHandle(f); }
    if (strncmp(back, "This file was inside the practice installer.", 44)) set(S_UNPACK, FAILED, "It ran, but the file inside did not come out.");
    else set(S_UNPACK, WORKED, "");
}

/* Delete DIR, which this program made. Links are removed, not followed. */
static void remove_folder(const wchar_t *dir)
{
    wchar_t *p = malloc(ROOM * sizeof *p);
    WIN32_FIND_DATAW d;
    path_in(p, dir, L"*");
    HANDLE f = FindFirstFileW(p, &d);
    if (f != INVALID_HANDLE_VALUE) {
        do {
            if (!wcscmp(d.cFileName, L".") || !wcscmp(d.cFileName, L"..")) continue;
            path_in(p, dir, d.cFileName);
            if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) DeleteFileW(p);
            else if (d.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) RemoveDirectoryW(p);
            else remove_folder(p);
        } while (FindNextFileW(f, &d));
        FindClose(f);
    }
    free(p);
    RemoveDirectoryW(dir);
}

static void timed(int s, void (*f)(void))
{
    LARGE_INTEGER a, b, hz;
    g_now = s;
    show_report();
    QueryPerformanceFrequency(&hz);
    QueryPerformanceCounter(&a);
    f();
    QueryPerformanceCounter(&b);
    g_step[s].seconds = (double)(b.QuadPart - a.QuadPart) / (double)hz.QuadPart;
    g_now = -1;
}
static void load_gcc(void) { step_load(S_DLL, L"gcc-module.dll"); }
static void load_tcc(void) { step_load(S_TCCDLL, L"tcc-module.dll"); }

static DWORD WINAPI work(void *unused)
{
    (void)unused;
    set(S_START, WORKED, "");
    timed(S_WRITE, step_write);
    timed(S_SDL, step_sdl);
    if (OK(S_WRITE)) {
        timed(S_PYTHON, step_python);
        timed(S_GCC, step_gcc);
        if (OK(S_GCC)) timed(S_DLL, load_gcc);
        else set(S_DLL, NOT_TRIED, "No file was made to load.");
        timed(S_TCC, step_tcc);
        if (OK(S_TCC)) timed(S_TCCDLL, load_tcc);
        else set(S_TCCDLL, NOT_TRIED, "No file was made to load.");
        timed(S_NASM, step_nasm);
        timed(S_UNPACK, step_unpack);
        if (!OK(S_PYTHON)) {
            set(S_LOADER, NOT_TRIED, "Python did not run.");
            set(S_CHILD, NOT_TRIED, "Python did not run.");
        }
        remove_folder(g_work);
    } else
        for (int i = S_PYTHON; i < STEPS; i++) set(i, NOT_TRIED, "Nothing can be written in this folder.");
    g_finished = 1;
    show_report();
    return 0;
}

/* ---- the window ---- */

static wchar_t *report_wide(void)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, g_report, -1, NULL, 0);
    wchar_t *w = malloc((size_t)n * sizeof *w);
    MultiByteToWideChar(CP_UTF8, 0, g_report, -1, w, n);
    return w;
}

static void copy_report(void)
{
    wchar_t *w = report_wide();
    size_t n = (wcslen(w) + 1) * sizeof *w;
    HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, n);
    if (g && OpenClipboard(g_window)) {
        memcpy(GlobalLock(g), w, n);
        GlobalUnlock(g);
        EmptyClipboard();
        SetClipboardData(CF_UNICODETEXT, g);
        CloseClipboard();
        SetWindowTextW(g_copy, L"Copied");
    }
    free(w);
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM a, LPARAM b)
{
    switch (m) {
    case WM_REPORT: {
        wchar_t *w = report_wide();
        SetWindowTextW(g_text, w);
        free(w);
        if (g_finished) {
            SetWindowTextW(h, g_saved ? L"Finished: the result is also in RESULT.txt, in this folder"
                                      : L"Finished: RESULT.txt could not be saved, so use Copy the result");
            EnableWindow(g_copy, TRUE);
        }
        return 0;
    }
    case WM_SIZE:
        MoveWindow(g_text, 0, 0, LOWORD(b), HIWORD(b) - 44, TRUE);
        MoveWindow(g_copy, 10, HIWORD(b) - 37, 170, 30, TRUE);
        return 0;
    case WM_COMMAND:
        if ((HWND)b == g_copy) copy_report();
        return 0;
    case WM_CLOSE:
        if (!g_finished && MessageBoxW(h, L"The test is not finished. Stop it?", L"Dark Sun Recompiled test", MB_YESNO | MB_ICONQUESTION) != IDYES) return 0;
        TerminateJobObject(g_job, 1);
        if (!g_finished && OK(S_WRITE)) { Sleep(300); remove_folder(g_work); }
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, a, b);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR line, int show)
{
    wchar_t p[ROOM];
    (void)prev; (void)line;
    DWORD n = GetModuleFileNameW(NULL, g_dir, ROOM);
    wchar_t *slash = n && n < ROOM ? wcsrchr(g_dir, L'\\') : NULL;
    if (!slash) return 1;
    *slash = 0;
    path_in(g_work, g_dir, WORK);
    path_in(p, g_dir, L"test-files\\module.c");
    if (GetFileAttributesW(p) == INVALID_FILE_ATTRIBUTES) {
        MessageBoxW(NULL, L"The other files of the test are not beside this program.\n\n"
                          L"Close this, right-click the zip, choose Extract All, and start dsun.exe from the folder that makes.",
                    L"Dark Sun Recompiled test", MB_OK | MB_ICONINFORMATION);
        return 1;
    }
    SetErrorMode(SEM_FAILCRITICALERRORS);          /* (a missing or refused DLL is reported, not boxed) */
    SetEnvironmentVariableW(L"TEMP", g_work);      /* (GCC's temporary files stay in the folder too) */
    SetEnvironmentVariableW(L"TMP", g_work);
    g_job = CreateJobObjectW(NULL, NULL);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim = { 0 };
    lim.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject(g_job, JobObjectExtendedLimitInformation, &lim, sizeof lim);

    WNDCLASSW c = { 0 };
    c.lpfnWndProc = proc;
    c.hInstance = inst;
    c.hCursor = LoadCursorW(NULL, IDC_ARROW);
    c.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    c.lpszClassName = L"DsunComputerCheck";
    RegisterClassW(&c);
    g_window = CreateWindowW(c.lpszClassName, L"Dark Sun Recompiled: what this computer allows", WS_OVERLAPPEDWINDOW,
                             CW_USEDEFAULT, CW_USEDEFAULT, 860, 560, NULL, NULL, inst, NULL);
    if (!g_window) return 1;
    g_text = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_READONLY,
                             0, 0, 10, 10, g_window, NULL, inst, NULL);
    g_copy = CreateWindowW(L"BUTTON", L"Copy the result", WS_CHILD | WS_VISIBLE | WS_DISABLED | WS_TABSTOP, 0, 0, 10, 10, g_window, NULL, inst, NULL);
    SendMessageW(g_text, WM_SETFONT, (WPARAM)CreateFontW(-14, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas"), TRUE);
    SendMessageW(g_copy, WM_SETFONT, (WPARAM)CreateFontW(-14, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI"), TRUE);
    ShowWindow(g_window, show);
    RECT rc;
    GetClientRect(g_window, &rc);
    SendMessageW(g_window, WM_SIZE, 0, MAKELPARAM(rc.right, rc.bottom));
    CloseHandle(CreateThread(NULL, 0, work, NULL, 0, NULL));
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        if (IsDialogMessageW(g_window, &m)) continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    return 0;
}
