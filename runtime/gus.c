/* A Gravis UltraSound for the game's GUS music driver (ADV 17), with the player's own patches.
 *
 * Under DOS that driver plays through Gravis's UltraMID, a resident program that holds the card's
 * instruments: the driver looks for the text "ULTRAMID" at offset 0103h of the segments interrupt
 * vectors 78h-7Fh point to, then far-calls that vector's address with a function number in AX.
 * Function 10h sends one MIDI byte (in CL); 16h asks whether the music may be served now (nonzero:
 * yes) and 17h ends that; 1Ah and 1Bh start and stop; 0Bh hands over a sequence's event list (for
 * UltraMID to load the instruments it needs); 0Eh comes with a sequence's start. That is all of
 * UltraMID the driver uses (ADV 17's code, read 2026-11-30), so this file stands in for it: a
 * stub segment at FFE1h with the text, vector 78h pointing into it, the calls answered in C, and
 * the MIDI played by a small wavetable synthesizer from Gravis-format patch files (.pat), mixed
 * into audio.c beside the OPL and the digital sound.
 *
 * The patches are the player's, nothing of Gravis's is shipped: named in dsun.ini (guspatches=)
 * or DS_GUS_PATCHES, either
 *   - a folder of Gravis's own patches (ULTRASND\MIDI: acpiano.pat, ...), the instruments named
 *     by the game's own UltraMID map (UM206A.INI, UM206.INI or UM200.INI, the one the game's
 *     SOUND.BAT would take for those files), or
 *   - a TiMidity configuration (a .cfg file, or a folder holding timidity.cfg, gravis.cfg,
 *     freepats.cfg or ultrasnd.cfg), as eawpats and freepats come with.
 * With patches the runtime's SOUND.CFG stand-in chooses the GUS driver (dos.c); without, nothing
 * changes.
 *
 * The synthesizer plays a patch as TiMidity does, more or less: the sample whose range holds the
 * note, looped as the patch says, through its six-stage volume envelope (held after the third
 * stage until the note ends), drums with their loops and envelopes left out, every sample scaled
 * to full height unless the configuration gives amp=. MIDI is queued with its time and applied
 * when the rendering reaches that moment, as audio.c does with the OPL's registers. */
#include "runtime.h"
#include <ctype.h>
#include <dirent.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int dos_host_path(const char *dos, char *out, size_t n, int must_exist);   /* dos.c: a file in the game's folder */

/* ---- the patches ------------------------------------------------------------------------- */

typedef struct {
    float *data;                     /* the sample, -1..1, with one more point past the end */
    int len;                         /* points */
    double loop_start, loop_end;     /* in points */
    int looped, pingpong;
    int envelope;                    /* the envelope is used */
    int sustain;                     /* it holds after its third stage while the key is down */
    double rate;                     /* its sample rate */
    double low, high, root;          /* frequencies, Hz */
    double scale_note, scale_factor; /* keyboard tracking: scale_factor 1024 = a semitone a key */
    int pan;                         /* 0..15, 7 the middle */
    double env_rate[6];              /* envelope steps per output sample, in offset units */
    double env_level[6];             /* 0..255 */
    float volume;
} Sample;

typedef struct {
    Sample *s;
    int n;
    int note;                        /* a drum's note to play at (cfg note=), -1 none */
} Patch;

#define NPATCH 256                   /* 0-127 instruments, 128+n drum note n */
static Patch *g_patch[NPATCH];
static char *g_name[NPATCH];         /* the file each takes (NULL: none) */
static int g_amp[NPATCH];            /* cfg amp= (percent), -1: scale to full height */
static int g_note[NPATCH];           /* cfg note=, -1 */
static unsigned char g_tried[NPATCH];
static short g_alt[NPATCH][4];       /* the UltraMID map's stand-ins for a missing patch, 1024K's first; -1 none */
static char g_dir[1024];             /* where the names are looked for */
static int g_rate = 49716;
static int g_on;
static unsigned long g_bytes, g_msgs, g_notes, g_loaded, g_missing;

