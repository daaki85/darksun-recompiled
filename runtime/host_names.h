/* host_names.h: a file's name between SDL's UTF-8 and this program's own file calls (host_names.c). */
#ifndef HOST_NAMES_H
#define HOST_NAMES_H
#include <stddef.h>

/* On Windows the command line, the environment and the narrow file calls (fopen, stat, CreateProcessA) are in
 * the system's code page, and SDL's names (SDL_GetBasePath, SDL_RWFromFile) are UTF-8: the two differ in every
 * letter outside ASCII, as in C:\Games\Café or a user name. On Linux they are the same bytes. */
void host_from_utf8(char *out, size_t size, const char *utf8);   /* SDL's name as the file calls take it */
char *host_to_utf8(const char *name);                            /* a name of the file calls as SDL takes it (SDL_free it) */

#endif
