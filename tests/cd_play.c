/* cd.c: a CD audio track must come to its end. The drive answers "busy" while it plays, and a game
 * that waits for the music's end to start its next piece reads that. The table of contents is made
 * from each TrackNN.ogg's last page, which says how many samples the whole track has; a file that
 * holds less than that (pages lost from its middle, or a page the decoder cannot read) once ran
 * dry short of its place in the table and played nothing from then on, the drive busy for good.
 * The tracks here are made by the test: Ogg Vorbis files of silence, one byte a packet. */
#include "../runtime/runtime.h"
#include <assert.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

void cd_init(void);
void cd_sample(unsigned rate, int *l, int *r);
void cd_device_request(CPU *cpu);

/* what cd.c needs of the rest of the program */
const char *g_cd_dir, *g_disc_dir;
static uint32_t code_base[DS_CODE_N];
uint32_t *ds_code_base = code_base;
void trace(const char *fmt, ...) { (void)fmt; }
static char dir[] = "/tmp/cd_play.XXXXXX";
int dos_host_path(const char *dos, char *out, size_t n, int must_exist)   /* C:\MUSIC\TrackNN.ogg: the test's folder's */
{
    (void)must_exist;
    const char *name = strrchr(dos, '\\');
    struct stat st;
    snprintf(out, n, "%s/%s", dir, name ? name + 1 : dos);
    return stat(out, &st) == 0;
}

/* ---- a track of silence ---------------------------------------------------------
 * Ogg pages (a 27-byte header, the lengths of the packets, the packets; a CRC over it all) carry
 * Vorbis packets: the identification, the comments, the setup (one codebook, one floor, one
 * residue, one mapping, one mode: the least a decoder takes), then the sound. A sound packet of
 * one zero byte says "nothing in either channel"; with one block size, every packet after the
 * first is HALF samples. Each page's header says how many samples the track has by its end. */
enum { RATE = 44100, HALF = 4096, PER_PAGE = 8, OUT = 49716, FPS = 75 };

static uint32_t crc_table[256];
static uint32_t page_crc(const uint8_t *p, size_t n)
{
    uint32_t c = 0;
    if (!crc_table[1])
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t r = i << 24;
            for (int k = 0; k < 8; k++) r = (r << 1) ^ (r & 0x80000000u ? 0x04C11DB7u : 0);
            crc_table[i] = r;
        }
    while (n--) c = (c << 8) ^ crc_table[(c >> 24) ^ *p++];
    return c;
}
static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

static void page(FILE *f, int flags, uint32_t samples, uint32_t seq, const uint8_t *lens, int n, const uint8_t *body, int size)
{
    uint8_t p[27 + 255 + 255] = "OggS";
    assert(n <= 255 && size <= 255);
    p[5] = (uint8_t)flags; put32(p + 6, samples); put32(p + 14, 0x44534352); put32(p + 18, seq); p[26] = (uint8_t)n;
    memcpy(p + 27, lens, (size_t)n); memcpy(p + 27 + n, body, (size_t)size);
    put32(p + 22, page_crc(p, (size_t)(27 + n + size)));
    assert(fwrite(p, 1, (size_t)(27 + n + size), f) == (size_t)(27 + n + size));
}

static uint8_t setup[64]; static int setup_bits;
static void bits(unsigned v, int n) { for (int i = 0; i < n; i++, setup_bits++) if (v >> i & 1) setup[setup_bits >> 3] |= (uint8_t)(1 << (setup_bits & 7)); }   /* (n up to 24) */

/* TrackNN.ogg of PAGES pages of sound. The pages from LOSE up to the last (which stays) are left
 * out, and page ZERO is written as zeros (-1: none). Returns the samples the last page says the
 * track has; *HELD is the samples the file holds before its first fault. */
