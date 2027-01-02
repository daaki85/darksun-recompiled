/*
 * main.c - start the recompiled game.
 *
 *   dsun [--game DIR|--game=DIR] [--data DIR|--data=DIR] [--build DIR] [--headless]
 *        [--seconds N] [--shots DIR] [--input "SECONDS:ACTION ..."]
 *   dsun --prepare --game=DIR ...     (build the game's module without a window, for RecompLauncher)
 *   --game-ds1=DIR, --game-ds2=DIR    (--game, and the folder must be Shattered Lands', or Wake of the Ravager's)
 *   dsun --obsidian --game=DIR        (that game with the Obsidian Edition that came with this program)
 *   dsun --built-in      (DSUN_BUILTIN_GAMES=none, or the games linked in)
 *
 * --game is the folder with the game's data files; the game is recognised by
 * the size of its DSUN.EXE. --build is the folder with image.bin and
 * misses.txt (default build/<tag>, beside the current folder or the program).
 * --data (or RECOMPLAUNCHER_DATA, which wins when --data is not given) moves
 * everything the program writes (dsun.ini, build/, the log and the saves)
 * under that folder instead of beside the program.
 * Without --game, game/ds1 and game/ds2 are looked for in the same places and
 * the picker opens. The image is the guest's memory as
 * DOS would leave it at the program's first instruction, every overlay already
 * in place (tools/build_image.py).
 */
#define _GNU_SOURCE        /* (new_file.h: a file without a name) */
#include "runtime.h"
#include "xms.h"
#include "dsmodule.h"
#include "build.h"
#include "game_files.h"
#include "loader_start.h"
#include "loader_files.h"
#include "new_release.h"
#include "host_names.h"
#include <errno.h>
#include <fcntl.h>
#include "ini_file.h"
#include "new_file.h"
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <setjmp.h>
#include <signal.h>
#include <dirent.h>
#include <strings.h>
#ifndef _WIN32
#include <unistd.h>
#else
#include <direct.h>
#include <io.h>
#include <process.h>
#include <windows.h>        /* (the builder's process, the folder picker) */
#endif
#include <ctype.h>
#define SDL_MAIN_HANDLED          /* our main stays main; SDL must not rename it */
#include <SDL.h>
#include "pad.h"
#include "sound_place.h"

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
    char path[PATH_ROOM];
    return file_in(dir, exe, path, sizeof path) ? file_size(path) : -1;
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

/* G's game is in DIR, one this program can play; WHOLE: a copy of it, any edition, that the mod can take pictures from. */
static int game_is_in(const char *dir, const GameDesc *g, int whole)
{
    return whole ? holds_copy(dir, !strcmp(g->tag, "ds2")) : game_in(dir) == g;
}

static const GameDesc *by_tag(const char *tag)
{
    for (int g = 0; g < g_ngames; g++) if (!strcmp(g_games[g]->tag, tag)) return g_games[g];
    return NULL;
}

char g_base[1024];                             /* the folder the program is in */
char g_data[1024];                             /* where dsun.ini, build/ and the log go: --data or RECOMPLAUNCHER_DATA, else g_base */
static int g_have_data;                        /* a data folder was given (g_data is not g_base) */

static void set_data_dir(const char *dir)
{
    size_t n = strlen(dir);
#ifdef _WIN32
    while (n > 1 && (dir[n - 1] == '/' || dir[n - 1] == '\\')) n--;
    const char sep = '\\';
#else
    while (n > 1 && dir[n - 1] == '/') n--;
    const char sep = '/';
#endif
    if (n > sizeof g_data - 2) n = sizeof g_data - 2;
    memcpy(g_data, dir, n);
    g_data[n] = 0;
    if (!n || g_data[n - 1] != sep) { g_data[n++] = sep; g_data[n] = 0; }
}

static int make_dirs(const char *path)          /* mkdir -p, for the data folder and its cache and saves */
{
    char tmp[1600];
    if (strlen(path) >= sizeof tmp) return -1;
    snprintf(tmp, sizeof tmp, "%s", path);
    size_t n = strlen(tmp);
    while (n > 1 && (tmp[n - 1] == '/'
#ifdef _WIN32
                     || tmp[n - 1] == '\\'
#endif
                     )) tmp[--n] = 0;
    for (size_t i = 1; i < n; i++) {
#ifdef _WIN32
        if (tmp[i] != '/' && tmp[i] != '\\') continue;
        if (i == 2 && tmp[1] == ':') continue;
#else
        if (tmp[i] != '/') continue;
#endif
        char save = tmp[i]; tmp[i] = 0;
#ifdef _WIN32
        _mkdir(tmp);
#else
        mkdir(tmp, 0755);
#endif
        tmp[i] = save;
    }
#ifdef _WIN32
    if (_mkdir(tmp) && errno != EEXIST) return -1;
#else
    if (mkdir(tmp, 0755) && errno != EEXIST) return -1;
#endif
    struct stat st;
    return stat(tmp, &st) == 0 && S_ISDIR(st.st_mode) ? 0 : -1;
}

static void pass_on(const char *name, const char *value)   /* an environment variable for the programs this one starts */
{
#ifdef _WIN32
    _putenv_s(name, value);
#else
    setenv(name, value, 1);
#endif
}

/* Under --data the saves go in the game's own folder there (shatteredlands or wakeofravager,
 * with -obsidian for the mod's);
 * without one they stay in the game folder, as they always have (dos.c's dos_saves_dir). */
static int saves_folder(const char *tag, char *dir, size_t size)   /* TAG's; 0 when its saves are in the game folder */
{
    /* (the mod's apart: the unmodded Wake of the Ravager can't read the Loader's bigger character sheets.
     * The mod's Loader knows the names: its ownsaves.py) */
    const char *saves = !strcmp(tag, "ds1") ? "shatteredlands" : !strcmp(tag, "ds1o") ? "shatteredlands-obsidian"
                      : !strcmp(tag, "ds2") ? "wakeofravager" : !strcmp(tag, "ds2o") ? "wakeofravager-obsidian" : NULL;
    if (!g_have_data || !saves) return 0;
    snprintf(dir, size, "%ssaves/%s", g_data, saves);
    return 1;
}

/* That folder made, and room in it for a few saves: 0 when a save can't be written there (the player told).
 * A game started without it lost every save made (#340). What is written to see that is a file of its own (new_file.h). */
static int saves_ready(const char *dir, const GameDesc *g, int headless)
{
    enum { ROOM = 1 << 20 };                    /* (a save has 200 KB or so, and a new one is written before the old one goes) */
    static char part[65536];
    char probe[1600], body[2200];
    int ok = !make_dirs(dir);
    if (ok) {
        NewFile f;
        snprintf(probe, sizeof probe, "%s/room", dir);
        ok = !new_file(&f, probe, 0644);
        memset(part, 'x', sizeof part);         /* (zeros take no room on some drives) */
        for (int n = 0; ok && n < ROOM; n += (int)sizeof part) {
            ssize_t got = write(f.fd, part, sizeof part);
            if (got != (ssize_t)sizeof part) { if (got >= 0) errno = ENOSPC; ok = 0; }
        }
        if (ok && to_disk(f.fd)) ok = 0;
        int why = errno;
        drop_file(&f);
        errno = why;
    }
    if (ok) return 1;
    fprintf(stderr, "[main] cannot write saves in %s: %s\n", dir, strerror(errno));
    snprintf(body, sizeof body, "This program can't write in the folder for saves. The disk is full, or the folder is locked.\n"
             "* The folder is %s.\n* Free some room or unlock it, then start again.", dir);
    tell_player(headless, g, "The game can't be saved", body, NULL);
    return 0;
}

static int setup_saves(const char *tag, int headless)      /* 0: they can't be written (said) */
{
    char dir[1500];
    if (!saves_folder(tag, dir, sizeof dir)) return 1;
    if (!saves_ready(dir, by_tag(tag), headless)) return 0;
    dos_saves_dir(dir);
    fprintf(stderr, "[main] saves in %s\n", dir);
    return 1;
}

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

static void ini_path(char *out, size_t n) { snprintf(out, n, "%sdsun.ini", g_data); }

static const char *remembered_in(const char *path, const char *tag)    /* what the dsun.ini at PATH has for TAG, if anything */
{
    static char line[PATH_ROOM + 32];
    FILE *f = fopen(path, "r");
    if (!f) return NULL;
    const char *hit = NULL;
    while (fgets(line, sizeof line, f)) {
        size_t l = strlen(line);
        if (l && line[l - 1] != '\n') {                  /* (too long to be a folder's: its end isn't a line of its own) */
            int c, more = 0;
            while ((c = fgetc(f)) != EOF && c != '\n') more = 1;
            if (more) continue;
        }
        while (l && (line[l - 1] == '\n' || line[l - 1] == '\r' || line[l - 1] == ' ')) line[--l] = 0;
        size_t t = strlen(tag);
        if (!strncmp(line, tag, t) && line[t] == '=' && line[t + 1]) { hit = line + t + 1; break; }
    }
    fclose(f);
    return hit;
}
static const char *remembered(const char *tag)         /* dsun.ini's folder for a game, if any */
{
    char path[1500]; ini_path(path, sizeof path);
    return remembered_in(path, tag);
}

static int remember(const char *tag, const char *dir);
void host_remember_window(int w, int h) { char v[32]; snprintf(v, sizeof v, "%dx%d", w, h); remember("window", v); }
void host_remember_fullscreen(int on) { remember("fullscreen", on ? "1" : "0"); }
/* The Loader's Show FPS comes as DS_FPS="1 since T" (or 0), T when its box was last clicked: F12 goes over that box until it
 * is clicked again (fpsover= in dsun.ini is what F12 went over). A plain DS_FPS=0|1 goes before all, as ever. */
static const char *loaders_fps(void) { const char *v = getenv("DS_FPS"); return v && strstr(v, " since ") ? v : NULL; }
void host_remember_fps(int on)
{
    remember("fps", on ? "1" : "0");
    if (loaders_fps()) remember("fpsover", loaders_fps());
}
static int fps_at_start(void)
{
    const char *v = getenv("DS_FPS"), *over = loaders_fps() ? remembered("fpsover") : NULL;
    if (!v || !*v || (over && !strcmp(over, v))) v = remembered("fps");
    return v && v[0] == '1';
}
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
    { const char *v = getenv("DS_SOUND_STEREO"); if (!v || !*v) v = remembered("stereo"); g_sound_stereo = !(v && v[0] == '0'); }
    { const char *v = getenv("DS_SOUND_ECHO"); if (!v || !*v) v = remembered("echo"); g_sound_echo = !(v && v[0] == '0'); }
}

static void display_settings(void)                       /* dsun.ini: window=WxH, fullscreen=0|1, scale=nearest|linear, zoom=2..5, fps=0|1; DS_WINDOW, DS_FULLSCREEN, DS_FPS over them */
{
    extern int g_window_w, g_window_h, g_fullscreen, g_scale_linear, g_zoom, g_fps;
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
    g_fps = fps_at_start();
    v = getenv("DS_FULLSCREEN");
    if (v && (v[0] == '0' || v[0] == '1')) g_fullscreen = v[0] == '1';
}

/* DS_ALLY=1 plays a ROG Ally in its Desktop mode, for a test. */
static int ally_pretended(void) { return 1; }

#ifdef _WIN32
/* A ROG Ally, by the name its maker gave it ("ROG Ally RC71L_RC71L", "ROG Ally X RC72LA"). */
static int is_ally(void)
{
    HKEY k;
    char name[128] = "";
    DWORD type = 0, size = sizeof name - 1;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\BIOS", 0, KEY_READ, &k)) return 0;
    if (RegQueryValueExA(k, "SystemProductName", NULL, &type, (BYTE *)name, &size) || type != REG_SZ) name[0] = 0;
    RegCloseKey(k);
    return strstr(name, "ROG") && strstr(name, "Ally");
}

/* Every mouse Windows knows is the Ally's own buttons (1ABE; 1B4C the Ally X's): one that was plugged in or paired
 * may be what moves. The log names them, for a report. */
static int ally_mouse_only(void)
{
    RAWINPUTDEVICELIST list[64];
    UINT n = 64, own = 0, others = 0;
    n = GetRawInputDeviceList(list, &n, sizeof list[0]);
    if (n == (UINT)-1) return 0;
    for (UINT i = 0; i < n; i++) {
        char name[256] = "";
        UINT size = sizeof name - 1;
        if (list[i].dwType != RIM_TYPEMOUSE) continue;
        if (GetRawInputDeviceInfoA(list[i].hDevice, RIDI_DEVICENAME, name, &size) == (UINT)-1) { others++; continue; }
        for (char *c = name; *c; c++) *c = (char)toupper((unsigned char)*c);
        if (strstr(name, "RDP_MOU")) continue;           /* (Windows' own for a remote desktop, always there) */
        if (strstr(name, "VID_0B05&PID_1ABE") || strstr(name, "VID_0B05&PID_1B4C")) own++;
        else { others++; fprintf(stderr, "[pad] another mouse: %.40s\n", name); }
    }
    return own && !others;
}
#endif

