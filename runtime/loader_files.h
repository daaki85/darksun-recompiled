/* The mod's files, still being made by the Obsidian Edition's Loader as this program asks its build question and
 * builds the game (loader_files.c). */
#ifndef LOADER_FILES_H
#define LOADER_FILES_H

/* 1: made (or no Loader is making any); 0: being made; -1: they won't be, so the game can't start. */
int loader_files(void);

/* loader_files' answer once it is no longer 0. */
int loader_files_wait(void);

#endif
