/*
 * main.c - start the recompiled game.
 *
 *   dsun [--game DIR] [--build DIR] [--headless] [--seconds N] [--shots DIR]
 *        [--input "SECONDS:ACTION ..."]
 *
 * --game is the folder with the game's data files; the game is recognised by
 * the size of its DSUN.EXE. --build is the folder with image.bin and
 * misses.txt (default build/<tag>, beside the current folder or the program).
 * Without --game, game/ds1 and game/ds2 are looked for in the same places and
 * a message box asks when both are there. The image is the guest's memory as
 * DOS would leave it at the program's first instruction, every overlay already
 * in place (tools/build_image.py).
 */
#include "runtime.h"
#include "xms.h"
#include "dsmodule.h"
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <setjmp.h>
#include <signal.h>
#ifndef _WIN32
#include <unistd.h>
#else
#include <io.h>
#include <process.h>
#include <windows.h>        /* (the builder's process, the folder picker) */
#endif
#include <ctype.h>
#define SDL_MAIN_HANDLED          /* our main stays main; SDL must not rename it */
#include <SDL.h>

CPU *g_cpu;
const GameDesc *g_game;
const char *g_game_dir = NULL;
const char *g_build_dir = NULL;

int host_run(int headless, double seconds, const char *shots, const char *input);

static CPU g_cpu_state;

static jmp_buf g_tsr_jmp;
static int g_tsr_running;

void host_tsr_done(void)                   /* INT 21h AH=31h: the helper stays, the game may start */
{
    if (g_tsr_running) longjmp(g_tsr_jmp, 1);
    extern void host_exit(int);
    host_exit(0);
}

int game_main(void *arg)
{
    (void)arg;
    CPU *cpu = g_cpu;
    if (g_game->tsr_cs) {
        /* the mod's helper first, as `lh dsclog.exe` would run it */
        g_tsr_running = 1;
        dos_set_psp(g_game->tsr_psp);
        if (setjmp(g_tsr_jmp) == 0) {
            cpu->ds = cpu->es = g_game->tsr_psp;
            cpu->ss = g_game->tsr_ss; cpu->sp = g_game->tsr_sp;
            cpu->cs = g_game->tsr_cs; cpu->ip = g_game->tsr_ip;
            cpu->flags = 0x0202;
            trace("[main] helper from %04X:%04X\n", cpu->cs, cpu->ip);
            if (!recomp_dispatch(cpu, g_game->tsr_cs, g_game->tsr_ip))
                fatal("no function at the helper's entry point");
            fprintf(stderr, "[main] the helper returned without staying resident\n");
        }
        g_tsr_running = 0;
        dispatch_reset_depth();
        /* DS_RULES=<hex>: the mod's rule switches (its Loader's game.RULE_*, all 32 bits), written
         * into the helper's header as the Loader does when it attaches (+170 the low word, +270 the
         * high): without a Loader the helper's rules are off, and the creation screen's weapon
         * window and psionic picks (2.17), among others, never show. The Loader's own run of this
         * program writes them itself. */
        if (getenv("DS_RULES")) {
            unsigned long r = strtoul(getenv("DS_RULES"), NULL, 16);
            unsigned hdr = 0;                     /* the header's signature, on a paragraph, where the install left it (the Loader scans the same way) */
            for (unsigned a = 0; a + 8 < 0x100000 && !hdr; a += 16)   /* "DSCLOGv" and the header's version letter ('a' to 2.17, 'e' from 2.18), as the Loader's dicelog.py matches it */
                if ((!memcmp(cpu->mem + a, "DSCLOGv", 7) || !memcmp(cpu->mem + a, "DSCLOGR", 7)) && isalnum(cpu->mem[a + 7])) hdr = a;   /* (DSCLOGR: Wake of the Ravager's DSCLOG2, its rule words at the same places) */
            if (hdr) {
                cpu->mem[hdr + 170] = r & 0xFF; cpu->mem[hdr + 171] = (r >> 8) & 0xFF;
                cpu->mem[hdr + 270] = (r >> 16) & 0xFF; cpu->mem[hdr + 271] = (r >> 24) & 0xFF;
                trace("[main] the helper's rules set to %08lX at %05X (DS_RULES)\n", r, hdr);
            } else fprintf(stderr, "[main] DS_RULES: the helper's header was not found\n");
        }
        dos_set_psp(g_game->psp);
    }
    cpu->ds = cpu->es = g_game->psp;
    cpu->ss = g_game->ss; cpu->sp = g_game->sp;
    cpu->cs = g_game->entry_cs; cpu->ip = g_game->entry_ip;
    cpu->flags = 0x0202;
    trace("[main] %s (%s) from %04X:%04X\n", g_game->exe, g_game->title, cpu->cs, cpu->ip);
    if (!recomp_dispatch(cpu, g_game->entry_cs, g_game->entry_ip))
        fatal("no function at the entry point");
    fprintf(stderr, "[main] the start-up returned (halted=%d)\n", cpu->halted);
    extern void host_exit(int);
    host_exit(0);
    return 0;
}

/* ---- which game ----------------------------------------------------------------
 * A game folder is recognised by the size of its DSUN.EXE. Without --game the
 * program looks for game/<tag> beside the current folder and beside itself,
 * then where it found the games before, then where GOG installs them, then
 * asks with a folder picker; and asks which game when it finds more than one. */
static long file_size(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 ? (long)st.st_size : -1;
}

/* ---- the games this program can start -----------------------------------------
 * Those linked in (a developer's build, tools/build_all.sh), those whose modules are built
 * (build/<tag>/game.dll beside the program: a release's, made on the player's machine by
 * tools/build_game.py), and, for the rest, a stand-in that knows the game's files, so that the
 * game is found as before and its module built when it is chosen (build_module, below). */
const GameDesc *g_games[32];
int g_ngames;