static unsigned write_track(int track, int pages, int lose, int zero, unsigned *held)
{
    static const uint8_t id[30] = { 1, 'v', 'o', 'r', 'b', 'i', 's', 0, 0, 0, 0, 2, RATE & 0xFF, RATE >> 8 & 0xFF, RATE >> 16, 0,
                                    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xDD /* both block sizes 2 * HALF */, 1 };
    static const uint8_t comment[16] = { 3, 'v', 'o', 'r', 'b', 'i', 's', 0, 0, 0, 0, 0, 0, 0, 0, 1 };
    uint8_t head[16 + 64], one[PER_PAGE], lens[2] = { 30, 0 };
    char path[64];
    snprintf(path, sizeof path, "%s/Track%02d.ogg", dir, track);
    FILE *f = fopen(path, "wb");
    assert(f);
    page(f, 2, 0, 0, lens, 1, id, 30);                           /* (2: the stream's first page) */
    memset(setup, 0, sizeof setup); memcpy(setup, "\5vorbis", 7); setup_bits = 56;
    bits(0, 8);                                                  /* one codebook: */
    bits(0x564342, 24); bits(1, 16); bits(2, 24);                /*   its mark, 1 dimension, 2 entries */
    bits(0, 2); bits(0, 5); bits(0, 5); bits(0, 4);              /*   a length each, both 1 bit; no values to look up */
    bits(0, 6); bits(0, 16);                                     /* one time transform (unused in Vorbis) */
    bits(0, 6); bits(1, 16); bits(0, 5); bits(0, 2); bits(6, 4); /* one floor: type 1, no partitions */
    bits(0, 6); bits(0, 16); bits(0, 24); bits(0, 24); bits(0, 24);   /* one residue: type 0, from 0 to 0, */
    bits(0, 6); bits(0, 8); bits(0, 4);                          /*   one class with no books */
    bits(0, 6); bits(0, 16); bits(0, 4); bits(0, 24);            /* one mapping: one submap, floor 0, residue 0 */
    bits(0, 6); bits(0, 1); bits(0, 16); bits(0, 16); bits(0, 8);   /* one mode: the short block, mapping 0 */
    bits(1, 1);                                                  /* the framing bit */
    int setup_len = (setup_bits + 7) / 8;
    memcpy(head, comment, 16); memcpy(head + 16, setup, (size_t)setup_len);
    lens[0] = 16; lens[1] = (uint8_t)setup_len;
    page(f, 0, 0, 1, lens, 2, head, 16 + setup_len);
    memset(one, 1, sizeof one);                                  /* (PER_PAGE packets of one byte) */
    static const uint8_t silence[PER_PAGE], nothing[27 + 2 * PER_PAGE];
    *held = 0;
    for (int p = 0, fault = 0; p < pages; p++) {
        int last = p == pages - 1;
        if (p >= lose && !last) { fault = 1; continue; }
        if (p == zero) { assert(fwrite(nothing, 1, sizeof nothing, f) == sizeof nothing); fault = 1; continue; }
        page(f, last ? 4 : 0, (uint32_t)(((p + 1) * PER_PAGE - 1) * HALF), (uint32_t)(p + 2), one, PER_PAGE, silence, PER_PAGE);   /* (4: the last page) */
        if (!fault) *held = (unsigned)(((p + 1) * PER_PAGE - 1) * HALF);
    }
    fclose(f);
    return (unsigned)((pages * PER_PAGE - 1) * HALF);
}

/* ---- the drive, as the game asks it (MSCDEX's device requests) ------------------- */
enum { HDR = 0x20000, CTL = 0x20100 };            /* the request's header and an IOCTL's control block, in guest memory */
static CPU cpu;

static unsigned request(int cmd)                  /* the request at HDR, sent: its status word */
{
    cpu.es = HDR >> 4; cpu.bx = 0;
    cpu.mem[HDR + 2] = (uint8_t)cmd;
    cd_device_request(&cpu);
    return cpu.mem[HDR + 3] | (unsigned)cpu.mem[HDR + 4] << 8;
}
static unsigned ioctl_in(int code, int arg)        /* IOCTL input CODE: its answer is at CTL */
{
    memset(cpu.mem + CTL, 0, 16);
    cpu.mem[CTL] = (uint8_t)code; cpu.mem[CTL + 1] = (uint8_t)arg;
    put32(cpu.mem + HDR + 14, (uint32_t)(CTL >> 4) << 16);
    return request(3);
}
static unsigned frames_of(const uint8_t *msf) { return (unsigned)msf[2] * 60 * FPS + msf[1] * FPS + msf[0]; }   /* a Red Book address (frame, second, minute) */
static unsigned track_start(int t) { assert(!(ioctl_in(0x0B, t) & 0x8000)); return frames_of(cpu.mem + CTL + 2); }
static int busy(void) { return (ioctl_in(6, 0) & 0x0200) != 0; }
static unsigned head(void) { ioctl_in(1, 1); return frames_of(cpu.mem + CTL + 2); }
static int track_now(void) { ioctl_in(0x0C, 0); return (cpu.mem[CTL + 2] >> 4) * 10 + (cpu.mem[CTL + 2] & 15); }   /* the Q channel's track (BCD) */
static void play(unsigned from, unsigned to)       /* PLAY AUDIO, HSG addressing: sectors counted from the data */
{
    cpu.mem[HDR + 13] = 0; put32(cpu.mem + HDR + 14, from - 150); put32(cpu.mem + HDR + 18, to - from);
    assert(!(request(132) & 0x8000));
}

/* The mixer takes samples until the drive is no longer busy: the seconds of sound that took, or -1
 * if the drive is still busy after LIMIT seconds. *SEEN is the last track the Q channel named. */