/* dsun.ini: controller=0|1, controllerspeed=50..200, controllerswap=0|1; DS_CONTROLLER=0|1 over the first */
static void controller_settings(void)
{
    const char *v = getenv("DS_CONTROLLER");
    if (!v || !*v) v = remembered("controller");
    g_pad_off = v && v[0] == '0';
    v = remembered("controllerspeed");
    int speed = v ? atoi(v) : 100;
    g_pad_speed = speed < 50 ? 50 : speed > 200 ? 200 : speed;
    v = remembered("controllerswap");
    g_pad_swap = v && v[0] == '1';
    v = getenv("DS_ALLY");
    if (v && v[0] == '1') g_pad_ally_mouse = ally_pretended;
#ifdef _WIN32
    else if (is_ally()) g_pad_ally_mouse = ally_mouse_only;
#endif
}

static int is_whole(const char *path)                    /* does PATH name its folder from anywhere? */
{
#ifdef _WIN32
    return (isalpha((unsigned char)path[0]) && path[1] == ':' && (path[2] == '\\' || path[2] == '/')) || (path[0] == '\\' && path[1] == '\\');
#else
    return path[0] == '/';
#endif
}

static int remember(const char *tag, const char *dir)    /* dsun.ini: this game's folder (the others' lines kept); 0: it can't be written */
{
    char path[1500], whole[PATH_ROOM]; ini_path(path, sizeof path);
    /* (a folder is kept whole: the next start may be from another folder, which "../Dark Sun" is not beside: #350) */
    if ((!strncmp(tag, "ds1", 3) || !strncmp(tag, "ds2", 3)) && !is_whole(dir) && whole_path(dir, whole, sizeof whole)) dir = whole;
    if (!ini_set(path, tag, dir)) return 0;
    if (strcmp(tag, "window") && strcmp(tag, "fullscreen") && strcmp(tag, "zoom") && strncmp(tag, "fps", 3)) fprintf(stderr, "[main] %s remembered in %s\n", dir, path);
    return 1;
}

#ifndef _WIN32
/* Storefronts name the product folder differently and may put the DOS install
 * below game/ or in a collection. Only descend into Dark Sun products. */
static int store_folder(const char *dir, const GameDesc *g, int whole, int depth, char *found, size_t size)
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
        char path[PATH_ROOM];
        if (snprintf(path, sizeof path, "%s/%s", dir, e->d_name) >= (int)sizeof path) continue;
        if (game_is_in(path, g, whole)) {
            snprintf(found, size, "%s", path);
            hit = 1;
        } else if (depth < 4) {                      /* (Steam's: four folders down in the product's, STEAM_PLACES) */
            hit = store_folder(path, g, whole, depth + 1, found, size);
        }
    }
    closedir(d);
    return hit;
}
#endif

static const char *gog_folder(const GameDesc *g, int whole)       /* the game in one of GOG's or Steam's usual places */
{
    static char buf[PATH_ROOM];
    for (int k = 0; k < 4; k++) {
    const char *name = GOG_NAMES[!strcmp(g->tag, "ds2")][k];
    if (!name) break;
    for (size_t r = 0; r < sizeof GOG_ROOTS / sizeof *GOG_ROOTS; r++) {
#ifdef _WIN32
        for (char drive = 'C'; drive <= 'H'; drive++) {
            snprintf(buf, sizeof buf, "%c:\\%s\\%s", drive, GOG_ROOTS[r], name);
            if (game_is_in(buf, g, whole)) return buf;
        }
#else
        const char *home = getenv("HOME");
        if (!home) continue;
        snprintf(buf, sizeof buf, "%s/%s/%s", home, GOG_ROOTS[r], name);
        if (game_is_in(buf, g, whole)) return buf;
#endif
    }
    }
#ifdef _WIN32
    static const char *const libraries[] = { "Program Files (x86)/Steam", "SteamLibrary" };   /* (the mod's launch.STEAM_LIBRARIES) */
    for (size_t l = 0; l < sizeof libraries / sizeof *libraries; l++)
        for (char drive = 'C'; drive <= 'H'; drive++) {
            snprintf(buf, sizeof buf, "%c:/%s/%s", drive, libraries[l], STEAM_PLACES[!strcmp(g->tag, "ds2")]);
            for (char *c = buf; *c; c++) if (*c == '/') *c = '\\';
            if (game_is_in(buf, g, whole)) return buf;
        }
#else
    const char *stores[] = { "GOG Games", "Games/Heroic", ".local/share/Steam/steamapps/common" };
    const char *home = getenv("HOME");
    for (size_t i = 0; home && i < sizeof stores / sizeof *stores; i++) {
        char dir[PATH_ROOM];
        if (snprintf(dir, sizeof dir, "%s/%s", home, stores[i]) < (int)sizeof dir &&
            store_folder(dir, g, whole, 0, buf, sizeof buf)) return buf;
    }
#endif
    return NULL;
}