static FILE *open_ci(const char *dir, const char *name)   /* DIR/NAME, the name's case as it comes */
{
    char path[2100];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "rb");
    if (f) return f;
    const char *slash = strrchr(name, '/');            /* a cfg's "Tone_000/000_x.pat": one level */
    char sub[1024] = "", base[512];
    if (slash) { snprintf(sub, sizeof sub, "%.*s", (int)(slash - name), name); snprintf(base, sizeof base, "%s", slash + 1); }
    else snprintf(base, sizeof base, "%s", name);
    char where[2100];
    snprintf(where, sizeof where, "%s%s%s", dir, *sub ? "/" : "", sub);
    DIR *d = opendir(where);
    if (!d) return NULL;
    struct dirent *e;
    while ((e = readdir(d)))
        if (!strcasecmp(e->d_name, base)) {
            snprintf(path, sizeof path, "%s/%s", where, e->d_name);
            f = fopen(path, "rb");
            break;
        }
    closedir(d);
    return f;
}

static int exists_ci(const char *dir, const char *name)
{
    FILE *f = open_ci(dir, name);
    if (f) fclose(f);
    return f != NULL;
}

static unsigned u16le(const unsigned char *p) { return p[0] | p[1] << 8; }
static unsigned long u32le(const unsigned char *p) { return p[0] | p[1] << 8 | (unsigned long)p[2] << 16 | (unsigned long)p[3] << 24; }

/* The envelope rate byte as GF1 has it: six bits of step, two of range (each range eight times
 * slower), as TiMidity converts it: offset units a second = step << 3*(3-range), times 44100/8192. */
static double env_rate(unsigned b)
{
    double r = (double)((b & 63) << (3 * (3 - ((b >> 6) & 3))));
    return r * 44100.0 / 8192.0 / g_rate;
}

static Patch *load_pat(const char *name, int drum, int amp)
{
    FILE *f = open_ci(g_dir, name);
    if (!f) {
        char with[600];                                 /* names in the maps come without .pat */
        snprintf(with, sizeof with, "%s.pat", name);
        f = open_ci(g_dir, with);
    }
    if (!f) return NULL;
    unsigned char h[239];
    Patch *p = NULL;
    if (fread(h, 1, 239, f) != 239 || (memcmp(h, "GF1PATCH110", 11) && memcmp(h, "GF1PATCH100", 11))) goto out;
    int nsamples = h[198];                              /* the first layer's samples */
    if (nsamples < 1) goto out;
    p = calloc(1, sizeof *p);
    p->s = calloc((size_t)nsamples, sizeof *p->s);
    p->note = -1;
    for (int i = 0; i < nsamples; i++) {
        unsigned char s[96];
        if (fread(s, 1, 96, f) != 96) break;
        unsigned frac = s[7];
        unsigned long bytes = u32le(s + 8), ls = u32le(s + 12), le = u32le(s + 16);
        unsigned modes = s[55];
        int bits16 = modes & 1, unsign = modes & 2;
        Sample *sp = &p->s[p->n];
        int width = bits16 ? 2 : 1;
        sp->len = (int)(bytes / (unsigned long)width);
        if (sp->len < 2 || bytes > 64u << 20) { fseek(f, (long)bytes, SEEK_CUR); continue; }
        unsigned char *raw = malloc(bytes);
        if (!raw || fread(raw, 1, bytes, f) != bytes) { free(raw); break; }
        sp->data = malloc(sizeof(float) * (size_t)(sp->len + 1));
        float peak = 0;
        for (int k = 0; k < sp->len; k++) {
            int v;
            if (bits16) { v = (int16_t)u16le(raw + 2 * k); if (unsign) v = (int)u16le(raw + 2 * k) - 32768; }
            else { v = (int8_t)raw[k] * 256; if (unsign) v = ((int)raw[k] - 128) * 256; }
            sp->data[k] = (float)v / 32768.0f;
            if ((float)fabs(sp->data[k]) > peak) peak = (float)fabs(sp->data[k]);
        }
        if (modes & 16) for (int a = 0, b = sp->len - 1; a < b; a++, b--) { float t = sp->data[a]; sp->data[a] = sp->data[b]; sp->data[b] = t; }
        sp->data[sp->len] = sp->data[sp->len - 1];
        free(raw);
        sp->loop_start = ((double)ls + (frac & 15) / 16.0) / width;
        sp->loop_end = ((double)le + (frac >> 4) / 16.0) / width;
        if (sp->loop_end > sp->len) sp->loop_end = sp->len;
        sp->looped = (modes & 4) && sp->loop_end > sp->loop_start + 1;
        sp->pingpong = (modes & 8) != 0;
        sp->envelope = (modes & 64) != 0;
        sp->sustain = (modes & 32) != 0;
        sp->rate = u16le(s + 20);
        sp->low = u32le(s + 22) / 1000.0;
        sp->high = u32le(s + 26) / 1000.0;
        sp->root = u32le(s + 30) / 1000.0;
        sp->pan = s[36] & 15;
        for (int k = 0; k < 6; k++) { sp->env_rate[k] = env_rate(s[37 + k]); sp->env_level[k] = s[43 + k]; }
        sp->scale_note = u16le(s + 56);
        sp->scale_factor = u16le(s + 58);
        if (sp->scale_factor > 2048) sp->scale_factor = 1024;
        if (sp->rate <= 0 || sp->root <= 0) { free(sp->data); continue; }
        if (drum) { sp->looped = 0; sp->envelope = 0; }      /* TiMidity's way with drums */
        /* and with odd envelopes: none for a sample with no loop (nothing to hold), none where
         * every rate is the fastest or the last stage ends loud */
        if (!sp->looped || !memcmp(s + 37, "??????", 6) || s[48] >= 100) sp->envelope = 0;
        sp->volume = amp >= 0 ? amp / 100.0f : (peak > 0 ? 1.0f / peak : 1.0f);
        p->n++;
    }
out:
    fclose(f);
    if (p && !p->n) { free(p->s); free(p); p = NULL; }
    return p;
}

