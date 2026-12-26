/*
 * iso.c - unpack GOG's CD image (game.gog) into a folder, once.
 *
 * Wake of the Ravager reads its data from a CD. GOG ships it as game.gog,
 * one raw MODE2/2352 data track: each 2,352-byte sector carries 2,048 bytes
 * of data at offset 24 (12 bytes sync, 4 header, 8 subheader). The data
 * sectors are a plain ISO 9660 image: the primary volume descriptor at
 * sector 16 names the root directory, and every directory is a list of
 * records (length, extent, size, flags, name). The files are written to
 * <game>/cd, which the program then serves as drive D:. Names are written
 * as the image spells them (upper case), without the ";1" version. An image
 * with a name that is no plain file name ("../X", a drive, a Windows device)
 * is a damaged or tampered one: it is refused there, so nothing is written
 * outside the folder.
 *
 * While the files are being written a mark stands beside the folder
 * (<game>/cd.unpacking), taken away after the last file: an unpacking that
 * stopped part-way (a short image, a full disk, the program closed) leaves
 * it, and iso_unpacked() then says the folder is not the CD, so the next
 * start unpacks again. The start whose unpacking failed does not go on
 * without the CD: iso_prepare() answers where it failed, the image or the
 * writing, and main.c stops and tells the player.
 */
#include "runtime.h"
#include "safe_names.h"
#include <string.h>
#include <stdlib.h>
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#define MKDIR(p) mkdir(p, 0755)
#endif

#define RAW 2352
#define DATA 2048
#define SKIP 24

static FILE *g_f;
static long g_sectors;
static int g_not_written;     /* the unpacking stopped at something it could not write, not at the image */

static int read_sector(unsigned lba, uint8_t *out)
{
    if (lba >= (unsigned long)g_sectors) return 0;
    if (fseek(g_f, (long)lba * RAW + SKIP, SEEK_SET) != 0) return 0;
    return fread(out, 1, DATA, g_f) == DATA;
}

static uint32_t le32(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }

/* PATH could not be written (errno says why): the unpacking stops here, and not for the image's sake. */
static int not_written(const char *path)
{
    fprintf(stderr, "[cd] cannot write %s: %s\n", path, strerror(errno));
    g_not_written = 1;
    return 0;
}

static int write_file(unsigned lba, uint32_t size, const char *path)
{
    FILE *o = fopen(path, "wb");
    if (!o) return not_written(path);
    uint8_t buf[DATA];
    while (size) {
        if (!read_sector(lba++, buf)) { fclose(o); return 0; }
        size_t n = size < DATA ? size : DATA;
        if (fwrite(buf, 1, n, o) != n) { not_written(path); fclose(o); return 0; }
        size -= (uint32_t)n;
    }
    /* The C library writes a file's last bytes (all of a small file) as it is closed: a full disk
     * can show here and nowhere before, and the file is then short of them. */
    if (fclose(o) != 0) return not_written(path);
    return 1;
}

/* Is NAME a file's name, and nothing else on any system: no part of a path, no drive, stream or device, no letter
 * Windows has none for, nor a space or dot at its end, which Windows drops ("..." and "X. " among them)? */
static int plain_name(const char *name)
{
    size_t n = strlen(name);
    for (size_t i = 0; i < n; i++) if ((unsigned char)name[i] < ' ' || strchr("/\\:*?\"<>|", name[i])) return 0;
    return n && name[n - 1] != '.' && name[n - 1] != ' ' && !device_name(name);
}

static int walk(unsigned lba, uint32_t size, const char *out, int depth, int *files)
{
    if (depth > 8) return 0;
    /* a directory lies inside the image: a size from a damaged one is not allocated or read
     * (0xFFFFF800 and up plus a sector wrapped to a small block, which the sectors then overran) */
    if (size > (uint64_t)g_sectors * DATA) return 0;
    uint8_t *dir = malloc((size_t)size + DATA);
    if (!dir) return 0;
    for (uint32_t off = 0, s = lba; off < size; off += DATA, s++)
        if (!read_sector(s, dir + off)) { free(dir); return 0; }
    for (uint32_t p = 0; p < size; ) {
        uint8_t len = dir[p];
        if (!len) { p = (p / DATA + 1) * DATA; continue; }    /* records never cross a sector: pad to the next */
        const uint8_t *r = dir + p;
        /* (a record holds its 33 bytes of fields and its name, and ends in its sector) */
        if (len < 34 || 33 + r[32] > len || p % DATA + len > DATA) {
            fprintf(stderr, "[cd] a directory record of %d bytes for a name of %d: a damaged image\n", len, len < 34 ? 0 : r[32]);
            free(dir); return 0;
        }
        uint32_t extent = le32(r + 2), fsize = le32(r + 10);
        uint8_t flags = r[25], nlen = r[32];
        char name[256];
        memcpy(name, r + 33, nlen); name[nlen] = 0;
        char *semi = strchr(name, ';'); if (semi) *semi = 0;
        size_t l = strlen(name); if (l && name[l - 1] == '.') name[l - 1] = 0;
        p += len;
        if (nlen == 1 && (name[0] == 0 || name[0] == 1)) continue;   /* . and .. */
        if (!plain_name(name)) {
            fprintf(stderr, "[cd] the image names a file \"%s\": not a file's name, so nothing more of it is unpacked\n", name);
            free(dir); return 0;
        }
        char path[1200];
        if ((size_t)snprintf(path, sizeof path, "%s/%s", out, name) >= sizeof path) {   /* (cut short it would be another file's) */
            errno = ENAMETOOLONG; not_written(path); free(dir); return 0;
        }
        if (flags & 2) {
            MKDIR(path);
            if (!walk(extent, fsize, path, depth + 1, files)) { free(dir); return 0; }
        } else {
            if (!write_file(extent, fsize, path)) { free(dir); return 0; }
            (*files)++;
        }
    }
    free(dir);
    return 1;
}

