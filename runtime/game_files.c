/* A game's files in a folder. The mod's Loader looks at the other game's folder too, and the two must agree on it
 * (its dsloader/bothgames.py, files.py and gff.py): both are tested on the cases in tests/unit/whole_copies.py. */
#include "game_files.h"
#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

static long file_length(const char *path)       /* -1: no file (a folder has a size too) */
{
    struct stat st;
    return !stat(path, &st) && S_ISREG(st.st_mode) ? (long)st.st_size : -1;
}
static int has_something(const char *path) { return file_length(path) > 0; }

/* PATH: the first file NAME in DIR, in any case, that FITS. */
static int fitting_file(const char *dir, const char *name, int (*fits)(const char *path), char *path, size_t size)
{
    int found = 0;
    DIR *d = opendir(dir);
    for (struct dirent *e; d && !found && (e = readdir(d)); )
        if (!strcasecmp(e->d_name, name))
            found = snprintf(path, size, "%s/%s", dir, e->d_name) < (int)size && fits(path);
    if (d) closedir(d);
    return found;
}

static int is_file(const char *path) { return file_length(path) >= 0; }
int file_in(const char *dir, const char *name, char *path, size_t size)
{
    int fits = snprintf(path, size, "%s/%s", dir, name) < (int)size;
    if (fits && has_something(path)) return 1;
    if (fitting_file(dir, name, has_something, path, size)) return 1;
    fits = snprintf(path, size, "%s/%s", dir, name) < (int)size;
    return (fits && is_file(path)) || fitting_file(dir, name, is_file, path, size);
}

/* ---- an archive with pictures -------------------------------------------------
 * A GFF file's table of contents is at its end (its place is at 12): how many kinds it lists (at 8), then each kind's
 * name and count, with its chunks' number, place and length, or (the count's top bit set) the number of the GFFI chunk
 * that holds their places and the runs of numbers they have. */
typedef struct { FILE *f; uint32_t size; } Archive;
typedef struct { const unsigned char *p, *end; } Table;     /* (what is left of it) */