/* The desktop's own window to pick a folder or a file: its path, or NULL (cancelled, or no such window here). */
static const char WHERE_IS_IT[] = "Where is Dark Sun installed? Pick the game folder with DSUN.EXE in it.";
#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#include <commdlg.h>
static const char *pick_folder(const char *title)
{
    static char path[MAX_PATH];
    CoInitialize(NULL);
    BROWSEINFOA bi = {0};
    bi.lpszTitle = title;
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    LPITEMIDLIST idl = SHBrowseForFolderA(&bi);
    if (!idl || !SHGetPathFromIDListA(idl, path)) return NULL;
    return path;
}
static const char *pick_installer(const char *title)
{
    static char path[PATH_ROOM];
    char downloads[PATH_ROOM];
    const char *home = getenv("USERPROFILE");
    OPENFILENAMEA of = { sizeof of };
    path[0] = 0;
    snprintf(downloads, sizeof downloads, "%s\\Downloads", home ? home : "");
    of.lpstrInitialDir = downloads;                      /* (one that isn't there: Windows opens on Documents) */
    of.lpstrFilter = "Installers (setup_*.exe)\0setup_*.exe\0Programs (*.exe)\0*.exe\0";
    of.lpstrFile = path;
    of.nMaxFile = sizeof path;
    of.lpstrTitle = title;
    of.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    return GetOpenFileNameA(&of) ? path : NULL;
}
#else
static const char *picked(const char *const *cmds, char *path, size_t size)     /* zenity or kdialog, when one is installed */
{
    for (; *cmds; cmds++) {
        FILE *p = popen(*cmds, "r");
        if (!p) continue;
        char *got = fgets(path, (int)size, p);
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
static const char *pick_folder(const char *title)        /* (TITLE: this program's own words, with no quote in them) */
{
    static char path[PATH_ROOM];
    char zenity[400], kdialog[400];
    snprintf(zenity, sizeof zenity, "zenity --file-selection --directory --title='%s' 2>/dev/null", title);
    snprintf(kdialog, sizeof kdialog, "kdialog --getexistingdirectory \"$HOME\" --title '%s' 2>/dev/null", title);
    return picked((const char *[]){ zenity, kdialog, NULL }, path, sizeof path);
}
static const char *pick_installer(const char *title)
{
    static char path[PATH_ROOM];
    char zenity[400], kdialog[400];
    snprintf(zenity, sizeof zenity, "zenity --file-selection --file-filter='*.exe *.EXE' --title='%s' 2>/dev/null", title);
    snprintf(kdialog, sizeof kdialog, "kdialog --getopenfilename \"$HOME\" '*.exe *.EXE' --title '%s' 2>/dev/null", title);
    return picked((const char *[]){ zenity, kdialog, NULL }, path, sizeof path);
}
#endif

static const char *game_name(const char *tag) { return strcmp(tag, "ds2") ? "Shattered Lands" : "Wake of the Ravager"; }

/* --prepare's word to RecompLauncher that the folder picked for TAG is wrong: Easy Setup opens that row again,
 * with WHY. (The inputs' ids in recomplauncher.json are the tags.) */
static void wrong_input(const char *tag, const char *why)
{
    if (!tag) return;
    printf("wrong-input %s %s\n", tag, why);
    fflush(stdout);
}

static const char *locate(const GameDesc *g)           /* the game's folder, by the search order above */
{
    char rel[64];
    snprintf(rel, sizeof rel, "game/%s", g->tag);
    const char *d = find_dir(rel);
    if (d && game_in(d) == g) return strdup(d);
    d = remembered(g->tag);
    if (d && game_in(d) == g) return strdup(d);
    d = gog_folder(g, 0);
    if (d) { remember(g->tag, d); return strdup(d); }
    return NULL;
}

/* ---- the Obsidian Edition needs both games (Daaki, 2026-12-26) ----------------
 * Whichever one is played, the mod makes pictures from the other's files. Any copy of the other game will do
 * (GOG, Steam or the original disc: only its files are read), so one this program can't play counts too: it is
 * remembered in dsun.ini on a line of its own (ds1files=, ds2files=). The mod's Loader asks for a game that is
 * missing (its dsloader/bothgames.py). DS_OTHER_GAME tells it the folder known here, and tells this program, when
 * the Loader starts it, the folder the Loader has. Only a start without the Loader is asked about here. */
static const char *other_tag(int sequel) { return sequel ? "ds1" : "ds2"; }   /* (SEQUEL: Wake of the Ravager is the one played) */
static const char *files_line(const char *tag) { return strcmp(tag, "ds2") ? "ds1files" : "ds2files"; }

static void remember_other_game(int sequel, const char *dir)
{
    const char *tag = other_tag(sequel);
    const GameDesc *g = game_in(dir);
    remember(g && !strcmp(g->tag, tag) ? tag : files_line(tag), dir);
}

static const char *other_game(int sequel)              /* the folder of the game not being played, or NULL */
{
    const char *tag = other_tag(sequel);
    char rel[64], at[PATH_ROOM];
    snprintf(rel, sizeof rel, "game/%s", tag);
    for (int place = 0; place < 3; place++) {
        const char *d = place == 0 ? find_dir(rel) : remembered(place == 1 ? tag : files_line(tag));
        if (d && copy_in(d, !sequel, at, sizeof at)) return strdup(at);
    }
    const char *d = by_tag(tag) ? gog_folder(by_tag(tag), 1) : NULL;
    if (!d) return NULL;
    /* (a folder named by the player stays, though its drive may be out now) */
    if (remembered(tag)) remember(files_line(tag), d); else remember_other_game(sequel, d);
    return strdup(d);
}

static const char *game_from_installer(const char *want);

/* The other game asked for, its folder or GOG's installer of it, and remembered; NULL when the player shows none. A wrong
 * folder is said, and it is asked again. */
static const char *ask_other_game(int sequel)
{
    static const char title[] = "Obsidian Edition needs both games";
    const char *tag = other_tag(sequel), *name = game_name(tag);
    for (;;) {
        char body[700];
        snprintf(body, sizeof body, "It takes pictures from both, whichever one you play. %s isn't found.\n"
                 "* Is it installed? Pick its folder, the one with DSUN.EXE. A GOG, Steam or original disc copy will do.\n"
                 "* Did you only download it from GOG? Pick the installer. The game's files are taken out of it, and the installer is never run.\n"
                 "* If you have neither, look in your GOG or Steam account. The two games are sold together there, so you may already own it.", name);
        int c = picker_ask(NULL, 0, title, body, "Pick folder", "Back", "Pick installer");
        fprintf(stderr, "[ask] %s: %s isn't found; %s\n", title, name, c == 0 ? "no folder shown" : c == 2 ? "an installer to pick" : "a folder to pick");
        if (c == 0) return NULL;
        if (c < 0) tell_player(0, NULL, title, body, NULL);     /* (no window of ours: SDL's box, then the folder) */
        const char *d = c == 2 ? game_from_installer(tag) : pick_folder(WHERE_IS_IT);
        char at[PATH_ROOM];
        if (!d) return NULL;
        if (copy_in(d, !sequel, at, sizeof at)) {
            remember_other_game(sequel, at);
            return strdup(at);
        }
        fprintf(stderr, "[main] %s doesn't hold %s\n", d, name);
        snprintf(body, sizeof body, "That folder doesn't hold %s.\n* Pick the one with that game's DSUN.EXE.", name);
        tell_player(0, NULL, "That isn't the game's folder", body, NULL);
    }
}

static void tell_loader(const char *other)              /* the mod's Loader told where the other game is */
{
    char whole[PATH_ROOM];
    if (other && whole_path(other, whole, sizeof whole)) pass_on("DS_OTHER_GAME", whole);
}

/* The folder the Loader has for the other game, kept: the picker says it is there from now on. */
static void keep_loaders_other_game(int sequel)
{
    const char *dir = getenv("DS_OTHER_GAME");
    if (dir && holds_copy(dir, !sequel) && !other_game(sequel)) remember_other_game(sequel, dir);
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

/* A look for a mod or in one: a drive's error is no "not there", or an old version would start itself, or be passed over, with no
 * word. AGAIN, just after a look at PATH failed: is it worth another? (Four in all.) What still can't be told then is kept in
 * g_unread, for settle_older_mod to say; not a folder that this account may not read, such as somebody else's further up. */
static char g_unread[2200];
static int again(const char *path, int *looks)
{
#ifdef _WIN32
    DWORD why = GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES ? GetLastError() : ERROR_BUSY;    /* (the C library says ENOENT to most) */
    if (why == ERROR_FILE_NOT_FOUND || why == ERROR_PATH_NOT_FOUND || why == ERROR_INVALID_NAME || why == ERROR_BAD_PATHNAME
        || why == ERROR_INVALID_DRIVE || why == ERROR_NOT_READY || why == ERROR_BAD_NETPATH || why == ERROR_BAD_NET_NAME) return 0;
    int code = (int)why;
    if (why == ERROR_ACCESS_DENIED) return 0;
#else
    int code = errno;
    if (code == ENOENT || code == ENOTDIR || code == ENAMETOOLONG || code == ELOOP || code == EACCES || code == EPERM) return 0;
#endif
    if (++*looks < 4) { SDL_Delay(50); return 1; }
    fprintf(stderr, "[main] %s can't be read (error %d)\n", path, code);
    if (!g_unread[0]) snprintf(g_unread, sizeof g_unread, "%.2199s", path);
    return 0;
}
static int look_at(const char *path, struct stat *st)
{
    int looks = 0, there;
    do there = !stat(path, st); while (!there && again(path, &looks));
    return there;
}
static int is_there(const char *path) { struct stat st; return look_at(path, &st); }
static FILE *open_text(const char *path)
{
    int looks = 0;
    FILE *f;
    do f = fopen(path, "r"); while (!f && again(path, &looks));
    return f;
}
static int really_at(const char *path, char *out, size_t size)     /* whole_path, with the same patience */
{
    int looks = 0, got;
    do got = whole_path(path, out, size); while (!got && again(path, &looks));
    return got;
}

/* The mod that came with this program: obsidian-edition beside it, with the SOURCE.txt tools/fetch_mod.sh
 * wrote (a mod the player put there has none). Never remembered: the next release brings its own.
 * With a data folder it is that folder with a Loader, SOURCE.txt or not: run where it is, it would keep the
 * player's settings and Journal beside the program, apart from the data folder's (#351). */
static const char *own_place(void)                   /* where that is, there or not */
{
    static char root[1300];
    snprintf(root, sizeof root, "%sobsidian-edition", g_base);
    return root;
}
static const char *bundled_mod(void)
{
    const char *root = own_place();
    char probe[1400];
    snprintf(probe, sizeof probe, "%s/SOURCE.txt", root);
    if (is_there(probe)) return root;
    snprintf(probe, sizeof probe, "%s/dsloader/__main__.py", root);
    return g_have_data && is_there(probe) ? root : NULL;
}
/* Are ONE and TWO the same whole path? Windows keeps the letters' case as each was typed, and doesn't look at it. */
static int same_path(const char *one, const char *two)
{
#ifdef _WIN32
    return !_stricmp(one, two);
#else
    return !strcmp(one, two);
#endif
}
static int same_place(const char *a, const char *b)
{
    char one[1300], two[1300];
    return a && b && really_at(a, one, sizeof one) && really_at(b, two, sizeof two) && same_path(one, two);
}
/* Is ROOT, however it is named, that mod? (Not by its SOURCE.txt: the mod that came with an earlier release has one too, and holds
 * the player's files.) */
static int came_with(const char *root) { return same_place(bundled_mod(), root); }

/* A mod's release unzipped in WHERE (a folder of the program's) under the zip's own name, with its Loader:
 * the newest version's, or NULL. Windows' Extract All puts the zip's folder in another of the same name, or,
 * from a download of it the browser already had, in one with " (1)" after it. */
#define MOD_ZIP "Dark-Sun-Shattered-Lands-Obsidian-Edition-"
typedef struct { char at[1300]; int v[3]; } ZipMod;
static const char *last_part(const char *path)
{
    for (const char *p = path; *p; p++) if (*p == '/' || *p == '\\') path = p + 1;
    return path;
}
static int name_version(const char *path, int v[3])       /* the version in such a folder's name, PATH's last part; 0: none */
{
    path = last_part(path);
    v[0] = v[1] = v[2] = 0;
    return !strncasecmp(path, MOD_ZIP, strlen(MOD_ZIP)) && sscanf(path + strlen(MOD_ZIP), "%d.%d.%d", &v[0], &v[1], &v[2]) >= 1;
}
static int zip_mods(const char *where, int any, ZipMod *found, int n, int room)      /* put in FOUND after its N: how many there are now. ANY: also under other names, and those that
                                                             * came with another release of this program */
{
    char dir[1100];
    int looks = 0, first = n, failed;
    snprintf(dir, sizeof dir, "%s%s", g_base, where);
    const char *place = dir[0] ? dir : ".";
    do {
        n = first;                                   /* (a list that broke off is begun again) */
        DIR *d = opendir(place);
        if ((failed = !d)) continue;
        for (struct dirent *e; errno = 0, n < room && (e = readdir(d)); ) {
            int v[3] = { 0, 0, 0 };
            int zip = !strncasecmp(e->d_name, MOD_ZIP, strlen(MOD_ZIP)) && name_version(e->d_name, v);
            if (!zip && (!any || e->d_name[0] == '.')) continue;
            int plain = zip ? (int)strcspn(e->d_name, " (") : (int)strlen(e->d_name);    /* (the name with no " (1)") */
            for (int inner = 0; inner < (any ? 4 : 2) && n < room; inner++) {
                char root[1300], probe[1400];
                struct stat st;
                int len = inner > 1 ? snprintf(root, sizeof root, "%s%s/%sobsidian-edition", dir, e->d_name, inner > 2 ? "darksun-recompiled/" : "")
                        : inner ? snprintf(root, sizeof root, "%s%s/%.*s", dir, e->d_name, plain, e->d_name)
                                : snprintf(root, sizeof root, "%s%s", dir, e->d_name);
                if (len < 0 || len >= (int)sizeof root) continue;
                snprintf(probe, sizeof probe, "%s/dsloader/__main__.py", root);
                if (!(zip && inner < 2 ? look_at(probe, &st) : !stat(probe, &st))) continue;      /* (any other folder there: a drive's that is off, say, is no concern) */
                strcpy(found[n].at, root); memcpy(found[n++].v, v, sizeof v);
                break;
            }
        }
        failed = n < room && errno;
        int why = errno;
        closedir(d);
        errno = why;
    } while (failed && again(place, &looks));
    return n;
}
static int newer(const int a[3], const int b[3]) { return a[0] != b[0] ? a[0] > b[0] : a[1] != b[1] ? a[1] > b[1] : a[2] > b[2]; }
#define ZIP_ROOM 64
static const char *unzipped_mod(const char *where)
{
    static ZipMod found[ZIP_ROOM];
    int n = zip_mods(where, 0, found, 0, ZIP_ROOM), best = 0;
    for (int i = 1; i < n; i++) if (newer(found[i].v, found[best].v)) best = i;
    return n ? found[best].at : NULL;
}

/* The version of the mod in ROOT, as its Loader has it (dsloader/__init__.py) or else its folder's name, in V; 0 when neither says one. */
static int mod_version(const char *root, int v[3])
{
    char path[1500], line[300];
    int got = 0;
    snprintf(path, sizeof path, "%s/dsloader/__init__.py", root);
    FILE *f = open_text(path);
    v[0] = v[1] = v[2] = 0;
    while (f && !got && fgets(line, sizeof line, f)) got = sscanf(line, "__version__ = \"%d.%d.%d", &v[0], &v[1], &v[2]) >= 2;
    if (f) fclose(f);
    return got || name_version(root, v);
}

/* Is the mod in ROOT an older version than the one in OWN? OLD and OURS: the two, as text. */
static int older_than(const char *root, const char *own, char old[24], char ours[24])
{
    int a[3], b[3];
    if (!own || !mod_version(root, a) || !mod_version(own, b)) return 0;
    snprintf(old, 24, "%d.%d.%d", a[0] % 1000, a[1] % 1000, a[2] % 1000);
    snprintf(ours, 24, "%d.%d.%d", b[0] % 1000, b[1] % 1000, b[2] % 1000);
    return newer(b, a);
}

static int older_than_ours(const char *root, char old[24], char ours[24]) { return older_than(root, bundled_mod(), old, ours); }

/* With a data folder the mod that came with this program runs from its copy there (bundled_mod_start). */
static const char *mod_home(void)
{
    static char home[1200];
    snprintf(home, sizeof home, "%sobsidian-edition", g_data);
    return home;
}

/* AT, a path of the player's under a mod's folder, whose own is the first ROOT characters: with each name below that as the drive has
 * it, where that is in other letters and the drive tells them apart ("named saves"; carry_mod.py finds them so too, #449). */
static const char *any_case(char *at, size_t root)
{
    struct stat st;
    for (char *name = at + root; *name == '/'; ) {
        char *end = name + 1 + strcspn(name + 1, "/"), was = *end;
        *end = 0;
        if (stat(at, &st)) {
            *name = 0;
            DIR *d = opendir(at);
            *name = '/';
            for (struct dirent *e; d && (e = readdir(d)); ) if (!strcasecmp(e->d_name, name + 1)) { memcpy(name + 1, e->d_name, strlen(e->d_name)); break; }
            if (d) closedir(d);
        }
        *end = was;
        name = end;
    }
    return at;
}

/* Does the mod in ROOT hold what they would miss in one that starts empty? And in LAST, if not NULL, when the newest of its named saves is from,
 * if that is later. (The folders in any letters: a drive that tells them apart can have two of one name, one of them empty.) */
static int has_things(const char *root, time_t *last)
{
    static const char *const THINGS[] = { "Named saves", "Named saves (Wake of the Ravager)", "Journal" };
    char at[2100];
    struct stat st;
    int any = 0;
    DIR *all = opendir(root);
    for (struct dirent *is; all && (last || !any) && (is = readdir(all)); ) {
        int i = 0;
        while (i < 3 && strcasecmp(is->d_name, THINGS[i])) i++;
        if (i == 3) continue;
        size_t folder = (size_t)snprintf(at, sizeof at, "%.1299s/%s", root, is->d_name);
        DIR *d = opendir(at);
        for (struct dirent *e; d && (e = readdir(d)); ) {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
            any = 1;
            snprintf(at + folder, sizeof at - folder, "/%s", e->d_name);
            if (last && i < 2 && !stat(at, &st) && !S_ISDIR(st.st_mode) && st.st_mtime > *last) *last = st.st_mtime;
        }
        if (d) closedir(d);
    }
    if (all) closedir(all);
    return any;
}

static int both_have(const char *one, const char *two, const char *rel)
{
    char at[2100], also[2100];
    struct stat st;
    snprintf(at, sizeof at, "%.1299s/%s", one, rel);
    snprintf(also, sizeof also, "%.1299s/%s", two, rel);
    return !stat(any_case(at, strlen(one)), &st) && !stat(any_case(also, strlen(two)), &st);
}

/* Has the mod in ROOT a map that its area editor was cut off with (areaeditrecovery.py)? It isn't copied: it says where it is to be saved,
 * which is in that folder, and that one's own editor offers it. */
static int has_unsaved_map(const char *root)
{
    static const char START[] = "area-recovery-", END[] = ".json";
    int any = 0;
    DIR *d = opendir(root);
    for (struct dirent *e; d && !any && (e = readdir(d)); ) {
        size_t n = strlen(e->d_name);
        any = n > sizeof START + sizeof END - 2 && !strncmp(e->d_name, START, sizeof START - 1) && !strcmp(e->d_name + n - (sizeof END - 1), END);
    }
    if (d) closedir(d);
    return any;
}

/* When a file that the Loader of the mod in ROOT writes for the player or for a game last changed: 0, there is none, it was never
 * played. Files' own dates alone: a folder's is new when it is moved to another computer, or a file is taken out of it. (What can't
 * be read here, such as a link to a drive that is off, is the copy's to say.) */
static time_t last_changed(const char *root)
{
    static const char *const FILES[] = { "Journal/journal.jsonl", "Journal/quests.json",
                                         "settings.json", "game.lock", "play.log", "dosbox_dicelog.conf", "dos/DSUNLOG.EXE", "dos/DSUNLOG2.EXE",
                                         "dos/RAVITEMS.GFF" };                  /* (the release has none of them) */
    time_t last = 0;
    char at[2100];
    struct stat st;
    for (size_t i = 0; i < sizeof FILES / sizeof *FILES; i++) {
        snprintf(at, sizeof at, "%s/%s", root, FILES[i]);
        if (!stat(any_case(at, strlen(root)), &st) && st.st_mtime > last) last = st.st_mtime;
    }
    has_things(root, &last);
    return last;
}

/* The I-th place a mod may be in, "" for one with none, NULL after the last: each under a developer's
 * checkout, then under the program's own folder. (Never the folder it was started from: the mod's Loader
 * is a program, and that folder may be anybody's.) The one that came with the program is last: a mod the
 * player put beside it is their choice. But one that is older than the program's own is passed over, wherever it is:
 * a player who unzipped this program beside the 2.21.7 they had got 2.21.7 from it, and was not told (2026-12-26).
 * settle_older_mod asks about those, and an older one starts only once the player has said so (declined). */
#define ZIP_PLACE 7
static const char *mod_place(size_t i)
{
    static const char *rels[] = { "mod", "darksun-obsidian-edition/obsidian-edition",
                                  "..", "../obsidian-edition", "../darksun-obsidian-edition/obsidian-edition",
                                  "../..", "../../obsidian-edition", [ZIP_PLACE] = NULL, "obsidian-edition" };   /* (NULL: a release's zip unzipped) */
    static char at[1300];
    if (i / 2 >= sizeof rels / sizeof *rels) return NULL;
    const char *rel = rels[i / 2], *zip = at;
    char old[24], ours[24];
    if (!rel) {
        if (!(zip = unzipped_mod(i % 2 ? "../" : ""))) return "";
    } else {
        const char *under = i % 2 ? g_base : checkout_root();
        if (!under) return "";
        snprintf(at, sizeof at, "%s%s", under, rel);
    }
    return older_than_ours(zip, old, ours) ? "" : zip;
}

/* ONE RULE says which mod starts: dsun.ini remembers the one that was started last, by the picker or --obsidian (mod=: its folder, or
 * OWN_MOD for the one that came with this program, wherever it runs). That one starts again. If a newer one is there, or it isn't
 * there itself, the player is told and asked (settle_older_mod), and the answer is the new last one. oldmod= is the version that
 * they chose it over: a still newer one is asked about again. (A folder after it is one that wasn't there as they chose, with their files
 * in it, maybe: the choice holds until that is back.) mod2= to mod32= are the folders of those started before it, since only
 * that line may know where they are, with the player's files in them. */
#define OWN_MOD "own"
enum { NAMED_MODS = 32 };
static const char *mod_key(int i)
{
    static char tag[16];
    snprintf(tag, sizeof tag, i > 1 ? "mod%d" : "mod", i);
    return tag;
}
static const char *named_mod(int i)                  /* the folder in the I-th of those lines, or NULL */
{
    const char *at = remembered(mod_key(i));
    return at && strcmp(at, OWN_MOD) ? at : NULL;
}
static const char *last_mod(void)                    /* the one that was started last, there or not; NULL: none that dsun.ini has */
{
    static char at[PATH_ROOM];
    const char *is = remembered(mod_key(1));
    if (!is) return NULL;
    if (strcmp(is, OWN_MOD)) snprintf(at, sizeof at, "%s", is);
    else if (bundled_mod()) return bundled_mod();
    else snprintf(at, sizeof at, "%s", own_place());        /* (gone: told_of_missing says so) */
    return at;
}

/* Has the player chosen the last one over the mod in ROOT, or over one as new, and is the one that was away then still away? */
static int has_loader(const char *root);
static int declined(const char *root)
{
    int over[3] = { 0 }, v[3];
    const char *is = remembered("oldmod"), *away = is ? strchr(is, ' ') : NULL;
    return is && sscanf(is, "%d.%d.%d", &over[0], &over[1], &over[2]) >= 2 && mod_version(root, v) && !newer(v, over) && !(away && has_loader(away + 1));
}

/* AT gets a line of its own in the dsun.ini at INI, after the first, if it has none. 0: that can't be written. */
static int name_mod(const char *ini, const char *at)
{
    int room = 0;
    for (int i = 2; i <= NAMED_MODS; i++) {
        const char *one = remembered_in(ini, mod_key(i));
        if (one && same_place(one, at)) return 1;
        if (!one && !room) room = i;
    }
    return !room || ini_set(ini, mod_key(room), at);
}

/* The mod in ROOT was started, and is the last one from now on; OVER: the version the player chose it over, or NULL. (Each line is written only
 * if the one before it was: else a folder would be forgotten, or another version start in its place, unasked.) */
static void remember_last(const char *root, const char *over)
{
    char ini[1500], at[PATH_ROOM];
    const char *is = named_mod(1);
    int own = came_with(root);
    if (is && (own || !same_place(is, root)) && (whole_path(is, at, sizeof at) || snprintf(at, sizeof at, "%s", is) > 0)) {
        ini_path(ini, sizeof ini);
        if (!name_mod(ini, at)) return;
    }
    if (own) snprintf(at, sizeof at, "%s", OWN_MOD);
    else if (!whole_path(root, at, sizeof at)) return;
    is = remembered(mod_key(1));
    if ((!is || strcmp(is, at)) && !remember(mod_key(1), at)) return;
    is = remembered("oldmod");
    if (over ? !is || strcmp(is, over) : is && strcmp(is, "none")) remember("oldmod", over ? over : "none");
    /* (played with a data folder, as from RecompLauncher: the program started without one has to know where that was) */
    if (own && g_have_data && whole_path(mod_home(), at, sizeof at)) {
        snprintf(ini, sizeof ini, "%sdsun.ini", g_base);
        name_mod(ini, at);
    }
}

/* The mod whose prepared files a start straight into it takes, with nobody to ask. */
static const char *find_mod_for(int sequel)
{
    const char *r = last_mod(), *d;
    char old[24], ours[24];
    if (r && (!older_than_ours(r, old, ours) || declined(bundled_mod())) && (d = mod_dos_dir_for(r, sequel))) return d;
    for (size_t i = 0; (r = mod_place(i)); i++) if (*r && (d = mod_dos_dir_for(r, sequel))) return d;
    return NULL;
}

/* G's Obsidian Edition is not in this copy of the program (a build made without build/<tag>o). */
static void tell_not_in_copy(int headless, const GameDesc *g)
{
    tell_player(headless, g, "Not in this copy", "This copy of Dark Sun Recompiled was made without this game's Obsidian Edition.\n"
         "* A newer Dark Sun Recompiled is needed.", NULL);
}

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
        tell_not_in_copy(headless, g1);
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
                                                     "* Install the game, or start this program with --game and its folder."
                                                   : "The Obsidian Edition needs Shattered Lands installed.\n"
                                                     "* Install the game, or start this program with --game and its folder.", NULL);
        return NULL;
    }
    if (!headless && !other_game(sequel) && !ask_other_game(sequel)) {   /* (a headless run is a test's) */
        fprintf(stderr, "[main] the Obsidian Edition not started: %s isn't found\n", game_name(other_tag(sequel)));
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
             "* Install both games, or give their folders with --ds1 and --ds2.", NULL);
        return NULL;
    }
    if (exe_size_in(ds2, ct->exe) != (long)ct->exe_size) {
        fprintf(stderr, "[main] %s has no %s of %u bytes (GOG's): the transfer utility this program was built from\n", ds2, ct->exe, ct->exe_size);
        tell_player(headless, NULL, "Unknown transfer program", "This program doesn't know the CHARTRAN.EXE in the Wake of the Ravager folder.\n"
             "* The party transfer needs the CHARTRAN.EXE from GOG's copy of the game.", NULL);
        return NULL;
    }
    g_game_dir = ds2;
    dos_mount("DSUN", ds1);
    dos_mount("RAVAGER", ds2);
    /* (with a data folder each game's saves are there, and the roster the utility writes goes there: #342) */
    char saves1[1500], saves2[1500];
    if (saves_folder("ds1", saves1, sizeof saves1) && saves_folder("ds2", saves2, sizeof saves2)) {
        if (!saves_ready(saves1, NULL, headless) || !saves_ready(saves2, NULL, headless)) return NULL;
        dos_mount_saves("DSUN", saves1);
        dos_mount_saves("RAVAGER", saves2);
        dos_saves_dir(saves2);                       /* (C:'s root is the sequel's folder too) */
        fprintf(stderr, "[main] saves in %s and %s\n", saves1, saves2);
    }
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
static int has_loader(const char *root)
{
    char probe[PATH_ROOM + 32];
    snprintf(probe, sizeof probe, "%s/dsloader/__main__.py", root);
    return *root && is_there(probe);
}
/* The folders around the program's own where mods are looked for under any name: Windows' Extract All puts each zip's folder in one of its
 * own, and docs/PLAYING.md has each release in one (three up, only those under their zip's name). In FOUND, after its N. */
