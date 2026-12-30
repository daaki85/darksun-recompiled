/*
 * panel.c - the mod's combat log panel, drawn by the program over the game's picture.
 *
 * The mod's helper (DSCLOG, DSCLOG2) shows the Loader's combat log as a panel over the map: it
 * copies the panel's picture into video memory, and many hooks put it back after the game draws
 * over it, scrolls it (which left copies of the panel on the map) or flips its two screens (which
 * made it flicker). Here the program draws the panel instead, on top of each picture it shows, so
 * the panel is never in the game's video memory: the first step of the interface as a layer of its
 * own (a wider map under an interface of the same size).
 *
 * The helper keeps everything else: whether the panel is on (the Loader's word), its place and
 * size, its clicks (kept from the game), and the bookkeeping of the screen it was last put on,
 * which says whether it is on screen now. Only its copy into video memory (PANEL_BLIT) returns at
 * once, by a guard the lifter puts there (tools/lift.py: `in PORT_HOST_PANEL`). The places come
 * from the helper's source at build time (tools/build_image.py, GameDesc.host_panel).
 *
 * The game draws its pointer into video memory: over the panel it would be hidden. The lifter has
 * the game's routine putting the pointer on say when it runs (`out PORT_POINTER_TAG`), video
 * memory marks what it draws (vga.c, vga_tag), and those pixels are left over the panel.
 *
 * Its colors come in full from the Loader's file (panel_colors.h).
 *
 * DS_HOST_PANEL=0 leaves the panel to the helper, as before; DS_LOG_COLORS=0 leaves its colors to the palette.
 */
#include "wide.h"
#include "panel_colors.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_pointer_depth;

static const unsigned *hp(void)
{
    return g_game ? g_game->host_panel : NULL;
}

int panel_host(void)
{
    static int on = -1;
    if (on < 0) {
        const char *e = getenv("DS_HOST_PANEL");
        on = !(e && *e == '0');
        trace("[panel] the combat log's panel is drawn by %s\n", on && hp() ? "the program" : "the helper");
    }
    return on && hp() != NULL;
}

/* the ports of runtime.h (bios.c's port_in8 and port_out8 come here) */
int panel_port_in(uint16_t port, uint8_t *v)
{
    if (port != PORT_HOST_PANEL) return 0;
    *v = (uint8_t)panel_host();
    return 1;
}

int panel_port_out(uint16_t port, uint8_t v)
{
    if (port != PORT_POINTER_TAG) return 0;
    g_pointer_depth += v ? 1 : -1;
    if (g_pointer_depth < 0) g_pointer_depth = 0;
    vga_tag(g_pointer_depth > 0);
    return 1;
}

static unsigned rd16(unsigned lin) { return g_cpu->mem[lin & 0xFFFFF] | (g_cpu->mem[(lin + 1) & 0xFFFFF] << 8); }

static volatile int shown_in_event;   /* the panel shown, and the helper told otherwise for one event (panel_event_begin) */

/* What the helper's PANEL_LIVE says (shared_routines.inc): shown, the screen on show the one it
 * was last put on (not while a window the game draws on the other screen is up), and the game on
 * the map (SCREEN_IS 1: no full screen over it). */
static int panel_live(const unsigned *t)
{
    const uint8_t *m = g_cpu->mem;
    if (!m[t[HP_SHOWN]] && !shown_in_event) return 0;
    unsigned pseg = rd16(t[HP_PSEG]);
    if (!pseg || rd16(pseg * 16u + t[HP_SHOWN_PAGE]) != rd16(t[HP_PAGE])) return 0;
    unsigned ds = rd16(t[HP_POINTER_DS]);
    return ds && rd16(ds * 16u + t[HP_SCREEN_IS]) == 1;
}

/* In shifted cameras the helper must let the world redraw behind its old rectangle. */
void panel_hide_in_pass(CPU *copy)
{
    const unsigned *t = hp();
    if (t && t[HP_SHOWN] < MEM_SIZE) copy->mem[t[HP_SHOWN]] = 0;
}

/* A mouse event goes to the helper's handler first, which keeps a left press on the panel's rectangle for the
 * log. One on the map there (OFF_LOG: wide_off_log) is the game's: the helper has no panel shown while it is
 * told (the picture keeps it: a pop-up menu lasts as long as the event). What PANEL_EVENT_BEGIN returns goes to
 * PANEL_EVENT_END. */
int panel_event_begin(CPU *cpu, int off_log)
{
    const unsigned *t = hp();
    if (!off_log || !t || t[HP_SHOWN] >= MEM_SIZE) return 0;
    int was = cpu->mem[t[HP_SHOWN]];
    shown_in_event = was;
    cpu->mem[t[HP_SHOWN]] = 0;
    return was;
}

void panel_event_end(CPU *cpu, int was)
{
    if (was) cpu->mem[hp()[HP_SHOWN]] = (uint8_t)was;
    shown_in_event = 0;
}