static const GameDesc KNOWN[] = {
    { .tag = "ds1", .title = "Dark Sun: Shattered Lands", .exe = "DSUN.EXE", .exe_size = 611408, .cd_sub = "", .build = "ds1", .variant = "", .tsr_exe = "" },
    { .tag = "ds2", .title = "Dark Sun: Wake of the Ravager", .exe = "DSUN.EXE", .exe_size = 634416, .cd_sub = "cd", .build = "ds2", .variant = "", .tsr_exe = "" },
    { .tag = "ct", .title = "Dark Sun: character transfer", .exe = "CHARTRAN.EXE", .exe_size = 24761, .cd_sub = "", .build = "ct", .variant = "", .tsr_exe = "" },
    { .tag = "ds1o", .title = "Dark Sun: Shattered Lands (Obsidian Edition)", .exe = "DSUNLOG.EXE", .exe_size = 611408, .cd_sub = "", .build = "ds1o", .variant = "obsidian", .tsr_exe = "DSCLOG.EXE" },
    { .tag = "ds2o", .title = "Dark Sun: Wake of the Ravager (Obsidian Edition)", .exe = "DSUNLOG2.EXE", .exe_size = 634416, .cd_sub = "cd", .build = "ds2o", .variant = "obsidian", .tsr_exe = "DSCLOG2.EXE" },
};
static int is_unbuilt(const GameDesc *g) { return g->dispatch == NULL; }   /* a stand-in from KNOWN */

static int is_game(const GameDesc *g) { return !strcmp(g->exe, "DSUN.EXE") && !g->variant[0]; }   /* a plain game: not the transfer utility, not the mod's build */

static long exe_size_in(const char *dir, const char *exe)   /* the size of dir/exe, in any case */
{
    char path[1200], lower[64], cap[64];
    snprintf(lower, sizeof lower, "%s", exe); snprintf(cap, sizeof cap, "%s", exe);
    for (char *c = lower; *c; c++) *c = (char)tolower((unsigned char)*c);
    for (char *c = cap + 1; *c; c++) *c = (char)tolower((unsigned char)*c);
    const char *names[] = { exe, lower, cap };
    for (size_t i = 0; i < 3; i++) {
        snprintf(path, sizeof path, "%s/%s", dir, names[i]);
        long n = file_size(path);
        if (n >= 0) return n;
    }
    return -1;
}

static const GameDesc *game_in(const char *dir)
{
    long n = exe_size_in(dir, "DSUN.EXE");
    if (n < 0) return NULL;
    for (int g = 0; g < g_ngames; g++)
        if (is_game(g_games[g]) && (long)g_games[g]->exe_size == n) return g_games[g];
    fprintf(stderr, "%s/DSUN.EXE is %ld bytes: not a DSUN.EXE this program was built from\n", dir, n);
    return NULL;
}

static const GameDesc *by_tag(const char *tag)
{
    for (int g = 0; g < g_ngames; g++) if (!strcmp(g_games[g]->tag, tag)) return g_games[g];
    return NULL;
}

static char g_base[1024];                      /* the folder the program is in */

static const char *find_dir(const char *rel)   /* rel, or rel beside the program, if it exists */
{
    static char buf[2200];
    struct stat st;
    if (stat(rel, &st) == 0) return rel;
    snprintf(buf, sizeof buf, "%s%s", g_base, rel);
    if (stat(buf, &st) == 0) return buf;
    return NULL;
}

/* ---- the modules --------------------------------------------------------------
 * build/<tag>, beside the current folder or the program, holds a game's image and, in a release,
 * its module and built-from.txt: the builder's format and the files it was made from (their
 * sizes and CRC-32s), so a module made from another release of the mod's helper is made again. */
#define DS_BUILD_FORMAT 1

static const char *module_dir(const char *tag)          /* the build folder with this game's module, or NULL */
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

static void games_init(void)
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
static const char *box_text(const char *text)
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

static void say(int headless, const char *text);
static int ask(int headless, const char *text)               /* OK (1) or Cancel (0); headless: OK */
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
    char cmd[6000], py[1400];
    struct stat st;
#ifdef _WIN32
    snprintf(py, sizeof py, "%spython\\python.exe", root);
    if (stat(py, &st) != 0) snprintf(py, sizeof py, "py");   /* (a developer's: the Python launcher) */
    int n = snprintf(cmd, sizeof cmd, "\"%s\" \"%stools\\build_game.py\" %s --game \"%s\" --out \"%s\"", py, root, tag, game_dir, out);
    if (!strcmp(py, "py")) n = snprintf(cmd, sizeof cmd, "py -3 \"%stools\\build_game.py\" %s --game \"%s\" --out \"%s\"", root, tag, game_dir, out);
    if (mod_dos) snprintf(cmd + n, sizeof cmd - n, " --mod-dos \"%s\"", mod_dos);
    if (getenv("DS_BUILD_ARGS")) strncat(cmd, getenv("DS_BUILD_ARGS"), sizeof cmd - strlen(cmd) - 1);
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
    snprintf(py, sizeof py, "%s", getenv("PYTHON") ? getenv("PYTHON") : "python3");
    (void)st; (void)headless;
    int n = snprintf(cmd, sizeof cmd, "'%s' '%stools/build_game.py' %s --game '%s' --out '%s'", py, root, tag, game_dir, out);
    if (mod_dos) n += snprintf(cmd + n, sizeof cmd - n, " --mod-dos '%s'", mod_dos);
    if (getenv("DS_BUILD_ARGS")) snprintf(cmd + n, sizeof cmd - n, " %s", getenv("DS_BUILD_ARGS"));
    fprintf(stderr, "[main] building: %s\n", cmd);
    fflush(stderr);
    int rc = system(cmd);
    return rc == -1 ? -1 : (rc >> 8) & 0xFF;
