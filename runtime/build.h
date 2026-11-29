/* build.h - the games' modules and their builder (build.c), for main.c. */
#ifndef DS_BUILD_H
#define DS_BUILD_H
#include "runtime.h"

extern char g_base[1024];                       /* the folder the program is in (main.c) */
extern const GameDesc *g_games[32];             /* the games this program can start (main.c) */
extern int g_ngames;

void games_init(void);                          /* g_games: those linked in, those built, stand-ins for the rest */
const char *module_dir(const char *tag);        /* the build folder with this game's module, or NULL */
const GameDesc *build_module(const GameDesc *g, int headless, int force);   /* the game ready, or NULL (said why) */
const char *box_text(const char *text);         /* a message box's text, its lines broken where SDL won't */
int ask(int headless, const char *text);        /* OK (1) or Cancel (0); headless: OK */
void say(int headless, const char *text);       /* a message, in a box unless headless (main.c) */

#endif
