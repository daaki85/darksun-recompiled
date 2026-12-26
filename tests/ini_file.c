/* dsun.ini written by the program (runtime/ini_file.h, main.c's remember): one setting changed at a time, the
 * player's other lines kept, their own # lines too, however many there are. The window's size, written at each
 * close, once deleted every # line and whatever stood past the 24th line. */
#define _GNU_SOURCE
#include "../runtime/ini_file.h"
#include <assert.h>
#include <signal.h>
#include <sys/resource.h>
#include <unistd.h>

static char text[65536];
static void put(const char *path, const char *s) { FILE *f = fopen(path, "w"); assert(f); fputs(s, f); fclose(f); }
static const char *get(const char *path)
{
    FILE *f = fopen(path, "r"); assert(f);
    text[fread(text, 1, sizeof text - 1, f)] = 0;
    fclose(f);
    assert(!strncmp(text, INI_HEAD, strlen(INI_HEAD)));       /* (the program's own line first, once) */
    char *rest = strchr(text, '\n') + 1;
    assert(!strstr(rest, INI_HEAD));
    return rest;
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    const char *path = argv[1];
    remove(path);
    assert(ini_set(path, "ds1", "/games/one") && !strcmp(get(path), "ds1=/games/one\n"));        /* no file yet */
    assert(ini_set(path, "window", "960x540") && ini_set(path, "ds1", "/games/two"));
    assert(!strcmp(get(path), "ds1=/games/two\nwindow=960x540\n"));
    /* a setting put aside with a #, a note, an empty line, and a last line with no end */
    put(path, "# my notes\n#mt32roms=/roms\n\nwindow=640x400\nwindow=1x1\nmt32roms=/other");
    assert(ini_set(path, "window", "960x540"));
    assert(!strcmp(get(path), "# my notes\n#mt32roms=/roms\n\nwindow=960x540\nmt32roms=/other\n"));
    assert(ini_set(path, "win", "7") && strstr(get(path), "window=960x540\nmt32roms=/other\nwin=7\n"));   /* (no other's name) */
    /* a long file: its last lines too */
    char many[8192] = "";
    for (int i = 0; i < 60; i++) sprintf(many + strlen(many), "# line %d\n", i);
    strcat(many, "mt32roms=/roms\nlog=full\n");
    put(path, many);
    assert(ini_set(path, "zoom", "3"));
    strcat(many, "zoom=3\n");
    assert(!strcmp(get(path), many));
    /* a full disk (here: no file may grow past 16 bytes): the file stays as it was */
    char *before = strdup(get(path));
    struct rlimit all, few;
    signal(SIGXFSZ, SIG_IGN);
    getrlimit(RLIMIT_FSIZE, &all);
    few = all; few.rlim_cur = 16;
    setrlimit(RLIMIT_FSIZE, &few);
    int wrote = ini_set(path, "zoom", "5");
    setrlimit(RLIMIT_FSIZE, &all);
    assert(!wrote && !strcmp(get(path), before));
    free(before);
    /* the new file's name taken by a link: what it leads to stays as it is */
    char fresh[1500], other[1500];
    snprintf(fresh, sizeof fresh, "%s.new", path); snprintf(other, sizeof other, "%s.other", path);
    put(other, "a save");
    assert(!symlink(other, fresh) && ini_set(path, "zoom", "4") && strstr(get(path), "zoom=4\n"));
    FILE *f = fopen(other, "r"); assert(f && fgets(text, sizeof text, f) && !strcmp(text, "a save"));
    fclose(f); remove(other);
    remove(path);
    puts("dsun.ini tests passed");
    return 0;
}
