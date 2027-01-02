/*
 * build.c - the games' modules: which are built (build/<tag> beside the program, its built-from.txt),
 * and the builder (tools/build_game.py) run for one that is missing or made from other files.
 * (Split out of main.c, which keeps finding the games and starting them.)
 */
#include "runtime.h"
#include "dsmodule.h"
#include "build.h"
#include "loader_files.h"
#include "new_release.h"
#include "game_files.h"
#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>        /* (the builder's process) */
#include "win_quote.h"      /* (its command line) */
#include <shellapi.h>       /* (a log opened: tell_player's Show the log) */
#else
#include <errno.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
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
 * build/<tag>, beside the program or in the data folder, holds a game's image and, in a release,
 * its module and built-from.txt: the builder's format and the files it was made from (their
 * sizes and CRC-32s), so a module made from another release of the mod's helper is made again.
 * The format goes up when the image's layout changes, so a module made by an older builder is made
 * again rather than run: 2 since the game loads at 00A0h (it was 0810h; 2026-12-01). */
#define DS_BUILD_FORMAT 2
/* What the translated code does for this program, beside what the game's own code did: it goes up
 * when a module made before would run wrong here though its layout is the same (build_game.py's CODE;
 * RELEASE.md, "Before tagging"). 1: the plain games' code says when it draws the pointer
 * (PORT_POINTER_TAG), which the wide view's pointer needs since 2026-12-20; one made by 0.2.7 left a
 * second pointer on the menus. (And the shop price site's number read as a number, 2026-12.)
 * 2: the plain games' armour class (build_image.py's AC_LIMIT; -4057 in a sequel built before).
 * 3: the games say when they take an event off their queue, so a window doesn't open with an item grabbed (event_taken).
 * 4: the games say when they draw a blow's burst (PORT_DAMAGE_BURST, 2026-12-30); one made before left holes in it by night.
 * 5: the switch that turns the dying Tarrasque is read (find_funcs.py's masked_arms); one made by 0.3.8 ended Wake's last battle.
 * 6: the games say who asks for a sound (PORT_SOUND_FROM, 2027-01-02); one made before plays all of them in the middle. */
#define DS_BUILD_CODE 6

/* A developer's program is in build/cmake of its checkout: that checkout's folder; NULL for a release's. */
const char *checkout_root(void)
{
    static char root[1100];
    char builder[1200];
    struct stat st;
    snprintf(root, sizeof root, "%s../../", g_base);
    snprintf(builder, sizeof builder, "%stools/build_game.py", root);
    return stat(builder, &st) == 0 ? root : NULL;
}

/* Prefer the release folder, including when only its kept slot survived; a developer's program has the
 * checkout's builds too. Under --data (or RECOMPLAUNCHER_DATA) the modules live only there, so the
 * program folder stays untouched. Never the current folder: a module is a program, run at once, and that
 * folder may be anybody's (a download, a shared one). */
