/*
 * build.c - the games' modules: which are built (build/<tag> beside the program, its built-from.txt),
 * and the builder (tools/build_game.py) run for one that is missing or made from other files.
 * (Split out of main.c, which keeps finding the games and starting them.)
 */
#include "runtime.h"
#include "dsmodule.h"
#include "build.h"
#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>        /* (the builder's process) */
#else
#include <errno.h>
#include <spawn.h>
#include <sys/wait.h>
extern char **environ;

static int run_and_wait(const char *program, char *const args[])
{
    pid_t pid;
    int err = posix_spawnp(&pid, program, NULL, NULL, args, environ);
    if (err) { fprintf(stderr, "%s: %s\n", program, strerror(err)); return -1; }
    int status;
    while (waitpid(pid, &status, 0) < 0) if (errno != EINTR) return -1;
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}
#endif
#include <SDL.h>

static const GameDesc KNOWN[] = {
    { .tag = "ds1", .title = "Dark Sun: Shattered Lands", .exe = "DSUN.EXE", .exe_size = 611408, .cd_sub = "", .build = "ds1", .variant = "", .tsr_exe = "" },
    { .tag = "ds2", .title = "Dark Sun: Wake of the Ravager", .exe = "DSUN.EXE", .exe_size = 634416, .cd_sub = "cd", .build = "ds2", .variant = "", .tsr_exe = "" },
    { .tag = "ct", .title = "Dark Sun: character transfer", .exe = "CHARTRAN.EXE", .exe_size = 24761, .cd_sub = "", .build = "ct", .variant = "", .tsr_exe = "" },
    { .tag = "ds1o", .title = "Dark Sun: Shattered Lands (Obsidian Edition)", .exe = "DSUNLOG.EXE", .exe_size = 611408, .cd_sub = "", .build = "ds1o", .variant = "obsidian", .tsr_exe = "DSCLOG.EXE" },
    { .tag = "ds2o", .title = "Dark Sun: Wake of the Ravager (Obsidian Edition)", .exe = "DSUNLOG2.EXE", .exe_size = 634416, .cd_sub = "cd", .build = "ds2o", .variant = "obsidian", .tsr_exe = "DSCLOG2.EXE" },
};
static int is_unbuilt(const GameDesc *g) { return g->dispatch == NULL; }   /* a stand-in from KNOWN */

/* ---- the modules --------------------------------------------------------------
 * build/<tag>, beside the current folder or the program, holds a game's image and, in a release,
 * its module and built-from.txt: the builder's format and the files it was made from (their
 * sizes and CRC-32s), so a module made from another release of the mod's helper is made again.
 * The format goes up when the image's layout changes, so a module made by an older builder is made
 * again rather than run: 2 since the game loads at 00A0h (it was 0810h; 2026-12-01). */
#define DS_BUILD_FORMAT 2

const char *module_dir(const char *tag)          /* the build folder with this game's module, or NULL */
{
    static char buf[2200];
    const char *rels[2] = { "", g_base };
    for (int i = 0; i < 2; i++) {
        snprintf(buf, sizeof buf, "%sbuild/%s/%s", rels[i], tag, module_file());
        struct stat st;
        if (stat(buf, &st) == 0) { snprintf(buf, sizeof buf, "%sbuild/%s", rels[i], tag); return buf; }
    }
    return NULL;
}

static unsigned long crc32_file(const char *path, long *size)   /* zlib's CRC-32 (the builder's zlib.crc32) */
{
    static unsigned long table[256];
    if (!table[1]) for (unsigned long n = 0; n < 256; n++) { unsigned long c = n; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320UL ^ (c >> 1) : c >> 1; table[n] = c; }
    *size = -1;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    unsigned long c = 0xFFFFFFFFUL; long n = 0; int ch;
    unsigned char buf[65536]; size_t got;
    while ((got = fread(buf, 1, sizeof buf, f)) > 0) { for (size_t i = 0; i < got; i++) c = table[(c ^ buf[i]) & 0xFF] ^ (c >> 8); n += (long)got; }
    (void)ch;
    fclose(f);
    *size = n;
    return c ^ 0xFFFFFFFFUL;
}

static const char *stamp_value(const char *dir, const char *key)   /* built-from.txt's key=value */
{
    static char line[1200];
    char path[1400]; snprintf(path, sizeof path, "%s/built-from.txt", dir);
    FILE *f = fopen(path, "r");
    if (!f) return NULL;
    const char *hit = NULL;
    size_t k = strlen(key);
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!strncmp(line, key, k) && line[k] == '=') { hit = line + k + 1; break; }
    }
    fclose(f);
    return hit;
}

