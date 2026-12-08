/*
 * main.c - start the recompiled game.
 *
 *   dsun [--game DIR] [--build DIR] [--headless] [--seconds N] [--shots DIR]
 *        [--input "SECONDS:ACTION ..."]
 *   dsun --built-in      (DSUN_BUILTIN_GAMES=none, or the games linked in)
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
#include "build.h"
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <setjmp.h>
#include <signal.h>
#ifndef _WIN32
#include <unistd.h>
#include <dirent.h>
#include <strings.h>
#include <fcntl.h>
#include <sys/wait.h>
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

/* The mod's helper's header signature ("DSCLOG..." at the image's start, past the PSP) is hidden from
 * the moment the image is read, before bios_init leaves this program's name for the Loader to find,
 * and shown again only when the helper stays resident. The memory image holds the helper and the
 * patched game from the first moment, where DOS would load and start them in an instant; a Loader
 * already waiting on this program (the first start, after the build) found the signature and attached
 * before the helper had started, and its writes broke the helper's start: "DSCLOG loaded." came out
 * garbled and the game ended with code 1 (issue #49, Daaki's PC). Hidden first in the game thread,
 * it was still there for a Loader polling while the sound, window and renderer started (Codex's
 * review of #51). */
static uint8_t *g_tsr_sig, g_tsr_sig_kept;

static void hide_tsr_sig(CPU *cpu)
{
    g_tsr_sig = cpu->mem + (((uint32_t)g_game->tsr_psp + 0x10) << 4);
    if (!memcmp(g_tsr_sig, "DSCLOG", 6)) { g_tsr_sig_kept = g_tsr_sig[0]; g_tsr_sig[0] = 0; }
}