static int mark_path(const char *out_dir, char *mark, size_t n)
{
    return (size_t)snprintf(mark, n, "%s.unpacking", out_dir) < n;
}

/* A folder with something in it (names that begin with a dot are the system's own). An empty one was taken for
 * the CD, over the image and over a copy unpacked before (#341). */
static int has_files(const char *dir)
{
    DIR *d = opendir(dir);
    int found = 0;
    for (struct dirent *e; d && !found && (e = readdir(d)); ) found = e->d_name[0] != '.';
    if (d) closedir(d);
    return found;
}

/* Is out_dir a whole CD: a folder with files, and no unpacking of it left unfinished? */
int iso_unpacked(const char *out_dir)
{
    char mark[1200];
    struct stat st;
    return has_files(out_dir) && mark_path(out_dir, mark, sizeof mark) && stat(mark, &st) != 0;
}

/* Unpack image_path into out_dir (made if missing). Returns the number of
 * files written. If the unpacking fails, iso_unpacked(out_dir) stays false
 * and the answer says where it failed: -1 at the image (it cannot be read,
 * is no CD image, ends early or is damaged), -2 at the writing (a full disk,
 * a folder that cannot be written). */
int iso_extract(const char *image_path, const char *out_dir)
{
    char mark[1200];
    g_not_written = 0;
    if (!mark_path(out_dir, mark, sizeof mark)) return -2;
    g_f = fopen(image_path, "rb");
    if (!g_f) { fprintf(stderr, "[cd] cannot read %s: %s\n", image_path, strerror(errno)); return -1; }
    fseek(g_f, 0, SEEK_END); g_sectors = ftell(g_f) / RAW;
    uint8_t pvd[DATA];
    if (!read_sector(16, pvd) || memcmp(pvd + 1, "CD001", 5) != 0 || pvd[0] != 1) {
        fprintf(stderr, "[cd] %s: no ISO 9660 primary volume descriptor at sector 16\n", image_path);
        fclose(g_f); return -1;
    }
    const uint8_t *root = pvd + 156;
    unsigned lba = le32(root + 2); uint32_t size = le32(root + 10);
    FILE *m = fopen(mark, "wb");
    if (!m) { not_written(mark); fclose(g_f); return -2; }
    fclose(m);
    MKDIR(out_dir);
    int files = 0;
    int ok = walk(lba, size, out_dir, 0, &files);
    fclose(g_f);
    if (!ok) {
        fprintf(stderr, "[cd] unpacking %s stopped after %d files%s\n", image_path, files,
                g_not_written ? "" : ": the image ends early or is damaged");
        return g_not_written ? -2 : -1;
    }
    remove(mark);
    return files;
}

/* The CD's files for this start: out_dir as it is when it is a whole CD, else unpacked into it now
 * from image_path (once; a few seconds). Returns 1 with out_dir the CD, and 0 with no CD at all:
 * nothing unpacked and no image to unpack. With the image there and the unpacking failed it
 * returns iso_extract's -1 or -2, and the start must stop and say so: started without its CD the
 * game goes on with none of the CD's music and without the files only the CD has (speech, scenes),
 * and nothing tells the player why. */
int iso_prepare(const char *image_path, const char *out_dir)
{
    struct stat st;
    if (iso_unpacked(out_dir)) return 1;
    if (stat(image_path, &st) != 0) return 0;
    fprintf(stderr, "[cd] unpacking the CD's files from %s into %s (once)\n", image_path, out_dir);
    int n = iso_extract(image_path, out_dir);
    if (n < 0) return n;
    fprintf(stderr, "[cd] %d files unpacked\n", n);
    return iso_unpacked(out_dir) ? 1 : -2;      /* (the mark could not be taken away) */
}
