/* dsun.ini's writing: one line changed, every other line the player's as it was (main.c reads the file; tests/ini_file.c). */
#ifndef DS_INI_FILE_H
#define DS_INI_FILE_H
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "new_file.h"

#define INI_HEAD "# Dark Sun Recompiled:"             /* (how the program's own first line begins) */

/* TAG=VALUE in the file at PATH, in the place of its line when it has one (the first is the one read; a second
 * goes), else at the end. 0 when the file could not be read or written: it is then left as it was. The new file is
 * written beside the old and takes its place once whole: on a full disk every setting was lost; read anew when another
 * program (a second game) changed the old one meanwhile: that one's line was lost. The whole file is
 * held, however long: a table of 24 lines once dropped the settings past it, and the player's own # lines went at
 * every write (a setting put aside with a # was gone when the window closed). */
static int ini_once(const char *path, const char *tag, const char *value)      /* -1: another program changed it meanwhile */
{
    struct stat st;
    Mark was;
    int there = look(path, &st);
    if (there < 0 || (there && mark(path, &was))) return 0;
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
    NewFile fresh;
    int fd = new_file(&fresh, path, there ? st.st_mode & 0777 : 0644) ? -1 : dup(fresh.fd);
#ifdef _WIN32
    if (fd >= 0) _setmode(fd, _O_TEXT);           /* (its lines end as Windows' do) */
#endif
    if (fd < 0 || !(f = fdopen(fd, "w"))) { if (fd >= 0) close(fd); drop_file(&fresh); free(old); return 0; }
    fprintf(f, INI_HEAD " your settings. They say where each game is and how the window looks (window=WxH, fullscreen=0|1, scale=nearest|linear, zoom=2..5, fps=0|1). You can change or delete any line.\n");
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
    char other[1700] = "";
    if (ok && name_file(&fresh, path, there ? &was : NULL, other)) ok = errno == EEXIST ? -1 : 0;
    if (other[0] && rename(other, path) == 0) ok = -1;       /* (another program's, there in the last instant: it is the one to change) */
    drop_file(&fresh);
    return ok;
}
static int ini_set(const char *path, const char *tag, const char *value)
{
    int ok = -1;
    for (int left = 100; ok < 0 && left; left--) if ((ok = ini_once(path, tag, value)) < 0) usleep(1000);
    return ok == 1;
}
#endif