#endif
}

static const char *builder_python_missing(const char *root)
{
#ifdef _WIN32
    char py[1400]; struct stat st;
    snprintf(py, sizeof py, "%spython\\python.exe", root);
    if (stat(py, &st) == 0) return NULL;
    if (system("py -3 -c \"\" >nul 2>nul") == 0) return NULL;
    return "The builder's Python is missing from this program's builder folder: unzip the release again, whole.";
#else
    char c[200]; snprintf(c, sizeof c, "'%s' -c '' >/dev/null 2>&1", getenv("PYTHON") ? getenv("PYTHON") : "python3");
    return system(c) == 0 ? NULL : "The builder needs Python 3 (python3), which was not found.";
#endif
}

/* The chosen game's translated code: its module, built first if it is missing or was made from
 * other files (the mod's helper or patched game of another release). Returns the game, ready, or
 * NULL (said why). FORCE: build it again whatever. */
static const GameDesc *build_module(const GameDesc *g, int headless, int force)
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
    int stale = 0, more = 0;
    if (!is_unbuilt(g) && mod && dir)
        stale = !stamp_matches_file(dir, "helper", helper) || !stamp_matches_file(dir, "patched", patched);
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
    if (more) snprintf(msg, sizeof msg, "Last time %s reached routines its build had missed. Dark Sun Recompiled will make it again with them now: under a minute, once.", g->title);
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

/* ---- finding the games without being told -------------------------------------
 * In this order: game/<tag> beside the program or the current folder; the
 * folders remembered in dsun.ini beside the program (one line per game,
 * `ds1=<folder>`); GOG's usual install folders; and, with a display, a folder
 * picker. A folder found by the last two is remembered in dsun.ini. */
static const char *GOG_NAMES[] = { "Dark Sun Shattered Lands", "Dark Sun Wake of the Ravager" };
#ifdef _WIN32
static const char *GOG_ROOTS[] = { "GOG Games", "Program Files (x86)\\GOG Galaxy\\Games", "Program Files\\GOG Galaxy\\Games",
                                   "GOG Galaxy\\Games", "Games" };
#else
static const char *GOG_ROOTS[] = { "GOG Games", ".wine/drive_c/GOG Games", "Games", ".local/share/games" };
#endif

static void ini_path(char *out, size_t n) { snprintf(out, n, "%sdsun.ini", g_base); }

static const char *remembered(const char *tag)         /* dsun.ini's folder for a game, if any */
{
    static char line[1200];
    char path[1100]; ini_path(path, sizeof path);
    FILE *f = fopen(path, "r");
    if (!f) return NULL;
    const char *hit = NULL;
    while (fgets(line, sizeof line, f)) {
        size_t l = strlen(line);
        while (l && (line[l - 1] == '\n' || line[l - 1] == '\r' || line[l - 1] == ' ')) line[--l] = 0;
        size_t t = strlen(tag);
        if (!strncmp(line, tag, t) && line[t] == '=' && line[t + 1]) { hit = line + t + 1; break; }
    }
    fclose(f);
    return hit;
}

static void remember(const char *tag, const char *dir);
void host_remember_window(int w, int h) { char v[32]; snprintf(v, sizeof v, "%dx%d", w, h); remember("window", v); }
void host_remember_fullscreen(int on) { remember("fullscreen", on ? "1" : "0"); }

const char *g_mt32_roms;                                /* dsun.ini: mt32roms=<folder with the MT-32's ROMs> (or DS_MT32_ROMS) */

static void display_settings(void)                       /* dsun.ini: window=WxH, fullscreen=0|1, scale=nearest|linear */
{
    { const char *r = getenv("DS_MT32_ROMS"); if (!r) r = remembered("mt32roms"); if (r && *r) g_mt32_roms = strdup(r); }
    extern int g_window_w, g_window_h, g_fullscreen, g_scale_linear;
    const char *v = remembered("window");
    if (v && sscanf(v, "%dx%d", &g_window_w, &g_window_h) != 2) g_window_w = g_window_h = 0;
    if (g_window_w < 320 || g_window_h < 200 || g_window_w > 16384 || g_window_h > 16384) g_window_w = g_window_h = 0;
    v = remembered("fullscreen"); g_fullscreen = v && v[0] == '1';
    v = remembered("scale"); g_scale_linear = v && !strcmp(v, "linear");
}

static void remember(const char *tag, const char *dir)   /* dsun.ini: this game's folder (the others' lines kept) */
{
    char path[1100]; ini_path(path, sizeof path);
    char keep[8][1200]; int nk = 0;
    FILE *f = fopen(path, "r");
    if (f) {
        char line[1200];
        while (fgets(line, sizeof line, f) && nk < 8)
            if (strncmp(line, tag, strlen(tag)) || line[strlen(tag)] != '=') snprintf(keep[nk++], sizeof keep[0], "%s", line);
        fclose(f);
    }
    f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "# Dark Sun Recompiled: where each game is, and the display (window=WxH, fullscreen=0|1, scale=nearest|linear); edit or delete freely\n");
    for (int i = 0; i < nk; i++) if (keep[i][0] != '#') fputs(keep[i], f);
    fprintf(f, "%s=%s\n", tag, dir);
    fclose(f);
    if (strcmp(tag, "window") && strcmp(tag, "fullscreen")) fprintf(stderr, "[main] %s remembered in %s\n", dir, path);
}

static const char *gog_folder(const GameDesc *g)       /* the game in one of GOG's usual places */
{
    static char buf[1300];
    const char *name = !strcmp(g->tag, "ds2") ? GOG_NAMES[1] : GOG_NAMES[0];
    for (size_t r = 0; r < sizeof GOG_ROOTS / sizeof *GOG_ROOTS; r++) {
#ifdef _WIN32
        for (char drive = 'C'; drive <= 'H'; drive++) {
            snprintf(buf, sizeof buf, "%c:\\%s\\%s", drive, GOG_ROOTS[r], name);
            if (game_in(buf) == g) return buf;
        }
#else
        const char *home = getenv("HOME");
        if (!home) continue;
        snprintf(buf, sizeof buf, "%s/%s/%s", home, GOG_ROOTS[r], name);
        if (game_in(buf) == g) return buf;
#endif
    }
    return NULL;
}