/* the patch for program PROG (128 + note for a drum), loaded the first time; NULL: none */
static Patch *patch(int prog)
{
    if (prog < 0 || prog >= NPATCH) return NULL;
    if (!g_tried[prog]) {
        g_tried[prog] = 1;
        if (g_name[prog]) {
            Patch *p = load_pat(g_name[prog], prog >= 128, g_amp[prog]);
            if (p) { p->note = g_note[prog]; g_loaded++; trace("[gus] %s %d: %s, %d samples\n", prog >= 128 ? "drum" : "program", prog & 127, g_name[prog], p->n); }
            else { g_missing++; trace("[gus] no patch %s for %s %d\n", g_name[prog], prog >= 128 ? "drum" : "program", prog & 127); }
            g_patch[prog] = p;                          /* (read only after this; the queue's order publishes it) */
        }
        /* none: the UltraMID map's stand-in (as it plays on a card with less memory), else for an
         * instrument the first of its family of eight that there is */
        for (int k = 0; k < 4 && !g_patch[prog]; k++)
            if (g_alt[prog][k] >= 0 && g_alt[prog][k] != prog) g_patch[prog] = patch(g_alt[prog][k]);
        if (!g_patch[prog] && prog < 128)
            for (int k = prog & ~7; k < (prog | 7) && !g_patch[prog]; k++) if (k != prog && g_name[k]) g_patch[prog] = patch(k);
    }
    return g_patch[prog];
}

/* ---- the maps: the game's UltraMID one, or a TiMidity configuration ------------------------- */

static void set_name(int prog, const char *name, int amp, int note)
{
    if (prog < 0 || prog >= NPATCH || !*name) return;
    free(g_name[prog]);
    g_name[prog] = strdup(name);
    g_amp[prog] = amp; g_note[prog] = note;
}

static int read_um_ini(const char *path)            /* "prog, 256K, 512K, 768K, 1024K, name" */
{
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[256]; int n = 0;
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#') continue;
        int prog, a, b, c, d; char name[64];
        if (sscanf(line, " %d , %d , %d , %d , %d , %63s", &prog, &a, &b, &c, &d, name) == 6 && prog >= 0 && prog < NPATCH) {
            set_name(prog, name, -1, -1); n++;
            g_alt[prog][0] = (short)d; g_alt[prog][1] = (short)c; g_alt[prog][2] = (short)b; g_alt[prog][3] = (short)a;
            for (int k = 0; k < 4; k++) if (g_alt[prog][k] < 0 || g_alt[prog][k] >= NPATCH) g_alt[prog][k] = -1;
        }
    }
    fclose(f);
    return n;
}

