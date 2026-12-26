/* dsun.ini's writing: one line changed, every other line the player's as it was (main.c reads the file; tests/ini_file.c). */
#ifndef DS_INI_FILE_H
#define DS_INI_FILE_H
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#endif

#define INI_HEAD "# Dark Sun Recompiled:"             /* (how the program's own first line begins) */

/* TAG=VALUE in the file at PATH, in the place of its line when it has one (the first is the one read; a second
 * goes), else at the end. 0 when the file could not be read or written: it is then left as it was. The new file is
 * written beside the old and takes its place once whole: on a full disk every setting was lost. The whole file is
 * held, however long: a table of 24 lines once dropped the settings past it, and the player's own # lines went at
 * every write (a setting put aside with a # was gone when the window closed). */
static int ini_set(const char *path, const char *tag, const char *value)
{
    char *old = NULL;
    size_t n = 0;
    FILE *f = fopen(path, "r");
    if (f) {
        size_t room = 0, got;
        do {
            if (n + 1 >= room) {
                char *more = realloc(old, room = room ? room * 2 : 4096);
                if (!more) { free(old); fclose(f); return 0; }
                old = more;
            }
            got = fread(old + n, 1, room - n - 1, f);
            n += got;
        } while (got);
        int bad = ferror(f);
        fclose(f);
        if (bad) { free(old); return 0; }
        old[n] = 0;
    } else if (errno != ENOENT) return 0;         /* (there, but not to be read) */
    char fresh[1600];
    int len = snprintf(fresh, sizeof fresh, "%s.new", path);
    f = NULL;
    if (len > 0 && len < (int)sizeof fresh) {
        remove(fresh);                            /* (one that a stop left, or a link: what it leads to stays as it is) */
        f = fopen(fresh, "w");
    }
    if (!f) { free(old); return 0; }
    fprintf(f, INI_HEAD " where each game is, and the display (window=WxH, fullscreen=0|1, scale=nearest|linear, zoom=2..5); edit or delete freely\n");
    size_t t = strlen(tag);
    int done = 0;
    for (char *line = old, *next; line && *line; line = next) {
        /* (each on a line of its own: the last of a file edited by hand often has no line end, and the
         *  next one written ran on from it: "mt32roms=C:\MT32window=960x540", both lost) */
        next = line + strcspn(line, "\n");
        if (*next) *next++ = 0;
        if (!strncmp(line, INI_HEAD, strlen(INI_HEAD))) continue;
        if (strncmp(line, tag, t) || line[t] != '=') fprintf(f, "%s\n", line);
        else if (!done++) fprintf(f, "%s=%s\n", tag, value);
    }
    if (!done) fprintf(f, "%s=%s\n", tag, value);
    free(old);
    int ok = !ferror(f);
    if (fclose(f)) ok = 0;
#ifdef _WIN32
    ok = ok && MoveFileExA(fresh, path, MOVEFILE_REPLACE_EXISTING);   /* (its rename takes no name that is there) */
#else
    ok = ok && !rename(fresh, path);
#endif
    if (!ok) remove(fresh);
    return ok;
}
#endif
