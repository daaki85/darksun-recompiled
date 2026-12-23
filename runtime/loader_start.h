/* The picker's Obsidian Edition handed to the mod's Loader (loader_start.c). */
#ifndef LOADER_START_H
#define LOADER_START_H
#include "runtime.h"

/* Start the Loader in ROOT (the mod's folder) for the game in GAME_DIR (SEQUEL: Wake of the Ravager's),
 * naming this program. 1: the Loader has the game (or one is already running, said to the player);
 * 0: it could not start (said), and the mod's game OG starts without it. */
int loader_start(const char *root, int sequel, const char *game_dir, const GameDesc *og);

/* The Loader's party transfer (`dsloader transfer`) from Shattered Lands in SL_DIR to Wake of the
 * Ravager in WOTR_DIR, waited for: SSI's own transfer (CHARTRAN) turns the mod's items into money bags.
 * 1: it ran (the player may have chosen no save); 0: the Loader could not start (said to the player). */
int loader_transfer(const char *root, const char *sl_dir, const char *wotr_dir);

/* The Obsidian Edition that came with this program (MOD), run from its copy in the data folder (HOME) and
 * waited for (tools/start_mod.py): WHAT is "ds1", "ds2" or "transfer", DS1 and DS2 the games' folders
 * (NULL: not known), LOG the file the Loader's words go to. 0, or 1 when it stopped with an error (said). */
int bundled_mod_start(const char *what, const char *mod, const char *home, const char *ds1, const char *ds2,
                      const char *log, const GameDesc *og, int headless);

/* A path made whole into OUT (the Loader, and the next start, run from other folders); 0 if it can't be. */
int whole_path(const char *rel, char *out, size_t size);

#ifdef _WIN32
void log_move_to(const char *name);   /* main.c: the picker's log moved aside, as the Loader's game writes dsun.log */
#endif

#endif