static int read_cfg(const char *path, int depth)
{
    FILE *f = fopen(path, "r");
    if (!f || depth > 4) { if (f) fclose(f); return 0; }
    char line[1100]; int n = 0, drums = 0, bank = 0;
    while (fgets(line, sizeof line, f)) {
        char *c = strchr(line, '#'); if (c) *c = 0;
        char *w[8]; int nw = 0;
        for (char *t = strtok(line, " \t\r\n"); t && nw < 8; t = strtok(NULL, " \t\r\n")) w[nw++] = t;
        if (!nw) continue;
        if (!strcmp(w[0], "dir") && nw > 1) {
            if (w[1][0] == '/' || (w[1][0] && w[1][1] == ':')) snprintf(g_dir, sizeof g_dir, "%s", w[1]);
            else { char rel[2100]; snprintf(rel, sizeof rel, "%s/%s", g_dir, w[1]); snprintf(g_dir, sizeof g_dir, "%s", rel); }
        } else if (!strcmp(w[0], "source") && nw > 1) {
            char inc[2100];
            if (w[1][0] == '/' || (w[1][0] && w[1][1] == ':')) snprintf(inc, sizeof inc, "%s", w[1]);
            else snprintf(inc, sizeof inc, "%s/%s", g_dir, w[1]);
            n += read_cfg(inc, depth + 1);
        } else if (!strcmp(w[0], "bank")) { drums = 0; bank = nw > 1 ? atoi(w[1]) : 0; }
        else if (!strcmp(w[0], "drumset")) { drums = 1; bank = nw > 1 ? atoi(w[1]) : 0; }
        else if (isdigit((unsigned char)w[0][0]) && nw > 1 && bank == 0) {
            int amp = -1, note = -1;
            for (int k = 2; k < nw; k++) {
                if (!strncmp(w[k], "amp=", 4)) amp = atoi(w[k] + 4);
                if (!strncmp(w[k], "note=", 5)) note = atoi(w[k] + 5);
            }
            set_name(atoi(w[0]) + (drums ? 128 : 0), w[1], amp, note); n++;
        }
    }
    fclose(f);
    return n;
}

static int is_dir(const char *p) { DIR *d = opendir(p); if (d) closedir(d); return d != NULL; }

/* ---- the synthesizer ----------------------------------------------------------------------- */

#define NVOICE 48
#define GAIN 6500.0f                    /* a voice at full height, before the mix */
typedef struct {
    int on;                          /* 0 free, 1 playing */
    int chan, note, held;            /* held: the key is down (or the pedal holds it) */
    const Sample *s;
    double pos, step;                /* in points; step before bend */
    int dir;                         /* 1, or -1 going back in a ping-pong loop */
    int stage;                       /* envelope stage 0-5; 6 done */
    double level;                    /* envelope, 0..255 */
    float vel;                       /* the note's own loudness */
    float fade;                      /* 1, falling to 0 when the voice is cut */
    int cut;
    unsigned long age;
} Voice;

typedef struct {
    int program, volume, expression, pan, bend, bend_range, rpn_lsb, rpn_msb, pedal;
    int pan_set;
    double bend_mul;                 /* the bend as a frequency ratio */
} Channel;

static Voice g_voice[NVOICE];
static Channel g_chan[16];
static unsigned long g_age;

static float g_curve[128], g_env_amp[4096];
static float curve(int v) { return g_curve[v & 127]; }

static void reset_channels(void)
{
    for (int c = 0; c < 16; c++) {
        Channel *ch = &g_chan[c];
        memset(ch, 0, sizeof *ch);
        ch->volume = 100; ch->expression = 127; ch->pan = 64; ch->bend = 8192; ch->bend_range = 2;
        ch->rpn_lsb = ch->rpn_msb = 127; ch->bend_mul = 1.0;
    }
}

static double bend_ratio(const Channel *ch) { return pow(2.0, (ch->bend - 8192) / 8192.0 * ch->bend_range / 12.0); }