#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
static const char *pick_folder(void)
{
    static char path[MAX_PATH];
    CoInitialize(NULL);
    BROWSEINFOA bi = {0};
    bi.lpszTitle = "Where is Dark Sun installed? Pick the GOG folder with DSUN.EXE in it.";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    LPITEMIDLIST idl = SHBrowseForFolderA(&bi);
    if (!idl || !SHGetPathFromIDListA(idl, path)) return NULL;
    return path;
}
#else
static const char *pick_folder(void)                   /* zenity or kdialog, when one is installed */
{
    static char path[1200];
    const char *cmds[] = {
        "zenity --file-selection --directory --title='Where is Dark Sun installed? Pick the GOG folder with DSUN.EXE in it.' 2>/dev/null",
        "kdialog --getexistingdirectory \"$HOME\" --title 'Where is Dark Sun installed?' 2>/dev/null" };
    for (size_t i = 0; i < sizeof cmds / sizeof *cmds; i++) {
        FILE *p = popen(cmds[i], "r");
        if (!p) continue;
        char *got = fgets(path, sizeof path, p);
        int rc = pclose(p);
        if (got && rc == 0) {
            size_t l = strlen(path);
            while (l && (path[l - 1] == '\n' || path[l - 1] == '/')) path[--l] = 0;
            return path;
        }
        if (rc != 127 * 256) return NULL;                /* the dialog ran and was cancelled */
    }
    return NULL;
}
#endif

