/* The wide character creation (docs/WIDE-SCREENS.md): the stock board at 4x
 * and the manual's words for what is being made beside it. */
#ifndef CREATION_PURE
#include "wide.h"
#include "conversation_art.h"
#include <SDL.h>
#endif
#include "wide_creation.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static CreationEntry entries[CREATION_ENTRIES];
static int nentries;

int creation_index_parse(char *data, size_t length)
{
    nentries = 0;
    if (length < 5 || memcmp(data, "DSC1\n", 5)) return 0;
    CreationEntry cur = {0};
    char *p = data + 5, *end = data + length;
    while (p < end) {
        char *nl = memchr(p, '\n', (size_t)(end - p));
        if (!nl) break;
        *nl = 0;
        char *space = strchr(p, ' ');
        if (!strcmp(p, "end")) {
            if (cur.key && cur.title && nentries < CREATION_ENTRIES) entries[nentries++] = cur;
            memset(&cur, 0, sizeof cur);
        } else if (!strncmp(p, "class ", 6) || !strncmp(p, "kit ", 4)) {
            memset(&cur, 0, sizeof cur);
            cur.key = p;
        } else if (space) {
            *space = 0;
            const char *value = space + 1;
            if (!strcmp(p, "title")) cur.title = value;
            else if (!strcmp(p, "text")) cur.text = value;
            else if (!strcmp(p, "need")) cur.need = value;
            else if (!strcmp(p, "gives")) cur.gives = value;
            else if (!strcmp(p, "costs")) cur.costs = value;
        }
        p = nl + 1;
    }
    return nentries;
}

const CreationEntry *creation_find(const char *key)
{
    for (int i = 0; i < nentries; i++)
        if (!strcmp(entries[i].key, key)) return &entries[i];
    return NULL;
}

int creation_subjects(int race, const uint8_t classes[3], int kit_byte, const CreationEntry *out[3])
{
    int c[3], n = 0;
    for (int i = 0; i < 3; i++)
        if (classes[i] >= 1 && classes[i] <= 8) c[n++] = classes[i];
    if (!n) return 0;
    for (int i = 1; i < n; i++)                /* sorted, as the index keys them */
        for (int j = i; j > 0 && c[j-1] > c[j]; j--) { int t = c[j]; c[j] = c[j-1]; c[j-1] = t; }
    int kit = kit_byte == 0xff ? 0 : kit_byte & 3; /* 0xFF: a kit taken back, none chosen */
    char key[32];
    if (kit) {
        if (n == 1) snprintf(key, sizeof key, "kit 0 %d %d", c[0], kit);
        else if (n == 2) snprintf(key, sizeof key, "kit %d %d,%d %d", race, c[0], c[1], kit);
        else snprintf(key, sizeof key, "kit %d %d,%d,%d %d", race, c[0], c[1], c[2], kit);
        if ((out[0] = creation_find(key))) return 1;
    }
    int found = 0;
    for (int i = 0; i < n; i++) {
        snprintf(key, sizeof key, "class %d", c[i]);
        if ((out[found] = creation_find(key))) found++;
    }
    return found;
}

#ifndef CREATION_PURE
static int active, loaded;
static char *index_data;
static const CreationEntry *shown[3];
static int nshown;

static void load_index(void)
{
    if (loaded) return;
    loaded = 1;
    const char *path = SDL_getenv("DS_WIDE_CREATION");
    size_t length = 0;
    if (!path || !*path || !(index_data = SDL_LoadFile(path, &length))) return;
    if (!creation_index_parse(index_data, length)) { SDL_free(index_data); index_data = NULL; }
}

static int creation_window(unsigned id)
{
    return (id >= 3011 && id <= 3013) || (id >= 19503 && id <= 19505);
}

void wide_creation_read(CPU *cpu, unsigned ds, int ravager, int screen)
{
    active = 0;
    if (screen != 0) return;
    load_index();
    if (!nentries || !conversation_art_load(ravager, g_game->tsr_cs != 0)) return;
    unsigned head = ravager ? 0xa105 : 0xa12f, p = mem_read32(cpu, ds, head);
    unsigned n = mem_read16(cpu, ds, head - 2);
    int creating = 0;
    for (unsigned i = 0; i < n && i < 16 && p; i++) {
        unsigned seg = p >> 16, off = p & 65535;
        if (seg*16 + off + 0xf2 > 0xa0000 || off > 0xff0e) break;
        if (creation_window(mem_read16(cpu, seg, off + 8))) { creating = 1; break; }
        p = mem_read32(cpu, seg, off + 0xee);
    }
    if (!creating) return;
    unsigned sheet = mem_read32(cpu, ds, ravager ? 0x1429 : 0x119c);
    unsigned at = (sheet >> 16)*16 + (sheet & 65535);
    if (!sheet || at + 0x48 > 0xa0000) return;
    unsigned race = ravager ? 0x12 : 0x18, classes = ravager ? 0x1b : 0x21, kit = ravager ? 0x3d : 0x43;
    uint8_t c[3] = { cpu->mem[at+classes], cpu->mem[at+classes+1], cpu->mem[at+classes+2] };
    nshown = creation_subjects(cpu->mem[at+race], c, cpu->mem[at+kit], shown);
    active = 1;
}