static const char *module_root(const char *tag)
{
    const char *roots[] = { g_data, strcmp(g_data, g_base) ? NULL : checkout_root() };
    for (int i = 0; i < 2 && roots[i]; i++) {
        char path[1400];
        struct stat st;
        snprintf(path, sizeof path, "%sbuild/%s/%s", roots[i], tag, module_file());
        if (!stat(path, &st)) return roots[i];
        snprintf(path, sizeof path, "%sbuild/previous/%s/%s", roots[i], tag, module_file());
        if (!stat(path, &st)) return roots[i];
    }
    return g_data;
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

/* A plain game's own program is not the one its module was made from: another file of the same size
 * (a patched or translated DSUN.EXE, or GOG's put back over one), which the game's folder is still
 * recognised by. The module holds the program's code and text, so the old one played on whatever
 * was in the folder. (The mod's games are made from the Loader's patched copy: "patched".) */
static int program_changed(const char *dir, const char *tag, const char *game_dir)
{
    const char *exe = !strcmp(tag, "ds1") || !strcmp(tag, "ds2") ? "DSUN.EXE" : !strcmp(tag, "ct") ? "CHARTRAN.EXE" : NULL;
    char path[1400], want[64];
    if (!exe || !game_dir || !file_in(game_dir, exe, path, sizeof path)) return 0;
    long size; unsigned long crc = crc32_file(path, &size);
    snprintf(want, sizeof want, "%ld %08lx", size, crc);
    const char *v = stamp_value(dir, "source");
    return v && size >= 0 && strcmp(v, want) != 0;
}

/* A translation's text for the game's program (tools/game_strings.py), beside its DSUN.EXE: the
 * build took it in, so one made with another (or none) is made again. built-from.txt has
 * strings=none, or the file's size and CRC-32; a build from before the key had none. */
#define STRINGS_FILE "DSUN_STRINGS.TXT"
static int strings_changed(const char *dir, const char *game_dir)   /* GAME_DIR: the game's folder (NULL: no text) */
{
    char path[1400], want[64] = "none";
    if (game_dir && file_in(game_dir, STRINGS_FILE, path, sizeof path)) { long size; unsigned long crc = crc32_file(path, &size); if (size >= 0) snprintf(want, sizeof want, "%ld %08lx", size, crc); }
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

static int complete_build(const char *dir)
{
    struct stat st;
    char path[1600];
    snprintf(path, sizeof path, "%s/image.bin", dir);
    if (stat(path, &st) || st.st_size != MEM_SIZE) return 0;
    snprintf(path, sizeof path, "%s/%s", dir, module_file());
    return stat(path, &st) == 0 && st.st_size > 0;
}

/* This marker only chooses which slot to evict on a third selection. The
 * fingerprints and the module ABI, not the marker, decide what can run. */
static void remember_slot(const char *marker, int previous)
{
    struct stat st;
    int exists = stat(marker, &st) == 0;
    if (exists == previous) return;
    if (previous) {
        FILE *f = fopen(marker, "wb");
        if (f) fclose(f);
    } else remove(marker);
}

static int current_module(const char *dir)
{
    const char *v = stamp_value(dir, "format");
    if (!v || atoi(v) != DS_BUILD_FORMAT) return 0;
    v = stamp_value(dir, "code");
    return v && atoi(v) == DS_BUILD_CODE;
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
        char dir[1400];
        snprintf(dir, sizeof dir, "%sbuild/%s", module_root(KNOWN[k].tag), KNOWN[k].tag);
        char why[1600];
        if (current_module(dir)) {
            g = module_load(dir, why, sizeof why);
            if (!g) fprintf(stderr, "[main] %s: %s (it will be built again)\n", KNOWN[k].tag, why);
            else if (strcmp(g->tag, KNOWN[k].tag)) { module_unload(g); g = NULL; }
        } else if (complete_build(dir)) fprintf(stderr, "[main] %s: the module in %s is from an older builder (it will be built again)\n", KNOWN[k].tag, dir);
        g_games[g_ngames++] = g ? g : &KNOWN[k];
    }
}

static const char *helper_name(const GameDesc *g)
{
    return g->tsr_exe[0] ? g->tsr_exe : !strcmp(g->tag, "ds2o") ? "DSCLOG2.EXE" : "DSCLOG.EXE";
}

static const char *patched_name(const GameDesc *g) { return !strcmp(g->tag, "ds2o") ? "DSUNLOG2.EXE" : "DSUNLOG.EXE"; }

/* Is the build in DIR one that today's files make: complete, from this builder, made from HELPER and
 * PATCHED (the mod's helper and patched game; NULL: not asked), from GAME_DIR's own program (a plain
 * game's) and from its translation, or none? build_module asks it of the second slot, game_built of both. */
static int slot_matches(const char *dir, const char *tag, const char *helper, const char *patched, const char *game_dir)
{
    return complete_build(dir) && current_module(dir)
        && (!helper || stamp_matches_file(dir, "helper", helper))
        && (!patched || stamp_matches_file(dir, "patched", patched))
        && !program_changed(dir, tag, game_dir)
        && !strings_changed(dir, game_dir);
}

int game_built(const GameDesc *g, const char *mod_dos, const char *game_dir)
{
    if (!g) return 0;
    for (int i = 0; i < g_nbuiltin_games; i++) if (g_builtin_games[i] == g) return 1;
    const char *base = module_root(g->tag);
    char helper[1400] = "", patched[1400] = "";
    struct stat st;
    if (g->variant[0] && mod_dos) {
        snprintf(helper, sizeof helper, "%s/%s", mod_dos, helper_name(g));
        snprintf(patched, sizeof patched, "%s/%s", mod_dos, patched_name(g));
    }
    const char *h = helper[0] && stat(helper, &st) == 0 ? helper : NULL;     /* (a file not there yet: not asked) */
    const char *p = patched[0] && stat(patched, &st) == 0 ? patched : NULL;
    for (int slot = 0; slot < 2; slot++) {           /* build/<tag>, then the kept one (build/previous/<tag>) */
        char dir[1400];
        /* (a stand-in: games_init could not load the module there, damaged or cut short, whatever its stamp
         * says, and a start builds it again: #347. Only the mod's games keep a second one.) */
        if (slot ? !g->variant[0] : is_unbuilt(g)) continue;
        snprintf(dir, sizeof dir, slot ? "%sbuild/previous/%s" : "%sbuild/%s", base, g->tag);
        if (slot_matches(dir, g->tag, h, p, strcmp(g->tag, "ct") ? game_dir : NULL) && !found_more(dir)) return 1;
    }
    return 0;
}

/* The picker's Rebuild: a mark beside the game's build folder that its next start reads (and takes
 * away) as --rebuild. A mark, not an argument, so it reaches the start the mod's Loader makes. */
static void rebuild_mark(const GameDesc *g, char *path, size_t size)
{
    snprintf(path, size, "%sbuild/%s.rebuild", module_root(g->tag), g->tag);
}

void game_rebuild_next(const GameDesc *g)
{
    char path[1400];
    rebuild_mark(g, path, sizeof path);
    FILE *f = fopen(path, "w");
    if (f) { fputs("asked for in the picker\n", f); fclose(f); }
    fprintf(stderr, "[main] %s: built again at its next start (%s%s)\n", g->title, path, f ? "" : ": could not be written");
}

static void games_replace(const GameDesc *old, const GameDesc *g)
{
    for (int i = 0; i < g_ngames; i++) if (g_games[i] == old) g_games[i] = g;
}

/* The builder: tools/build_game.py, in the release's builder folder (builder/tools, with its own
 * Python, GCC and TinyCC) or, in a developer's checkout, two folders up from build/cmake/dsun. */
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

const char *g_build_both_offer;
int g_build_both_chosen, g_build_yes, g_build_not_now;

/* TEXT for SDL's own box (no window of ours could be made): "* " points as "- " lines. */
static void plain_points(char *out, size_t size, const char *text)
{
    size_t n = strlen(out);
    for (const char *p = text; *p && n + 3 < size; p++) {
        if ((p == text || p[-1] == '\n') && p[0] == '*' && p[1] == ' ') { out[n++] = '-'; continue; }
        out[n++] = *p;
    }
    out[n] = '\0';
}

static void open_file(const char *path)          /* the log, in the player's own viewer */
{
#ifdef _WIN32
    ShellExecuteA(NULL, "open", path, NULL, NULL, SW_SHOWNORMAL);
#else
    char url[1600];
    snprintf(url, sizeof url, "file://%s", path);
    if (SDL_OpenURL(url) != 0) fprintf(stderr, "[main] %s not opened: %s\n", path, SDL_GetError());
#endif
}

/* A message to the player (Daaki, 2026-12-08: every one in the picker's look, short and plain,
 * in place of Windows' box): TITLE says what happened, BODY (picker_ask's: a paragraph a line,
 * "* " a point) what it means and what to do. G, when given, puts the game's name and its Obsidian
 * Edition mark at the top. LOG, a file that says more, gets a Show the log button. The whole message
 * goes to stderr (the log) too, with any detail the box leaves out said there by the caller. */
void tell_player(int headless, const GameDesc *g, const char *title, const char *body, const char *log)
{
    fprintf(stderr, "[say] %s%s%s\n", title ? title : "", title ? ": " : "", body);
    if (log) fprintf(stderr, "[say] more in %s\n", log);
    if (headless) return;
    char name[256] = "";
    if (g) {
        snprintf(name, sizeof name, "%s", g->title);
        char *mark = strstr(name, " (Obsidian Edition)");
        if (mark) *mark = '\0';                      /* (the mark says it) */
    }
    struct stat st;
    if (log && stat(log, &st) != 0) log = NULL;     /* (no button for a log that isn't there) */
    int c = picker_tell(g ? name : NULL, g && g->variant[0], title, body, log ? "Show the log" : NULL);
    if (c == 1) open_file(log);
    if (c >= 0) return;
    char plain[2400] = "";                           /* no window of ours: SDL's box */
    if (title) snprintf(plain, sizeof plain, "%s\n\n", title);
    plain_points(plain, sizeof plain, body);
    if (log) { strncat(plain, "\n\nMore in ", sizeof plain - strlen(plain) - 1); strncat(plain, log, sizeof plain - strlen(plain) - 1); }
    SDL_Init(SDL_INIT_VIDEO);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Dark Sun Recompiled", box_text(plain), NULL);
}

/* Build G now? OK (1), Cancel (0), or Build both (2, offered with g_build_both_offer); headless or
 * --build-yes: OK. The question is asked in the picker's look
 * (picker_ask: the game's name and its Obsidian Edition mark above TEXT), or in SDL's box when no
 * window can be made. TEXT is picker_ask's: paragraphs one a line, "* " a point. */
int ask(int headless, const GameDesc *g, const char *text, const char *no)
{
    fprintf(stderr, "%s: %s\n", g->title, text);
    if (headless || g_build_yes) return 1;
    char name[256];
    snprintf(name, sizeof name, "%s", g->title);
    char *mark = strstr(name, " (Obsidian Edition)");
    if (mark) *mark = '\0';                          /* (the mark says it) */
    char body[2300];
    if (g_build_both_offer) snprintf(body, sizeof body, "%s\n* Build both makes %s too.", text, g_build_both_offer);
    else snprintf(body, sizeof body, "%s", text);
    text = body;
    int yes = picker_ask(name, g->variant[0] != 0, NULL, text, "Build it", no, g_build_both_offer ? "Build both" : NULL);
    if (yes >= 0) return yes;
    char plain[2400];                                  /* SDL's box: the points as plain lines */
    snprintf(plain, sizeof plain, "%s\n\n", g->title);
    plain_points(plain, sizeof plain, text);
    SDL_Init(SDL_INIT_VIDEO);
    const SDL_MessageBoxButtonData buttons[] = {
        { SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Build it" },
        { SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, no },
        { 0, 2, "Build both" } };
    SDL_MessageBoxData box = { SDL_MESSAGEBOX_INFORMATION, NULL, "Dark Sun Recompiled", box_text(plain), g_build_both_offer ? 3 : 2, buttons, NULL };
    int id = 0;
    return SDL_ShowMessageBox(&box, &id) == 0 && (id == 1 || id == 2) ? id : 0;
}

/* Drain complete lines without blocking the SDL thread. Python flushes one untruncated
 * line per tick in --progress-pipe mode. Keep the diagnostic for tell_player. */
typedef struct {
    BuildMeter *meter;
    const GameDesc *areas;       /* its HD-2D areas are made: the window opens with the first line of progress */
    int prepare;                 /* --prepare: progress lines as `progress <0-1> <text>`, the rest on stderr */
    char line[2048], error[768];
    size_t used;
} BuildOutput;

/* A builder progress line (`NN% | step ...`) as RecompLauncher's `progress 0.NN <text>`. */
static int prepare_progress(const char *line)
{
    size_t k = strspn(line, "0123456789");
    if (!k || k > 3 || line[k] != '%' || strncmp(line + k, "% | step ", 9)) return 0;
    int pct = atoi(line);
    if (pct < 0 || pct > 100) return 0;
    const char *in = line + k + 4;             /* (past "NN% | ") */
    char text[2048];
    size_t n = 0;
    while (*in && n + 3 < sizeof text) {
        if (!strncmp(in, " | ", 3)) { text[n++] = ','; text[n++] = ' '; in += 3; }
        else text[n++] = *in++;
    }
    text[n] = 0;
    printf("progress %d.%02d %s\n", pct / 100, pct % 100, text);
    fflush(stdout);
    return 1;
}

static void consume(BuildOutput *b, const char *data, size_t size)
{
    for (size_t i = 0; i < size; i++) {
        if (data[i] == '\r') continue;
        if (data[i] != '\n') {
            if (b->used < sizeof b->line - 1) b->line[b->used++] = data[i];
            continue;
        }
        b->line[b->used] = 0;
        if (b->prepare) {
            if (!prepare_progress(b->line) && *b->line) fprintf(stderr, "%s\n", b->line);
        } else {
            if (b->areas && !b->meter && strstr(b->line, "% | step ")) { b->meter = meter_open_areas(b->areas->title, b->areas->variant[0] != 0); b->areas = NULL; }
            if (b->meter) meter_update(b->meter, b->line);
        }
        if (!strncmp(b->line, "The build stopped: ", 19))
            SDL_strlcpy(b->error, b->line + 19, sizeof b->error);
        else if (!strncmp(b->line, "The unpacking stopped: ", 23))
            SDL_strlcpy(b->error, b->line + 23, sizeof b->error);
        else if (!strncmp(b->line, "The HD-2D areas stopped: ", 25))
            SDL_strlcpy(b->error, b->line + 25, sizeof b->error);
        else if (*b->error && *b->line && strncmp(b->line, "(The whole log", 14)) {
            SDL_strlcat(b->error, " ", sizeof b->error);
            SDL_strlcat(b->error, b->line, sizeof b->error);
        }
        b->used = 0;
    }
}

#ifdef _WIN32
static int pipe_builder(BuildOutput *b, char *cmd)
{
    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
    HANDLE rd, wr;
    if (!CreatePipe(&rd, &wr, &sa, 0)) return -1;
    if (!SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0)) {
        CloseHandle(rd); CloseHandle(wr); return -1;
    }
    STARTUPINFOA si = { sizeof si };
    PROCESS_INFORMATION pi;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = si.hStdError = wr;
    si.hStdInput = CreateFileA("NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               &sa, OPEN_EXISTING, 0, NULL);
    char piped[6100];
    snprintf(piped, sizeof piped, "%s --progress-pipe --no-pause", cmd);
    BOOL ok = CreateProcessA(NULL, piped, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
    if (si.hStdInput != INVALID_HANDLE_VALUE) CloseHandle(si.hStdInput);
    CloseHandle(wr);
    if (!ok) { CloseHandle(rd); return -1; }
    CloseHandle(pi.hThread);
    int exited = 0;
    for (;;) {
        char buf[4096];
        DWORD avail = 0, n;
        if (b->meter) meter_update(b->meter, NULL);
        if (PeekNamedPipe(rd, NULL, 0, NULL, &avail, NULL) && avail &&
            ReadFile(rd, buf, sizeof buf, &n, NULL) && n) {
            consume(b, buf, n);
        } else if (exited) break;
        else exited = WaitForSingleObject(pi.hProcess, 40) == WAIT_OBJECT_0;
    }
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(rd); CloseHandle(pi.hProcess);
    return code ? 1 : 0;
}
#else
#include <poll.h>
static int pipe_builder(BuildOutput *b, char *const args[])
{
    int fd[2];
    if (pipe(fd)) return -1;
    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions)) {
        close(fd[0]); close(fd[1]); return -1;
    }
    pid_t pid;
    int failed = posix_spawn_file_actions_addclose(&actions, fd[0]) ||
        posix_spawn_file_actions_adddup2(&actions, fd[1], STDOUT_FILENO) ||
        posix_spawn_file_actions_adddup2(&actions, fd[1], STDERR_FILENO) ||
        posix_spawn_file_actions_addclose(&actions, fd[1]) ||
        posix_spawnp(&pid, args[0], &actions, NULL, args, environ);
    posix_spawn_file_actions_destroy(&actions);
    close(fd[1]);
    if (failed) { close(fd[0]); return -1; }
    struct pollfd p = { fd[0], POLLIN, 0 };
    int status = 0, exited = 0;
    for (;;) {
        if (b->meter) meter_update(b->meter, NULL);
        int ready = poll(&p, 1, exited ? 0 : 40);
        if (ready < 0 && errno == EINTR) continue;
        if (ready > 0 && (p.revents & POLLIN)) {
            char buf[4096];
            ssize_t n = read(fd[0], buf, sizeof buf);
            if (n > 0) {
                if (!b->prepare) { fwrite(buf, 1, n, stdout); fflush(stdout); }
                consume(b, buf, n);
                continue;
            }
        }
        if (exited) break;
        pid_t done = waitpid(pid, &status, WNOHANG);
        if (done < 0 && errno != EINTR) { close(fd[0]); return 1; }
        exited = done == pid;
        if (!exited && ready) SDL_Delay(20);
    }
    close(fd[0]);
    return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}
#endif

#ifndef _WIN32
/* The builder's Python: $PYTHON if set, else the release's own (builder/python/bin/python3), else
 * python3 on the PATH. BUNDLED is 1 for the release's own, which runs with -E -s (no PYTHON*
 * environment and no user site folder can change it). */
static const char *builder_python(const char *root, int *bundled)
{
    static char path[1400];
    struct stat st;
    const char *env = getenv("PYTHON");
    *bundled = 0;
    if (env && env[0]) return env;
    snprintf(path, sizeof path, "%spython/bin/python3", root);
    if (stat(path, &st) == 0 && S_ISREG(st.st_mode)) { *bundled = 1; return path; }
    return "python3";
}
#endif

/* Run the builder for one game and wait for it: a window of its own shows its progress. */
static int run_builder(const char *root, const char *tag, const char *game_dir, const char *mod_dos, const char *out, int headless, BuildOutput *b)
{
#ifdef _WIN32
    char cmd[6000], py[1400];
    struct stat st;
    snprintf(py, sizeof py, "%spython\\python.exe", root);
    if (stat(py, &st) != 0) snprintf(py, sizeof py, "py");   /* (a developer's: the Python launcher) */
    /* (the folders through win_quote: one that ends in a backslash would take the rest of the line) */
    char game_q[1500], out_q[1500], mod_q[1500];
    win_quote(game_q, sizeof game_q, game_dir);
    win_quote(out_q, sizeof out_q, out);
    /* (-E -s: no PYTHON* variable and no user site folder changes the release's own Python) */
    int n = snprintf(cmd, sizeof cmd, "\"%s\" -E -s \"%stools\\build_game.py\" %s --game %s --out %s", py, root, tag, game_q, out_q);
    if (!strcmp(py, "py")) n = snprintf(cmd, sizeof cmd, "py -3 \"%stools\\build_game.py\" %s --game %s --out %s", root, tag, game_q, out_q);
    if (mod_dos) { win_quote(mod_q, sizeof mod_q, mod_dos); snprintf(cmd + n, sizeof cmd - n, " --mod-dos %s", mod_q); }
    if (getenv("DS_BUILD_ARGS")) {   /* (after a space, as on Linux below) */
        strncat(cmd, " ", sizeof cmd - strlen(cmd) - 1);
        strncat(cmd, getenv("DS_BUILD_ARGS"), sizeof cmd - strlen(cmd) - 1);
    }
    fprintf(stderr, "[main] building: %s\n", cmd);
    fflush(stderr);
    if (b->meter || b->prepare) {
        int rc = pipe_builder(b, cmd);
        if (rc >= 0) return rc;
        meter_close(b->meter);
        b->meter = NULL;
    }
    STARTUPINFOA si = { sizeof si };
    PROCESS_INFORMATION pi;
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, headless ? CREATE_NO_WINDOW : CREATE_NEW_CONSOLE, NULL, NULL, &si, &pi)) {
        fprintf(stderr, "[main] the builder would not start (error %lu)\n", (unsigned long)GetLastError());
        return -1;
    }
    AllowSetForegroundWindow(pi.dwProcessId);      /* (its window comes to the front: front_window in build_game.py) */
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    return (int)code;
#else
    (void)headless;
    char script[1600];
    snprintf(script, sizeof script, "%stools/build_game.py", root);
    int bundled;
    const char *py = builder_python(root, &bundled);
    char *args[16] = {0};
    int next = 0;
    args[next++] = (char *)py;
    if (bundled) { args[next++] = "-E"; args[next++] = "-s"; }
    args[next++] = script;
    args[next++] = (char *)tag;
    args[next++] = "--game";
    args[next++] = (char *)game_dir;
    args[next++] = "--out";
    args[next++] = (char *)out;
    args[next] = NULL;
    if (mod_dos) { args[next++] = "--mod-dos"; args[next++] = (char *)mod_dos; args[next] = NULL; }
    fprintf(stderr, "[main] building:");
    for (int i = 0; i < next; i++) fprintf(stderr, " %s", args[i]);
    fputc('\n', stderr);
    fflush(stderr);
    if (b->meter || b->prepare) {
        int pipe_at = next;
        args[next++] = "--progress-pipe";
        if (b->prepare) args[next++] = "--no-pause";
        args[next] = NULL;
        int rc = pipe_builder(b, args);
        if (rc >= 0) return rc;
        next = pipe_at;
        args[next] = NULL;
        meter_close(b->meter);
        b->meter = NULL;
    }
    return run_and_wait(py, args);
