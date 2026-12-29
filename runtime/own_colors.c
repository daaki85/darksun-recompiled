/* The frames with colors of their own (own_colors.h), read from OWNCOLOR.DAT, which the Loader keeps beside its copies of the
 * game's files, drive D: (the mod's dsloader/owncolors.py): "OWNCOL1" and a zero, the palette (256 times red, green, blue), the
 * area's numbers that never change (256 times 1 or 0, red, green, blue), then a record for each frame:
 * the CRC-32 of its width, height and unpacked numbers, the width and height (16 bits each), and a byte for each dot. A figure dressed
 * anew while the game runs adds records at the end. */
#include "own_colors.h"
#include "runtime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int dos_host_path(const char *dos, char *out, size_t n, int must_exist);

enum { SLOTS = 1 << 15, HEAD = 8 + 768 + 1024, MOST = 1 << 26 };
typedef struct Frame { struct Frame *next; uint32_t crc; uint16_t w, h; uint8_t own[]; } Frame;
static Frame *frames[SLOTS];
static uint32_t palette[256], unchanging[256];
static volatile int have;
static long read_to;
static unsigned news = 1;

static uint32_t crc_of(uint32_t crc, const uint8_t *p, size_t n)
{
    static uint32_t table[256];
    if (!table[1]) for (uint32_t i = 0; i < 256; i++) {
        uint32_t c = i;
        for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ c >> 1 : c >> 1;
        table[i] = c;
    }
    crc = ~crc;
    while (n--) crc = table[(crc ^ *p++) & 255] ^ crc >> 8;
    return ~crc;
}

/* What the file has gained since the last look. A record not all there yet is left for the next one. */
static void read_more(void)
{
    static int off;
    if (off) return;
    char path[1024];
    if (!dos_host_path("D:OWNCOLOR.DAT", path, sizeof path, 1)) return;
    FILE *f = fopen(path, "rb");
    if (!f) return;
    fseek(f, 0, SEEK_END);
    long end = ftell(f);
    if (end > MOST) end = MOST;
    if (!have && end >= HEAD) {
        uint8_t head[HEAD];
        fseek(f, 0, SEEK_SET);
        if (fread(head, 1, HEAD, f) != HEAD || memcmp(head, "OWNCOL1", 8)) { off = 1; fclose(f); return; }
        for (int i = 0; i < 256; i++)
            palette[i] = 0xFF000000u | (uint32_t)head[8+3*i] << 16 | (uint32_t)head[9+3*i] << 8 | head[10+3*i];
        for (int i = 0; i < 256; i++) {
            const uint8_t *s = head + 776 + 4*i;
            unchanging[i] = s[0] ? 0xFF000000u | (uint32_t)s[1] << 16 | (uint32_t)s[2] << 8 | s[3] : 0;
        }
        read_to = HEAD;
        have = 1;
    }
    if (have) fseek(f, read_to, SEEK_SET);
    uint8_t at[8];
    while (have && read_to + 8 <= end && fread(at, 1, 8, f) == 8) {
        unsigned w = at[4] | at[5] << 8, h = at[6] | at[7] << 8;
        if (!w || !h || w > 320 || h > 200) { off = 1; break; }
        if (read_to + 8 + (long)(w*h) > end) break;
        Frame *r = malloc(sizeof *r + w*h);
        if (!r || fread(r->own, 1, w*h, f) != w*h) { free(r); break; }
        r->crc = at[0] | (uint32_t)at[1] << 8 | (uint32_t)at[2] << 16 | (uint32_t)at[3] << 24;
        r->w = (uint16_t)w;
        r->h = (uint16_t)h;
        r->next = frames[r->crc % SLOTS];
        frames[r->crc % SLOTS] = r;
        read_to += 8 + (long)(w*h);
        news++;
    }
    fclose(f);
}

unsigned own_news(void)
{
    static uint64_t next;
    uint64_t now = host_us();
    if (now >= next) { read_more(); next = now + 250000; }
    return news;
}

const uint8_t *own_frame(const uint8_t *pixels, unsigned w, unsigned h)
{
    static int off = -1;
    if (off < 0) { const char *s = getenv("DS_WIDE_OWN"); off = s && !strcmp(s, "0"); }
    if (off) return NULL;
    const uint8_t size[4] = {(uint8_t)w, (uint8_t)(w >> 8), (uint8_t)h, (uint8_t)(h >> 8)};
    uint32_t crc = crc_of(crc_of(0, size, 4), pixels, (size_t)w*h);
    for (Frame *r = frames[crc % SLOTS]; r; r = r->next) if (r->crc == crc && r->w == w && r->h == h) return r->own;
    return NULL;
}

int own_palette(uint32_t *home, uint32_t *steady)
{
    if (!have) return 0;
    memcpy(home, palette, sizeof palette);
    memcpy(steady, unchanging, sizeof unchanging);
    return 1;
}