static void release(Voice *v)
{
    v->held = 0;
    if (v->s->envelope) { if (v->stage < 3) v->stage = 3; }
    else if (v->s->looped) v->cut = 1;               /* no envelope to end it: a quick fade */
}

static void note_off(int c, int note)
{
    for (int i = 0; i < NVOICE; i++) {
        Voice *v = &g_voice[i];
        if (v->on && v->chan == c && v->note == note && v->held == 1) {
            if (g_chan[c].pedal) v->held = 2; else release(v);
        }
    }
}

static void note_on(int c, int note, int vel)
{
    if (vel == 0) { note_off(c, note); return; }
    int drum = c == 9;
    Patch *p = drum ? g_patch[128 + note] : g_patch[g_chan[c].program];
    if (!p) return;
    int play = drum && p->note >= 0 ? p->note : note;
    double freq = 440.0 * pow(2.0, (play - 69) / 12.0);
    const Sample *s = NULL;
    for (int k = 0; k < p->n && !s; k++) if (freq >= p->s[k].low && freq <= p->s[k].high) s = &p->s[k];
    if (!s) {                                          /* none covers it: the nearest root */
        double best = 1e30;
        for (int k = 0; k < p->n; k++) { double d = fabs(log(freq / p->s[k].root)); if (d < best) { best = d; s = &p->s[k]; } }
    }
    if (s->scale_factor != 1024) {                     /* keyboard tracking other than a semitone a key */
        double sn = s->scale_note ? s->scale_note : 60;
        freq = 440.0 * pow(2.0, ((sn + (play - sn) * s->scale_factor / 1024.0) - 69) / 12.0);
    }
    for (int i = 0; i < NVOICE; i++)                   /* the same key again: the old one goes */
        if (g_voice[i].on && g_voice[i].chan == c && g_voice[i].note == note) g_voice[i].cut = 1;
    Voice *v = NULL;
    for (int i = 0; i < NVOICE && !v; i++) if (!g_voice[i].on) v = &g_voice[i];
    if (!v) {                                          /* none free: the oldest released, else the oldest */
        for (int i = 0; i < NVOICE; i++) if (!g_voice[i].held && (!v || g_voice[i].age < v->age)) v = &g_voice[i];
        if (!v) for (int i = 0; i < NVOICE; i++) if (!v || g_voice[i].age < v->age) v = &g_voice[i];
    }
    memset(v, 0, sizeof *v);
    v->on = 1; v->chan = c; v->note = note; v->held = 1; v->s = s;
    v->step = freq / s->root * s->rate / g_rate;
    v->dir = 1; v->fade = 1.0f; v->vel = curve(vel);
    v->level = s->envelope ? 0 : 255;
    v->age = ++g_age;
    g_notes++;
}

static void controller(int c, int num, int val)
{
    Channel *ch = &g_chan[c];
    switch (num) {
    case 7: ch->volume = val; break;
    case 10: ch->pan = val; ch->pan_set = 1; break;
    case 11: ch->expression = val; break;
    case 64:
        ch->pedal = val >= 64;
        if (!ch->pedal) for (int i = 0; i < NVOICE; i++) if (g_voice[i].on && g_voice[i].chan == c && g_voice[i].held == 2) release(&g_voice[i]);
        break;
    case 100: ch->rpn_lsb = val; break;
    case 101: ch->rpn_msb = val; break;
    case 6: if (ch->rpn_lsb == 0 && ch->rpn_msb == 0) { ch->bend_range = val; ch->bend_mul = bend_ratio(ch); } break;
    case 121: ch->volume = 100; ch->expression = 127; ch->bend = 8192; ch->bend_mul = 1.0; ch->pedal = 0; break;
    case 120: for (int i = 0; i < NVOICE; i++) if (g_voice[i].on && g_voice[i].chan == c) g_voice[i].cut = 1; break;
    case 123: for (int i = 0; i < NVOICE; i++) if (g_voice[i].on && g_voice[i].chan == c && g_voice[i].held) release(&g_voice[i]); break;
    }
}