#endif
}

const char *bundled_loader_python(void)
{
    const char *root = builder_root();
    static char path[1400];
    char tk[1400]; struct stat st;
    if (!root) return NULL;
#ifdef _WIN32
    snprintf(path, sizeof path, "%spython\\pythonw.exe", root);
    snprintf(tk, sizeof tk, "%spython\\Lib\\tkinter\\__init__.py", root);
#else
    snprintf(path, sizeof path, "%spython/bin/python3", root);
    snprintf(tk, sizeof tk, "%spython/lib/python3.12/tkinter/__init__.py", root);
#endif
    if (stat(path, &st) != 0 || stat(tk, &st) != 0) return NULL;
    static char whole[1400];                         /* (the Loader runs from the mod's folder) */
#ifdef _WIN32
    if (!_fullpath(whole, path, sizeof whole)) return NULL;
#else
    char *r = realpath(path, NULL);
    if (!r) return NULL;
    snprintf(whole, sizeof whole, "%s", r);
    free(r);
#endif
    return whole;
}

const char *release_version(void)
{
    static char mine[24];
    char path[1500];
    const char *root = builder_root();
    if (mine[0]) return mine;
    if (!root) return NULL;
    snprintf(path, sizeof path, "%sversion.txt", root);
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    int got = (int)fread(mine, 1, sizeof mine, f);
    int length = ferror(f) ? 0 : release_version_length(mine, got);
    fclose(f);
    mine[length] = 0;
    return length ? mine : NULL;
}