/* The panel's picture (the Loader's, combatlog.py: PANEL_W pixels a row, each row its four planes'
 * bytes in turn) over the picture shown, from its top for its rows (kept within the screen as
 * PANEL_BLIT keeps them), the game's pointer left over it. */
int panel_picture(int screen_h, const uint8_t **picture, int *px, int *py, int *width, int *height)
{
    const unsigned *t = hp();
    if (!panel_host() || !g_cpu || !panel_live(t)) return 0;
    unsigned seg = rd16(t[HP_SEG]), off = rd16(t[HP_OFF]);
    int top = (int)rd16(t[HP_TOP]), rows = (int)rd16(t[HP_ROWS]);
    int x0 = (int)t[HP_X0], pw = (int)t[HP_W];
    if (!seg || pw <= 0 || pw > 320 || (pw & 3) || top < 0 || top >= screen_h) return 0;
    if (rows > (int)t[HP_H_MOST]) rows = (int)t[HP_H_MOST];
    if (rows > screen_h - top) rows = screen_h - top;
    unsigned at = seg * 16u + off;                 /* (the HMA's, FFFF:xxxx, often: the memory goes past 1 MB) */
    if (at + (unsigned)(rows * pw) > MEM_SIZE) return 0;
    *picture = g_cpu->mem + at;
    *px = x0; *py = top; *width = pw; *height = rows;
    return 1;
}

/* The log's colors, read as the game starts (the Loader has written them by then), and the Loader told. */
int dos_host_path(const char *dos, char *out, size_t n, int must_exist);
static uint32_t log_color[256];
static int log_count;
void panel_colors_start(CPU *cpu)
{
    const char *e = getenv("DS_LOG_COLORS");
    char path[1024];
    uint8_t at[8 + 3*256];
    log_count = 0;
    if ((e && *e == '0') || !panel_host() || !dos_host_path("D:LOGCOLOR.DAT", path, sizeof path, 1)) return;
    FILE *f = fopen(path, "rb");
    if (!f) return;
    size_t size = fread(at, 1, sizeof at, f);
    fclose(f);
    if (size < 8 + 3 || memcmp(at, "LOGCOL1", 8)) return;
    log_count = (int)(size - 8)/3;
    for (int i = 0; i < log_count; i++)
        log_color[i] = 0xFF000000u | (uint32_t)at[8+3*i] << 16 | (uint32_t)at[9+3*i] << 8 | at[10+3*i];
    memcpy(cpu->mem + LOG_COLORS_AT, "LOG1", 5);            /* (and a 0: no picture with these numbers yet) */
}

void panel_colors(PanelColors *c)
{
    enum { HDR_FAR = 142, HDR_DAC = 238, SL_FIRST = 16, RAV_FIRST = 32, LAST = 223 };   /* (the numbers the game doesn't turn round) */
    c->count = 0;
    if (!log_count || !g_cpu || g_cpu->mem[LOG_COLORS_ON] != 1) return;
    unsigned hdr = g_game->tsr_code * 16u, at = rd16(hdr + HDR_FAR) * 16u + rd16(hdr + HDR_DAC);
    if (!hdr || at + 768 > MEM_SIZE) return;
    memset(c->steady, 0, sizeof c->steady);
    for (int i = strncmp(g_game->tag, "ds2", 3) ? SL_FIRST : RAV_FIRST; i <= LAST; i++) {
        uint32_t rgb = 0xFF;
        for (int k = 0; k < 3; k++) { unsigned v = g_cpu->mem[at + 3*i + k] & 63u; rgb = rgb << 8 | v << 2 | v >> 4; }
        c->steady[i] = rgb;
    }
    memcpy(c->color, log_color, sizeof c->color);
    c->count = log_count;
}

void panel_overlay(uint32_t *rgba, int w, int h, const uint32_t *pal)
{
    const uint8_t *pic;
    int x0, top, pw, rows;
    if (!panel_picture(h, &pic, &x0, &top, &pw, &rows)) return;
    int w4 = pw / 4;
    static PanelColors colors;
    uint32_t now[256];
    panel_colors(&colors);
    panel_colors_now(&colors, pal, now);
    const unsigned *t = hp();
    unsigned ds = rd16(t[HP_POINTER_DS]);
    int pointer = ds && rd16(ds * 16u + t[HP_POINTER_HIDE]) == 0 && rd16(ds * 16u + t[HP_POINTER_KIND]) != 0xFFFF;
    for (int r = 0; r < rows; r++) {
        int y = top + r;
        for (int x = x0; x < x0 + pw && x < w; x++) {
            if (pointer && vga_pointer_at(x, y)) continue;
            int i = x - x0;
            uint8_t c = pic[r * pw + (i & 3) * w4 + (i >> 2)];
            rgba[y * w + x] = now[c];
        }
    }
}