int game_main(void *arg)
{
    (void)arg;
    CPU *cpu = g_cpu;
    if (g_game->tsr_cs) {
        /* the mod's helper first, as `lh dsclog.exe` would run it */
        /* (its header's signature hidden since the image was read: hide_tsr_sig) */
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
        } else if (g_tsr_sig_kept)
            g_tsr_sig[0] = g_tsr_sig_kept;         /* (resident: the Loader may find it now) */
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

char g_base[1024];                             /* the folder the program is in */

static const char *find_dir(const char *rel)   /* rel, or rel beside the program, if it exists */
{
    static char buf[2200];
    struct stat st;
    if (stat(rel, &st) == 0) return rel;
    snprintf(buf, sizeof buf, "%s%s", g_base, rel);
    if (stat(buf, &st) == 0) return buf;
    return NULL;
}

/* ---- finding the games without being told -------------------------------------
 * In this order: game/<tag> beside the program or the current folder; the
 * folders remembered in dsun.ini beside the program (one line per game,
 * `ds1=<folder>`); GOG's usual install folders; and, with a display, a folder
 * picker. A folder found by the last two is remembered in dsun.ini. */
/* (GOG Galaxy installs them as "Dark Sun" and "Dark Sun 2": the mod's Loader looks there too,
 * launch.GOG_SUBDIRS and wotrart.GOG_NAMES) */
static const char *GOG_NAMES[][4] = { { "Dark Sun Shattered Lands", "Dark Sun", NULL },
                                      { "Dark Sun Wake of the Ravager", "Dark Sun 2", "Dark Sun - Wake of the Ravager",
                                        "Wake of the Ravager" } };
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
void host_remember_zoom(int quarters)                    /* dsun.ini: zoom=3 (the wide map's zoom, 2 to 5) */
{
    char v[16];
    if (quarters % 4) snprintf(v, sizeof v, "%g", quarters / 4.0);
    else snprintf(v, sizeof v, "%d", quarters / 4);
    remember("zoom", v);
}

const char *g_mt32_roms;                                /* dsun.ini: mt32roms=<folder with the MT-32's ROMs> (or DS_MT32_ROMS) */
const char *g_gus_patches;                              /* dsun.ini: guspatches=<GUS patches' folder, or a TiMidity .cfg> (or DS_GUS_PATCHES) */

int g_log_full;                                         /* DS_LOG=full or dsun.ini's log=full: host.c's trace keeps every line */

static void sound_settings(void)                         /* read before audio_init, which uses them */
{
    { const char *r = getenv("DS_MT32_ROMS"); if (!r) r = remembered("mt32roms"); if (r && *r) g_mt32_roms = strdup(r); }
    { const char *r = getenv("DS_GUS_PATCHES"); if (!r) r = remembered("guspatches"); if (r && *r) g_gus_patches = strdup(r); }
}

static void display_settings(void)                       /* dsun.ini: window=WxH, fullscreen=0|1, scale=nearest|linear, zoom=2..5; DS_WINDOW, DS_FULLSCREEN over them */
{
    extern int g_window_w, g_window_h, g_fullscreen, g_scale_linear, g_zoom;
    const char *v = remembered("window");
    if (v && sscanf(v, "%dx%d", &g_window_w, &g_window_h) != 2) g_window_w = g_window_h = 0;
    if (g_window_w < 320 || g_window_h < 200 || g_window_w > 16384 || g_window_h > 16384) g_window_w = g_window_h = 0;
    v = remembered("fullscreen"); g_fullscreen = v && v[0] == '1';
    v = remembered("scale"); g_scale_linear = v && !strcmp(v, "linear");
    v = remembered("zoom"); g_zoom = v ? (int)(atof(v) * 4 + 0.5) : 0;
    /* the mod's Loader passes its Game window choice (16:9 with the wide view, 4:3 without),
     * over dsun.ini's: DS_WINDOW=WxH, DS_FULLSCREEN=0|1 */
    v = getenv("DS_WINDOW");
    if (v && *v) {
        int w = 0, h = 0;
        if (sscanf(v, "%dx%d", &w, &h) == 2 && w >= 320 && h >= 200 && w <= 16384 && h <= 16384) {
            g_window_w = w; g_window_h = h;
        }
    }
    v = getenv("DS_FULLSCREEN");
    if (v && (v[0] == '0' || v[0] == '1')) g_fullscreen = v[0] == '1';
}

static void remember(const char *tag, const char *dir)   /* dsun.ini: this game's folder (the others' lines kept) */
{
    char path[1100]; ini_path(path, sizeof path);
    char keep[24][1200]; int nk = 0;
    FILE *f = fopen(path, "r");
    if (f) {
        char line[1200];
        while (fgets(line, sizeof line, f) && nk < 24)
            if (strncmp(line, tag, strlen(tag)) || line[strlen(tag)] != '=') snprintf(keep[nk++], sizeof keep[0], "%s", line);
        fclose(f);
    }
    f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "# Dark Sun Recompiled: where each game is, and the display (window=WxH, fullscreen=0|1, scale=nearest|linear, zoom=2..5); edit or delete freely\n");
    for (int i = 0; i < nk; i++) if (keep[i][0] != '#') fputs(keep[i], f);
    fprintf(f, "%s=%s\n", tag, dir);
    fclose(f);
    if (strcmp(tag, "window") && strcmp(tag, "fullscreen") && strcmp(tag, "zoom")) fprintf(stderr, "[main] %s remembered in %s\n", dir, path);
}

#ifndef _WIN32
/* Storefronts name the product folder differently and may put the DOS install
 * below game/ or in a collection. Only descend into Dark Sun products. */
