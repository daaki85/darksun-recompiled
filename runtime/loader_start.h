/* The picker's Obsidian Edition handed to the mod's Loader (loader_start.c). */
#ifndef LOADER_START_H
#define LOADER_START_H
#include "runtime.h"

/* Start the Loader in ROOT (the mod's folder) for the game in GAME_DIR (SEQUEL: Wake of the Ravager's),
 * naming this program. 1: the Loader has the game (or one is already running, said to the player);
 * 0: it could not start (said), and the mod's game OG starts without it. */
int loader_start(const char *root, int sequel, const char *game_dir, const GameDesc *og);

#ifdef _WIN32
void log_move_to(const char *name);   /* main.c: the picker's log moved aside, as the Loader's game writes dsun.log */
#endif

#endif