void ask_new_release(void)
{
    char script[1500];
    const char *root = builder_root(), *py = bundled_loader_python(), *mine = release_version();
    if (!root || !py || !mine) return;
    snprintf(script, sizeof script, "%stools/release_check.py", root);
    new_release_ask(py, script, mine);
}

int run_loader_tool(const char *tool, const char *const *args)
{
    const char *root = builder_root(), *py = bundled_loader_python();
    if (!root) return -1;
    char script[1500];
#ifdef _WIN32
    snprintf(script, sizeof script, "%stools\\%s", root, tool);
    static char cmd[32000]; char q[3200];       /* (Windows takes no longer one) */
    int n = 0;
    if (py) { win_quote(q, sizeof q, py); n = snprintf(cmd, sizeof cmd, "%s -E -s", q); }
    else n = snprintf(cmd, sizeof cmd, "pyw -3");    /* (a developer's: the Python launcher) */
    win_quote(q, sizeof q, script);
    n += snprintf(cmd + n, sizeof cmd - n, " %s", q);
    for (int i = 0; args[i]; i++) {
        win_quote(q, sizeof q, args[i]);
        n += snprintf(cmd + n, sizeof cmd - n, " %s", q);
        if (n >= (int)sizeof cmd) return -1;
    }
    fprintf(stderr, "[main] running: %s\n", cmd);
    STARTUPINFOA si = { sizeof si };
    PROCESS_INFORMATION pi;
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        fprintf(stderr, "[main] it would not start (error %lu)\n", (unsigned long)GetLastError());
        return -1;
    }
    AllowSetForegroundWindow(pi.dwProcessId);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    return (int)code;