static void midi_msg(unsigned m)
{
    unsigned st = m & 0xFF, d1 = (m >> 8) & 0x7F, d2 = (m >> 16) & 0x7F;
    int c = st & 15;
    switch (st & 0xF0) {
    case 0x80: note_off(c, (int)d1); break;
    case 0x90: note_on(c, (int)d1, (int)d2); break;
    case 0xB0: controller(c, (int)d1, (int)d2); break;
    case 0xC0: g_chan[c].program = (int)d1; break;
    case 0xE0: g_chan[c].bend = (int)(d1 | d2 << 7); g_chan[c].bend_mul = bend_ratio(&g_chan[c]); break;
    }
}

/* one voice's next sample, mono; 0 and the voice freed when it ends */
static float voice_sample(Voice *v)
{
    const Sample *s = v->s;
    /* the envelope: toward the stage's level at its rate; held after stage 2 while the key is down */
    if (s->envelope && v->stage < 6 && !(v->stage == 3 && v->held && s->sustain)) {
        double target = s->env_level[v->stage], r = s->env_rate[v->stage];
        if (r <= 0 || fabs(v->level - target) <= r) { v->level = target; v->stage++; }
        else v->level += v->level < target ? r : -r;
        if (v->stage == 6 || (v->stage > 3 && v->level < 1)) { v->on = 0; return 0; }
    }
    if (v->cut) { v->fade -= 1.0f / 256; if (v->fade <= 0) { v->on = 0; return 0; } }
    int i = (int)v->pos;
    double f = v->pos - i;
    float out = (float)(s->data[i] + (s->data[i + 1] - s->data[i]) * f);
    double step = v->step * g_chan[v->chan].bend_mul;
    v->pos += step * v->dir;
    if (s->looped) {
        if (s->pingpong) {
            if (v->dir > 0 && v->pos >= s->loop_end) { v->pos = 2 * s->loop_end - v->pos; v->dir = -1; }
            else if (v->dir < 0 && v->pos <= s->loop_start) { v->pos = 2 * s->loop_start - v->pos; v->dir = 1; }
            if (v->pos < 0) v->pos = 0;
            if (v->pos > s->len - 1) v->pos = s->len - 1;
        } else if (v->pos >= s->loop_end) {
            double span = s->loop_end - s->loop_start;
            while (v->pos >= s->loop_end) v->pos -= span;
        }
    } else if (v->pos >= s->len - 1) v->on = 0;
    float amp = s->envelope ? g_env_amp[(int)(v->level * 16) & 4095] : 1.0f;
    return (float)(out * amp) * v->vel * s->volume * v->fade;
}

/* ---- MIDI in, queued by its time ------------------------------------------------------------ */

#define QUEUE 8192
typedef struct { uint64_t t; unsigned msg; } Msg;
static Msg g_q[QUEUE];
static volatile unsigned g_qr, g_qw;
static unsigned g_msg, g_msg_len, g_msg_need, g_running;
static int g_in_sysex;
static int g_program[16];            /* each channel's program, as the game's thread last sent it */

static void queue_msg(unsigned m)
{
    unsigned st = m & 0xFF, d1 = (m >> 8) & 0x7F;
    /* the patches a message needs are loaded here, on the game's thread, before it is queued */
    if ((st & 0xF0) == 0xC0) { g_program[st & 15] = (int)d1; patch((int)d1); }
    if ((st & 0xF0) == 0x90) patch((st & 15) == 9 ? 128 + (int)d1 : g_program[st & 15]);
    unsigned w = g_qw, n = (w + 1) % QUEUE;
    if (n == g_qr) return;
    g_q[w].t = host_us(); g_q[w].msg = m;
    g_qw = n;
    g_msgs++;
}

static void midi_byte(unsigned b)
{
    g_bytes++;
    if (b >= 0xF8) return;                                       /* real-time */
    if (g_in_sysex) { if (b == 0xF7) g_in_sysex = 0; return; }   /* SysEx: nothing for this synthesizer */
    if (b == 0xF0) { g_in_sysex = 1; return; }
    if (b & 0x80) {
        if (b >= 0xF0) { g_running = 0; g_msg_need = 0; return; }
        g_running = b; g_msg = b; g_msg_len = 1;
        g_msg_need = ((b & 0xF0) == 0xC0 || (b & 0xF0) == 0xD0) ? 2 : 3;
        return;
    }
    if (!g_running || !g_msg_need) return;
    if (g_msg_len < 3) { g_msg |= b << (8 * g_msg_len); g_msg_len++; }
    if (g_msg_len == g_msg_need) { queue_msg(g_msg); g_msg = g_running; g_msg_len = 1; }
}

