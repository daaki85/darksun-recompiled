/* The frames with colors of their own (own_colors.h), read from OWNCOLOR.DAT and OWNSCRN.DAT (the windows' pictures), which the
 * Loader keeps beside its copies of the game's files, drive D: (the mod's dsloader/owncolors.py): "OWNCOL1" and a zero, the palette (256 times red, green, blue), the
 * area's numbers that never change (256 times 1 or 0, red, green, blue), then a record for each frame:
 * the CRC-32 of its width, height and unpacked numbers, the width and height (16 bits each), and a byte for each dot. A figure dressed
 * anew while the game runs adds records at the end of OWNCOLOR.DAT. Shattered Lands has one such file, OWNHOME.DAT. */
#include "own_colors.h"
#include "paints.h"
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
static void read_more(const char *name, int which)
{
    static struct { int off; long read_to; } files[2];
    if (files[which].off) return;
    char path[1024];
    if (!dos_host_path(name, path, sizeof path, 1)) return;
    FILE *f = fopen(path, "rb");
    if (!f) return;
    fseek(f, 0, SEEK_END);
    long end = ftell(f);
    if (end > MOST) end = MOST;
    long read_to = files[which].read_to;
    if (!read_to && end >= HEAD) {
        uint8_t head[HEAD];
        fseek(f, 0, SEEK_SET);
        if (fread(head, 1, HEAD, f) != HEAD || memcmp(head, "OWNCOL1", 8)) { files[which].off = 1; fclose(f); return; }
        for (int i = 0; i < 256 && !have; i++)
            palette[i] = 0xFF000000u | (uint32_t)head[8+3*i] << 16 | (uint32_t)head[9+3*i] << 8 | head[10+3*i];
        for (int i = 0; i < 256 && !have; i++) {
            const uint8_t *s = head + 776 + 4*i;
            unchanging[i] = s[0] ? 0xFF000000u | (uint32_t)s[1] << 16 | (uint32_t)s[2] << 8 | s[3] : 0;
        }
        read_to = HEAD;
        have = 1;
    }
    if (read_to) fseek(f, read_to, SEEK_SET);
    uint8_t at[8];
    while (read_to && read_to + 8 <= end && fread(at, 1, 8, f) == 8) {
        unsigned w = at[4] | at[5] << 8, h = at[6] | at[7] << 8;
        if (!w || !h || w > 320 || h > 200) { files[which].off = 1; break; }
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
    files[which].read_to = read_to;
    fclose(f);
}

unsigned own_news(int sequel)
{
    static uint64_t next;
    uint64_t now = host_us();
    if (now < next) return news;
    next = now + 250000;
    read_more(sequel ? "D:OWNCOLOR.DAT" : "D:OWNHOME.DAT", 0);
    if (sequel) read_more("D:OWNSCRN.DAT", 1);
    return news;
}

uint32_t own_crc(const uint8_t *pixels, unsigned w, unsigned h)
{
    const uint8_t size[4] = {(uint8_t)w, (uint8_t)(w >> 8), (uint8_t)h, (uint8_t)(h >> 8)};
    return crc_of(crc_of(0, size, 4), pixels, (size_t)w*h);
}

const uint8_t *own_frame(const uint8_t *pixels, unsigned w, unsigned h)
{
    static int off = -1;
    if (off < 0) { const char *s = getenv("DS_WIDE_OWN"); off = s && !strcmp(s, "0"); }
    if (off) return NULL;
    uint32_t crc = own_crc(pixels, w, h);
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

/* The windows. For each dot of the screen its last numbers with an ink of their own (no shine), the newest first; an ink of 0 is no entry. */
enum { SCREEN = 64000, KEPT = 6, ARTS = 8, FAR_OFF = 400 };
static struct { uint8_t number; uint16_t ink; } kept[SCREEN][KEPT];
static uint16_t shown_ink[SCREEN];
static uint8_t shown_number[SCREEN];
/* The pictures kept, by where they are, and the last one asked for (NULL: PICTURE isn't one of them) */
enum { PICTURES = 24 };
typedef struct { const uint8_t *picture; uint8_t number[SCREEN]; uint16_t ink[SCREEN]; } Picture;
static Picture *pictures[PICTURES], *asked;
static const uint8_t *asked_for;
static int strange;              /* (the colors on the screen are no area's: own_window_colors) */

static int remembered(unsigned at, uint8_t number)
{
    if (shown_number[at] == number) return shown_ink[at] ? shown_ink[at] : number;   /* (it is what stands there now) */
    for (int k = 0; k < KEPT && kept[at][k].ink; k++) if (kept[at][k].number == number) return kept[at][k].ink;
    return number;
}

/* INK as it can be shown now: where the colors on the screen are not the ones it was made for it is NUMBER. */
static int here(int ink, uint8_t number)
{
    if (ink >= PAINT_FIRST) return PAINT_IS(ink) & PAINT_OFF || (strange && !(PAINT_IS(ink) & PAINT_SCENE)) ? number : ink;
    return strange ? number : ink;
}

int own_ink(unsigned at, uint8_t number) { return at >= SCREEN ? number : here(remembered(at, number), number); }

static Picture *picture_of(const uint8_t *picture)
{
    if (picture != asked_for) {
        int k = 0;
        while (k < PICTURES && pictures[k] && pictures[k]->picture != picture) k++;
        asked = k < PICTURES ? pictures[k] : NULL;
        asked_for = picture;
    }
    return asked;
}

static Picture *picture_new(const uint8_t *picture)
{
    Picture *p = picture_of(picture);
    if (p) return p;
    int k = 0;
    while (k < PICTURES && pictures[k]) k++;
    if (k == PICTURES || !(p = calloc(1, sizeof *p))) return NULL;
    p->picture = picture;
    asked_for = NULL;
    return pictures[k] = p;
}

static int ink_in(const Picture *p, unsigned at, uint8_t number)
{
    if (!p || p->number[at] != number) return remembered(at, number);
    return p->ink[at] ? p->ink[at] : number;
}

int own_ink_in(const uint8_t *picture, unsigned at)
{
    return at >= SCREEN ? picture[at] : here(ink_in(picture_of(picture), at, picture[at]), picture[at]);
}

void own_keep(uint8_t *kept_as, const uint8_t *picture)
{
    Picture *to = picture_new(kept_as);
    const Picture *from = picture_of(picture);
    memcpy(kept_as, picture, SCREEN);
    if (!to) return;
    for (unsigned i = 0; i < SCREEN; i++) {
        int ink = ink_in(from, i, picture[i]);
        to->number[i] = picture[i];
        to->ink[i] = (uint16_t)(ink == picture[i] ? 0 : ink);
    }
}

int own_ink_now(unsigned at, uint8_t number)
{
    return at < SCREEN && shown_ink[at] && shown_number[at] == number ? here(shown_ink[at], number) : number;
}

int own_art_ink(const uint8_t *pixels, unsigned w, unsigned h, unsigned at)
{
    static struct { const uint8_t *pixels; uint16_t *ink; unsigned w, h, news, painted; } arts[ARTS];
    int k = 0;
    while (k < ARTS-1 && arts[k].pixels && (arts[k].pixels != pixels || arts[k].w != w || arts[k].h != h)) k++;
    if (arts[k].pixels != pixels || arts[k].w != w || arts[k].h != h || arts[k].news != news || arts[k].painted != paint_news) {
        const uint8_t *own = have ? own_frame(pixels, w, h) : NULL;
        arts[k].pixels = pixels; arts[k].w = w; arts[k].h = h; arts[k].news = news; arts[k].painted = paint_news;
        free(arts[k].ink);
        arts[k].ink = own || paint_news ? calloc((size_t)w*h, sizeof *arts[k].ink) : NULL;
        for (unsigned i = 0; own && arts[k].ink && i < w*h; i++) arts[k].ink[i] = own[i] ? (uint16_t)(OWN_FIRST + own[i]) : 0;
        if (paint_news && arts[k].ink && !paints_ink(pixels, w, h, arts[k].ink) && !own) { free(arts[k].ink); arts[k].ink = NULL; }
    }
    return arts[k].ink && arts[k].ink[at] ? here(arts[k].ink[at], pixels[at]) : pixels[at];
}

void own_shown(const uint8_t *pixels, const uint16_t *inks, int live)
{
    if (live) { memcpy(shown_ink, inks, sizeof shown_ink); memcpy(shown_number, pixels, SCREEN); }
    Picture *p = live ? NULL : picture_new(pixels);
    if (p) { memcpy(p->number, pixels, SCREEN); memcpy(p->ink, inks, sizeof p->ink); }
    for (int i = 0; i < SCREEN; i++) {
        if (inks[i] >= SHINE_FIRST && inks[i] < PAINT_FIRST) continue;
        if (!inks[i] || (kept[i][0].number == pixels[i] && kept[i][0].ink == inks[i])) continue;
        int k = 0;
        while (k < KEPT-1 && kept[i][k].ink && kept[i][k].number != pixels[i]) k++;
        for (; k > 0; k--) kept[i][k] = kept[i][k-1];
        kept[i][0].number = pixels[i];
        kept[i][0].ink = inks[i];
    }
}

void own_window_colors(const uint32_t *pal, uint32_t *all)
{
    memmove(all, pal, 256*sizeof *all);
    memcpy(all + OWN_FIRST, pal, 256*sizeof *all);
    strange = have;          /* (without the file only the shines have an ink of their own, and theirs follow PAL) */
    if (!have) return;
    OwnFade fade = own_fade(unchanging, pal);
    float off = 0;
    int n = 0;
    for (int i = 0; i < 256; i++) if (unchanging[i]) {
        uint32_t c = own_fade_color(&fade, unchanging[i]);
        n++;
        for (int at = 0; at < 24; at += 8) { float d = (float)(c >> at & 255) - (float)(pal[i] >> at & 255); off += d*d; }
    }
    strange = !n || off > (float)(FAR_OFF*n);
    if (!strange) for (int i = 0; i < 256; i++) all[OWN_FIRST + i] = own_fade_color(&fade, palette[i]);
}