static void say(int headless, const char *text)
{
    fputs(text, stderr); fputc('\n', stderr);
    if (!headless) { SDL_Init(SDL_INIT_VIDEO); SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Dark Sun Recompiled", box_text(text), NULL); }
}

static const char *locate(const GameDesc *g)           /* the game's folder, by the search order above */
{
    char rel[64];
    snprintf(rel, sizeof rel, "game/%s", g->tag);
    const char *d = find_dir(rel);
    if (d && game_in(d) == g) return strdup(d);
    d = remembered(g->tag);
    if (d && game_in(d) == g) return strdup(d);
    d = gog_folder(g);
    if (d) { remember(g->tag, d); return strdup(d); }
    return NULL;
}

/* ---- the Obsidian Edition mod -------------------------------------------------
 * The mod's build of Shattered Lands (tag ds1o: its patched game and its
 * helper, translated together) runs the plain game folder with the mod's
 * prepared folder as D:, where the patched game reads its data files. The
 * mod's Loader writes that folder (<mod>/dos: DSUNLOG.EXE and the data
 * files) the first time it starts the game. The folder is found as --mod
 * names it, as dsun.ini remembers it (mod=), or in the usual places: the
 * mod beside the program, or the program inside the mod's folder. */
/* The patched game the Loader writes into the mod's dos folder: Shattered Lands' DSUNLOG.EXE,
 * Wake of the Ravager's DSUNLOG2.EXE (with DSCLOG2.EXE, its helper, and its data files' copies:
 * the mod's dsloader/ravager.py). */
static const char *patched_exe(int sequel) { return sequel ? "DSUNLOG2.EXE" : "DSUNLOG.EXE"; }

static const char *mod_dos_dir_for(const char *mod, int sequel)   /* the prepared folder in or at mod, or NULL */
{
    static char buf[1300];
    if (!mod) return NULL;
    snprintf(buf, sizeof buf, "%s/dos", mod);
    if (exe_size_in(buf, patched_exe(sequel)) > 0) return buf;
    snprintf(buf, sizeof buf, "%s", mod);
    if (exe_size_in(buf, patched_exe(sequel)) > 0) return buf;
    return NULL;
}
static const char *mod_dos_dir(const char *mod) { return mod_dos_dir_for(mod, 0); }

static const char *find_mod_for(int sequel)
{
    static const char *rels[] = { "mod", "obsidian-edition", "darksun-obsidian-edition/obsidian-edition",
                                  "..", "../obsidian-edition", "../darksun-obsidian-edition/obsidian-edition" };
    const char *d = mod_dos_dir_for(remembered("mod"), sequel);
    if (d) return d;
    for (size_t i = 0; i < sizeof rels / sizeof *rels; i++) {
        const char *r = find_dir(rels[i]);
        d = r ? mod_dos_dir_for(r, sequel) : NULL;
        if (d) { remember("mod", r); return d; }
    }
    return NULL;
}
static const char *find_mod(void) { return find_mod_for(0); }

/* SEQUEL: Wake of the Ravager with the mod (ds2o), its CD on F: and the mod's folder on D:, as
 * the Loader starts it in DOSBox. Its roster's and saves' character sheets must be the Loader's
 * (48h bytes, its ravager.widen_files, done at each of its starts): the Loader starts this
 * program after doing so; a player starting the program alone starts the mod once first. */
static const GameDesc *mod_setup_game(const char *mod, int sequel, int headless)
{
    const char *tag = sequel ? "ds2o" : "ds1o";
    const GameDesc *o = by_tag(tag), *g1 = by_tag(sequel ? "ds2" : "ds1");
    if (!o) {
        say(headless, sequel ? "This program was built without Wake of the Ravager's Obsidian Edition (build/ds2o)."
                             : "This program was built without the Obsidian Edition's game (build/ds1o).");
        return NULL;
    }
    const char *dos = mod ? mod_dos_dir_for(mod, sequel) : find_mod_for(sequel);
    if (!dos) {
        char msg[1600];
        snprintf(msg, sizeof msg, "The Obsidian Edition's prepared files were not found%s%s. Start the mod once with its own \"Start Obsidian Edition.bat\" (its Loader writes %s and the data files into its dos folder), then start this program with --mod <the mod's obsidian-edition folder>, or put this program's folder inside it.",
                 mod ? " in " : "", mod ? mod : "", patched_exe(sequel));
        say(headless, msg);
        return NULL;
    }
    if (!g_game_dir && g1) g_game_dir = locate(g1);
    if (!g_game_dir || game_in(g_game_dir) != g1) {
        say(headless, sequel ? "Wake of the Ravager's Obsidian Edition needs Wake of the Ravager: give its folder with --game, or install it where this program finds it."
                             : "The Obsidian Edition needs Shattered Lands: give its folder with --game, or install it where this program finds it.");
        return NULL;
    }
    extern const char *g_cd_dir;
    g_cd_dir = dos;
    fprintf(stderr, "[main] Obsidian Edition: the mod's files from %s\n", dos);
    return o;
}
static const GameDesc *mod_setup(const char *mod, int headless)
{
    /* (--game naming Wake of the Ravager's folder: its mod) */
    const GameDesc *g = g_game_dir ? game_in(g_game_dir) : NULL;
    return mod_setup_game(mod, g && !strcmp(g->tag, "ds2"), headless);
}

/* The character transfer utility (CHARTRAN.EXE, in Wake of the Ravager's
 * folder, built in as "ct"): it wants both games, as C:\DSUN and C:\RAVAGER,
 * and writes the party it makes into Wake of the Ravager's CHARSAVE.GFF. */
static const GameDesc *transfer_setup(const char *ds1, const char *ds2, int headless)
{
    const GameDesc *ct = by_tag("ct");
    if (!ct) { say(headless, "This program was built without the character transfer utility (build/ct)."); return NULL; }
    const GameDesc *g1 = by_tag("ds1"), *g2 = by_tag("ds2");
    if (!ds1 && g1) ds1 = locate(g1);
    if (!ds2 && g2) ds2 = locate(g2);
    if (!ds1 || !ds2) {
        say(headless, "The character transfer needs both games: Shattered Lands (--ds1 <folder>) and Wake of the Ravager (--ds2 <folder>), or both installed where this program finds them.");
        return NULL;
    }
    if (exe_size_in(ds2, ct->exe) != (long)ct->exe_size) {
        char msg[1500];
        snprintf(msg, sizeof msg, "%s has no %s of %u bytes (GOG's): the transfer utility this program was built from.", ds2, ct->exe, ct->exe_size);
        say(headless, msg);
        return NULL;
    }
    g_game_dir = ds2;
    dos_mount("DSUN", ds1);
    dos_mount("RAVAGER", ds2);
    fprintf(stderr, "[main] character transfer: C:\\DSUN is %s, C:\\RAVAGER is %s\n", ds1, ds2);
    return ct;
}

/* ---- the mod through its Loader -------------------------------------------------
 * The Obsidian Edition is more than its patched game: its Loader (dsloader, Python) switches the
 * helper's rules on (kits, the creation screen's picks, class portraits), keeps the shadows, the
 * dust, the outfits on the map and the middle button's scrolling going, and reads the dice. It
 * starts this program itself (--game <game> --cd <mod>/dos) and stays with it. So the picker's
 * Obsidian Edition hands the start to the Loader (its "play": no window of its own), naming this
 * program (--recompiled), and goes; started alone the mod would have only its files (2026-11-29:
 * a player's game had outfits on the creation screen but no kits, shadows, dust or scrolling).
 * 0 when the mod's folder has no Loader (or it can't be started): the mod then runs without it. */
static const char *find_mod_root(void)      /* the mod's folder with its Loader (dsloader), or NULL */
{
    static const char *rels[] = { "mod", "obsidian-edition", "darksun-obsidian-edition/obsidian-edition",
                                  "..", "../obsidian-edition", "../darksun-obsidian-edition/obsidian-edition",
                                  "../..", "../../obsidian-edition" };
    static char buf[1300];
    const char *r = remembered("mod");
    for (size_t i = 0; ; i++) {
        if (r) {
            snprintf(buf, sizeof buf, "%s/dsloader/__main__.py", r);
            FILE *f = fopen(buf, "r");
            if (f) { fclose(f); snprintf(buf, sizeof buf, "%s", r); remember("mod", buf); return buf; }
        }
        if (i == sizeof rels / sizeof *rels) return NULL;
        r = find_dir(rels[i]);
    }
}

static int loader_start(const char *root_rel, int sequel, const char *game_rel)
{
    if (!root_rel || !game_rel) return 0;
    char root[1300], game[1300];                  /* (whole paths: the Loader runs from the mod's folder) */
#ifdef _WIN32
    if (!_fullpath(root, root_rel, sizeof root) || !_fullpath(game, game_rel, sizeof game)) return 0;
#else
    char *r = realpath(root_rel, NULL), *g = realpath(game_rel, NULL);
    if (r) snprintf(root, sizeof root, "%s", r);
    if (g) snprintf(game, sizeof game, "%s", g);
    free(r); free(g);
    if (!r || !g) return 0;
#endif
#ifdef _WIN32
    char self[MAX_PATH], tmp[MAX_PATH], bat[MAX_PATH + 40];
    if (!GetModuleFileNameA(NULL, self, sizeof self) || !GetTempPathA(sizeof tmp, tmp)) return 0;
    snprintf(bat, sizeof bat, "%sdsun-start-mod.bat", tmp);
    FILE *b = fopen(bat, "w");
    if (!b) return 0;
    fprintf(b, "@echo off\r\nrem Dark Sun Recompiled: the Obsidian Edition through its Loader\r\n"
               "pushd \"%s\"\r\ncall \"%s\\dsloader\\find-python.bat\"\r\nif errorlevel 1 exit /b 1\r\n"
               "start \"\" %%PYW%% -m dsloader play %s \"%s\" --recompiled \"%s\"\r\n",
            root, root, sequel ? "--ravager" : "--game-dir", game, self);
    fclose(b);
    char cmd[MAX_PATH * 2];
    snprintf(cmd, sizeof cmd, "cmd.exe /c \"\"%s\"\"", bat);
    STARTUPINFOA si = { sizeof si }; PROCESS_INFORMATION pi;
    si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_SHOWMINNOACTIVE;   /* (its console only asks if Python is missing) */
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NEW_CONSOLE, NULL, root, &si, &pi)) return 0;
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
#else
    char self[1200];
    ssize_t n = readlink("/proc/self/exe", self, sizeof self - 1);
    if (n <= 0) return 0;
    self[n] = 0;
    pid_t pid = fork();
    if (pid < 0) return 0;
    if (pid == 0) {
        setsid();
        if (chdir(root) != 0) _exit(127);
        const char *py = getenv("PYTHON") ? getenv("PYTHON") : "python3";
        execlp(py, py, "-m", "dsloader", "play", sequel ? "--ravager" : "--game-dir", game, "--recompiled", self, (char *)NULL);
        _exit(127);
    }