static int mods_around(ZipMod *found, int n)
{
    static const char *const AROUND[] = { "", "../", "../../", "../../../" };
    for (int i = 0; i < 4; i++) n = zip_mods(AROUND[i], i < 3, found, n, ZIP_ROOM);
    return n;
}
static const char *find_mod_root(void)      /* the mod's folder with its Loader (dsloader), or NULL: the last one, or a newer one (settle_older_mod asks) */
{
    static char best[1300];
    static ZipMod around[ZIP_ROOM];
    char one[24], two[24];
    const char *r;
    best[0] = 0;
    for (size_t i = 0; (r = mod_place(i)); i++)
        if (strlen(r) < sizeof best && has_loader(r) && (!best[0] || older_than(best, r, one, two))) strcpy(best, r);
    for (int i = 2; i <= NAMED_MODS; i++) {
        char at[PATH_ROOM];
        snprintf(at, sizeof at, "%s", (r = named_mod(i)) ? r : "");
        if (best[0] && strlen(at) < sizeof best && has_loader(at) && older_than(best, at, one, two)) strcpy(best, at);
    }
    /* (a newer one under a name of the player's own, #448. Not another release's of this program, which has a SOURCE.txt: it is made for that one) */
    for (int i = 0, n = best[0] ? mods_around(around, 0) : 0; i < n; i++) {
        char probe[1400];
        snprintf(probe, sizeof probe, "%.1299s/SOURCE.txt", around[i].at);
        if (older_than(best, around[i].at, one, two) && !is_there(probe) && !same_place(around[i].at, mod_home())) strcpy(best, around[i].at);
    }
    r = last_mod();
    if (r && strlen(r) < sizeof best && has_loader(r) && !(best[0] && older_than(r, best, one, two) && !declined(best))) strcpy(best, r);
    return best[0] ? best : NULL;
}

/* That mod started: WHAT is "ds1", "ds2" or "transfer"; the exit code. */
static int start_bundled(const char *what, const char *ds1, const char *ds2, int headless)
{
    char log[1200], saves[1500];
    snprintf(log, sizeof log, "%sloader.log", g_data);
    for (int sequel = 0; sequel < 2; sequel++) {     /* (now: the Loader copies saves there before it starts the game) */
        const char *tag = sequel ? "ds2o" : "ds1o";
        if (strcmp(what, "transfer") && strncmp(what, tag, 3)) continue;
        if (saves_folder(tag, saves, sizeof saves) && !saves_ready(saves, by_tag(tag), headless)) return 1;
    }
    return bundled_mod_start(what, bundled_mod(), mod_home(), ds1, ds2, log, by_tag(!strcmp(what, "ds2") ? "ds2o" : "ds1o"), headless);
}

/* The folder the mod in ROOT runs from: with a data folder, the one that came with this program from its copy there. */
static int runs_from(const char *root, char *out, size_t size)
{
    if (g_have_data && came_with(root)) return snprintf(out, size, "%s", mod_home()) > 0;
    return really_at(root, out, size);
}

/* The line of tools/carry_mod.py's note for the folder OLDER with that VERSION in it: both, since the player may unzip another there
 * and play on in it. (No path has a "//", but a name may have a line's end.) */
static void note_line(const char *older, const char *version, char *line, size_t size)
{
    size_t n = (size_t)snprintf(line, size, "%s ", version);
    for (; *older && n + 3 < size; older++) if (*older == '\n') { line[n++] = '/'; line[n++] = '/'; } else line[n++] = *older;
    line[n] = 0;
}

