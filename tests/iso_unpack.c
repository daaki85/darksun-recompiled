/* iso.c: an unpacking of the CD image that stopped part-way (a short image, a full disk, the
 * program closed) must not leave a folder the next start takes for the whole CD. The image here is
 * made by the test: A.TXT and SUB/B.DAT (two sectors) in MODE2/2352 sectors. And a directory size
 * no image can hold must be refused, not unpacked past the end of a block. And a disk found full
 * only as a file is closed (its last bytes are written then) stops the unpacking as any other.
 * A start's answer about the CD (iso_prepare) is what main.c acts on: with an image there and its
 * unpacking failed the start stops and tells the player which it was, the image or the writing;
 * the game once started all the same, without its CD. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int iso_extract(const char *image_path, const char *out_dir);
int iso_unpacked(const char *out_dir);
int iso_prepare(const char *image_path, const char *out_dir);

enum { RAW = 2352, DATA = 2048, SKIP = 24, SECTORS = 23 };
static uint8_t img[SECTORS * RAW];

static uint8_t *sector(int lba) { return img + lba * RAW + SKIP; }
static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

/* one directory record at p; returns its length */
static int record(uint8_t *p, const char *name, int nlen, uint32_t extent, uint32_t size, int dir)
{
    int len = (33 + nlen + 1) & ~1;
    p[0] = (uint8_t)len; put32(p + 2, extent); put32(p + 10, size); p[25] = dir ? 2 : 0; p[32] = (uint8_t)nlen;
    memcpy(p + 33, name, (size_t)nlen);
    return len;
}

static void write_image(const char *path, int sectors, uint32_t root_size)
{
    memset(img, 0, sizeof img);
    uint8_t *pvd = sector(16), *root = sector(18), *sub = sector(20);
    pvd[0] = 1; memcpy(pvd + 1, "CD001", 5);
    record(pvd + 156, "\0", 1, 18, root_size, 1);
    int p = record(root, "\0", 1, 18, DATA, 1);
    p += record(root + p, "\1", 1, 18, DATA, 1);
    p += record(root + p, "A.TXT;1", 7, 19, 5, 0);
    record(root + p, "SUB", 3, 20, DATA, 1);
    p = record(sub, "\0", 1, 20, DATA, 1);
    p += record(sub + p, "\1", 1, 18, DATA, 1);
    record(sub + p, "B.DAT;1", 7, 21, 3000, 0);
    memcpy(sector(19), "hello", 5);
    memset(sector(21), 'b', DATA); memset(sector(22), 'c', 3000 - DATA);
    FILE *f = fopen(path, "wb");
    assert(f && fwrite(img, RAW, (size_t)sectors, f) == (size_t)sectors);
    fclose(f);
}

/* The image with A.TXT's record under another NAME (up to 200 characters), a folder's when DIR; LEN, when not 0, is
 * the record's length in place of its own. */
static void write_named(const char *path, const char *name, int nlen, int dir, int len)
{
    write_image(path, SECTORS, DATA);
    uint8_t *root = sector(18);
    memset(root + 68, 0, DATA - 68);                     /* (after "." and "..", 34 bytes each) */
    record(root + 68, name, nlen, dir ? 20 : 19, dir ? DATA : 5, dir);
    if (len) root[68] = (uint8_t)len;
    FILE *f = fopen(path, "wb");
    assert(f && fwrite(img, RAW, SECTORS, f) == SECTORS);
    fclose(f);
}

static long file_size(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 ? (long)st.st_size : -1;
}