#else
    snprintf(script, sizeof script, "%stools/%s", root, tool);
    const char *env = getenv("PYTHON");
    int all = 0, k = 0;
    while (args[all]) all++;
    char *argv[all + 6];
    if (env && env[0]) argv[k++] = (char *)env;
    else if (py) { argv[k++] = (char *)py; argv[k++] = "-E"; argv[k++] = "-s"; }
    else argv[k++] = "python3";
    argv[k++] = script;
    for (int i = 0; i < all; i++) argv[k++] = (char *)args[i];
    argv[k] = NULL;
    fprintf(stderr, "[main] running:");
    for (int i = 0; i < k; i++) fprintf(stderr, " %s", argv[i]);
    fputc('\n', stderr);
    return run_and_wait(argv[0], argv);
#endif
}

/* ---- a game's files out of GOG's installer (tools/unpack_installer.py) ---- */
#define UNPACK_TOOL "unpack_installer.py"

const char *installer_game(const char *installer, const char **why)
{
    const char *args[] = { "--which", installer, NULL };
    int code = run_loader_tool(UNPACK_TOOL, args);
    *why = code == 10 || code == 11 ? NULL
         : code == 20 ? "This program can't open that file as an installer.\n"
                        "* Pick the setup file that you downloaded from GOG. Its name starts with setup_dark_sun.\n"
                        "* If it is that one, download it again. The download may have stopped partway."
         : code == 21 ? "This program finds neither Shattered Lands nor Wake of the Ravager in that installer.\n"
                        "* Pick the setup file that you downloaded from GOG. Its name starts with setup_dark_sun."
         : "The tool that opens installers won't start.\n* Unzip the release again, whole.";
    return code == 10 ? "ds1" : code == 11 ? "ds2" : NULL;
}