/* Has the NOTE of tools/carry_mod.py a line for the folder OLDER with that VERSION in it, or with NULL, any? */
static int is_noted(const char *note, const char *older, const char *version)
{
    char line[1400], own[1400];
    int done = 0;
    note_line(older, version ? version : "", own, sizeof own);
    FILE *f = open_text(note);
    while (f && !done && fgets(line, sizeof line, f)) {
        size_t n = strcspn(line, "\n");              /* (one cut off as it was written is none, nor with a zero after it) */
        const char *is = version ? line : memchr(line, ' ', n);
        int whole = line[n] && is && n - (size_t)(is - line) == strlen(own);
        line[n] = 0;
        done = whole && same_path(is, own);
    }
    if (f) fclose(f);
    return done;
}

/* Was the area editor's test of a map cut short in the mod in ROOT? The player's own saves wait there then, and only its Loader puts them back. */
static int has_saves_to_put_back(const char *root)
{
    char at[2100];
    struct stat st;
    snprintf(at, sizeof at, "%.1299s/area-test-saves/saves.json", root);
    return !stat(any_case(at, strlen(root)), &st);
}

/* Another mod than the one that is to start: its folder and version, whether it was the last one started, or is as new as the one to
 * start, and when it was last played (last_changed), which is told to the player and decides nothing. */
typedef struct { char at[1300], version[24]; int v[3], last, same; time_t changed; } OlderMod;
/* The mods that may hold the player's files, around the program's folder, that NOTE doesn't have, in FOUND: those older than the one in
 * ROOT, which is to start, and those as new with a Journal or saves in them. How many; the one started last, LAST, is first, whatever NOTE
 * has (it was played since), then the one changed last. One with saves of the player's to put back counts too, noted or not. Those around it
 * (mods_around), and all that would start without the question if they were newer: the places of mod_place, and those named in dsun.ini; EVERY 0: those named alone. Not the one in TO, where it runs. One that came with this program, or another
 * release of it, counts only once it was played. */
static int older_mods(const char *root, const char *to, const char *note, const char *last, int every, OlderMod *found, char ours[24])
{
    static const char *const OTHERS[] = { "obsidian-edition", "mod", "..", "../obsidian-edition", "../darksun-obsidian-edition/obsidian-edition", "../..", "../../obsidian-edition" };
    static ZipMod all[ZIP_ROOM];
    char here_now[1300] = "";
    int many = 0, n = 0;
    if (!really_at(to, here_now, sizeof here_now)) here_now[0] = 0;
    for (int i = 1; i <= NAMED_MODS; i++) {
        const char *named = named_mod(i);
        if (named && strlen(named) < sizeof all[0].at) strcpy(all[many++].at, named);
    }
    if (every && g_have_data) strcpy(all[many++].at, mod_home());
    for (size_t i = 0; every && i < sizeof OTHERS / sizeof *OTHERS; i++) {
        char probe[1400];
        snprintf(all[many].at, sizeof all[many].at, "%s%s", g_base, OTHERS[i]);
        snprintf(probe, sizeof probe, "%s/dsloader/__main__.py", all[many].at);
        many += is_there(probe);
    }
    if (every) many = mods_around(all, many);
    for (int i = 0; i < many; i++) {
        OlderMod one;
        char probe[1400];
        int here = 0, known = 0;
        /* (Windows gives a whole path to a folder that isn't there too: one that dsun.ini names, its drive off, was asked about by its name's version) */
        if (!really_at(all[i].at, one.at, sizeof one.at) || same_path(one.at, here_now) || !is_there(one.at)) continue;
        /* (its version, if it can't be read, is in the name it has here, which may be a link) */
        one.same = 0;
        if (!older_than(one.at, root, one.version, ours) && !older_than(all[i].at, root, one.version, ours)) {
            one.same = mod_version(one.at, one.v) && !older_than(root, one.at, ours, one.version) && (has_things(one.at, NULL) || has_saves_to_put_back(one.at));
            if (!one.same) continue;                 /* (a newer one is told of by itself; an empty one has nothing to miss) */
            snprintf(one.version, sizeof one.version, "%s", ours);
        }
        one.last = last && same_place(last, one.at);
        if (!one.last && is_noted(note, one.at, one.version) && !has_saves_to_put_back(one.at)) continue;
        for (int k = 0; k < n; k++) known |= same_path(found[k].at, one.at);
        if (known) continue;
        sscanf(one.version, "%d.%d.%d", &one.v[0], &one.v[1], &one.v[2]);
        one.changed = last_changed(one.at);
        snprintf(probe, sizeof probe, "%s/SOURCE.txt", one.at);
        if (!one.changed && is_there(probe)) continue;
        while (here < n && (found[here].last != one.last ? found[here].last : found[here].changed != one.changed ? found[here].changed > one.changed : !newer(one.v, found[here].v))) here++;
        memmove(found + here + 1, found + here, (size_t)(n++ - here) * sizeof *found);
        found[here] = one;
    }
    return n;
}

/* What is the player's in the mod IT copied to TO, where ROOT, the program's own, runs (tools/carry_mod.py): NULL, and it is; or the
 * mod's folder to start in its place, "" for none. The N mods OTHERS, which the player didn't pick, are noted with it, so that
 * they aren't asked about again. ASKED: there was a window to ask in. WHOLE: all is copied. The last one is copied though it is noted: it was played since.
 * FRESH: nothing is copied, and IT is noted with the others (Start fresh; Daaki, 2027-01-01). */
static const char *carry_older_mod(const OlderMod *it, const OlderMod *others, int n, const char *root, const char *to, const char *note, const GameDesc *g, int asked, int fresh, int *whole)
{
    static char done_line[ZIP_ROOM + 1][2800];       /* (in hex: the note is compared byte for byte, whatever the code page) */
    const char *args[2 * ZIP_ROOM + 12] = { "--from", it->at, "--to", to };
    char body[900], line[1400];
    int k = 4, own = came_with(root);
    if (g_have_data && own) { args[k++] = "--mod"; args[k++] = root; }
    for (int i = -1; i < n; i++) {
        const OlderMod *one = i < 0 ? it : &others[i];
        char *hex = done_line[i + 1];
        if (i >= 0 && same_path(one->at, it->at)) continue;
        note_line(one->at, one->version, line, sizeof line);
        hex[0] = 0;
        for (size_t c = 0; line[c]; c++) snprintf(hex + 2 * c, 3, "%02x", (unsigned char)line[c]);
        args[k++] = "--done"; args[k++] = hex;
    }
    int before = is_noted(note, it->at, it->version);
    if (fresh) args[k++] = "--fresh";
    else if (before) args[k++] = "--again";
    args[k] = args[k + 1] = NULL;
    int failed = run_loader_tool("carry_mod.py", args);
    *whole = 0;
    if (fresh) {                      /* (not noted: they play all the same, and the next start asks again) */
        *whole = !failed;
        return NULL;
    }
    if (failed == 5) {                               /* (a drive that is off, which a link in the old one leads to, say; or another account's folder) */
        static const char title[] = "Some of your files can't be reached";
        snprintf(body, sizeof body, "%s has files on a drive that isn't connected, or in a locked folder.\n"
                 "* Connect the drive or unlock the folder, then try again.\n"
                 "* Start anyway copies the rest and plays without them. The next start asks again.\n"
                 "* If the drive is gone for good, remove the link to it.\n* The folder is %.300s.", it->version, it->at);
        fprintf(stderr, "[say] %s: %s\n", title, body);
        if (!asked || picker_tell(g ? g->title : NULL, g != NULL, title, body, "Start anyway") != 1) return "";
        args[k] = "--rest";                          /* (a drive that is gone must not keep them from playing) */
        failed = run_loader_tool("carry_mod.py", args);
        if (failed == 5) return NULL;
    }
    if ((*whole = !failed || (!before && is_noted(note, it->at, it->version)))) return NULL;    /* (or it was stopped after its last step: the next start won't ask) */
    if (failed == 3) {                               /* (the older one's own saves are still to be put back: #396) */
        snprintf(body, sizeof body, "An area test in %s was cut short, so your saves aren't back yet. %s starts now and puts them back.\n"
                 "* Then close it, start this program again and choose once more.", it->version, it->version);
        tell_player(!asked, g, "The old version has to finish first", body, NULL);
        return it->at;
    }
    if (failed == 4) {
        snprintf(body, sizeof body, "%s is still open, or another program is using its files. Your files aren't copied yet.\n"
                 "* Close %s and its game, then try again.", it->version, it->version);
        tell_player(!asked, g, "Close the old version first", body, NULL);
        return "";
    }
    if (failed == 6) snprintf(body, sizeof body, "One of your folders in the new version is a link to the same folder in %s, so your files weren't copied. %s starts this time.\n"
                 "* Remove that link, then start this program again to copy your files.\n* The folder is %.300s.", it->version, it->version, to);
    else snprintf(body, sizeof body, "The disk may be full, or a folder may be locked. %s starts this time, with your files as they were.\n"
             "* Free some room or unlock the folder, then start this program again.\n* The folder is %.300s.", it->version, to);
    tell_player(!asked, g, "Your files couldn't be copied", body, log_path());    /* (it says which link or file) */
    return it->at;
}

static const char *said_changed(const OlderMod *older, char *said, size_t size)
{
    static const char MONTHS[][4] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    const struct tm *day = older->changed ? localtime(&older->changed) : NULL;
    if (day) snprintf(said, size, "%s, last played %s %d, %d", older->version, MONTHS[day->tm_mon % 12], day->tm_mday, day->tm_year + 1900);
    else snprintf(said, size, "%s, no saves or options in it", older->version);
    return said;
}

/* Which of the N mods FOUND is the player's (Daaki, 2026-12-26: a date or a version picked the wrong one): its place there, -1 for Back, or N for Start fresh.
 * THINGS: the box's heading. OURS: the version to start, EMPTY: with nothing of the player's in it. ASKED 0: there was no window to ask in, and it is the first. */
static int which_older_mod(const OlderMod *found, int n, const char *ours, int empty, const char *things, const GameDesc *g, int *asked)
{
    static char said[ZIP_ROOM][60];
    PickEntry e[ZIP_ROOM];
    char body[500], why[200];
    for (int i = 0; i < n; i++) empty &= !found[i].same;
    for (int i = 0; i < n; i++) e[i] = (PickEntry){ said_changed(&found[i], said[i], sizeof said[i]), found[i].at, 0, 0 };
    if (empty) snprintf(why, sizeof why, "This version is new, so it has none of your options, Journal entries, named saves or maps yet.");
    else snprintf(why, sizeof why, "You have %d other copies of the Obsidian Edition. Your options, Journal, named saves or maps may be in them.", n);
    snprintf(body, sizeof body, "%s\n"
             "Click the version you want to copy them from. That is usually the one you played last.\n"
             "* Start fresh: %s starts with nothing copied.\n"
             "* Nothing is removed from your %s.", why, ours, empty ? "old versions" : "other copies");
    int c = picker_list(g ? g->title : NULL, g != NULL, things, body, e, n, "Start fresh");
    *asked = c >= -1;
    return *asked ? c : 0;
}

/* Is the one started last, LAST, which may hold the player's files, not there: its drive is off, say, or it was moved? */
static int is_missing(const char *last)
{
    char probe[PATH_ROOM + 32];
    snprintf(probe, sizeof probe, "%s/dos", last);
    return !has_loader(last) && !is_there(probe) && !g_unread[0];
}

/* Is the mod at AT one of LAST's name, in a place that dsun.ini has no line for? */
static int maybe_moved(const char *at, const char *last)
{
    int known = strcmp(last_part(at), last_part(last));
    for (int i = 1; i <= NAMED_MODS && !known; i++) known = named_mod(i) && same_place(named_mod(i), at);
    return !known;
}

/* That said. ROOT, which is to start in its place, or one of the N mods FOUND may be LAST itself, as the whole games folder was moved: only
 * the player can tell. 0: they want Back; -1: there was no window to say it in. */
static int told_of_missing(const char *last, const char *root, const char *ours, const OlderMod *found, int n, const GameDesc *g)
{
    static const char title[] = "The version you played last isn't there";
    char body[1200];
    char there[PATH_ROOM];
    const char *moved = !came_with(root) && maybe_moved(root, last) ? root : NULL, *back = strcmp(last, own_place()) ? "If it's on a drive that isn't connected, connect it and try again."
                                                                : "It came with this program. If you moved the folder, put it back and try again.";
    for (int i = 0; i < n && !moved; i++) if (maybe_moved(found[i].at, last)) moved = found[i].at;
    if (moved) snprintf(body, sizeof body, "Your options, Journal and named saves may be in a folder that isn't there now.\n"
                        "* There is a folder of the same name in another place. If you moved it there, choose Start anyway, and %s.\n"
                        "* If not, put the missing folder back or connect its drive. Then try again.\n* The folder found is %.300s.\n* The missing folder is %.300s.",
                        moved == root ? "it starts with your files" : "the next question is about it",
                        whole_path(moved, there, sizeof there) ? there : moved, last);
    else snprintf(body, sizeof body, "Your options, Journal and named saves may be in a folder that isn't there now.\n* %s\n"
                  "* Start anyway plays %s without them. You are asked about them once the folder is back.\n* The folder is %.300s.", back, ours, last);
    fprintf(stderr, "[main] the mod started last isn't there: %s\n[say] %s\n", last, body);
    int c = picker_tell(g ? g->title : NULL, g != NULL, title, body, "Start anyway");
    return c < 0 ? -1 : c;
}