int main(void)
{
    char tmp[] = "/tmp/iso_unpack.XXXXXX", image[64], cd[64], path[96];
    assert(mkdtemp(tmp));
    snprintf(image, sizeof image, "%s/game.gog", tmp);
    snprintf(cd, sizeof cd, "%s/cd", tmp);
    assert(!iso_unpacked(cd));                           /* nothing there yet */

    /* the image ends inside B.DAT: the unpacking stops with A.TXT written */
    write_image(image, SECTORS - 1, DATA);
    assert(iso_extract(image, cd) == -1);
    snprintf(path, sizeof path, "%s/A.TXT", cd);
    assert(file_size(path) == 5);
    assert(!iso_unpacked(cd));                           /* half a CD is not the CD */

    /* the next start, with the whole image, unpacks again and now has all of it */
    write_image(image, SECTORS, DATA);
    assert(iso_extract(image, cd) == 2);
    assert(iso_unpacked(cd));
    assert(file_size(path) == 5);
    snprintf(path, sizeof path, "%s/SUB/B.DAT", cd);
    assert(file_size(path) == 3000);

    /* a damaged image: a root directory said to be bigger than the image itself is refused (its
     * size plus a sector once wrapped to a small block, which the sectors then overran) */
    snprintf(path, sizeof path, "%s/bad", tmp);
    write_image(image, SECTORS, 0xFFFFFFFFu);
    assert(iso_extract(image, path) == -1);
    write_image(image, SECTORS, 0xFFFFF800u);
    assert(iso_extract(image, path) == -1);

    /* a tampered image: a name that is no plain file name (one that leaves the CD's folder, a Windows drive, stream or
     * device) is refused with the image, and nothing is written under it, in the folder or out of it */
    {
        static const struct { const char *name; int len; } bad[] = {
            { "../OUT.SAV", 10 }, { "../OUT.SAV;1", 12 }, { "..", 2 }, { "...", 3 }, { "..;1", 4 }, { "SUB/OUT.SAV", 11 }, { "/tmp/OUT.SAV", 12 },
            { "..\\OUT.SAV", 10 }, { "C:OUT.SAV", 9 }, { "A.TXT:OUT", 9 }, { "NUL", 3 }, { "con.txt;1", 9 }, { "LPT1.", 5 },
            { "OUT.SAV..", 9 }, { "OUT.SAV ", 8 }, { "OUT\n.SAV", 8 }, { "OUT?.SAV", 8 }, { ";1", 2 }, { "\0OUT", 4 }, { "", 0 } };
        char outside[96], cmd[256];
        snprintf(cd, sizeof cd, "%s/in/cd", tmp);
        snprintf(path, sizeof path, "%s/in", tmp); assert(!mkdir(path, 0755));
        snprintf(outside, sizeof outside, "%s/in/OUT.SAV", tmp);
        for (size_t i = 0; i < sizeof bad / sizeof *bad; i++)
            for (int dir = 0; dir < 2; dir++) {
                { FILE *f = fopen(outside, "wb"); assert(f); fputs("a player's own", f); fclose(f); }
                write_named(image, bad[i].name, bad[i].len, dir, 0);
                int n = iso_extract(image, cd);
                snprintf(cmd, sizeof cmd, "test -z \"$(find '%s' -mindepth 1)\"", cd);
                if (n != -1 || iso_unpacked(cd) || file_size(outside) != 14 || system(cmd)) {
                    fprintf(stderr, "a name of the image (%s, %s) was not refused: %d\n", bad[i].name, dir ? "a folder" : "a file", n);
                    return 1;
                }
            }
        /* a record shorter than its own fields, or longer than its sector */
        static const int lens[] = { 1, 33, 34, 39, 255 };
        for (size_t i = 0; i < sizeof lens / sizeof *lens; i++) {
            write_named(image, "OUT.SAV", 7, 0, lens[i]);
            if (lens[i] == 255) {                            /* (the last record of the sector, running past it) */
                uint8_t *root = sector(18);
                for (int p = 68; p < 2006; p += 34) record(root + p, "\0", 1, 18, DATA, 1);
                record(root + 2006, "Z", 1, 19, 5, 0); root[2006] = 60;
                FILE *f = fopen(image, "wb"); assert(f && fwrite(img, RAW, SECTORS, f) == SECTORS); fclose(f);
            }
            assert(iso_extract(image, cd) == -1);
        }
        /* names of real CDs go on: digits, underscores, a dot at the end, no version, a dash */
        static const char *const good[] = { "GPLDATA.GFF;1", "README.;1", "TRACK_01.VOC", "A-B.TXT;1", "NULL.DAT;1", "LONGER_NAME.TEXT;1", ".HIDDEN" };
        for (size_t i = 0; i < sizeof good / sizeof *good; i++) {
            write_named(image, good[i], (int)strlen(good[i]), 0, 0);
            assert(iso_extract(image, cd) == 1);
        }
        snprintf(path, sizeof path, "%s/README", cd); assert(file_size(path) == 5);
        /* a file whose path is too long for the runtime's room: the writing fails, and no file is made under a path cut short */
        char deep[1300], file[64]; size_t at = (size_t)snprintf(deep, sizeof deep, "%s/in", tmp);
        while (at < 1180) { size_t k = 1180 - at > 200 ? 200 : 1180 - at; deep[at] = '/'; memset(deep + at + 1, 'D', k - 1); at += k; deep[at] = 0; assert(!mkdir(deep, 0755)); }
        memset(file, 'F', 40); file[40] = 0;
        write_named(image, file, 40, 0, 0);
        assert(iso_extract(image, deep) == -2);
        { char *q = malloc(2000); snprintf(q, 2000, "test -z \"$(find '%s' -type f)\"", deep); assert(!system(q)); free(q); }
        snprintf(path, sizeof path, "%s/cd", tmp);
    }

    /* a full disk, found as a file is closed: A.TXT's five bytes wait in the C library until then.
     * Here A.TXT is a link to /dev/full (Linux's device that has no room for a byte), so writing
     * it fails as on a full disk; the file once counted as written, and the folder as the whole CD */
    if (access("/dev/full", W_OK) == 0) {
        snprintf(cd, sizeof cd, "%s/full", tmp);
        snprintf(path, sizeof path, "%s/A.TXT", cd);
        assert(mkdir(cd, 0755) == 0 && symlink("/dev/full", path) == 0);
        write_image(image, SECTORS, DATA);
        int n = iso_extract(image, cd);
        if (n != -2 || iso_unpacked(cd)) {                /* (-2: it failed at the writing) */
            fprintf(stderr, "a disk full as A.TXT is closed: the unpacking answered %d, and the folder %s the whole CD\n",
                    n, iso_unpacked(cd) ? "counts as" : "is not");
            return 1;
        }
        assert(iso_prepare(image, cd) == -2);             /* and so the start stops: the writing */
    }

    /* a folder this code did not write (an earlier release's, the player's own copy) is the CD */
    snprintf(path, sizeof path, "%s/own", tmp);
    assert(mkdir(path, 0755) == 0 && !iso_unpacked(path));   /* (an empty one is not: #341) */
    snprintf(path, sizeof path, "%s/own/.DS_Store", tmp);
    { FILE *f = fopen(path, "wb"); assert(f); fclose(f); }
    snprintf(path, sizeof path, "%s/own", tmp);
    assert(!iso_unpacked(path));
    snprintf(path, sizeof path, "%s/own/GPLDATA.GFF", tmp);
    { FILE *f = fopen(path, "wb"); assert(f); fclose(f); }
    snprintf(path, sizeof path, "%s/own", tmp);
    assert(iso_unpacked(path));

    /* ---- a start: 1, the folder is the CD; 0, there is no CD and no image to unpack (the game
     * starts without, as it always did); below 0, the image is there and its unpacking failed: the
     * start stops, -1 for the image's sake and -2 for the writing's ---- */
    char game[40];
    snprintf(game, sizeof game, "%s/game", tmp);
    snprintf(image, sizeof image, "%s/game.gog", game);
    snprintf(cd, sizeof cd, "%s/cd", game);
    assert(mkdir(game, 0755) == 0);
    assert(iso_prepare(image, cd) == 0);                 /* no folder, no image: no CD */
    assert(mkdir(cd, 0755) == 0);
    assert(iso_prepare(image, cd) == 0);                 /* an empty folder is no CD either (#341) */
    write_image(image, SECTORS, DATA);
    assert(iso_prepare(image, cd) == 1);                 /* and the image is unpacked into it */
    snprintf(path, sizeof path, "%s/A.TXT", cd);
    assert(file_size(path) == 5);
    { char rm[96]; snprintf(rm, sizeof rm, "rm -rf '%s' '%s'", cd, image); assert(system(rm) == 0); }
    assert(file_size(cd) == -1);                         /* (and nothing made) */
    write_image(image, SECTORS - 1, DATA);
    assert(iso_prepare(image, cd) == -1);                /* a short image: stop */
    assert(iso_prepare(image, cd) == -1);                /* at every start, until the image is whole */
    assert(remove(image) == 0);
    assert(iso_prepare(image, cd) == 0);                 /* half a CD and no image left: no CD */
    write_image(image, SECTORS, DATA);
    assert(iso_prepare(image, cd) == 1);                 /* the whole image: unpacked at this start */
    snprintf(path, sizeof path, "%s/SUB/B.DAT", cd);
    assert(file_size(path) == 3000);
    assert(remove(image) == 0);
    assert(iso_prepare(image, cd) == 1);                 /* and the folder is the CD from then on, image or none */
    /* nothing can be written where the CD's folder should be (here: the folder it is in is not
     * there; for a player, one that cannot be written, or a full disk): stop, and not the image's fault */
    write_image(image, SECTORS, DATA);
    snprintf(cd, sizeof cd, "%s/nowhere/cd", tmp);
    assert(iso_prepare(image, cd) == -2 && !iso_unpacked(cd));

    snprintf(path, sizeof path, "rm -rf %s", tmp);
    assert(system(path) == 0);
    puts("CD image unpacking tests passed");
    return 0;
}