/* One of the builder's tools with ARGS, its lines taken by B as they come: its exit code, or -1 if it didn't start. */
static int piped_tool(BuildOutput *b, const char *tool, const char *const *args)
{
    const char *root = builder_root();
    if (!root) return -1;
#ifdef _WIN32
    char cmd[6000], py[1400], q[PATH_ROOM + 8];
    struct stat st;
    snprintf(py, sizeof py, "%spython\\python.exe", root);
    int n = stat(py, &st) == 0 ? snprintf(cmd, sizeof cmd, "\"%s\" -E -s \"%stools\\%s\"", py, root, tool)
                               : snprintf(cmd, sizeof cmd, "py -3 \"%stools\\%s\"", root, tool);
    for (int i = 0; args[i] && n < (int)sizeof cmd; i++) { win_quote(q, sizeof q, args[i]); n += snprintf(cmd + n, sizeof cmd - n, " %s", q); }
    if (n >= (int)sizeof cmd) return -1;
    fprintf(stderr, "[main] running: %s\n", cmd);
#else
    char script[1600];
    snprintf(script, sizeof script, "%stools/%s", root, tool);
    int bundled, k = 0;
    char *cmd[24];
    cmd[k++] = (char *)builder_python(root, &bundled);
    if (bundled) { cmd[k++] = "-E"; cmd[k++] = "-s"; }
    cmd[k++] = script;
    for (int i = 0; args[i] && k < 23; i++) cmd[k++] = (char *)args[i];
    cmd[k] = NULL;
    fprintf(stderr, "[main] running:");
    for (int i = 0; i < k; i++) fprintf(stderr, " %s", cmd[i]);
    fputc('\n', stderr);
#endif
    fflush(stderr);
    return pipe_builder(b, cmd);
}

int unpack_installer(const GameDesc *g, const char *installer, const char *folder, char *why, size_t nwhy)
{
    const char *args[] = { installer, "--into", folder, NULL };
    BuildOutput b = {0};
    snprintf(why, nwhy, "The unpacking stopped before the game's files were out.");
    if (!builder_root()) return 0;
    b.meter = meter_open_unpacking(g->title);
    int rc = piped_tool(&b, UNPACK_TOOL, args);
    meter_close(b.meter);
    if (*b.error) snprintf(why, nwhy, "%s", b.error);
    fprintf(stderr, "[main] %s\n", rc == 0 ? "unpacked" : why);
    return rc == 0;
}

/* ---- the HD-2D view's areas (tools/hd2d/make_areas.py) ---- */
void hd2d_areas(const GameDesc *g, const char *game_dir, const char *mod_dos, int headless)
{
    extern const char *g_hd2d_dir;
    extern int hd2d_offered(void);
    const char *wide = getenv("DS_WIDE");
    if (!hd2d_offered() || getenv("DS_HD2D_DIR") || (wide && *wide == '0') || strncmp(g->tag, "ds", 2)) return;
    static char out[1400];
    snprintf(out, sizeof out, "%shd2d", g_data);
    g_hd2d_dir = out;
    const char *args[] = { "--game", game_dir, "--out", out, mod_dos ? "--mod-dos" : NULL, mod_dos, NULL };
    BuildOutput b = {0};
    b.areas = headless ? NULL : g;               /* (the window opens when there is something to cut, which is seldom) */
    int rc = piped_tool(&b, "hd2d/make_areas.py", args);
    meter_close(b.meter);
    fprintf(stderr, "[main] the HD-2D view's areas: %s\n", rc == 0 ? "ready" : rc == 2 ? "ready, but for those named above" : *b.error ? b.error : "the tool stopped");
    if (rc == 0 || rc == 2) return;
    char body[1100];
    snprintf(body, sizeof body, "The HD-2D view couldn't be made ready, so the game starts in the normal view.\n* The error: %s", *b.error ? b.error : "the tool that makes it stopped. Unzip the release again, whole.");
    tell_player(headless, g, "No HD-2D view this time", body, NULL);
}

static const char *builder_python_missing(const char *root)
{
#ifdef _WIN32
    char py[1400]; struct stat st;
    snprintf(py, sizeof py, "%spython\\python.exe", root);
    if (stat(py, &st) == 0) return NULL;
    char found[MAX_PATH];                                  /* (a developer's: the Python launcher, looked up, not run through cmd.exe) */
    if (SearchPathA(NULL, "py.exe", NULL, sizeof found, found, NULL)) return NULL;
    return "The builder's Python is missing from the builder folder.\n* Unzip the release again, whole.";
#else
    int bundled;
    const char *py = builder_python(root, &bundled);
    char *args[] = {(char *)py, "-c", "", NULL};
    char *bargs[] = {(char *)py, "-E", "-s", "-c", "", NULL};
    if (run_and_wait(py, bundled ? bargs : args) == 0) return NULL;
    if (bundled) return "The builder's Python will not run.\n* Unzip the release again, whole.";
    return "The builder needs Python 3.\n* Unzip the release again, whole, or see \"If a message asks for Python\" in PLAYING.md.";
#endif
}

/* The chosen game's translated code: its module, built first if it is missing or was made from
 * other files (the mod's helper or patched game of another release). Returns the game, ready, or
 * NULL (said why). FORCE: build it again whatever. SINK: where --prepare takes the builder's
 * output, or NULL for the window. */
