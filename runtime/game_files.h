/* game_files.h - a game's files in a folder: finding one by name, and whether a folder holds a whole copy of a game. */
#ifndef GAME_FILES_H
#define GAME_FILES_H
#include <stddef.h>

#define PATH_ROOM 4200   /* room for a folder's name and a file's: Linux takes 4,096, and a game may be deep down (#420) */

/* PATH: the file NAME in DIR in whatever case the folder has it. Of several that differ by their case, one with
 * something in it, as it is spelt here first (build_game.py's find, the Loader's find_file). 0: DIR has none; a folder
 * of that name isn't it. */
int file_in(const char *dir, const char *name, char *path, size_t size);

/* DIR holds a copy of Shattered Lands (SEQUEL: of Wake of the Ravager) that the mod can take pictures from, any
 * edition of it. */
int holds_copy(const char *dir, int sequel);

/* Where Steam has each game, under its library's folder (the mod's launch.STEAM_SERIES, STEAM_SL and STEAM_WOTR). */
extern const char *const STEAM_PLACES[2];

/* The same for DIR, one a player may have chosen: itself, where Steam has the game when DIR is one of the folders above
 * (its "Browse local files" opens the product's, four up), or a folder in it. Which, in PATH. 0: none of them. */
int copy_in(const char *dir, int sequel, char *path, size_t size);

#endif