/* A translation's text for the game's program (tools/game_strings.py), beside its DSUN.EXE: the
 * build took it in, so one made with another (or none) is made again. built-from.txt has
 * strings=none, or the file's size and CRC-32; a build from before the key had none. */
#define STRINGS_FILE "DSUN_STRINGS.TXT"
static int strings_changed(const char *dir)
{
    char path[1400] = "", want[64] = "none";
    if (g_game_dir) {
        DIR *d = opendir(g_game_dir);
        struct dirent *e;
        while (d && (e = readdir(d)))
            if (!strcasecmp(e->d_name, STRINGS_FILE)) { snprintf(path, sizeof path, "%s/%s", g_game_dir, e->d_name); break; }
        if (d) closedir(d);
    }
    if (path[0]) { long size; unsigned long crc = crc32_file(path, &size); if (size >= 0) snprintf(want, sizeof want, "%ld %08lx", size, crc); }
    const char *v = stamp_value(dir, "strings");
    return strcmp(v ? v : "none", want) != 0;
}

/* A run of the module that reached routines its build missed adds them to misses.txt
 * (dispatch_dump_misses): more of them than built-from.txt counted means a build would have them. */
static int found_more(const char *dir)
{
    const char *v = stamp_value(dir, "misses");
    if (!v) return 0;                                   /* (a build from before the count was kept) */
    long built = atol(v), now = 0;
    char path[1400]; snprintf(path, sizeof path, "%s/misses.txt", dir);
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    unsigned x;
    while (fscanf(f, "%x", &x) == 1) now++;
    fclose(f);
    return now > built;
}

static int stamp_matches_file(const char *dir, const char *key, const char *path)   /* the file is the one the module was made from */
{
    const char *v = stamp_value(dir, key);
    long size; unsigned long crc = crc32_file(path, &size);
    char want[64]; snprintf(want, sizeof want, "%ld %08lx", size, crc);
    return v && size >= 0 && !strcmp(v, want);
}

void games_init(void)
{
    g_ngames = 0;
    for (int i = 0; i < g_nbuiltin_games && g_ngames < 32; i++) g_games[g_ngames++] = g_builtin_games[i];
    for (size_t k = 0; k < sizeof KNOWN / sizeof *KNOWN; k++) {
        int have = 0;
        for (int i = 0; i < g_ngames; i++) if (!strcmp(g_games[i]->tag, KNOWN[k].tag)) have = 1;
        if (have) continue;
        const GameDesc *g = NULL;
        const char *dir = module_dir(KNOWN[k].tag);
        const char *fmt = dir ? stamp_value(dir, "format") : NULL;
        char why[1600];
        if (dir && fmt && atoi(fmt) == DS_BUILD_FORMAT) {
            g = module_load(dir, why, sizeof why);
            if (!g) fprintf(stderr, "[main] %s: %s (it will be built again)\n", KNOWN[k].tag, why);
            else if (strcmp(g->tag, KNOWN[k].tag)) { module_unload(g); g = NULL; }
        } else if (dir) fprintf(stderr, "[main] %s: the module in %s is from an older builder (it will be built again)\n", KNOWN[k].tag, dir);
        g_games[g_ngames++] = g ? g : &KNOWN[k];
    }
}

static void games_replace(const GameDesc *old, const GameDesc *g)
{
    for (int i = 0; i < g_ngames; i++) if (g_games[i] == old) g_games[i] = g;
}

/* The builder: tools/build_game.py, in the release's builder folder (builder/tools, with its own
 * Python and TinyCC) or, in a developer's checkout, two folders up from build/cmake/dsun. */
static const char *builder_root(void)
{
    static char buf[1300];
    const char *rels[] = { "builder/", "../../" };
    for (size_t i = 0; i < sizeof rels / sizeof *rels; i++) {
        snprintf(buf, sizeof buf, "%s%stools/build_game.py", g_base, rels[i]);
        struct stat st;
        if (stat(buf, &st) == 0) { snprintf(buf, sizeof buf, "%s%s", g_base, rels[i]); return buf; }
    }
    return NULL;
}

/* A message box's text: Windows' boxes wrap their lines, SDL's own (Linux) don't, so there each
 * line is broken at a space before 72 characters. */