#endif
    fprintf(stderr, "[main] the Obsidian Edition handed to its Loader in %s\n", root);
    return 1;
}

/* The start-up picker's choices, always all four (each game, with the Obsidian Edition or as GOG
 * ships it) and the party transfer when both games are there: one that can't start yet says why,
 * and clicking it asks for the game's folder or says where the mod must be. The mod goes through
 * its Loader (loader_start). The last choice is lit at the next start (dsun.ini's pick=). */
static const GameDesc *pick_and_start(const GameDesc **found, const char **dirs, int n)
{
    static const char SL[] = "Dark Sun: Shattered Lands", WR[] = "Dark Sun: Wake of the Ravager";
    for (;;) {
        const char *dir[2] = { NULL, NULL };            /* each game's folder: Shattered Lands, Wake of the Ravager */
        for (int i = 0; i < n; i++) dir[!strcmp(found[i]->tag, "ds2")] = dirs[i];
        const char *root = find_mod_root();
        PickEntry e[5]; int k = 0;
        for (int sequel = 0; sequel < 2; sequel++)       /* 0, 1: the mod's; 2, 3: the plain games */
            e[k++] = (PickEntry){ sequel ? WR : SL,
                !dir[sequel] ? (sequel ? "Not found yet: click to show where Wake of the Ravager is"
                                       : "Not found yet: click to show where Shattered Lands is")
                : !by_tag(sequel ? "ds2o" : "ds1o") ? "This program was built without it"
                : !root ? "The mod's folder not found: click to see where it goes"
                : "The whole mod: kits, outfits, shadows, dust", 1 };
        for (int sequel = 0; sequel < 2; sequel++)
            e[k++] = (PickEntry){ sequel ? WR : SL,
                dir[sequel] ? "The game as GOG ships it, without the mod"
                            : (sequel ? "Not found yet: click to show where Wake of the Ravager is"
                                      : "Not found yet: click to show where Shattered Lands is"), 0 };
        int with_ct = dir[0] && dir[1] && by_tag("ct");
        if (with_ct) e[k++] = (PickEntry){ "Transfer a party", "From Shattered Lands to Wake of the Ravager", 0 };
        const char *last = remembered("pick");
        int lit = last ? atoi(last) : 0;
        if (lit < 0 || lit >= k) lit = 0;
        int id = picker_choose(e, k, lit);
        if (id < 0) return NULL;                         /* (closed, or Escape: nothing started) */
        char num[16]; snprintf(num, sizeof num, "%d", id); remember("pick", num);
        if (id == 4) return transfer_setup(NULL, NULL, 0);
        int sequel = id & 1, mod = id < 2;
        if (!dir[sequel]) {                              /* the game's folder, asked for */
            const char *d = pick_folder();
            if (!d) continue;
            const GameDesc *g = game_in(d);
            if (!g || !strcmp(g->tag, "ct")) {
                char msg[1500];
                snprintf(msg, sizeof msg, "%s has no DSUN.EXE this program knows. Pick the GOG folder of %s, the one with DSUN.EXE in it.", d, sequel ? WR : SL);
                say(0, msg);
                continue;
            }
            remember(g->tag, d);
            if (n < 8) { found[n] = g; dirs[n++] = strdup(d); }
            continue;                                    /* (the picker again, with the game found) */
        }
        if (!mod) { g_game_dir = dir[sequel]; return by_tag(sequel ? "ds2" : "ds1"); }
        if (!by_tag(sequel ? "ds2o" : "ds1o")) {
            say(0, "This copy of Dark Sun Recompiled was built without that game's Obsidian Edition: a newer one is needed.");
            continue;
        }
        if (!root) {
            say(0, "The Obsidian Edition's folder was not found. Put this program's folder (the one with dsun.exe) inside the mod's obsidian-edition folder, or beside it, and start it again. The mod is started through its Loader, which needs Python (its Start Obsidian Edition.bat offers to install it).");
            continue;
        }
        if (!getenv("DS_NO_LOADER") && loader_start(root, sequel, dir[sequel])) exit(0);
        g_game_dir = NULL;                               /* (no Loader to be had: the mod's files alone) */
        return mod_setup_game(NULL, sequel, 0);
    }
}