/* The folder that the mod IT is started from: the program's own, played where it runs, is started as that. */
static const char *starts_from(const OlderMod *it)
{
    return g_have_data && (came_with(it->at) || same_place(it->at, mod_home())) ? bundled_mod() : it->at;
}

/* IT has saves of the player's to put back: the game's folder has a map's test's until then. So it starts before anything else is asked, copied
 * or played, also if the player was asked about it before. 1: it is to start; 0: Back; -1: there was no window to say it in. */
static int ask_to_finish(const OlderMod *it, const GameDesc *g)
{
    char body[900];
    snprintf(body, sizeof body, "An area test in %s was cut short. The game has the saves from that test for now. Yours are safe in that version's folder.\n"
             "* %s: %s starts and puts your saves back. Then close it and start this program again.\n"
             "* The folder is %.300s.", it->version, it->same ? "Other one" : "Old version", it->version, it->at);
    fprintf(stderr, "[main] a map's test was cut short in %s\n[say] %s\n", it->at, body);
    return picker_ask(g ? g->title : NULL, g != NULL, "Your saves aren't back yet", body, it->same ? "Other one" : "Old version", "Back", NULL);
}

/* The mod in ROOT is about to start (find_mod_root). If it isn't the one started last, or others are there that may hold the player's
 * options, Journal and named saves, they are told and asked. Of several the player picks one; then they say
 * whether to play it or the one in ROOT, which gets what is the player's in it (carry_older_mod). That is noted once every file is
 * there, and only then is ROOT the last one: until then each start asks. If it is
 * the other one, that is the last one from now on. Start fresh, in either box, plays the one in ROOT with nothing copied, and all the others
 * are noted, so that they aren't asked about again. The mod's folder to start, or NULL for none: the
 * player's choice, or FAILED. */
static const char *settle_older_mod(const char *root, const GameDesc *g, int *failed)
{
    static OlderMod found[ZIP_ROOM];
    static char start[1300];
    char ours[24], old[24], note[1400], to[1300], last[PATH_ROOM] = "", over[PATH_ROOM + 32] = "", body[1700], things[60], kept[600] = "";
    const char *title = g ? g->title : NULL, *is = last_mod();
    int n = 0, asked = 1, sure = 1, v[3], own = root && came_with(root);
    *failed = 0;
    if (is) snprintf(last, sizeof last, "%s", is);
    int again = root && is && same_place(root, last);     /* (it was the last one too) */
    if (root && !older_than_ours(root, old, ours) && mod_version(root, v) && runs_from(root, to, sizeof to)) {
        snprintf(ours, sizeof ours, "%d.%d.%d", v[0] % 1000, v[1] % 1000, v[2] % 1000);
        snprintf(note, sizeof note, "%s/carried-over.txt", to);
        snprintf(over, sizeof over, "%s", ours);
        int away = is && !again && is_missing(last);
        if (is && came_with(last) && !runs_from(last, last, sizeof last)) last[0] = 0;
        n = older_mods(root, to, note, again || !is ? NULL : last, own || !again || !has_things(root, NULL), found, ours);
        if (away) {
            int c = told_of_missing(last, root, ours, found, n, g);
            if (!c) return NULL;
            sure = c > 0;
            snprintf(over, sizeof over, "%s %s", ours, last);
        }
    }
    if (g_unread[0]) {                               /* (what is there can't be told: an older one with the player's files, maybe) */
        snprintf(body, sizeof body, "This program looks for your older versions in the folder below, but the drive failed.\n"
                 "* Check the drive, then try again.\n"
                 "* Start anyway plays with what was found. The next start looks again.\n* The folder is %.300s.", g_unread);
        g_unread[0] = 0;
        int c = picker_tell(title, g != NULL, "A folder can't be read", body, "Start anyway");
        if (c != 1) { *failed = c < 0; return NULL; }
        sure = 0;
    }
    if (!n) {
        if (root && !again && sure) remember_last(root, NULL);
        return root;
    }
    for (int i = 0; i < n; i++) fprintf(stderr, "[main] the Obsidian Edition %s is to start; %s is in %s\n", ours, found[i].version, found[i].at);
    for (int i = 0; i < n; i++) if (has_saves_to_put_back(found[i].at)) {
        int c = ask_to_finish(&found[i], g);
        if (c < 0) break;                            /* (no window: carry_mod.py won't copy from it) */
        if (c) snprintf(start, sizeof start, "%.1299s", starts_from(&found[i]));
        return c ? start : NULL;
    }
    snprintf(things, sizeof things, "Copy your things into %s", ours);     /* (what the question is about: not which one to play) */
    int empty = !both_have(to, to, "settings.json") && !has_things(to, NULL);
    int which = n > 1 ? which_older_mod(found, n, ours, empty, things, g, &asked) : 0;
    if (which < 0) return NULL;
    int fresh = which == n;
    const OlderMod *it = &found[fresh ? 0 : which];
    /* (played without a data folder: it is this very one, and with one it can't run where it is) */
    int here = g_have_data && came_with(it->at);
    const char *which_is = own ? "This program came with" : again ? "You last played" : "The newest one here is";
    if (has_things(to, NULL)) snprintf(kept, sizeof kept, "* What is already in %s stays. If both have a file, the copy gets \"Older version\" before its name.\n", ours);
    else if (both_have(it->at, to, "settings.json")) snprintf(kept, sizeof kept, "* %s has options already, and those stay. The old ones are kept beside them.\n", ours);
    if (is_noted(note, it->at, it->version) && both_have(it->at, to, "Journal/journal.jsonl"))    /* (played again since: each Journal numbers its lines, and the saves have the numbers) */
        snprintf(kept + strlen(kept), sizeof kept - strlen(kept), "* New entries in %s's Journal won't show in %s's Journal. They are kept in a file beside it.\n", it->version, ours);
    if (has_unsaved_map(it->at))
        snprintf(kept + strlen(kept), sizeof kept - strlen(kept), "* A map of yours in %s isn't saved yet. To keep it, open the area editor there once more.\n", it->same ? "that folder" : it->version);
    if (it->same) snprintf(body, sizeof body, "%s Obsidian Edition %s. You also have it in another folder, with a Journal or saves in it.\n"
             "* Copy: your options, Journal, named saves and maps in that folder are copied first.\n"
             "* Start fresh: this one starts with nothing copied.\n%s%s"
             "* That folder stays as it is. It is %.300s.", which_is, ours, here ? "" : "* Other one: that one starts, now and next time.\n", kept, it->at);
    else snprintf(body, sizeof body, "%s Obsidian Edition %s. You %s %s.\n"
             "* New version: your options, Journal, named saves and maps are copied first.\n%s"
             "* Start fresh: %s starts with nothing copied.\n"
             "* Old version: %s starts, now and next time.\n"
             "* The old folder stays as it is. A game saved in %s may not load in %s.", which_is, ours, it->last ? "last played" : "also have", it->version, kept, ours, it->version, ours, it->version);
    const char *labels[4] = { it->same ? "Copy" : "New version", "Start fresh" };      /* (the buttons' letters have no figures) */
    int k = 2, c = 1;
    if (!here) labels[k++] = it->same ? "Other one" : "Old version";
    labels[k++] = "Back";
    if (!fresh) {
        fprintf(stderr, "[say] %s\n", body);
        c = picker_ask_of(title, g != NULL, things, body, labels, k);
        fresh = c == 1;
    }
    if (c == k - 1) return NULL;
    snprintf(start, sizeof start, "%.1299s", starts_from(it));
    if (c == 2) { remember_last(start, over); return start; }
    int whole;
    const char *instead = carry_older_mod(it, found, asked ? n : 0, root, to, note, g, c >= 0, fresh, &whole);    /* (nobody to ask: the others are asked about yet) */
    *failed = instead && !*instead;
    if (whole && sure && (asked || it->last)) remember_last(root, NULL);
    if (whole && fresh && !own) {                     /* (with files of the player's in ROOT only the folders named there are looked at: they may take the note out to copy later) */
        char ini[1500];
        ini_path(ini, sizeof ini);
        for (int i = 0; i < n && name_mod(ini, found[i].at); i++) {}
    }
    return !instead ? root : *instead ? start : NULL;                        /* (carry_mod.py has written the note) */
}

static void tell_no_game(int headless)                   /* the folder given holds neither game (moved, or another) */
{
    tell_player(headless, NULL, "That isn't the game's folder", "The folder given with --game has no DSUN.EXE this program knows.\n"
                "* It knows the ones GOG sells: Shattered Lands and Wake of the Ravager.\n"
                "* Give the folder with DSUN.EXE in it.", NULL);
}

/* --game-ds1 and --game-ds2 (RecompLauncher's two folders): is DIR's game the one asked for (TAG, or NULL for
 * either)? Both folders hold a DSUN.EXE, all RecompLauncher can look for, and one picked for the other
 * started the wrong game under the right one's name (#339). A folder with no game in it is said elsewhere. */
static int right_game(const char *dir, const char *tag)
{
    const GameDesc *g = tag ? game_in(dir) : NULL;
    return !g || !strcmp(g->tag, tag);
}

/* --obsidian: the game in GAME_DIR with that mod; the exit code. */
static int play_obsidian(const char *game_dir, int headless)
{
    const GameDesc *g = game_in(game_dir);
    int sequel = g && !strcmp(g->tag, "ds2");
    if (!g || (!sequel && strcmp(g->tag, "ds1"))) {
        fprintf(stderr, "[main] no game to start: none known in %s\n", game_dir);
        tell_no_game(headless);
        return 1;
    }
    const char *root = find_mod_root();              /* (the one that the picker starts) */
    if (!root) {
        fprintf(stderr, "[main] no Obsidian Edition came with this program (%sobsidian-edition)\n", g_base);
        tell_player(headless, g, "The Obsidian Edition is missing", "Its folder, obsidian-edition, isn't beside this program.\n"
                    "* Unzip the release again, whole.", NULL);
        return 1;
    }
    int failed = 0;
    const char *use = headless ? root : settle_older_mod(root, g, &failed);
    if (!use) return failed;                         /* (0: Back) */
    const char *other = other_game(sequel);
    tell_loader(other);
    if (!g_have_data || !came_with(use)) {           /* (the program's own folder: the mod runs where it is) */
        return !loader_start(use, sequel, game_dir, by_tag(sequel ? "ds2o" : "ds1o"));
    }
    char one[PATH_ROOM], two[PATH_ROOM] = "";
    snprintf(one, sizeof one, "%s", game_dir);
    if (other) snprintf(two, sizeof two, "%s", other);
    return start_bundled(g->tag, sequel ? (two[0] ? two : NULL) : one, sequel ? one : (two[0] ? two : NULL), headless);
}

/* The picker's line that a newer version is out: asked for once a run, unless dsun.ini's newversion=0 (the line's Stop
 * telling me). Not with a data folder: that is a launcher's start, and the launcher brings new versions itself. The mod's Loader
 * has the same line in its window. DS_NEW_RELEASE tells it that the player has seen this one (1) or wants none (0). */
#define NEWS_SAID "DS_NEW_RELEASE"
static void no_more_news(void)
{
    remember("newversion", "0");
    pass_on(NEWS_SAID, "0");
    g_pick_news = NULL;
}
static void ask_for_news(void)
{
    static PickNews news = { new_release_known, new_release_open, no_more_news, 0 };
    const char *v = remembered("newversion");
    if (v && v[0] == '0') { pass_on(NEWS_SAID, "0"); return; }
    if (g_have_data) return;
    g_pick_news = &news;
    ask_new_release();
}

/* A game from GOG's installer, which is never run (Daaki, 2026-12-30: a computer may run no installers without an
 * administrator): the player picks the file they downloaded and a place, and the game goes there in a folder of its own,
 * under GOG's name for it. Any of the two games' installers will do, whichever game was clicked. The game's folder,
 * or NULL (cancelled, or said why not). WANT: only this game's installer will do; NULL: either. */