/* gus_sample: the synthesizer's stereo sample for host time T (audio.c's mixer) */
void gus_sample(uint64_t t, int *l, int *r)
{
    *l = *r = 0;
    if (!g_on) return;
    while (g_qr != g_qw && g_q[g_qr].t <= t) { midi_msg(g_q[g_qr].msg); g_qr = (g_qr + 1) % QUEUE; }
    float sl = 0, sr = 0;
    for (int i = 0; i < NVOICE; i++) {
        Voice *v = &g_voice[i];
        if (!v->on) continue;
        const Channel *ch = &g_chan[v->chan];
        float x = voice_sample(v) * curve(ch->volume) * curve(ch->expression);
        int sp = v->s->pan, pan = ch->pan_set ? ch->pan : sp <= 7 ? sp * 64 / 7 : 64 + (sp - 7) * 63 / 8;
        float pl = pan <= 64 ? 1.0f : (127 - pan) / 63.0f, pr = pan >= 64 ? 1.0f : pan / 64.0f;
        sl += x * pl; sr += x * pr;
    }
    int a = (int)(sl * GAIN), b = (int)(sr * GAIN);
    *l = a > 32767 ? 32767 : a < -32768 ? -32768 : a;
    *r = b > 32767 ? 32767 : b < -32768 ? -32768 : b;
}

/* ---- UltraMID's stand-in: the signature, the vector, the calls --------------------------------- */

#define UM_SEG    0xFFE1u                /* FFE1:0103 is F000:FF13, between the XMS entry and the runtime's name */
#define UM_ENTRY  0x0120u                /* FFE1:0120, F000:FF30 */
#define UM_VECTOR 0x78

int gus_available(void) { return g_on; }

void gus_install(CPU *cpu)               /* after bios_init: UltraMID's signature and vector */
{
    if (!g_on) return;
    memcpy(cpu->mem + (UM_SEG << 4) + 0x103, "ULTRAMID", 8);
    cpu->mem[(UM_SEG << 4) + UM_ENTRY] = 0xCB;                    /* retf, for anyone who looks */
    mem_write16(cpu, 0, UM_VECTOR * 4, UM_ENTRY);
    mem_write16(cpu, 0, UM_VECTOR * 4 + 2, UM_SEG);
}

static unsigned long g_calls[32];

/* 1 if (SEG, OFF) is UltraMID's entry, which is then answered (its retf included) */
int gus_call(CPU *cpu, unsigned seg, unsigned off)
{
    if (!g_on || ((seg & 0xFFFF) << 4) + (off & 0xFFFF) != (UM_SEG << 4) + UM_ENTRY) return 0;
    unsigned fn = cpu->ax;
    if (fn < 32) g_calls[fn]++;
    switch (fn) {
    case 0x10: midi_byte(cpu->cx & 0xFF); cpu->ax = 0; break;
    case 0x16: cpu->ax = 1; break;                               /* yes, serve the music now */
    default:
        if (fn != 0x17) trace("[gus] UltraMID function %02X\n", fn);
        cpu->ax = 0; break;
    }
    cpu->sp += 4;
    return 1;
}