static uint32_t le32(const unsigned char *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

static unsigned char *part_of(Archive a, uint32_t at, uint64_t length)     /* (free it) NULL: the file hasn't got it */
{
    if ((uint64_t)at + length > a.size) return NULL;
    unsigned char *data = malloc((size_t)length + 1);
    if (data && (fseek(a.f, (long)at, SEEK_SET) || fread(data, 1, (size_t)length, a.f) != length)) { free(data); data = NULL; }
    return data;
}

static const unsigned char *take(Table *t, uint64_t length)
{
    if ((uint64_t)(t->end - t->p) < length) return NULL;
    const unsigned char *at = t->p;
    t->p += length;
    return at;
}

/* The next kind in the table: its name (NULL: the table ends too soon, or was filled so far and no further) and COUNT.
 * RANGED: its GFFI chunk's number is at DATA, else its chunks (12 bytes each) are. */
static const unsigned char *next_kind(Table *t, uint32_t *count, int *ranged, const unsigned char **data)
{
    const unsigned char *kind = take(t, 8);
    if (!kind || !kind[0]) return NULL;
    *count = le32(kind + 4) & 0x7FFFFFFF;
    *ranged = kind[7] >> 7;
    if (!*ranged) return (*data = take(t, 12 * (uint64_t)*count)) ? kind : NULL;
    const unsigned char *head = take(t, 12), *runs = head ? take(t, 8 * (uint64_t)le32(head + 8)) : NULL;
    if (!runs) return NULL;
    uint64_t listed = 0;
    for (; runs < t->p; runs += 8) listed += le32(runs + 4);
    *data = head + 4;
    return listed == *count ? kind : NULL;
}

static int blank(Archive a, uint32_t at, uint32_t length)     /* the start of a chunk is all zeros */
{
    unsigned char *data = part_of(a, at, length = length < 16 ? length : 16);
    int something = 0;
    for (uint32_t i = 0; data && i < length; i++) something |= data[i];
    free(data);
    return !something;
}

/* A chunk's places as the table (or a kind's GFFI chunk) has them, STEP bytes apart: 0 when one isn't in the file.
 * SHOWN (NULL: not pictures) is set when one of them has something in it. */
static int places_good(Archive a, const unsigned char *place, uint32_t count, int step, int *shown)
{
    for (uint32_t i = 0; i < count; i++, place += step) {
        uint32_t at = le32(place), length = le32(place + 4);
        if (at < 28 || (uint64_t)at + length > a.size) return 0;     /* (28: the header's length) */
        if (shown && !*shown) *shown = !blank(a, at, length);
    }
    return 1;
}

static int pictures_listed(Archive a, const unsigned char *table, size_t length)
{
    if (length < 10) return 0;
    const Table whole = { table + 10, table + length };
    unsigned kinds = table[8] | table[9] << 8;
    int shown = 0;
    Table t = whole;
    for (unsigned k = 0; k < kinds; k++) {
        uint32_t count; int ranged; const unsigned char *data;
        const unsigned char *kind = next_kind(&t, &count, &ranged, &data);
        if (!kind) return 0;
        int *pictures = memcmp(kind, "BMP ", 4) ? NULL : &shown;
        if (!ranged) {
            if (!places_good(a, data + 4, count, 12, pictures)) return 0;
            continue;
        }
        const unsigned char *index = NULL;           /* (the GFFI chunk of that number: the last one listed) */
        Table look = whole;
        for (unsigned j = 0; j < kinds; j++) {
            uint32_t n; int r; const unsigned char *d;
            const unsigned char *other = next_kind(&look, &n, &r, &d);
            if (!other) return 0;
            if (!r && !memcmp(other, "GFFI", 4)) for (uint32_t i = 0; i < n; i++) if (!memcmp(d + 12 * i, data, 4)) index = d + 12 * i + 4;
        }
        uint64_t places = 8 * (uint64_t)count;
        if (!index || le32(index + 4) < 4 + places || le32(index) > a.size) return 0;
        unsigned char *held = part_of(a, le32(index) + 4, places);
        int good = held && places_good(a, held, count, 8, pictures);
        free(held);
        if (!good) return 0;
    }
    return shown;
}

/* The archive PATH can be read, its table of contents is all there and lists pictures, and they aren't all blank: so
 * not one whose copying stopped (#407, #418). A picture lost here and there isn't seen: when in doubt a copy counts,
 * as one wrongly refused keeps a player who has both games out for good. */
static int has_pictures(const char *path)
{
    long size = file_length(path);
    Archive a = { size > 0 ? fopen(path, "rb") : NULL, (uint32_t)size };
    if (!a.f) return 0;
    unsigned char *head = part_of(a, 0, 16), *table = NULL;
    uint32_t at = head && !memcmp(head, "GFFI", 4) ? le32(head + 12) : a.size;
    if (at < a.size) table = part_of(a, at, a.size - at);
    int shown = table && pictures_listed(a, table, a.size - at);
    free(table);
    free(head);
    fclose(a.f);
    return shown;
}

/* ---- a whole copy ------------------------------------------------------------- */
int holds_copy(const char *dir, int sequel)
{
    char path[PATH_ROOM];
    /* (nothing is read from the other game's program, so one that can't be read rules nothing out: #408) */
    return fitting_file(dir, "DSUN.EXE", has_something, path, sizeof path) &&
           fitting_file(dir, "RESOURCE.GFF", has_pictures, path, sizeof path) &&
           fitting_file(dir, sequel ? "OBJEX.GFF" : "SEGOBJEX.GFF", has_pictures, path, sizeof path);
}

const char *const STEAM_PLACES[2] = { "steamapps/common/Dungeons & Dragons Dark Sun Series/games/Dark Sun-ENG/GAME/DARKSUN",
                                      "steamapps/common/Dungeons & Dragons Dark Sun Series/games/Dark Sun 2/GAME/RAVAGER" };

int copy_in(const char *dir, int sequel, char *path, size_t size)
{
    if (holds_copy(dir, sequel)) return snprintf(path, size, "%s", dir) < (int)size;
    for (const char *rest = STEAM_PLACES[!!sequel]; rest; ) {
        if (snprintf(path, size, "%s/%s", dir, rest) < (int)size && holds_copy(path, sequel)) return 1;
        rest = strchr(rest, '/');
        if (rest) rest++;
    }
    int found = 0;
    char inner[PATH_ROOM];
    DIR *d = opendir(dir);
    for (struct dirent *e; d && (e = readdir(d)); ) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        if (snprintf(inner, sizeof inner, "%s/%s", dir, e->d_name) >= (int)sizeof inner || !holds_copy(inner, sequel)) continue;
        if (found && strcmp(inner, path) > 0) continue;     /* (of several, the first by name, as the Loader takes it) */
        found = snprintf(path, size, "%s", inner) < (int)size;
    }
    if (d) closedir(d);
    return found;
}