static const GameDesc *choose_game(int headless)
{
    const GameDesc *found[8]; const char *dirs[8]; int n = 0;
    for (int g = 0; g < g_ngames && n < 8; g++) {
        if (!is_game(g_games[g])) continue;
        const char *d = locate(g_games[g]);
        if (d) { found[n] = g_games[g]; dirs[n++] = d; }
    }
    const char *want = getenv("DS_GAME");
    if (!headless && !want) return pick_and_start(found, dirs, n);
    if (n == 0) {
        char msg[2000];
        int k = snprintf(msg, sizeof msg, "No game found. Install Dark Sun from GOG, or start this program with --game <folder> (the folder with DSUN.EXE), or put the game in game/ds1 (Shattered Lands) or game/ds2 (Wake of the Ravager) beside it. This program has:\n");
        for (int g = 0; g < g_ngames && k < (int)sizeof msg - 100; g++)
            k += snprintf(msg + k, sizeof msg - k, "  %s (%s, %u bytes)\n", g_games[g]->title, g_games[g]->exe, g_games[g]->exe_size);
        say(headless, msg);
        return NULL;
    }
    int pick = 0;
    if (want) for (int i = 0; i < n; i++) if (!strcmp(found[i]->tag, want)) pick = i;
    if (want && !strcmp(want, "ct")) return transfer_setup(NULL, NULL, headless);
    if (want && !strcmp(want, "ds1o")) return mod_setup_game(NULL, 0, headless);
    if (want && !strcmp(want, "ds2o")) return mod_setup_game(NULL, 1, headless);
    g_game_dir = dirs[pick];
    return found[pick];
}

/* A crash of the program itself (a bad host pointer, a stack blown by the
 * guest): say where the guest was, keep the addresses found so far for the
 * next build (they are otherwise written when the game ends), and go. */
static void crashed(int sig)
{
    signal(sig, SIG_DFL);
    fprintf(stderr, "[host] the program crashed (signal %d)\n", sig);
    if (g_cpu) fprintf(stderr, "[host] guest at cs:ip=%04X:%04X ds=%04X ss:sp=%04X:%04X\n", g_cpu->cs, g_cpu->ip, g_cpu->ds, g_cpu->ss, g_cpu->sp);
    extern void dispatch_backtrace(void); dispatch_backtrace();
    extern void recomp_trace_last(int); recomp_trace_last(60);
    extern void dispatch_dump_misses(const char *);
    if (g_build_dir) { char p[1024]; snprintf(p, sizeof p, "%s/misses.txt", g_build_dir); dispatch_dump_misses(p); }
    fflush(stderr);
    _exit(128 + sig);
}