static const char *game_from_installer(const char *want)
{
    const char *why, *picked_file = pick_installer("Pick the installer that you downloaded from GOG");
    if (!picked_file) return NULL;
    char installer[PATH_ROOM], title[120], folder[PATH_ROOM + 80], said[1200], body[PATH_ROOM + 200];
    snprintf(installer, sizeof installer, "%s", picked_file);
    const char *tag = installer_game(installer, &why);
    if (!tag) { tell_player(0, NULL, "That installer can't be used", why, NULL); return NULL; }
    if (want && strcmp(tag, want)) {
        snprintf(body, sizeof body, "It holds %s.\n* Pick the installer of %s.", game_name(tag), game_name(want));
        tell_player(0, NULL, "That is the other game's installer", body, NULL);
        return NULL;
    }
    const GameDesc *g = by_tag(tag);
    snprintf(title, sizeof title, "Where should %s go? It gets a new folder in the one you pick.", game_name(tag));
    const char *place = pick_folder(title);
    if (!place) return NULL;
    size_t n = strlen(place);
    snprintf(folder, sizeof folder, "%s%s%s", place, n && strchr("/\\", place[n - 1]) ? "" : SDL_GetPlatform()[0] == 'W' ? "\\" : "/",
             GOG_NAMES[!strcmp(tag, "ds2")][0]);
    if (game_in(folder) == g) {                          /* (never over a game, which has the player's saves) */
        snprintf(body, sizeof body, "%s is already in the folder you picked, so nothing was unpacked.\n* It will be played from %s.", game_name(tag), folder);
        tell_player(0, NULL, "The game is already there", body, NULL);
        return strdup(folder);
    }
    if (!unpack_installer(g, installer, folder, said, sizeof said)) {
        tell_player(0, NULL, "The game wasn't unpacked", said, NULL);
        return NULL;
    }
    return strdup(folder);
}

/* A game that isn't found, clicked: its folder, asked for, or its files from GOG's installer. NULL: neither (Back). */
static const char *ask_for_game(int sequel, int mod)
{
    static const char body[] = "* Is it installed? Pick its folder, the one with DSUN.EXE.\n"
                               "* Did you only download it from GOG? Pick the installer. The game's files are taken out of it, "
                               "and the installer is never run.";
    int c = picker_ask(sequel ? "Dark Sun: Wake of the Ravager" : "Dark Sun: Shattered Lands", mod, "This game isn't found yet", body,
                       "Pick folder", "Back", "Pick installer");
    if (c == 0) return NULL;
    if (c == 2) return game_from_installer(NULL);
    const char *d = pick_folder(WHERE_IS_IT);            /* (or no window of ours) */
    return d ? strdup(d) : NULL;
}

/* Does the mod's Loader find the other game where this program doesn't: in its settings, or beside the game played
 * (tools/find_other_game.py)? MOD: the folder whose Loader will run. When it can't be told, yes: the Loader asks for it. */
#define OTHER_NOT_FOUND 3
static int loader_finds_other(const char *mod, const char *played)
{
    const char *args[] = { mod, played, NULL };
    int code = run_loader_tool("find_other_game.py", args);
    fprintf(stderr, "[main] the other game: the Loader %s\n", code == OTHER_NOT_FOUND ? "doesn't find it either" : code ? "can't be asked now" : "finds it");
    return code != OTHER_NOT_FOUND;
}

/* The start-up picker's choices, always all four (each game, with the Obsidian Edition or as GOG
 * ships it) and the party transfer when both games are there: one that can't start yet says why,
 * and clicking it asks for the game's folder or says where the mod must be. The mod goes through
 * its Loader (loader_start). The last choice is lit at the next start (dsun.ini's pick=). */