/* gus_init: the patches named by WHERE (a folder or a TiMidity .cfg; NULL: none, the GUS stays out) */
void gus_init(const char *where, int rate)
{
    g_rate = rate;
    for (int i = 0; i <= 127; i++) g_curve[i] = i ? (float)pow(i / 127.0, 1.66096404744) : 0.0f;   /* TiMidity's vol_table */
    for (int i = 0; i < 4096; i++) g_env_amp[i] = (float)pow(2.0, (i / 16.0 - 255.0) / 16.0);     /* GF1's volume: 16 units, 6 dB */
    if (getenv("DS_GUS_PORT")) {                       /* UltraMID's stand-in alone, no patches: the driver's MIDI counted (tests) */
        g_on = 1;
        reset_channels();
        fprintf(stderr, "[gus] UltraMID's stand-in on INT %02Xh with no patches behind it (DS_GUS_PORT)\n", UM_VECTOR);
        return;
    }
    if (!where || !*where) return;
    for (int i = 0; i < NPATCH; i++) { g_amp[i] = -1; g_note[i] = -1; for (int k = 0; k < 4; k++) g_alt[i][k] = -1; }
    int n = 0;
    const char *how = "";
    size_t wl = strlen(where);
    if (wl > 4 && !strcasecmp(where + wl - 4, ".cfg")) {
        snprintf(g_dir, sizeof g_dir, "%s", where);                /* its folder: where its names start */
        char *cut = strrchr(g_dir, '/'), *bs = strrchr(g_dir, '\\');
        if (bs > cut) cut = bs;
        if (cut) *cut = 0; else snprintf(g_dir, sizeof g_dir, ".");
        n = read_cfg(where, 0); how = where;
    } else if (is_dir(where)) {
        static const char *cfgs[] = { "timidity.cfg", "gravis.cfg", "freepats.cfg", "ultrasnd.cfg", "gus.cfg", NULL };
        for (int i = 0; cfgs[i] && !n; i++) {
            snprintf(g_dir, sizeof g_dir, "%s", where);
            FILE *f = open_ci(where, cfgs[i]);
            if (!f) continue;
            fclose(f);
            char path[2100]; snprintf(path, sizeof path, "%s/%s", where, cfgs[i]);
            n = read_cfg(path, 0);
            how = cfgs[i];
        }
        if (!n) {                                                 /* Gravis's own patches, by the game's map */
            snprintf(g_dir, sizeof g_dir, "%s", where);
            if (!exists_ci(g_dir, "acpiano.pat")) {
                char midi[1100]; snprintf(midi, sizeof midi, "%s/midi", where);
                if (is_dir(midi) && exists_ci(midi, "acpiano.pat")) snprintf(g_dir, sizeof g_dir, "%s", midi);
                else { snprintf(midi, sizeof midi, "%s/MIDI", where); if (exists_ci(midi, "acpiano.pat")) snprintf(g_dir, sizeof g_dir, "%s", midi); }
            }
            /* SOUND.BAT's choice: UM206A with tremstr, charang and echovox; UM206 with honky; else UM200 */
            const char *ini = exists_ci(g_dir, "tremstr.pat") && exists_ci(g_dir, "charang.pat") && exists_ci(g_dir, "echovox.pat") ? "UM206A.INI"
                            : exists_ci(g_dir, "honky.pat") ? "UM206.INI" : "UM200.INI";
            char path[1100];
            if (exists_ci(g_dir, "acpiano.pat") && dos_host_path(ini, path, sizeof path, 1)) { n = read_um_ini(path); how = ini; }
            else if (!exists_ci(g_dir, "acpiano.pat")) how = "no acpiano.pat, and no timidity.cfg";
            else how = "the game has no UltraMID map";
        }
    }
    if (n) {
        patch(0);
        if (!g_patch[0]) {                                        /* the piano at least, or nothing is there */
            for (int i = 1; i < 128 && !g_patch[0]; i++) if (g_name[i] && patch(i)) g_patch[0] = g_patch[i];
        }
    }
    if (!n || !g_patch[0]) {
        fprintf(stderr, "[gus] no GUS patches in %s (%s): FM music instead\n", where, *how ? how : "no such folder or file");
        return;
    }
    reset_channels();
    g_on = 1;
    fprintf(stderr, "[gus] Gravis UltraSound (UltraMID's stand-in on INT %02Xh) with the patches in %s, by %s\n", UM_VECTOR, g_dir, how);
}

void gus_report(void)
{
    if (!g_on) return;
    if (g_bytes || g_calls[0x1A]) fprintf(stderr, "[gus] %lu MIDI bytes: %lu messages, %lu notes; %lu patches loaded, %lu missing\n",
                                         g_bytes, g_msgs, g_notes, g_loaded, g_missing);
}