static const uint32_t WHITE = 0xfff8f4dd, GOLD = 0xffffdf40;

/* The height wrapped text takes at SCALE in WIDTH, 0 if it never fits. */
static int text_height(const char *text, int width, int scale)
{
    for (int h = 9*scale; h <= WIDE_OUTPUT_H; h += 9*scale)
        if (inventory_text_scaled(NULL, (PanelRect){0, 0, width, h}, text, 0, scale)) return h;
    return 0;
}

typedef struct { const char *text; uint32_t ink; int gap; } Block;

/* Lay out the blocks at SCALE from Y; returns the bottom, or -1 if past LIMIT. */
static int blocks(uint32_t *dst, const Block *b, int count, int x, int y, int width, int scale, int limit)
{
    for (int i = 0; i < count; i++) {
        if (!b[i].text || !*b[i].text) continue;
        y += b[i].gap*scale;
        int h = text_height(b[i].text, width, scale);
        if (!h || y + h > limit) return -1;
        if (dst) inventory_text_scaled(dst, (PanelRect){x, y, width, h}, b[i].text, b[i].ink, scale);
        y += h;
    }
    return y;
}

int wide_creation_draw(uint32_t *dst, const uint32_t *pal, const uint8_t *live)
{
    if (!active) return 0;
    unsigned edge = live[0]==live[319] && live[0]==live[63680] && live[0]==live[63999] ? live[0] : 0;
    for (int i = 0; i < WIDE_OUTPUT_W*WIDE_OUTPUT_H; i++) dst[i] = pal[edge];
    for (int y = 0; y < 200*CREATION_SCALE; y++) {
        const uint8_t *row = live + y/CREATION_SCALE*320;
        uint32_t *out = dst + (CREATION_TOP + y)*WIDE_OUTPUT_W + CREATION_LEFT;
        for (int x = 0; x < 320*CREATION_SCALE; x++) out[x] = pal[row[x/CREATION_SCALE]];
    }
    PanelRect panel = {CREATION_PANEL_X, CREATION_TOP, CREATION_PANEL_W, 200*CREATION_SCALE};
    for (int y = 0; y < panel.h; y++)
        for (int x = 0; x < panel.w; x++) {
            unsigned index = conversation_stone_pixel(panel, x, y);
            if (index) dst[(panel.y + y)*WIDE_OUTPUT_W + panel.x + x] = pal[index];
        }
    if (!nshown) return 1;
    int left = panel.x + 28, width = panel.w - 56, top = panel.y + 32, bottom = panel.y + panel.h - 24;
    char heading[96] = "";
    for (int i = 0; i < nshown; i++) {
        if (i) strncat(heading, " / ", sizeof heading - strlen(heading) - 1);
        strncat(heading, shown[i]->title, sizeof heading - strlen(heading) - 1);
    }
    conversation_heading(dst, (PanelRect){left, top, width, 44}, heading, WHITE, 1);
    Block b[12];
    int count = 0;
    if (nshown == 1) {
        const CreationEntry *e = shown[0];
        b[count++] = (Block){e->text, WHITE, 0};
        b[count++] = (Block){e->gives ? "Who may take it" : "Needs", GOLD, 4};
        b[count++] = (Block){e->need, WHITE, 1};
        if (e->gives) {
            b[count++] = (Block){"Gains", GOLD, 4};
            b[count++] = (Block){e->gives, WHITE, 1};
            b[count++] = (Block){"Costs", GOLD, 4};
            b[count++] = (Block){e->costs, WHITE, 1};
        }
    } else {
        for (int i = 0; i < nshown; i++) {
            b[count++] = (Block){shown[i]->title, GOLD, i ? 4 : 0};
            b[count++] = (Block){shown[i]->text, WHITE, 1};
            b[count++] = (Block){shown[i]->need, WHITE, 2};
        }
    }
    int scale = 4;
    while (scale > 2 && blocks(NULL, b, count, left, top + 56, width, scale, bottom) < 0) scale--;
    blocks(dst, b, count, left, top + 56, width, scale, bottom); /* (as much as fits) */
    return 1;
}

int wide_creation_mouse(int wx, int wy, int *x, int *y, int *hit)
{
    if (!active) return 0;
    *hit = wx >= CREATION_LEFT && wy >= CREATION_TOP &&
           wx < CREATION_LEFT + 320*CREATION_SCALE && wy < CREATION_TOP + 200*CREATION_SCALE;
    if (*hit) { *x = (wx - CREATION_LEFT)/CREATION_SCALE; *y = (wy - CREATION_TOP)/CREATION_SCALE; }
    return 1;
}
#endif
