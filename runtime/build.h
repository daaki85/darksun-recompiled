/* build.h - the games' modules and their builder (build.c), for main.c. */
#ifndef DS_BUILD_H
#define DS_BUILD_H
#include "runtime.h"

const char *checkout_root(void);                /* a developer's checkout, its folder with a separator at the end; NULL for a release (build.c) */
extern char g_base[1024];                       /* the folder the program is in (main.c) */
extern char g_data[1024];                       /* where dsun.ini, build/ and the log go: --data or RECOMPLAUNCHER_DATA, else g_base (main.c) */
extern const GameDesc *g_games[32];             /* the games this program can start (main.c) */
extern int g_ngames;

void games_init(void);                          /* g_games: those linked in, those built, stand-ins for the rest */
const GameDesc *build_module(const GameDesc *g, int headless, int force, const char **selected_dir);   /* the game ready, or NULL (said why) */
/* --prepare (RecompLauncher's Easy Setup): build G from GAME_DIR without a window, printing
 * `progress <0-1> <text>` lines, or print that it is already built. 0 when ready. */
int prepare_game(const GameDesc *g, const char *game_dir);
/* Is G built and current, so that starting it launches it at once (the picker's Launch, Daaki
 * 2026-12-08)? MOD_DOS: the mod's prepared folder, for its helper and patched game, or NULL; GAME_DIR:
 * the game's folder, for a translation's text, or NULL. The same test as the start's (slot_matches),
 * but a best guess all the same: the start checks again and asks to build when a file has changed. */
int game_built(const GameDesc *g, const char *mod_dos, const char *game_dir);
/* The release's own Python when it can show the Loader's window (it has tkinter), whole path, else NULL. */
const char *bundled_loader_python(void);
/* A Python tool of the builder's folder (tools/TOOL) run with that Python (else the system's) and ARGS, a
 * NULL-ended list, with no console, and waited for: its exit code, -1 when it could not start. */
int run_loader_tool(const char *tool, const char *const *args);
/* Which game GOG's installer INSTALLER holds, "ds1" or "ds2"; NULL: neither, or it can't be opened, and WHY is a message's text. */
const char *installer_game(const char *installer, const char **why);
/* G's files taken out of INSTALLER, which isn't run, into FOLDER, a new one, with a window that shows how far it is.
 * 0: they aren't, and WHY says it. */
int unpack_installer(const GameDesc *g, const char *installer, const char *folder, char *why, size_t nwhy);
/* Ask whether a newer release of this program is out (new_release.h), with the release's own Python and its own
 * version (builder/version.txt). Not in a developer's checkout, nor in a release with either missing. */
void ask_new_release(void);
/* This release's number, "0.3.8", read from builder/version.txt; NULL in a developer's checkout or with the file missing. */
const char *release_version(void);
void game_rebuild_next(const GameDesc *g);       /* the picker's Rebuild: G's next start builds it again */
const char *box_text(const char *text);         /* a message box's text, its lines broken where SDL won't */
int ask(int headless, const GameDesc *g, const char *text, const char *no);   /* build G now? (1), NO (0), both games (2); headless: 1 */

/* Build both (Daaki, 2026-12-07): the build question's third button builds this game and the other
 * one, and starts neither. main.c sets the offer (the other game is there to build) and reads the
 * choice; --build-yes answers Build it without asking (the Loader's second build). With the
 * Obsidian Edition, the Loader makes the other game's files, so the program ends with
 * BUILD_OTHER_EXIT after the first build and the Loader starts the second (--build-only --build-yes). */
#define BUILD_OTHER_EXIT 75
extern const char *g_build_both_offer;          /* the other game's name, or NULL: no Build both button */
extern int g_build_both_chosen, g_build_yes;
extern int g_build_not_now;                     /* Not now was the answer: the player's choice, no failure (exit code 0) */
int build_other(const GameDesc *game, const GameDesc *other, const char *other_dir, int headless, const char *argv0);
void tell_player(int headless, const GameDesc *g, const char *title, const char *body, const char *log);   /* a message: titled, the game named, a log to show */
const char *log_path(void);   /* this run's own log file, for tell_player (main.c): NULL but on Windows */

#endif