static const GameDesc *pick_and_start(const GameDesc **found, const char **dirs, int n)
{
    static const char SL[] = "Dark Sun: Shattered Lands", WR[] = "Dark Sun: Wake of the Ravager";
    ask_for_news();
    for (;;) {
        const char *dir[2] = { NULL, NULL };            /* each game's folder: Shattered Lands, Wake of the Ravager */
        for (int i = 0; i < n; i++) dir[!strcmp(found[i]->tag, "ds2")] = dirs[i];
        const char *root = find_mod_root();
        int bundled = g_have_data && root && came_with(root);
        const char *ready_root = bundled ? mod_home() : root;   /* (where the mod's prepared files are) */
        /* (the game each one with the mod needs beside it) */
        const char *other[2] = { dir[1] && holds_copy(dir[1], 1) ? dir[1] : other_game(0),
                                 dir[0] && holds_copy(dir[0], 0) ? dir[0] : other_game(1) };
        /* (an older mod than the program's own, in a folder of the player's: said, or nothing would say it) */
        char old[24], ours[24], version[100] = "The whole mod: kits, outfits, shadows, dust";
        if (root && !came_with(root) && older_than_ours(root, old, ours))
            snprintf(version, sizeof version, "Version %s. This program came with %s", old, ours);
        PickEntry e[6]; int k = 0;
        for (int sequel = 0; sequel < 2; sequel++) {     /* 0, 1: the mod's; 2, 3: the plain games */
            const GameDesc *o = by_tag(sequel ? "ds2o" : "ds1o");
            int ready = dir[sequel] && o && root;
            e[k++] = (PickEntry){ sequel ? WR : SL,
                !dir[sequel] ? (sequel ? "Not found yet: click to show where Wake of the Ravager is"
                                       : "Not found yet: click to show where Shattered Lands is")
                : !o ? "This program was built without it"
                : !root ? "The mod's folder is missing: click to see what to do"
                : !other[sequel] ? (sequel ? "Needs Shattered Lands too, which isn't found yet"
                                           : "Needs Wake of the Ravager too, which isn't found yet")
                : version, 1,
                !ready ? PICK_PLAIN : game_built(o, mod_dos_dir_for(ready_root, sequel), dir[sequel]) ? PICK_LAUNCH : PICK_BUILD };
        }
        for (int sequel = 0; sequel < 2; sequel++)
            e[k++] = (PickEntry){ sequel ? WR : SL,
                dir[sequel] ? "As the game ships, without the mod"
                            : (sequel ? "Not found yet: click to show where Wake of the Ravager is"
                                      : "Not found yet: click to show where Shattered Lands is"), 0,
                !dir[sequel] ? PICK_PLAIN : game_built(by_tag(sequel ? "ds2" : "ds1"), NULL, dir[sequel]) ? PICK_LAUNCH : PICK_BUILD };
        /* The party transfer: with the Obsidian Edition its Loader's (loader_transfer), which carries the
         * mod's items, kits and specs (not a weapon a spell made: Codex's review); SSI's own (CHARTRAN) knows only the original game's items and turns the mod's
         * into money bags, so with the mod there it is the second choice, said so. */
        int mod_ct = -1, plain_ct = -1;
        if (dir[0] && dir[1] && root) {
            mod_ct = k;
            e[k++] = (PickEntry){ "Obsidian Loader", "The mod's Loader: keeps mod items, kits and chosen weapons", 1, PICK_TRANSFER };
        }
        if (dir[0] && dir[1] && by_tag("ct")) {
            plain_ct = k;
            e[k++] = (PickEntry){ "SSI transfer", mod_ct >= 0 ? "SSI's utility: original items only. Mod items are lost."
                                                                  : "From Shattered Lands to Wake of the Ravager", 0, PICK_TRANSFER };
        }
        const char *last = remembered("pick");
        int lit = last ? atoi(last) : 0;
        if (lit < 0 || lit >= k) lit = 0;
        int rebuild = 0;
        int id = picker_choose(e, k, lit, &rebuild);
        new_release_forget();                            /* (an answer known by now stays, for the picker's next time up) */
        if (g_pick_news && g_pick_news->shown) pass_on(NEWS_SAID, "1");
        if (id < 0) { fprintf(stderr, "[main] nothing chosen: the program ends\n"); return NULL; }   /* (closed, or Escape) */
        char num[16]; snprintf(num, sizeof num, "%d", id); remember("pick", num);
        if (rebuild > 0 && id < 4) game_rebuild_next(by_tag(id < 2 ? (id & 1 ? "ds2o" : "ds1o") : (id & 1 ? "ds2" : "ds1")));
        if (id == plain_ct) return transfer_setup(NULL, NULL, 0);
        if (root && (id == mod_ct || (id < 2 && dir[id & 1] && by_tag(id & 1 ? "ds2o" : "ds1o")))) {
            int failed;                                  /* (said) */
            const char *use = settle_older_mod(root, id == mod_ct ? NULL : by_tag(id & 1 ? "ds2" : "ds1"), &failed);
            if (!use && rebuild < 0) return NULL;        /* (nobody can choose again: it would go round for ever) */
            if (!use) continue;
            if (use != root) { root = use; bundled = g_have_data && came_with(use); }
        }
        if (id == mod_ct) {                              /* (then the picker again, the sequel with the mod lit) */
            if (bundled ? !start_bundled("transfer", dir[0], dir[1], 0) : loader_transfer(root, dir[0], dir[1])) remember("pick", "1");
            continue;
        }
        int sequel = id & 1, mod = id < 2;
        if (!dir[sequel]) {                              /* the game's folder, asked for */
            const char *d = ask_for_game(sequel, mod);
            if (!d) continue;
            const GameDesc *g = game_in(d);
            if (!g || !strcmp(g->tag, "ct")) {
                char msg[300];
                fprintf(stderr, "[main] %s has no DSUN.EXE this program knows\n", d);
                snprintf(msg, sizeof msg, "The folder you picked has no DSUN.EXE this program knows.\n* Pick the game folder of %s, the one with DSUN.EXE.", sequel ? WR : SL);
                tell_player(0, NULL, "That isn't the game's folder", msg, NULL);
                continue;
            }
            remember(g->tag, d);
            if (n < 8) { found[n] = g; dirs[n++] = d; }
            continue;                                    /* (the picker again, with the game found) */
        }
        if (!mod) { g_game_dir = dir[sequel]; return by_tag(sequel ? "ds2" : "ds1"); }
        if (!by_tag(sequel ? "ds2o" : "ds1o")) {
            tell_not_in_copy(0, by_tag(sequel ? "ds2" : "ds1"));
            continue;
        }
        if (!root) {
            tell_player(0, NULL, "The mod's folder wasn't found", checkout_root()
                 ? "Dark Sun Recompiled looks for the Obsidian Edition in and beside its own folder.\n"
                   "* Put this program's folder inside the mod's obsidian-edition folder, or beside it. Then start this program again."
                 : "The Obsidian Edition comes with this program, in a folder named obsidian-edition. That folder is missing.\n"
                   "* Unzip the release again, whole, into a new folder, and start the program there.", NULL);
            continue;
        }
        if (!other[sequel]) {                            /* (asked for here, where GOG's installer will do too: the Loader takes a folder alone) */
            char at[PATH_ROOM];
            snprintf(at, sizeof at, "%s/dsloader/bothgames.py", ready_root);
            if (!loader_finds_other(is_there(at) ? ready_root : root, dir[sequel])) {
                other[sequel] = ask_other_game(sequel);
                if (!other[sequel] && rebuild < 0) return NULL;     /* (as above: nobody can choose again) */
                if (!other[sequel]) continue;
            }
        }
        tell_loader(other[sequel]);                      /* (one not found: the Loader looks further, and asks) */
        if (bundled) exit(start_bundled(sequel ? "ds2" : "ds1", sequel ? other[1] : dir[0], sequel ? dir[1] : other[0], 0));
        if (!getenv("DS_NO_LOADER") && loader_start(root, sequel, dir[sequel], by_tag(sequel ? "ds2o" : "ds1o"))) exit(0);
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
             "* Install Dark Sun, or put the game beside this program in game/ds1 (Shattered Lands) or game/ds2 (Wake of the Ravager).\n"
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
/* The log on Windows: dsun.log beside dsun.exe (or, with --data / RECOMPLAUNCHER_DATA, in the
 * data folder), whatever folder the program was started from (a shortcut's or the Loader's), with
 * the last run's kept as dsun-previous.log (the picker's start of the mod is one run, the game the
 * Loader starts is the next). Not buffered: Windows' C library has no line buffering (_IOLBF
 * buffers whole blocks), so a program that died at once left an empty log (issue #49).
 * %TEMP%\dsun.log when the program's folder can't be written. */
static char g_log_path[1500];
const char *log_path(void) { return g_log_path[0] ? g_log_path : NULL; }
static void open_log(void)
{
    char dir[1400];
    if (g_have_data) snprintf(dir, sizeof dir, "%s", g_data);
    else {
        DWORD n = GetModuleFileNameA(NULL, dir, sizeof dir);
        char *slash = n && n < sizeof dir ? strrchr(dir, '\\') : NULL;
        if (slash) slash[1] = 0; else dir[0] = 0;
    }
    char old[1500];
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
void log_move_to(const char *name)
{
    if (!g_log_path[0]) return;
    char to[1500];
    snprintf(to, sizeof to, "%s", g_log_path);
    char *slash = strrchr(to, '\\'), *fwd = strrchr(to, '/');
    if (fwd && (!slash || fwd > slash)) slash = fwd;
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
#else
/* With a data folder the log is a file there too (RecompLauncher's crash reports look there),
 * with the start before kept as dsun-previous.log as on Windows. Without one it stays stderr,
 * as it always has been on Linux. */
static char g_log_path[1500];
const char *log_path(void) { return g_log_path[0] ? g_log_path : NULL; }   /* (NULL: the terminal's, or the Loader's file) */
static void open_log(void)
{
    if (!g_have_data) return;
    char path[1500], old[1500];
    snprintf(path, sizeof path, "%sdsun.log", g_data);
    snprintf(old, sizeof old, "%sdsun-previous.log", g_data);
    rename(path, old);
    if (!freopen(path, "w", stderr)) { fprintf(stderr, "[main] cannot write %s: %s\n", path, strerror(errno)); return; }
    setvbuf(stderr, NULL, _IONBF, 0);
    snprintf(g_log_path, sizeof g_log_path, "%s", path);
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
    for (int fd; (fd = open("/dev/null", O_RDWR)) >= 0; ) if (fd > 2) { close(fd); break; }      /* (started with them closed: a save would get what is said) */
#endif
    int headless = 0;
    double seconds = 0;
    const char *shots = NULL, *input = NULL, *wav = NULL;
    int transfer = 0; const char *ds1 = NULL, *ds2 = NULL, *mod = NULL;
    int build_only = 0, rebuild = 0, prepare = 0, obsidian = 0;
    const char *data_arg = NULL;
    const char *prep_games[32], *prep_tags[32]; int n_prep_games = 0;
    const char *want_tag = NULL;                 /* (--game-ds1, --game-ds2: the game that folder must hold) */
    for (int i = 1; i < argc; i++) {
        const char *dir = !strcmp(argv[i], "--game") && i + 1 < argc ? argv[++i] : !strncmp(argv[i], "--game=", 7) ? argv[i] + 7
                        : !strncmp(argv[i], "--game-ds1=", 11) || !strncmp(argv[i], "--game-ds2=", 11) ? argv[i] + 11 : NULL;
        if (dir) {
            g_game_dir = dir;
            want_tag = strncmp(argv[i], "--game-ds", 9) ? NULL : argv[i][9] == '1' ? "ds1" : "ds2";
            if (n_prep_games < (int)(sizeof prep_games / sizeof *prep_games)) { prep_tags[n_prep_games] = want_tag; prep_games[n_prep_games++] = dir; }
        }
        else if (!strcmp(argv[i], "--data") && i + 1 < argc) data_arg = argv[++i];
        else if (!strncmp(argv[i], "--data=", 7)) data_arg = argv[i] + 7;
        else if (!strcmp(argv[i], "--prepare")) prepare = 1;
        else if (!strcmp(argv[i], "--obsidian")) obsidian = 1;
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
    { char *b = SDL_GetBasePath(); if (b) { host_from_utf8(g_base, sizeof g_base, b); SDL_free(b); } }   /* (UTF-8, and every file call here isn't: #346) */
    if (!g_base[0]) {                        /* (its files would be looked for in the current folder, which may be anybody's) */
        fprintf(stderr, "[main] this program can't tell which folder it is in: %s\n", SDL_GetError());
        return 1;
    }
    { const char *dir = data_arg && data_arg[0] ? data_arg : getenv("RECOMPLAUNCHER_DATA");
      if (dir && dir[0]) {
          set_data_dir(dir);
          g_have_data = 1;
          if (make_dirs(g_data)) fprintf(stderr, "[main] cannot make %s: %s\n", g_data, strerror(errno));
          /* (whole: the Loader and the program it starts run in other folders) */
#ifdef _WIN32
          { char whole[1000]; if (_fullpath(whole, g_data, sizeof whole)) set_data_dir(whole); }
#else
          { char *whole = realpath(g_data, NULL); if (whole) { set_data_dir(whole); free(whole); } }
#endif
          char cache[1500]; snprintf(cache, sizeof cache, "%scache", g_data);
          make_dirs(cache);
          /* the mod's Loader, and the program it starts, use the same folder and its saves */
          char saves[1500]; snprintf(saves, sizeof saves, "%ssaves", g_data);
          pass_on("RECOMPLAUNCHER_DATA", g_data);
          pass_on("DS_LOADER_SAVES", saves);
      } else snprintf(g_data, sizeof g_data, "%s", g_base);
    }
    if (!prepare) {
#ifdef _WIN32
        open_log();                          /* no terminal: the log goes to a file */
        g_crt_filter = SetUnhandledExceptionFilter(unhandled);
        { ULONG keep = 64 << 10; SetThreadStackGuarantee(&keep); }   /* (room for unhandled() after a stack overflow) */
#else
        open_log();
#endif
    }
    g_release_version = release_version();
    fprintf(stderr, "[main] Dark Sun Recompiled %s\n", g_release_version ? g_release_version : "(not a release)");
    games_init();
    if (prepare) {
        if (!n_prep_games) {
            fprintf(stderr, "No game folder given: use --prepare --game=DIR.\n");
            return 1;
        }
        for (int i = 0; i < n_prep_games; i++) {
            const char *dir = prep_games[i];
            const GameDesc *g = dir[0] ? game_in(dir) : NULL;
            if (!g) {
                wrong_input(prep_tags[i], "This folder has no DSUN.EXE this program knows.");
                fprintf(stderr, "Can't build from %s: it is not a Dark Sun game folder (the one with DSUN.EXE).\n", dir);
                return 1;
            }
            if (!right_game(dir, prep_tags[i])) {
                char why[200];
                snprintf(why, sizeof why, "This folder holds %s, not %s.", game_name(g->tag), game_name(prep_tags[i]));
                wrong_input(prep_tags[i], why);
                fprintf(stderr, "Can't build from %s: %s\n", dir, why);
                return 1;
            }
            g_game = g;
            if (!setup_saves(g->tag, headless)) return 1;
            if (prepare_game(g, dir)) return 1;
            if (g_have_data) remember(g->tag, dir);   /* (each game's Loader finds the other: the party transfer) */
        }
        return 0;
    }
    controller_settings();
    { const char *l = getenv("DS_LOG"); if (!l) l = remembered("log");
      g_log_full = l && !strcmp(l, "full");
      if (g_log_full) fprintf(stderr, "[main] the full log (log=full): every line, no limit per place\n"); }
    if (g_game_dir && !right_game(g_game_dir, want_tag)) {
        char body[400];
        const char *other = game_in(g_game_dir)->tag;
        fprintf(stderr, "[main] %s holds %s, not %s\n", g_game_dir, game_name(other), game_name(want_tag));
        snprintf(body, sizeof body, "The folder given for %s holds %s.\n* Give the folder of %s, the one with DSUN.EXE.",
                 game_name(want_tag), game_name(other), game_name(want_tag));
        tell_player(headless, by_tag(want_tag), "That is the other game's folder", body, NULL);
        return 1;
    }
    if (obsidian && g_game_dir) return play_obsidian(g_game_dir, headless);
    if (transfer) g_game = transfer_setup(ds1, ds2, headless);
    else if (mod) g_game = mod_setup(mod, headless);
    else if (g_game_dir) {
        g_game = game_in(g_game_dir);
        if (!g_game) tell_no_game(headless);
    } else g_game = choose_game(headless);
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
              tell_not_in_copy(headless, g_game);
              return 1;
          }
          g_game = by_tag("ds2o");
          fprintf(stderr, "[main] Wake of the Ravager's Obsidian Edition: the mod's files from %s\n", g_cd_dir);
      }
      if (g_cd_dir && g_game->variant[0] && !headless) keep_loaders_other_game(!strcmp(g_game->tag, "ds2o"));
    }
    if (build_only && !loader_told(0)) return 1;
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
              && !game_built(other, NULL, other_dir))
              g_build_both_offer = sequel ? "Shattered Lands" : "Wake of the Ravager";
          g_game = build_module(g_game, headless, rebuild, &mine);
          /* (Not now: the Loader wrote a crash report for an exit code of 1, mod issue 2121. --build-only keeps it: 0 is "built" there) */
          if (!g_game) return g_build_not_now && !build_only ? 0 : 1;
          if (g_build_both_chosen) return build_other(g_game, other, other_dir, headless, argv[0]);
          /* its image.bin is the module's own: one from another --build folder (another release of
           * the helper) would not match the code it runs */
          if (g_build_dir && strcmp(g_build_dir, mine))
              fprintf(stderr, "[main] %s: the build beside its module (%s), not %s\n", g_game->tag, mine, g_build_dir);
          g_build_dir = strdup(mine);
      } else if (rebuild) fprintf(stderr, "[main] %s is linked into this program: --rebuild does nothing (tools/build_all.sh)\n", g_game->tag);
      if (build_only) { fprintf(stderr, "[main] %s is built\n", g_game->title); return 0; } }
    if (!loader_told(1)) return 1;               /* (a game built already, which nothing was asked about) */
    if (loader_files_wait() < 0) return 1;       /* (the Loader has said why, or its window was closed) */
    { extern const char *g_cd_dir; hd2d_areas(g_game, g_game_dir, g_game->variant[0] ? g_cd_dir : NULL, headless); }   /* (after the Loader: it writes the files they are cut from) */
    if (!setup_saves(g_game->tag, headless)) return 1;
    char build_rel[64], cd_rel[1500];
    if (!g_build_dir) {
        snprintf(build_rel, sizeof build_rel, "build/%s", g_game->build);
        g_build_dir = find_dir(build_rel);
        if (!g_build_dir) { fprintf(stderr, "cannot find %s (the folder with image.bin from tools/build_image.py)\n", build_rel); return 1; }
    }
    { extern const char *g_cd_dir, *g_disc_dir; extern int g_disc_drive;
      int beside = g_cd_dir && !strcmp(g_game->tag, "ds2o");   /* (the mod's folder on D:, the CD on F:) */
      if ((!g_cd_dir || beside) && g_game->cd_sub[0]) {
          extern int iso_unpacked(const char *);
          snprintf(cd_rel, sizeof cd_rel, "%s/%s", g_game_dir, g_game->cd_sub);
          /* (with a data folder it is unpacked there, but one the game folder has already is read where it is) */
          if (g_have_data && !iso_unpacked(cd_rel)) snprintf(cd_rel, sizeof cd_rel, "%scache/%s", g_data, g_game->tag);
          /* the CD's files: if they are not unpacked yet (or an unpacking stopped part-way), they
           * are now, from GOG's image (once; a few seconds) */
          extern int iso_prepare(const char *, const char *);
          char gog[1200]; snprintf(gog, sizeof gog, "%s/game.gog", g_game_dir);
          int cd = iso_prepare(gog, cd_rel);
          if (cd < 0) {
              /* The unpacking failed (iso.c's lines in the log say at which file). The game would
               * start all the same, without its CD: no music, the CD's speech and scenes missing,
               * and no word of why. The player is told what to put right instead; the next start
               * unpacks again. */
              char body[2200];                /* (the folder by name: with a data folder it isn't the game's, #349) */
              snprintf(body, sizeof body, "The files of the game's CD couldn't be written: the disk is full, or the folder is locked.\n"
                       "* The folder is %s.\n* Free 100 MB there or unlock it, then start the game again.", cd_rel);
              tell_player(headless, g_game, "The CD couldn't be unpacked",
                          cd == -2 ? body
                                   : "The game's CD image, game.gog in the game's folder, is damaged or not all there.\n"
                                     "* Reinstall the game, then start it again.", NULL);
              return 1;
          }
          if (!cd) fprintf(stderr, "[main] no %s and no game.gog: the CD's files are missing\n", cd_rel);
          else if (beside) { g_disc_dir = cd_rel; g_disc_drive = 5; fprintf(stderr, "[main] the CD's files on F: from %s\n", cd_rel); }
          else g_cd_dir = cd_rel;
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
    code_names_setup(g_cpu);                    /* the overlays' code to its names, their room the game's */
    if (g_game->tsr_cs) hide_tsr_sig(g_cpu);    /* (before bios_init's name for the Loader) */
    bios_init(g_cpu);
    dos_init(g_cpu);
    panel_colors_start(g_cpu);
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
    /* the guest's memory, past it the XMS pool (bios.c), and past that the overlays' code (code_names.h) */
    cpu->mem = calloc(1, MEM_SIZE + (size_t)XMS_KB * 1024 + MEM_SIZE);
    { extern void code_names_reset(void); code_names_reset(); }
    return cpu->mem ? 0 : -1;
}