static int store_folder(const char *dir, const GameDesc *g, int depth, char *found, size_t size)
{
    DIR *d = opendir(dir);
    if (!d) return 0;
    struct dirent *e;
    int hit = 0;
    while (!hit && (e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        if (depth == 0) {
            const char *p = e->d_name;
            while (*p && strncasecmp(p, "dark sun", 8) && strncasecmp(p, "darksun", 7)) p++;
            if (!*p) continue;
        }
        if (e->d_type != DT_DIR && e->d_type != DT_LNK && e->d_type != DT_UNKNOWN) continue;
        char path[1300];
        if (snprintf(path, sizeof path, "%s/%s", dir, e->d_name) >= (int)sizeof path) continue;
        if (game_in(path) == g) {
            snprintf(found, size, "%s", path);
            hit = 1;
        } else if (depth < 2) {
            hit = store_folder(path, g, depth + 1, found, size);
        }
    }
    closedir(d);
    return hit;
}
#endif

static const char *gog_folder(const GameDesc *g)       /* the game in one of GOG's usual places */
{
    static char buf[1300];
    for (int k = 0; k < 4; k++) {
    const char *name = GOG_NAMES[!strcmp(g->tag, "ds2")][k];
    if (!name) break;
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
    }
#ifndef _WIN32
    const char *stores[] = { "GOG Games", "Games/Heroic", ".local/share/Steam/steamapps/common" };
    const char *home = getenv("HOME");
    for (size_t i = 0; home && i < sizeof stores / sizeof *stores; i++) {
        char dir[1300];
        if (snprintf(dir, sizeof dir, "%s/%s", home, stores[i]) < (int)sizeof dir &&
            store_folder(dir, g, 0, buf, sizeof buf)) return buf;
    }
#endif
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
        fprintf(stderr, "[main] no build/%s in this program\n", tag);
        tell_player(headless, g1, "Not in this copy", "This copy of Dark Sun Recompiled was made without this game's Obsidian Edition.\n"
             "* A newer Dark Sun Recompiled is needed.", NULL);
        return NULL;
    }
    const char *dos = mod ? mod_dos_dir_for(mod, sequel) : find_mod_for(sequel);
    if (!dos) {
        fprintf(stderr, "[main] the mod's prepared files (%s and the data files in its dos folder) not found%s%s\n",
                patched_exe(sequel), mod ? " in " : "", mod ? mod : "");
        tell_player(headless, o, "The mod isn't ready yet", "The Obsidian Edition's files haven't been prepared.\n"
#ifdef _WIN32
             "* Start the mod once with Start Obsidian Edition.bat, then start this program again.", NULL);
#else
             "* Start the mod once with python3 -m dsloader in its folder, then start this program again.", NULL);
#endif
        return NULL;
    }
    if (!g_game_dir && g1) g_game_dir = locate(g1);
    if (!g_game_dir || game_in(g_game_dir) != g1) {
        tell_player(headless, o, "Game not found", sequel ? "The Obsidian Edition needs Wake of the Ravager installed.\n"
                                                     "* Install it from GOG, or start this program with --game and its folder."
                                                   : "The Obsidian Edition needs Shattered Lands installed.\n"
                                                     "* Install it from GOG, or start this program with --game and its folder.", NULL);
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
    if (!ct) {
        fprintf(stderr, "[main] no build/ct in this program\n");
        tell_player(headless, NULL, "Not in this copy", "This copy of Dark Sun Recompiled was made without the party transfer.\n"
             "* A newer Dark Sun Recompiled is needed.", NULL);
        return NULL;
    }
    const GameDesc *g1 = by_tag("ds1"), *g2 = by_tag("ds2");
    if (!ds1 && g1) ds1 = locate(g1);
    if (!ds2 && g2) ds2 = locate(g2);
    if (!ds1 || !ds2) {
        tell_player(headless, NULL, "Both games are needed", "The party transfer needs Shattered Lands and Wake of the Ravager.\n"
             "* Install both from GOG, or give their folders with --ds1 and --ds2.", NULL);
        return NULL;
    }
    if (exe_size_in(ds2, ct->exe) != (long)ct->exe_size) {
        fprintf(stderr, "[main] %s has no %s of %u bytes (GOG's): the transfer utility this program was built from\n", ds2, ct->exe, ct->exe_size);
        tell_player(headless, NULL, "Unknown transfer program", "Wake of the Ravager's party transfer program isn't the one this program knows.\n"
             "* It needs GOG's copy of Wake of the Ravager.", NULL);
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
 * Obsidian Edition hands the start to the Loader (its "launch": the game, then the Loader's window with
 * its dice log and Options tab, the tab's engine choices greyed for this program; Daaki's choice,
 * 2026-12-01, where the windowless "play" before left players thinking the Loader was not there),
 * naming this program (--recompiled), and goes; started alone the mod would have only its files
 * (2026-11-29: a player's game had outfits on the creation screen but no kits, shadows, dust or scrolling).
 * 0 when the mod's folder has no Loader (or it can't be started): the mod then runs without it. */
static const char *find_mod_root(void)      /* the mod's folder with its Loader (dsloader), or NULL */
{
    static const char *rels[] = { "mod", "obsidian-edition", "darksun-obsidian-edition/obsidian-edition",
                                  "..", "../obsidian-edition", "../darksun-obsidian-edition/obsidian-edition",
                                  "../..", "../../obsidian-edition" };
    static char buf[1300];
    const char *saved = remembered("mod");
    if (saved) {
        snprintf(buf, sizeof buf, "%s/dsloader/__main__.py", saved);
        if (file_size(buf) >= 0) { snprintf(buf, sizeof buf, "%s", saved); return buf; }
    }
    for (size_t i = 0; i < sizeof rels / sizeof *rels; i++) {
        char probe[256];
        snprintf(probe, sizeof probe, "%s/dsloader/__main__.py", rels[i]);
        const char *entry = find_dir(probe);
        if (!entry || strlen(entry) >= sizeof buf) continue;
        strcpy(buf, entry);
        buf[strlen(buf) - strlen("/dsloader/__main__.py")] = 0;
        remember("mod", buf);
        return buf;
    }
    return NULL;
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
static void log_move_to(const char *name);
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
    return strstr(buf, "is already started or followed by") || strstr(buf, "though the Loader that started it has closed");
}

static void tell_game_busy(int sequel, const char *log)
{
    fprintf(stderr, "[main] the Loader stopped: a game from this mod folder is already running (see %s)\n", log);
    tell_player(0, by_tag(sequel ? "ds2o" : "ds1o"), "A game is already running",
                "A game started from this Obsidian Edition is still open.\n"
                "* Close it, or go back to it, before starting another.", NULL);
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
    /* The Loader's Python started straight, with no console: as the mod's own find-python.bat looks for
     * it (the Python launcher's 64-bit 3, pythonw on PATH, then python.org's per-user install), and
     * each one first passes find-python.bat's own check (3.8 or later, 64-bit, with tkinter), so an old,
     * 32-bit or tkinter-less Python on PATH is passed over rather than started to fail unseen. No
     * batch file and no cmd.exe: a program that writes a .bat to the temp folder and runs it is what
     * a virus scanner takes for a dropper (Windows Defender flagged the 0.1 alpha's zip, 2026-11-30). */
    char self[MAX_PATH];
    if (!GetModuleFileNameA(NULL, self, sizeof self)) return 0;
    fprintf(stderr, "[main] the Obsidian Edition goes to its Loader; the game's own log is dsun.log\n");
    log_move_to("dsun-picker.log");
    char userpy[MAX_PATH] = "";
    const char *lad = getenv("LOCALAPPDATA");
    if (lad) snprintf(userpy, sizeof userpy, "\"%s\\Programs\\Python\\Python312\\pythonw.exe\"", lad);
    const char *pys[] = { "pyw.exe -3-64", "pythonw.exe", userpy };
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
    long log_from = file_size(loader_log);          /* (the Loader's words this time start here) */
    HANDLE out = CreateFileA(loader_log, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    int started = 0;
    DWORD code = 0; const char *last = NULL;
    for (size_t i = 0; i < sizeof pys / sizeof *pys && !started; i++) {
        if (!pys[i][0] || !loader_python_ok(pys[i], root)) continue;
        char cmd[MAX_PATH * 4];
        snprintf(cmd, sizeof cmd, "%s -m dsloader launch %s \"%s\" --recompiled \"%s\"",
                 pys[i], sequel ? "--ravager" : "--game-dir", game, self);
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
        if (WaitForSingleObject(pi.hProcess, 6000) == WAIT_OBJECT_0 && GetExitCodeProcess(pi.hProcess, &code) && code != 0) {
            fprintf(stderr, "[main] the Loader stopped at once with %s (code %lu): see loader.log\n", pys[i], (unsigned long)code);
            last = pys[i];
            if (loader_said_busy(loader_log, log_from)) {   /* (not Python's fault: another Python would say the same) */
                CloseHandle(pi.hProcess);
                if (out != INVALID_HANDLE_VALUE) CloseHandle(out);
                tell_game_busy(sequel, loader_log);
                return 1;
            }
        } else started = 1;
        CloseHandle(pi.hProcess);
    }
    if (out != INVALID_HANDLE_VALUE) CloseHandle(out);
    if (!started) {
        const GameDesc *og = by_tag(sequel ? "ds2o" : "ds1o");
        if (last) {
            fprintf(stderr, "[main] the Loader stopped as it started (%s ended with code %lu): see %s\n", last, (unsigned long)code, loader_log);
            tell_player(0, og, "The mod's Loader didn't start", "Its Python stopped as soon as it started.\n"
                 "* The game starts now without the Loader: no kits, shadows, dust or scrolling.\n"
                 "* To fix it, run Start Obsidian Edition.bat once. It checks Python.", loader_log);
        } else {
            fprintf(stderr, "[main] no Python for the Loader (3.8 or later, 64-bit, with tkinter: pyw, pythonw, or python.org's in %%LOCALAPPDATA%%)\n");
            tell_player(0, og, "No Python for the mod's Loader", "The Loader needs Python 3.8 or later (64-bit).\n"
                 "* The game starts now without the Loader: no kits, shadows, dust or scrolling.\n"
                 "* To fix it, run Start Obsidian Edition.bat once. It installs Python.", NULL);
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
    const char *py = getenv("PYTHON") ? getenv("PYTHON") : "python3";
    long log_from = file_size(loader_log);
    pid_t pid = fork();
    if (pid < 0) return 0;
    if (pid == 0) {
        setsid();
        int fd = open(loader_log, O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); close(fd); }
        if (chdir(root) != 0) _exit(127);
        execlp(py, py, "-m", "dsloader", "launch", sequel ? "--ravager" : "--game-dir", game, "--recompiled", self, (char *)NULL);
        _exit(127);
    }
    int status = 0;
    for (int i = 0; i < 60; i++) {                   /* (6 seconds, as Windows' wait) */
        pid_t done = waitpid(pid, &status, WNOHANG);
        if (done == 0) { usleep(100000); continue; }
        if (done == pid && !(WIFEXITED(status) && WEXITSTATUS(status) == 0)) {
            if (loader_said_busy(loader_log, log_from)) { tell_game_busy(sequel, loader_log); return 1; }
            const GameDesc *og = by_tag(sequel ? "ds2o" : "ds1o");
            fprintf(stderr, "[main] the Loader stopped as it started (%s ended with %s %d): see %s\n", py,
                    WIFEXITED(status) ? "code" : "signal", WIFEXITED(status) ? WEXITSTATUS(status) : WTERMSIG(status), loader_log);
            tell_player(0, og, "The mod's Loader didn't start", "Its Python stopped as soon as it started.\n"
                 "* The game starts now without the Loader: no kits, shadows, dust or scrolling.\n"
                 "* To fix it, see Installing on Linux in PLAYING.md: the Loader needs Python 3 with tkinter.", loader_log);
            return 0;
        }
        break;                                       /* (it ended well: it started the game and went) */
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
        for (int sequel = 0; sequel < 2; sequel++) {     /* 0, 1: the mod's; 2, 3: the plain games */
            const GameDesc *o = by_tag(sequel ? "ds2o" : "ds1o");
            int ready = dir[sequel] && o && root;
            e[k++] = (PickEntry){ sequel ? WR : SL,
                !dir[sequel] ? (sequel ? "Not found yet: click to show where Wake of the Ravager is"
                                       : "Not found yet: click to show where Shattered Lands is")
                : !o ? "This program was built without it"
                : !root ? "The mod's folder not found: click to see where it goes"
                : "The whole mod: kits, outfits, shadows, dust", 1,
                !ready ? PICK_PLAIN : game_built(o, mod_dos_dir_for(root, sequel)) ? PICK_LAUNCH : PICK_BUILD };
        }
        for (int sequel = 0; sequel < 2; sequel++)
            e[k++] = (PickEntry){ sequel ? WR : SL,
                dir[sequel] ? "The game as GOG ships it, without the mod"
                            : (sequel ? "Not found yet: click to show where Wake of the Ravager is"
                                      : "Not found yet: click to show where Shattered Lands is"), 0,
                !dir[sequel] ? PICK_PLAIN : game_built(by_tag(sequel ? "ds2" : "ds1"), NULL) ? PICK_LAUNCH : PICK_BUILD };
        int with_ct = dir[0] && dir[1] && by_tag("ct");
        if (with_ct) e[k++] = (PickEntry){ "Transfer a party", "From Shattered Lands to Wake of the Ravager", 0, PICK_PLAIN };
        const char *last = remembered("pick");
        int lit = last ? atoi(last) : 0;
        if (lit < 0 || lit >= k) lit = 0;
        int rebuild = 0;
        int id = picker_choose(e, k, lit, &rebuild);
        if (id < 0) { fprintf(stderr, "[main] nothing chosen: the program ends\n"); return NULL; }   /* (closed, or Escape) */
        char num[16]; snprintf(num, sizeof num, "%d", id); remember("pick", num);
        if (rebuild && id < 4) game_rebuild_next(by_tag(id < 2 ? (id & 1 ? "ds2o" : "ds1o") : (id & 1 ? "ds2" : "ds1")));
        if (id == 4) return transfer_setup(NULL, NULL, 0);
        int sequel = id & 1, mod = id < 2;
        if (!dir[sequel]) {                              /* the game's folder, asked for */
            const char *d = pick_folder();
            if (!d) continue;
            const GameDesc *g = game_in(d);
            if (!g || !strcmp(g->tag, "ct")) {
                char msg[300];
                fprintf(stderr, "[main] %s has no DSUN.EXE this program knows\n", d);
                snprintf(msg, sizeof msg, "There is no DSUN.EXE this program knows in it.\n* Pick the GOG folder of %s, the one with DSUN.EXE.", sequel ? WR : SL);
                tell_player(0, NULL, "That isn't the game's folder", msg, NULL);
                continue;
            }
            remember(g->tag, d);
            if (n < 8) { found[n] = g; dirs[n++] = strdup(d); }
            continue;                                    /* (the picker again, with the game found) */
        }
        if (!mod) { g_game_dir = dir[sequel]; return by_tag(sequel ? "ds2" : "ds1"); }
        if (!by_tag(sequel ? "ds2o" : "ds1o")) {
            tell_player(0, by_tag(sequel ? "ds2" : "ds1"), "Not in this copy", "This copy of Dark Sun Recompiled was made without this game's Obsidian Edition.\n"
                 "* A newer Dark Sun Recompiled is needed.", NULL);
            continue;
        }
        if (!root) {
            tell_player(0, NULL, "The mod's folder wasn't found", "Dark Sun Recompiled looks for the Obsidian Edition around its own folder.\n"
                 "* Put this program's folder inside the mod's obsidian-edition folder, or beside it, and start it again.", NULL);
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
        fprintf(stderr, "[main] no game found; this program has:\n");
        for (int g = 0; g < g_ngames; g++)
            fprintf(stderr, "  %s (%s, %u bytes)\n", g_games[g]->title, g_games[g]->exe, g_games[g]->exe_size);
        tell_player(headless, NULL, "No game found", "Dark Sun Recompiled plays your own copy of the games.\n"
             "* Install Dark Sun from GOG, or put the game beside this program in game/ds1 (Shattered Lands) or game/ds2 (Wake of the Ravager).\n"
             "* Or start this program with --game and the folder with DSUN.EXE.", NULL);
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

#ifdef _WIN32
/* The log on Windows: dsun.log beside dsun.exe, whatever folder the program was started from (a
 * shortcut's or the Loader's), with the last run's kept as dsun-previous.log (the picker's start of
 * the mod is one run, the game the Loader starts is the next). Not buffered: Windows' C library
 * has no line buffering (_IOLBF buffers whole blocks), so a program that died at once left an empty
 * log (issue #49). %TEMP%\dsun.log when the program's folder can't be written. */
static char g_log_path[MAX_PATH + 32];
static void open_log(void)
{
    char dir[MAX_PATH];
    DWORD n = GetModuleFileNameA(NULL, dir, sizeof dir);
    char *slash = n && n < sizeof dir ? strrchr(dir, '\\') : NULL;
    if (slash) slash[1] = 0; else dir[0] = 0;
    char old[MAX_PATH + 40];
    snprintf(g_log_path, sizeof g_log_path, "%sdsun.log", dir);
    snprintf(old, sizeof old, "%sdsun-previous.log", dir);
    MoveFileExA(g_log_path, old, MOVEFILE_REPLACE_EXISTING);
    if (!freopen(g_log_path, "w", stderr)) {
        const char *t = getenv("TEMP");
        snprintf(g_log_path, sizeof g_log_path, "%s\\dsun.log", t ? t : ".");
        if (!freopen(g_log_path, "w", stderr)) g_log_path[0] = 0;
    }
    setvbuf(stderr, NULL, _IONBF, 0);
    SetHandleInformation((HANDLE)_get_osfhandle(_fileno(stderr)), HANDLE_FLAG_INHERIT, 0);   /* (not the Loader's to hold) */
    SYSTEMTIME t; GetLocalTime(&t);
    char cwd[MAX_PATH]; if (!GetCurrentDirectoryA(sizeof cwd, cwd)) cwd[0] = 0;
    fprintf(stderr, "[main] Dark Sun Recompiled, started %04d-%02d-%02d %02d:%02d:%02d\n[main] command line: %s\n[main] started in %s\n",
            t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, GetCommandLineA(), cwd);
}

/* The picker's run, handing the mod to its Loader, moves its log to dsun-picker.log beside dsun.exe:
 * the game the Loader starts writes dsun.log while the picker may still be waiting on the Loader. */
static void log_move_to(const char *name)
{
    if (!g_log_path[0]) return;
    char to[MAX_PATH + 40];
    snprintf(to, sizeof to, "%s", g_log_path);
    char *slash = strrchr(to, '\\');
    snprintf(slash ? slash + 1 : to, sizeof to - (slash ? (size_t)(slash + 1 - to) : 0), "%s", name);
    if (!freopen("NUL", "w", stderr)) return;
    MoveFileExA(g_log_path, to, MOVEFILE_REPLACE_EXISTING);
    if (!freopen(to, "a", stderr)) return;
    setvbuf(stderr, NULL, _IONBF, 0);
    SetHandleInformation((HANDLE)_get_osfhandle(_fileno(stderr)), HANDLE_FLAG_INHERIT, 0);
    snprintf(g_log_path, sizeof g_log_path, "%s", to);
}

/* A crash Windows reports to no signal handler (one in another thread, a stack overflow, an
 * exception the C library does not map): its code and the module it happened in, then on to the
 * C library's own filter (which raises the signal, see crashed()). Written with WriteFile and a
 * small buffer, as little stack as can be: a stack overflow comes here too. */
static LPTOP_LEVEL_EXCEPTION_FILTER g_crt_filter;
static LONG WINAPI unhandled(EXCEPTION_POINTERS *x)
{
    char line[400], mod[MAX_PATH] = "?";
    void *at = x->ExceptionRecord->ExceptionAddress;
    HMODULE m = NULL;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)at, &m) && m)
        GetModuleFileNameA(m, mod, sizeof mod);
    int k = snprintf(line, sizeof line, "[host] Windows stopped the program: exception %08lX at %p (%s + %llX), thread %lu\n",
                     (unsigned long)x->ExceptionRecord->ExceptionCode, at, mod,
                     (unsigned long long)((char *)at - (char *)m), (unsigned long)GetCurrentThreadId());
    DWORD w; WriteFile(GetStdHandle(STD_ERROR_HANDLE), line, k > 0 ? (DWORD)k : 0, &w, NULL);
    HANDLE h = (HANDLE)_get_osfhandle(_fileno(stderr));
    if (h != INVALID_HANDLE_VALUE && h != GetStdHandle(STD_ERROR_HANDLE)) WriteFile(h, line, k > 0 ? (DWORD)k : 0, &w, NULL);
    return g_crt_filter ? g_crt_filter(x) : EXCEPTION_CONTINUE_SEARCH;
}
#endif

int main(int argc, char **argv)
{
    signal(SIGSEGV, crashed);
    signal(SIGILL, crashed);
    signal(SIGFPE, crashed);
    if (argc == 2 && !strcmp(argv[1], "--built-in")) { puts(g_builtin_marker); return 0; }   /* the games linked in: none in a release */
#ifndef _WIN32
    signal(SIGBUS, crashed);
#endif
#ifdef _WIN32
    open_log();                              /* no terminal: the log goes to a file */
    g_crt_filter = SetUnhandledExceptionFilter(unhandled);
    { ULONG keep = 64 << 10; SetThreadStackGuarantee(&keep); }   /* (room for unhandled() after a stack overflow) */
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
        else if (!strcmp(argv[i], "--build-yes")) g_build_yes = 1;   /* build without asking (the Loader's Build both) */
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
    { const char *l = getenv("DS_LOG"); if (!l) l = remembered("log");
      g_log_full = l && !strcmp(l, "full");
      if (g_log_full) fprintf(stderr, "[main] the full log (log=full): every line, no limit per place\n"); }
    games_init();
    if (transfer) g_game = transfer_setup(ds1, ds2, headless);
    else if (mod) g_game = mod_setup(mod, headless);
    else if (g_game_dir) g_game = game_in(g_game_dir);
    else g_game = choose_game(headless);
    if (!g_game) {                           /* (said why, or the player closed the picker; a line in the log either way) */
        fprintf(stderr, "[main] no game to start%s%s\n", g_game_dir ? ": none known in " : "", g_game_dir ? g_game_dir : "");
        return 1;
    }
    { extern const char *g_cd_dir;          /* the mod's Loader starts the game as --game <game> --cd <mod>/dos */
      if (g_cd_dir && !strcmp(g_game->tag, "ds1") && by_tag("ds1o") && mod_dos_dir(g_cd_dir)) {
          g_game = by_tag("ds1o");
          fprintf(stderr, "[main] Obsidian Edition: the mod's files from %s\n", g_cd_dir);
      } else if (g_cd_dir && !strcmp(g_game->tag, "ds2") && mod_dos_dir_for(g_cd_dir, 1)) {
          if (!by_tag("ds2o")) {
              tell_player(headless, g_game, "Not in this copy", "This copy of Dark Sun Recompiled was made without this game's Obsidian Edition.\n"
                   "* A newer Dark Sun Recompiled is needed.", NULL);
              return 1;
          }
          g_game = by_tag("ds2o");
          fprintf(stderr, "[main] Wake of the Ravager's Obsidian Edition: the mod's files from %s\n", g_cd_dir);
      } }
    { int linked = 0;
      for (int i = 0; i < g_nbuiltin_games; i++) if (g_builtin_games[i] == g_game) linked = 1;
      if (!linked) {                          /* a release's game: its module, made first if need be */
          const char *mine = NULL;
          /* Build both: offered when the other game is there to build. With the Obsidian Edition,
           * only when the Loader started this program and says it makes the other game's files
           * (DS_LOADER_BUILD_BOTH, set when it found that game); without it, the other game's folder. */
          int sequel = !strcmp(g_game->tag, "ds2") || !strcmp(g_game->tag, "ds2o");
          int mod_game = g_game->variant[0] != 0;
          const GameDesc *other = strcmp(g_game->tag, "ct") ? by_tag(mod_game ? (sequel ? "ds1o" : "ds2o") : (sequel ? "ds1" : "ds2")) : NULL;
          const char *other_dir = other && !mod_game ? locate(other) : NULL;
          /* (nor when the other game is built already: nothing of it to build, Daaki 2026-12-08) */
          if (other && (mod_game ? getenv("DS_LOADER_BUILD_BOTH") != NULL : other_dir != NULL) && !build_only
              && !game_built(other, NULL))
              g_build_both_offer = sequel ? "Shattered Lands" : "Wake of the Ravager";
          g_game = build_module(g_game, headless, rebuild, &mine);
          if (!g_game) return 1;
          if (g_build_both_chosen) return build_other(g_game, other, other_dir, headless, argv[0]);
          /* its image.bin is the module's own: one from another --build folder (another release of
           * the helper) would not match the code it runs */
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
                tell_player(headless, g_game, "The mod doesn't match", "The Obsidian Edition is from a different release than this program, so the mod may misbehave.\n"
                     "* Use the Dark Sun Recompiled that came with this release of the mod.", NULL);
            }
        }
    }
    fclose(f);
    if (n != MEM_SIZE) { fprintf(stderr, "%s is short\n", path); return 1; }
    if (g_game->tsr_cs) hide_tsr_sig(g_cpu);    /* (before bios_init's name for the Loader) */
    bios_init(g_cpu);
    dos_init(g_cpu);
    vga_init();
    { extern void cd_init(void); cd_init(); }
    { extern int audio_init(void); extern int audio_wav_open(const char *);
      sound_settings();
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