int main(int argc, char **argv)
{
    signal(SIGSEGV, crashed);
    signal(SIGILL, crashed);
    signal(SIGFPE, crashed);
#ifndef _WIN32
    signal(SIGBUS, crashed);
#endif
#ifdef _WIN32
    freopen("dsun.log", "w", stderr);        /* no terminal: the log goes to a file */
    setvbuf(stderr, NULL, _IOLBF, 0);
#endif
    int headless = 0;
    double seconds = 0;
    const char *shots = NULL, *input = NULL, *wav = NULL;
    int transfer = 0; const char *ds1 = NULL, *ds2 = NULL, *mod = NULL;
    int build_only = 0, rebuild = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--game") && i + 1 < argc) g_game_dir = argv[++i];
        else if (!strcmp(argv[i], "--transfer")) transfer = 1;
        else if (!strcmp(argv[i], "--mod") && i + 1 < argc) mod = argv[++i];
        else if (!strcmp(argv[i], "--ds1") && i + 1 < argc) { ds1 = argv[++i]; transfer = 1; }
        else if (!strcmp(argv[i], "--ds2") && i + 1 < argc) { ds2 = argv[++i]; transfer = 1; }
        else if (!strcmp(argv[i], "--build") && i + 1 < argc) g_build_dir = argv[++i];
        else if (!strcmp(argv[i], "--headless")) headless = 1;
        else if (!strcmp(argv[i], "--build-only")) build_only = 1;   /* make the chosen game's module if it needs making, then stop */
        else if (!strcmp(argv[i], "--rebuild")) rebuild = 1;         /* make it again whatever */
        else if (!strcmp(argv[i], "--seconds") && i + 1 < argc) seconds = atof(argv[++i]);
        else if (!strcmp(argv[i], "--shots") && i + 1 < argc) shots = argv[++i];
        else if (!strcmp(argv[i], "--input") && i + 1 < argc) input = argv[++i];
        else if (!strcmp(argv[i], "--wav") && i + 1 < argc) wav = argv[++i];
        else if (!strcmp(argv[i], "--cd") && i + 1 < argc) { extern const char *g_cd_dir; g_cd_dir = argv[++i]; }
        else { fprintf(stderr, "unknown argument %s\n", argv[i]); return 2; }
    }
    if (!getenv("DISPLAY") && !getenv("WAYLAND_DISPLAY")) {
#ifndef _WIN32
        headless = 1;
#endif
    }
    { char *b = SDL_GetBasePath(); if (b) { snprintf(g_base, sizeof g_base, "%s", b); SDL_free(b); } }
    games_init();
    if (transfer) g_game = transfer_setup(ds1, ds2, headless);
    else if (mod) g_game = mod_setup(mod, headless);
    else if (g_game_dir) g_game = game_in(g_game_dir);
    else g_game = choose_game(headless);
    if (!g_game) return 1;
    { extern const char *g_cd_dir;          /* the mod's Loader starts the game as --game <game> --cd <mod>/dos */
      if (g_cd_dir && !strcmp(g_game->tag, "ds1") && by_tag("ds1o") && mod_dos_dir(g_cd_dir)) {
          g_game = by_tag("ds1o");
          fprintf(stderr, "[main] Obsidian Edition: the mod's files from %s\n", g_cd_dir);
      } else if (g_cd_dir && !strcmp(g_game->tag, "ds2") && mod_dos_dir_for(g_cd_dir, 1)) {
          if (!by_tag("ds2o")) {
              say(headless, "This program was built without Wake of the Ravager's Obsidian Edition (build/ds2o): a newer Dark Sun Recompiled is needed to play the sequel with the mod.");
              return 1;
          }
          g_game = by_tag("ds2o");
          fprintf(stderr, "[main] Wake of the Ravager's Obsidian Edition: the mod's files from %s\n", g_cd_dir);
      } }
    { int linked = 0;
      for (int i = 0; i < g_nbuiltin_games; i++) if (g_builtin_games[i] == g_game) linked = 1;
      if (!linked) {                          /* a release's game: its module, made first if need be */
          g_game = build_module(g_game, headless, rebuild);
          if (!g_game) return 1;
          /* its image.bin is the module's own: one from another --build folder (another release of
           * the helper) would not match the code it runs */
          const char *mine = module_dir(g_game->tag);
          if (g_build_dir && strcmp(g_build_dir, mine))
              fprintf(stderr, "[main] %s: the build beside its module (%s), not %s\n", g_game->tag, mine, g_build_dir);
          g_build_dir = strdup(mine);
      } else if (rebuild) fprintf(stderr, "[main] %s is linked into this program: --rebuild does nothing (tools/build_all.sh)\n", g_game->tag);
      if (build_only) { fprintf(stderr, "[main] %s is built\n", g_game->title); return 0; } }
    char build_rel[64], cd_rel[1200];
    if (!g_build_dir) {
        snprintf(build_rel, sizeof build_rel, "build/%s", g_game->build);
        g_build_dir = find_dir(build_rel);
        if (!g_build_dir) { fprintf(stderr, "cannot find %s (the folder with image.bin from tools/build_image.py)\n", build_rel); return 1; }
    }
    { extern const char *g_cd_dir, *g_disc_dir; extern int g_disc_drive;
      int beside = g_cd_dir && !strcmp(g_game->tag, "ds2o");   /* (the mod's folder on D:, the CD on F:) */
      if ((!g_cd_dir || beside) && g_game->cd_sub[0]) {
          snprintf(cd_rel, sizeof cd_rel, "%s/%s", g_game_dir, g_game->cd_sub);
          struct stat st;
          if (stat(cd_rel, &st) != 0) {
              /* the CD's files are not unpacked yet: do it from GOG's image (once; a minute or so) */
              extern int iso_extract(const char *, const char *);
              char gog[1200]; snprintf(gog, sizeof gog, "%s/game.gog", g_game_dir);
              if (stat(gog, &st) == 0) {
                  fprintf(stderr, "[main] unpacking the CD's files from %s into %s (once)\n", gog, cd_rel);
                  int n = iso_extract(gog, cd_rel);
                  if (n > 0) fprintf(stderr, "[main] %d files unpacked\n", n);
              } else fprintf(stderr, "[main] no %s and no game.gog: the CD's files are missing\n", cd_rel);
          }
          if (stat(cd_rel, &st) == 0) {
              if (beside) { g_disc_dir = cd_rel; g_disc_drive = 5; fprintf(stderr, "[main] the CD's files on F: from %s\n", cd_rel); }
              else g_cd_dir = cd_rel;
          }
      } }
    fprintf(stderr, "[main] %s: game %s, build %s\n", g_game->title, g_game_dir, g_build_dir);
    g_cpu = &g_cpu_state;
    cpu_init(g_cpu);
    if (cpu_alloc_mem(g_cpu)) return 1;
    char path[1024];
    snprintf(path, sizeof path, "%s/image.bin", g_build_dir);
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "cannot open %s (run tools/build_image.py)\n", path); return 1; }
    size_t n = fread(g_cpu->mem, 1, MEM_SIZE, f);
    extern const char *g_cd_dir;
    if (g_game->tsr_cs && g_cd_dir) {
        /* The mod's helper in its dos folder must be the one this build was lifted from: its
         * code is in the image, and a newer helper's routines sit elsewhere (every run of it
         * would end in "no function at B....", or worse). Its file has a 32-byte header. */
        char hp[1100]; snprintf(hp, sizeof hp, "%s/%s", g_cd_dir, g_game->tsr_exe[0] ? g_game->tsr_exe : "DSCLOG.EXE");
        FILE *hf = fopen(hp, "rb");
        if (hf) {
            static unsigned char head[2048 + 32];
            size_t got = fread(head, 1, sizeof head, hf); fclose(hf);
            int diff = 0;
            for (size_t i = 32; i < got; i++) if (head[i] != g_cpu->mem[(unsigned)g_game->tsr_code * 16 + i - 32]) diff++;
            if (diff > 64) {
                fprintf(stderr, "[main] the mod's helper %s is not the one this build was lifted from (%d of %zu bytes differ): rebuild with tools/build_mod.sh\n", hp, diff, got - 32);
                say(headless, "The Obsidian Edition's helper (in its dos folder) is a different release from the one this program was built with. The mod may misbehave; a program built from this release of the mod is needed (tools/build_mod.sh).");
            }
        }
    }
    fclose(f);
    if (n != MEM_SIZE) { fprintf(stderr, "%s is short\n", path); return 1; }
    bios_init(g_cpu);
    dos_init(g_cpu);
    vga_init();
    { extern void cd_init(void); cd_init(); }
    { extern int audio_init(void); extern int audio_wav_open(const char *);
      if (!getenv("DS_NO_AUDIO")) audio_init();
      if (wav && !audio_wav_open(wav)) fprintf(stderr, "cannot write %s\n", wav); }
    display_settings();
    return host_run(headless, seconds, shots, input);
}

int cpu_alloc_mem(CPU *cpu)
{
    cpu->mem = calloc(1, MEM_SIZE + (size_t)XMS_KB * 1024);   /* the guest's memory, and past it the XMS pool (bios.c) */
    return cpu->mem ? 0 : -1;
}