static double play_out(double limit, int *seen)
{
    long n = 0, most = (long)(limit * OUT);
    int l, r;
    while (busy()) {
        if (n >= most) return -1;
        if (seen) *seen = track_now();
        for (int i = 0; i < OUT / FPS; i++, n++) cd_sample(OUT, &l, &r);
    }
    cd_sample(OUT, &l, &r);
    assert(l == 0 && r == 0);                      /* (nothing more is mixed in) */
    return (double)n / OUT;
}

static int about(double got, double want) { return got > want - 0.05 && got < want + 0.05; }

int main(void)
{
    unsigned held[8], says[8];
    char cmd[64];
    assert(mkdtemp(dir));
    g_cd_dir = dir;
    cpu.mem = calloc(1, MEM_SIZE);
    assert(cpu.mem);
    says[2] = write_track(2, 6, 6, -1, &held[2]);   /* a whole track: 6 pages, 4.4 seconds */
    says[3] = write_track(3, 6, 2, -1, &held[3]);   /* its last page says 4.4 seconds; pages 2 to 4 are lost */
    says[4] = write_track(4, 3, 3, -1, &held[4]);   /* a whole track, 2.1 seconds */
    says[5] = write_track(5, 6, 6, 3, &held[5]);    /* page 3 of 6 cannot be read */
    { char bad[64]; snprintf(bad, sizeof bad, "%s/Track06.ogg", dir);   /* not an Ogg file at all: no decoder opens it */
      FILE *f = fopen(bad, "wb"); assert(f); fputs("not a track", f); fclose(f); }
    says[7] = write_track(7, 3, 3, -1, &held[7]);   /* a whole track after it, 2.1 seconds */
    assert(held[2] == says[2] && held[4] == says[4] && held[3] < says[3] / 2 && held[5] < says[5] * 2 / 3);
    cd_init();

    /* the table of contents: the data track and the six here, each as long as its last page says; the one that
     * cannot be opened keeps its number and a place of two seconds (it dropped every track from it on) */
    assert(!(ioctl_in(0x0A, 0) & 0x8000) && cpu.mem[CTL + 1] == 1);
    if (cpu.mem[CTL + 2] != 7) { fprintf(stderr, "track 6 cannot be opened: the table of contents ends at track %d, not 7\n", cpu.mem[CTL + 2]); return 1; }
    unsigned start[9];
    for (int t = 2; t <= 7; t++) start[t] = track_start(t);
    ioctl_in(0x0A, 0); start[8] = frames_of(cpu.mem + CTL + 3);   /* the lead-out */
    for (int t = 2; t <= 7; t++) if (t != 6) assert(start[t + 1] - start[t] == says[t] * FPS / RATE + 1);
    assert(start[7] - start[6] == 2 * FPS);
    assert(!busy());

    /* a whole track plays for as long as it is, and then the drive is free, its head at the play's end */
    double took;
    play(start[2], start[3]);
    assert(busy() && track_now() == 2);
    took = play_out(60, NULL);
    assert(about(took, (double)says[2] / RATE));
    assert(!busy() && head() == start[3]);

    /* a track cut short ends where its sound ends: the drive is not busy for good */
    play(start[3], start[4]);
    assert(busy());
    took = play_out(60, NULL);
    if (took < 0) { fprintf(stderr, "track 3 holds %.1f s of its %.1f s: the drive is still busy a minute after it began\n", (double)held[3] / RATE, (double)says[3] / RATE); return 1; }
    assert(took < (double)says[3] / RATE - 1);      /* (it did not play silence to the table's end either) */
    assert(!busy() && head() == start[4]);

    /* a play of two tracks goes on into the second when the first runs dry */
    int seen = 0;
    play(start[3], start[5]);
    took = play_out(60, &seen);
    assert(took > 0 && seen == 4 && !busy() && head() == start[5]);
    assert(took > (double)says[4] / RATE && took < (double)(says[3] + says[4]) / RATE - 1);

    /* a page the decoder cannot read ends the track there, as the file's end does */
    play(start[5], start[6]);
    took = play_out(60, NULL);
    assert(took > 0 && took < (double)says[5] / RATE - 1);
    assert(!busy() && head() == start[6]);
    /* the track that cannot be opened plays nothing: the drive is free at once; the one after it plays whole */
    play(start[6], start[7]);
    assert(!busy());
    play(start[7], start[8]);
    assert(busy() && track_now() == 7);
    took = play_out(60, NULL);
    assert(about(took, (double)says[7] / RATE));
    assert(!busy() && head() == start[8]);

    snprintf(cmd, sizeof cmd, "rm -rf %s", dir);
    assert(system(cmd) == 0);
    puts("CD track end tests passed");
    return 0;
}