static const GameDesc *build_module_impl(const GameDesc *g, int headless, int force, const char **selected_dir, BuildOutput *sink)
{
    for (int i = 0; i < g_nbuiltin_games; i++) if (g_builtin_games[i] == g) return g;   /* linked in: never rebuilt */
    extern const char *g_cd_dir;
    int mod = g->variant[0] != 0;
    { char mark[1400];
      rebuild_mark(g, mark, sizeof mark);
      if (remove(mark) == 0) { fprintf(stderr, "[main] %s: Rebuild was asked for in the picker\n", g->title); force = 1; } }
    char helper[1400] = "", patched[1400] = "";
    if (mod && g_cd_dir) {
        snprintf(helper, sizeof helper, "%s/%s", g_cd_dir, helper_name(g));
        snprintf(patched, sizeof patched, "%s/%s", g_cd_dir, patched_name(g));
    }
    static char out[1400];  /* also returned to main, which reads this module's image */
    snprintf(out, sizeof out, "%sbuild/%s", g_data, g->tag);
    const char *base = module_root(g->tag);
    char dir[1400];
    snprintf(dir, sizeof dir, "%sbuild/%s", base, g->tag);
    char marker[1600];
    snprintf(marker, sizeof marker, "%sbuild/%s/using-previous", base, g->tag);
    int usable = !is_unbuilt(g) && complete_build(dir);
    int helper_same = usable && mod && stamp_matches_file(dir, "helper", helper);
    int stale = usable && mod && (!helper_same || !stamp_matches_file(dir, "patched", patched));
    int text = usable && strcmp(g->tag, "ct") && strings_changed(dir, g_game_dir);
    int program = usable && program_changed(dir, g->tag, g_game_dir);
    int more = usable && found_more(dir);
    if (usable && !stale && !program && !text && !more && !force) {
        if (mod) remember_slot(marker, 0);
        snprintf(out, sizeof out, "%s", dir);
        *selected_dir = out;
        return g;
    }

    /* Keep each module together with its image and the lists that play writes.
     * Old installations already have the first slot. A cache hit needs no builder. */
    char kept[1400];
    snprintf(kept, sizeof kept, "%sbuild/previous/%s", base, g->tag);
    const char *compare = dir;
    const GameDesc *kept_game = NULL;   /* the second slot's module, current but missing routines: "Not now" plays it */
    char kept_marker[1600];
    snprintf(kept_marker, sizeof kept_marker, "%s", marker);
    int build_previous = 0;
    if (mod && (!usable || stale || text)) {
        int current = slot_matches(kept, g->tag, helper, patched, g_game_dir);
        if (current) {
            char why[1600];
            const GameDesc *saved = module_load(kept, why, sizeof why);
            if (saved && !strcmp(saved->tag, g->tag)) {
                stale = text = 0;
                more = found_more(kept);
                build_previous = 1;
                if (!more && !force) {
                    games_replace(g, saved);
                    if (!is_unbuilt(g)) module_unload(g);
                    snprintf(out, sizeof out, "%s", kept);
                    remember_slot(marker, 1);
                    *selected_dir = out;
                    return saved;
                }
                kept_game = saved;
                saved = NULL;
            }
            if (saved) module_unload(saved);
        }
        struct stat st;
        int last_was_kept = !stat(marker, &st) && complete_build(kept) && stamp_value(kept, "format");
        if (!build_previous && last_was_kept) {
            compare = kept;
            helper_same = stamp_matches_file(kept, "helper", helper);
            stale = !helper_same || !stamp_matches_file(kept, "patched", patched);
            text = strings_changed(kept, g_game_dir);
            more = found_more(kept);
        }
        if (usable && !strcmp(base, g_data) && (current || !last_was_kept)) build_previous = 1;
    }
    if (build_previous)
        snprintf(out, sizeof out, "%sbuild/previous/%s", g_data, g->tag);
    snprintf(marker, sizeof marker, "%sbuild/%s/using-previous", g_data, g->tag);
    const char *root = builder_root();
    if (!root) {
        fprintf(stderr, "[main] %s not built, and no builder folder beside this program\n", g->title);
        tell_player(headless, g, "The builder is missing", "Before you can play, this game has to be made from your copy. That needs the builder folder, which is missing.\n"
             "* Unzip the release again, whole.", NULL);
        if (kept_game) module_unload(kept_game);
        return NULL;
    }
    const char *why = builder_python_missing(root);
    if (why) { tell_player(headless, g, "The builder can't start", why, NULL); if (kept_game) module_unload(kept_game); return NULL; }
    char msg[1600];
    if (program) snprintf(msg, sizeof msg, "%s in the game's folder has changed since this game was made.\n"
                       "* Dark Sun Recompiled makes the game again from the new file. This takes a few minutes, once.\n"
                       "* A window shows how far it has got.", g->exe);
    else if (text && !stale) snprintf(msg, sizeof msg, "The translation file %s, beside %s, has changed since this game was made.\n"
                       "* Dark Sun Recompiled makes the game again with the new text. This takes a few minutes, once.\n"
                       "* A window shows how far it has got.", STRINGS_FILE, g->exe);
    else if (more && !stale) snprintf(msg, sizeof msg, "Last time, this game reached a part of its code that was missing from the build.\n"
                       "* Dark Sun Recompiled builds it again with that part in it.\n"
                       "* A window shows how far it has got.");
    else if (stale) {
        int pace_changed = helper_same && stamp_matches_file(compare, "other_pace", patched);
        snprintf(msg, sizeof msg, "%s Build the game again to match?\n"
                 "* It takes from half a minute to a few minutes.\n"
                 "* A window shows how far it has got.",
                 pace_changed ? "The Steady pace setting in the Loader changed." :
                                "The mod's Loader has changed the game's files.");
    } else if (complete_build(dir) && !current_module(dir))
        snprintf(msg, sizeof msg, "This Dark Sun Recompiled is newer than the one that made this game.\n"
                 "* It has to make the game again. This takes a few minutes, once.\n"
                 "* A window shows how far it has got.");
    else if (force) snprintf(msg, sizeof msg, "Build this game again from the current game files?\n"
                       "* A window shows how far it has got.");
    else snprintf(msg, sizeof msg, "Before your first steps across Athas, Dark Sun Recompiled makes this game "
                  "from your own copy of it, here on your computer.\n"
                  "* It takes a few minutes. You may have to do it again after an update.\n"
                  "* A window shows how far it has got.\n"
                  "* Nothing is sent anywhere.");
    /* No to a build that can be played as it is (current, only missing routines a run reached, or
     * a Rebuild asked for): Just launch (Daaki, 2026-12-08); otherwise Not now, which ends here. */
    int playable = kept_game || (usable && !stale && !program && !text && (more || force) && compare == dir);
    int answer = ask(headless, g, msg, playable ? "Just launch" : "Not now");
    if (answer == 2) g_build_both_chosen = 1;
    if ((answer || playable) && !loader_told(answer != 2)) { if (kept_game) module_unload(kept_game); return NULL; }
    if (!answer) {
        if (kept_game) {                          /* (the second slot matches today's files: play that one, not the first slot's) */
            fprintf(stderr, "[main] %s: played as built (second slot), without the routines it missed\n", g->title);
            games_replace(g, kept_game);
            if (!is_unbuilt(g)) module_unload(g);
            snprintf(out, sizeof out, "%s", kept);
            remember_slot(kept_marker, 1);
            *selected_dir = out;
            return kept_game;
        }
        /* Not now, to a build that is only missing routines a run reached, or to a Rebuild of one that
         * is current: play it as it is (it asks again next time, for the routines). Closing here was
         * "Dark Sun Recompiled closed with exit code 1", and the Loader wrote a crash report for it
         * (2026-12-06). */
        if (playable) {
            fprintf(stderr, "[main] %s: played as built%s\n", g->title, more ? ", without the routines it missed" : "");
            if (mod) remember_slot(marker, 0);
            snprintf(out, sizeof out, "%s", dir);
            *selected_dir = out;
            return g;
        }
        fprintf(stderr, "[main] %s: not built (Not now)\n", g->title);
        g_build_not_now = 1;
        if (kept_game) module_unload(kept_game);
        return NULL;
    }
    if (kept_game) module_unload(kept_game);   /* (its slot is about to be built over) */
    if (!is_unbuilt(g)) {                         /* (the old module is loaded: let it go before it is overwritten) */
        const GameDesc *k = NULL;
        for (size_t i = 0; i < sizeof KNOWN / sizeof *KNOWN; i++) if (!strcmp(KNOWN[i].tag, g->tag)) k = &KNOWN[i];
        module_unload(g);
        games_replace(g, k);
        g = k;
    }
    const char *game_dir = g_game_dir;
    BuildOutput local = {0};
    BuildOutput *output = sink ? sink : &local;
    if (!headless) output->meter = meter_open(g->title, mod);
    int rc = run_builder(root, g->tag, game_dir ? game_dir : "", mod ? g_cd_dir : NULL, out, headless, output);
    meter_close(output->meter);
    output->meter = NULL;
    if (rc != 0) {
        char log[1500];
        snprintf(log, sizeof log, "%s/build.log", out);
        fprintf(stderr, "[main] %s not built: the builder stopped with code %d\n", g->title, rc);
        tell_player(headless, g, "The build stopped", *output->error ? output->error : "The builder stopped before the game was made.\n"
             "* Press Show the log, and look for the first error in it.", log);
        return NULL;
    }
    char lwhy[1600];
    const GameDesc *b = module_load(out, lwhy, sizeof lwhy);
    if (!b) {
        fprintf(stderr, "[main] %s was built, but %s\n", g->title, lwhy);
        snprintf(msg, sizeof msg, "The game was made, but this program can't load it.\n* The error: %s.\n* Unzip the release again, whole, and build it again.", lwhy);
        tell_player(headless, g, "The build won't load", msg, NULL);
        return NULL;
    }
    { const char *e = stamp_value(out, "entries");
      if (e && !strcmp(e, "missing")) {
          snprintf(msg, sizeof msg, "The game is built. But this Dark Sun Recompiled doesn't know this release of %s yet, so the game may stop partway.\n"
                   "* A newer Dark Sun Recompiled will know it.", mod ? "the Obsidian Edition" : "the game");
          tell_player(headless, g, "The game may stop partway", msg, NULL);
      } }
    games_replace(g, b);
    if (mod) remember_slot(marker, build_previous);
    *selected_dir = out;
    return b;
}