const char *box_text(const char *text)
{
#ifdef _WIN32
    return text;
#else
    static char buf[2048];
    snprintf(buf, sizeof buf, "%s", text);
    for (char *line = buf, *space = NULL, *p = buf; *p; p++) {
        if (*p == '\n') { line = p + 1; space = NULL; continue; }
        if (*p == ' ') space = p;
        if (p - line >= 72 && space) { *space = '\n'; line = space + 1; space = NULL; }
    }
    return buf;
#endif
}

int ask(int headless, const char *text)               /* OK (1) or Cancel (0); headless: OK */
{
    fputs(text, stderr); fputc('\n', stderr);
    if (headless) return 1;
    SDL_Init(SDL_INIT_VIDEO);
    const SDL_MessageBoxButtonData buttons[] = {
        { SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Build it" },
        { SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Cancel" } };
    SDL_MessageBoxData box = { SDL_MESSAGEBOX_INFORMATION, NULL, "Dark Sun Recompiled", box_text(text), 2, buttons, NULL };
    int id = 0;
    return SDL_ShowMessageBox(&box, &id) == 0 && id == 1;
}

/* Run the builder for one game and wait for it: a window of its own shows its progress. */
static int run_builder(const char *root, const char *tag, const char *game_dir, const char *mod_dos, const char *out, int headless)
{
#ifdef _WIN32
    char cmd[6000], py[1400];
    struct stat st;
    snprintf(py, sizeof py, "%spython\\python.exe", root);
    if (stat(py, &st) != 0) snprintf(py, sizeof py, "py");   /* (a developer's: the Python launcher) */
    int n = snprintf(cmd, sizeof cmd, "\"%s\" \"%stools\\build_game.py\" %s --game \"%s\" --out \"%s\"", py, root, tag, game_dir, out);
    if (!strcmp(py, "py")) n = snprintf(cmd, sizeof cmd, "py -3 \"%stools\\build_game.py\" %s --game \"%s\" --out \"%s\"", root, tag, game_dir, out);
    if (mod_dos) snprintf(cmd + n, sizeof cmd - n, " --mod-dos \"%s\"", mod_dos);
    if (getenv("DS_BUILD_ARGS")) {   /* (after a space, as on Linux below) */
        strncat(cmd, " ", sizeof cmd - strlen(cmd) - 1);
        strncat(cmd, getenv("DS_BUILD_ARGS"), sizeof cmd - strlen(cmd) - 1);
    }
    fprintf(stderr, "[main] building: %s\n", cmd);
    fflush(stderr);
    STARTUPINFOA si = { sizeof si };
    PROCESS_INFORMATION pi;
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, headless ? CREATE_NO_WINDOW : CREATE_NEW_CONSOLE, NULL, NULL, &si, &pi)) {
        fprintf(stderr, "[main] the builder would not start (error %lu)\n", (unsigned long)GetLastError());
        return -1;
    }
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    return (int)code;
#else
    (void)headless;
    char script[1600];
    snprintf(script, sizeof script, "%stools/build_game.py", root);
    char *py = getenv("PYTHON") ? getenv("PYTHON") : "python3";
    char *args[] = {py, script, (char *)tag, "--game", (char *)game_dir, "--out", (char *)out,
                    mod_dos ? "--mod-dos" : NULL, (char *)mod_dos, NULL};
    return run_and_wait(py, args);
#endif
}

static const char *builder_python_missing(const char *root)
{
#ifdef _WIN32
    char py[1400]; struct stat st;
    snprintf(py, sizeof py, "%spython\\python.exe", root);
    if (stat(py, &st) == 0) return NULL;
    char found[MAX_PATH];                                  /* (a developer's: the Python launcher, looked up, not run through cmd.exe) */
    if (SearchPathA(NULL, "py.exe", NULL, sizeof found, found, NULL)) return NULL;
    return "The builder's Python is missing from this program's builder folder: unzip the release again, whole.";
#else
    char *py = getenv("PYTHON") ? getenv("PYTHON") : "python3";
    char *args[] = {py, "-c", "", NULL};
    return run_and_wait(py, args) == 0 ? NULL : "The builder needs Python 3. See Installing on Linux in PLAYING.md.";
#endif
}

/* The chosen game's translated code: its module, built first if it is missing or was made from
 * other files (the mod's helper or patched game of another release). Returns the game, ready, or
 * NULL (said why). FORCE: build it again whatever. */
const GameDesc *build_module(const GameDesc *g, int headless, int force)
{
    for (int i = 0; i < g_nbuiltin_games; i++) if (g_builtin_games[i] == g) return g;   /* linked in: never rebuilt */
    extern const char *g_cd_dir;
    int mod = g->variant[0] != 0;
    char helper[1400] = "", patched[1400] = "";
    if (mod && g_cd_dir) {
        snprintf(helper, sizeof helper, "%s/%s", g_cd_dir, g->tsr_exe[0] ? g->tsr_exe : (!strcmp(g->tag, "ds2o") ? "DSCLOG2.EXE" : "DSCLOG.EXE"));
        snprintf(patched, sizeof patched, "%s/%s", g_cd_dir, !strcmp(g->tag, "ds2o") ? "DSUNLOG2.EXE" : "DSUNLOG.EXE");
    }
    const char *dir = module_dir(g->tag);
    int stale = 0, more = 0, text = 0;
    if (!is_unbuilt(g) && mod && dir)
        stale = !stamp_matches_file(dir, "helper", helper) || !stamp_matches_file(dir, "patched", patched);
    if (!is_unbuilt(g) && !stale && dir && strcmp(g->tag, "ct"))
        stale = text = strings_changed(dir);
    if (!is_unbuilt(g) && !stale && dir) more = found_more(dir);
    stale |= more;
    if (!is_unbuilt(g) && !stale && !force) return g;
    const char *root = builder_root();
    if (!root) {
        char msg[1600];
        snprintf(msg, sizeof msg, "%s is not built yet, and the builder that makes it from your copy of the game is not beside this program (its builder folder). Unzip the release again, whole.", g->title);
        say(headless, msg);
        return NULL;
    }
    const char *why = builder_python_missing(root);
    if (why) { say(headless, why); return NULL; }
    char msg[1600];
    if (text) snprintf(msg, sizeof msg, "The translation's %s beside %s has changed since %s was made. Dark Sun Recompiled will make it again with it now: a few minutes, once. A window shows how far it has got.",
                       STRINGS_FILE, g->exe, g->title);
    else if (more) snprintf(msg, sizeof msg, "Last time %s reached routines its build had missed. Dark Sun Recompiled will make it again with them now: under a minute, once.", g->title);
    else snprintf(msg, sizeof msg, stale ? "%s was made from another release of the Obsidian Edition. Dark Sun Recompiled will make it again from the mod's files now: a few minutes, once. A window shows how far it has got."
                                    : "Dark Sun Recompiled makes %s from your own copy of the game the first time it starts it: a few minutes, once. A window shows how far it has got. Nothing is sent anywhere.", g->title);
    if (!ask(headless, msg)) return NULL;
    if (!is_unbuilt(g)) {                         /* (the old module is loaded: let it go before it is overwritten) */
        const GameDesc *k = NULL;
        for (size_t i = 0; i < sizeof KNOWN / sizeof *KNOWN; i++) if (!strcmp(KNOWN[i].tag, g->tag)) k = &KNOWN[i];
        module_unload(g);
        games_replace(g, k);
        g = k;
    }
    char out[1400];
    snprintf(out, sizeof out, "%sbuild/%s", g_base, g->tag);
    const char *game_dir = g_game_dir;
    int rc = run_builder(root, g->tag, game_dir ? game_dir : "", mod ? g_cd_dir : NULL, out, headless);
    if (rc != 0) {
        snprintf(msg, sizeof msg, "%s could not be built (the builder stopped with code %d). Its window, or %s/build.log, says why.", g->title, rc, out);
        say(headless, msg);
        return NULL;
    }
    char lwhy[1600];
    const GameDesc *b = module_load(out, lwhy, sizeof lwhy);
    if (!b) { snprintf(msg, sizeof msg, "%s was built, but %s.", g->title, lwhy); say(headless, msg); return NULL; }
    { const char *e = stamp_value(out, "entries");
      if (e && !strcmp(e, "missing")) {
          snprintf(msg, sizeof msg, "%s is built, but this release of Dark Sun Recompiled does not know this release of %s yet: "
                   "the game may stop at a routine the build missed. A newer Dark Sun Recompiled will know it.",
                   g->title, mod ? "the Obsidian Edition" : "the game");
          say(headless, msg);
      } }
    games_replace(g, b);
    return b;
}