const GameDesc *build_module(const GameDesc *g, int headless, int force, const char **selected_dir)
{
    return build_module_impl(g, headless, force, selected_dir, NULL);
}

int prepare_game(const GameDesc *g, const char *game_dir)
{
    g_game_dir = game_dir;
    if (game_built(g, NULL, game_dir)) {
        printf("progress 1 Already built\n");
        fflush(stdout);
        return 0;
    }
    printf("progress 0 Building %s\n", g->title);
    fflush(stdout);
    const char *mine = NULL;
    BuildOutput output = {0};
    output.prepare = 1;
    if (!build_module_impl(g, 1, 0, &mine, &output)) {
        if (*output.error) { fprintf(stderr, "The build stopped: %s\n", output.error); fflush(stderr); }
        return 1;
    }
    printf("progress 1 Built\n");
    fflush(stdout);
    return 0;
}

/* Build both, without the mod: both games built, this program started again with no arguments, so
 * its picker comes up to choose what to play (with the mod, the Loader's window does that). */
static void restart_picker(const char *argv0)
{
#ifdef _WIN32
    (void)argv0;
    char self[MAX_PATH];
    if (!GetModuleFileNameA(NULL, self, sizeof self)) return;
    char cmd[MAX_PATH + 4];
    snprintf(cmd, sizeof cmd, "\"%s\"", self);
    STARTUPINFOA si = { sizeof si }; PROCESS_INFORMATION pi;
    if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    }
#else
    char self[1200];
    ssize_t n = readlink("/proc/self/exe", self, sizeof self - 1);
    if (n <= 0) return;
    self[n] = 0;
    char *args[] = { (char *)argv0, NULL };
    fflush(NULL);
    execv(self, args);
#endif
}

/* Build both chosen in GAME's build question, GAME now built: with the Obsidian Edition the Loader
 * makes OTHER's files and starts its build (BUILD_OTHER_EXIT); without it, OTHER (in OTHER_DIR) is
 * built here, and the picker comes up again to choose what to play. The program's exit code. */
int build_other(const GameDesc *game, const GameDesc *other, const char *other_dir, int headless, const char *argv0)
{
    fprintf(stderr, "[main] %s is built; Build both: %s next, and neither started\n", game->title, other->title);
    if (game->variant[0]) return BUILD_OTHER_EXIT;
    g_build_both_offer = NULL;
    g_build_yes = 1;
    g_game_dir = other_dir;
    const char *theirs = NULL;
    if (!build_module(other, headless, 0, &theirs)) return 1;
    fprintf(stderr, "[main] both games are built: the picker again\n");
    if (!headless) restart_picker(argv0);   /* (Daaki: built, then choose what to play) */
    return 0;
}
