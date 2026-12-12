/* The wide character creation (docs/WIDE-SCREENS.md): the stock board at 4x
 * and the manual's words for what is being made beside it. */
#ifndef CREATION_PURE
#include "wide.h"
#include "guest_data.h"
#include "conversation_art.h"
#include "wide_windows.h"
#include <SDL.h>
#endif
#include "wide_creation.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* (as many as the index has: a fixed table once dropped the last spheres and disciplines when the
 * multiclass entries came in) */
static CreationEntry *entries;
static int nentries, room;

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
            if (cur.key && cur.title) {
                if (nentries == room) {
                    CreationEntry *more = realloc(entries, (size_t)(room ? room*2 : 64)*sizeof *more);
                    if (!more) return nentries = 0;
                    entries = more;
                    room = room ? room*2 : 64;
                }
                entries[nentries++] = cur;
            }
            memset(&cur, 0, sizeof cur);
        } else if (!strncmp(p, "class ", 6) || !strncmp(p, "kit ", 4) ||
                   !strncmp(p, "race ", 5) || !strncmp(p, "multi ", 6) || !strncmp(p, "sphere ", 7) ||
                   !strncmp(p, "discipline ", 11)) {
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
            else if (!strcmp(p, "limits")) cur.limits = value;
            else if (!strcmp(p, "scores")) cur.scores = value;
            else if (!strcmp(p, "notes")) cur.notes = value;
            else if (!strcmp(p, "classes")) cur.classes = value;
            else if (!strcmp(p, "wield")) cur.wield = value;
            else if (!strcmp(p, "about")) cur.about = value;
            else if (!strcmp(p, "uses")) cur.uses = value;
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
    if (n > 1) {                               /* the combination's own entry, if the index has one */
        if (n == 2) snprintf(key, sizeof key, "multi %d,%d", c[0], c[1]);
        else snprintf(key, sizeof key, "multi %d,%d,%d", c[0], c[1], c[2]);
        if ((out[0] = creation_find(key))) return 1;
    }
    int found = 0;
    for (int i = 0; i < n; i++) {
        snprintf(key, sizeof key, "class %d", c[i]);
        if ((out[found] = creation_find(key))) found++;
    }
    return found;
}

/* The one row a creation list marks: its bit, 80h for the first row. */
static int marked_row(int bits)
{
    for (int row = 1; row <= 4; row++)
        if (bits == (0x100 >> row)) return row;
    return 0;
}

const CreationEntry *creation_sphere(int bits)
{
    char key[24];
    int row = marked_row(bits);
    if (!row) return NULL;
    snprintf(key, sizeof key, "sphere %d", row);
    return creation_find(key);
}

const CreationEntry *creation_race(int race)
{
    char key[24];
    if (race < 1 || race > 8) return NULL;
    snprintf(key, sizeof key, "race %d", race);
    return creation_find(key);
}

const CreationEntry *creation_discipline(int bits)
{
    char key[24];
    int row = marked_row(bits);
    if (!row || row > 3) return NULL;
    snprintf(key, sizeof key, "discipline %d", row);
    return creation_find(key);
}

static int creation_window(unsigned id)
{
    return (id >= 3011 && id <= 3013) || (id >= 19503 && id <= 19505);
}

int creation_covering(unsigned id, int x, int y, int w, int h)
{
    return !creation_window(id) && x <= 0 && y <= 10 && x + w >= 320 && h >= 180;
}

int creation_fold(int t, int length, int source, int offset, int edge)
{
    if (t < edge) return t;
    if (t >= length - edge) return source - (length - t);
    int lo = edge, hi = source - edge, u = t - offset;
    if (u >= lo && u < hi) return u;
    /* Between an edge and the board: out from the board's interior and back,
     * so the stone runs on without a seam at either end. */
    int d, gap, k;
    if (u < lo) { d = t - edge; gap = offset; k = d < gap - d ? d : gap - d; }
    else { d = t - (offset + hi); gap = length - edge - (offset + hi); k = d + 1 < gap - 1 - d ? d + 1 : gap - 1 - d; }
    if (k > hi - lo - 1) k = hi - lo - 1;
    return u < lo ? lo + k : hi - 1 - k;
}

#ifndef CREATION_PURE
static int active, loaded, sequel, modded, focus, picking;
static PanelRect pick_box;
static const CreationEntry *picked;
static char *index_data;
static const CreationEntry *shown[3], *race_shown;
/* When a pick window was last in the game's list (SDL ticks). After each pick the game takes the
 * window out of its list and puts it back at the end while it redraws it: for a read or two it is
 * missing or under the board. Taken for closed, the window was drawn small on the live board, and
 * the picture of the board behind it was taken with the window in it, which then showed through the
 * large one as debris (the trailer's CHOOSE A SPELL, 2026-12-09). */
static uint64_t pick_seen, shape_at;   /* (and when the drawing began to learn its outline) */
enum { PICK_HOLD_MS = 250, PICK_SETTLE_MS = 600, PICK_SHAPE_MS = 400 };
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

void wide_creation_read(CPU *cpu, unsigned ds, int ravager, int screen)
{
    active = picking = 0;
    sequel = ravager;
    modded = g_game->tsr_cs != 0;
    if (screen != 0) return;
    unsigned head = ravager ? 0xa105 : 0xa12f, p = mem_read32(cpu, ds, head);
    unsigned n = mem_read16(cpu, ds, head - 2);
    int creating = 0;
    for (unsigned i = 0; i < n && i < 16 && p; i++) {
        unsigned seg = p >> 16, off = p & 65535;
        if (!guest_data(seg*16 + off, 0xf2) || off > 0xff0e) break;
        unsigned id = mem_read16(cpu, seg, off + 8);
        /* Another screen over the board (VIEW CHARACTER after the last pick, 2026-12-09: it
         * was drawn on the widened board, at 4x, its message bar torn where STORE and RECALL
         * are moved down): the whole picture, as for any screen */
        if (!creating && creation_covering(id, (int16_t)mem_read16(cpu, seg, off + 0x96),
                                           (int16_t)mem_read16(cpu, seg, off + 0x98),
                                           (int16_t)mem_read16(cpu, seg, off + 0xbe),
                                           (int16_t)mem_read16(cpu, seg, off + 0xc0))) {
            picking = 0;
            break;
        }
        /* A new character's spells, powers or weapon specs, after DONE (on top, or anywhere in
         * the list while the game redraws it) */
        if (!picking && ((id >= 17500 && id <= 17502) || id == 3021)) {
            int x = (int16_t)mem_read16(cpu, seg, off + 0x96), y = (int16_t)mem_read16(cpu, seg, off + 0x98);
            int w = (int16_t)mem_read16(cpu, seg, off + 0xbe), h = (int16_t)mem_read16(cpu, seg, off + 0xc0);
            if (x >= 0 && y >= 0 && w > 0 && h > 0 && x + w <= 320 && y + h <= 200) {
                pick_box = (PanelRect){x, y, w, h};
                picking = 1;
            }
        }
        if (creation_window(id)) creating = 1;
        p = mem_read32(cpu, seg, off + 0xee);
    }
    uint64_t now = SDL_GetTicks64();
    if (picking) pick_seen = now;
    else if (creating && pick_seen && now - pick_seen < PICK_HOLD_MS) picking = 1;   /* (the last box) */
    load_index();
    /* (the board's art too: without it the stock picture is drawn, and clicks must follow it) */
    if (!creating || !nentries || !conversation_art_load(ravager, g_game->tsr_cs != 0) ||
        !creation_art_load(ravager, modded, NULL, NULL)) return;
    unsigned sheet = mem_read32(cpu, ds, ravager ? 0x1429 : 0x119c);
    unsigned at = (sheet >> 16)*16 + (sheet & 65535);
    if (!sheet || !guest_data(at, 0x48)) return;
    unsigned race = ravager ? 0x12 : 0x18, classes = ravager ? 0x1b : 0x21, kit = ravager ? 0x3d : 0x43;
    uint8_t c[3] = { cpu->mem[at+classes], cpu->mem[at+classes+1], cpu->mem[at+classes+2] };
    nshown = creation_subjects(cpu->mem[at+race], c, cpu->mem[at+kit], shown);
    /* The lists' marks, kept by the game until DONE (SL DS:4980h, Ravager DS:42C0h: the
     * discipline, then the sphere). The panel follows whatever was picked last. */
    unsigned marks = ravager ? 0x42c0 : 0x4980;
    int discipline = cpu->mem[ds*16 + marks], sphere = cpu->mem[ds*16 + marks + 2];
    unsigned subject = (unsigned)c[0] | c[1] << 8 | c[2] << 16 | (unsigned)cpu->mem[at+kit] << 24;
    static unsigned last_subject;
    static int last_discipline, last_sphere;
    if (subject != last_subject) focus = 0;
    else if (sphere != last_sphere && sphere) focus = 1;
    else if (discipline != last_discipline && discipline) focus = 2;
    last_subject = subject; last_sphere = sphere; last_discipline = discipline;
    race_shown = nshown ? NULL : creation_race(cpu->mem[at+race]);
    picked = focus == 1 ? creation_sphere(sphere)
           : focus == 2 ? creation_discipline(discipline) : NULL;
    active = 1;
}

static uint32_t ink_for(void) { return sequel ? 0xff2a1408 : 0xff240c04; }

typedef struct { const char *text; int capitals, gap; } Block;

/* The height wrapped text takes at SCALE in WIDTH, 0 if it never fits. */
static int text_height(const char *text, int width, int scale)
{
    for (int h = 8*scale; h <= WIDE_OUTPUT_H; h += 8*scale)
        if (parchment_text(NULL, (PanelRect){0, 0, width, h}, text, 0, scale)) return h;
    return 0;
}

/* Lay out the blocks at SCALE from Y; returns the bottom, or -1 if past LIMIT. */
static int blocks(uint32_t *dst, const Block *b, int count, int x, int y, int width, int scale, int limit)
{
    for (int i = 0; i < count; i++) {
        if (!b[i].text || !*b[i].text) continue;
        y += b[i].gap*scale;
        if (b[i].capitals) {                   /* labels at the board's own size */
            /* (a combination of classes too long for a line goes on after a slash, on the next) */
            char line[64];
            for (const char *rest = b[i].text; *rest; ) {
                size_t len = strlen(rest);
                if (len >= sizeof line) len = sizeof line - 1;
                memcpy(line, rest, len); line[len] = 0;
                for (char *slash; parchment_capitals(NULL, x, y, line, CREATION_SCALE, 1, 0) > width
                                  && (slash = strrchr(line, '/')) && slash[1]; )
                    slash[1] = 0;
                rest += strlen(line);
                if (y + 7*CREATION_SCALE > limit) return -1;
                /* (one too long for the parchment, as PSYCHOMETABOLISM, with its letters closer) */
                int gap = CREATION_SCALE;
                while (gap > 0 && parchment_capitals(NULL, x, y, line, CREATION_SCALE, gap, 0) > width) gap--;
                if (dst) parchment_capitals(dst, x, y, line, CREATION_SCALE, gap, ink_for());
                y += 7*CREATION_SCALE + (*rest ? 2*CREATION_SCALE : 0);
            }
            continue;
        }
        int h = text_height(b[i].text, width, scale);
        if (!h || y + h > limit) return -1;
        if (dst) parchment_text(dst, (PanelRect){x, y, width, h}, b[i].text, ink_for(), scale);
        y += h;
    }
    return y;
}

static void texel(uint32_t *dst, int tx, int ty, uint32_t colour)
{
    for (int j = 0; j < CREATION_SCALE; j++) {
        uint32_t *row = dst + (ty*CREATION_SCALE + j)*WIDE_OUTPUT_W + tx*CREATION_SCALE;
        for (int i = 0; i < CREATION_SCALE; i++) row[i] = colour;
    }
}

/* The picture behind a pick window: the board as it was before it opened. */
static uint8_t before[64000], newer[64000];
static int have_before, before_board, newer_board;   /* (taken with the creation layout up) */
static uint64_t newer_at;

static WindowStack pick_stack(void)
{
    /* (no shadow margin: round the zoomed window it holds the board's own pixels under the game's
     * small shadow, which the board behind, darkened, already shows) */
    WindowStack stack = { .boxes = { pick_box }, .bare = { 1 }, .count = 1 };
    window_zoom(&stack);
    if (!stack.scale) { stack.scale = WINDOW_SCALE; stack.left = WINDOW_LEFT; stack.top = WINDOW_TOP; }
    return stack;
}

static int draw_board(uint32_t *dst, const uint32_t *pal, const uint8_t *live, const uint8_t *pointer);

/* STORE and RECALL (the same place in both games) sit a little lower on the wide board, where
 * it has room: the game's own buttons are moved, and the mouse over them mapped back. */
enum { BUTTONS_X = 88, BUTTONS_Y = 185, BUTTONS_W = 119, BUTTONS_H = 15, BUTTONS_DROP = 8 };
static int pointer_dy, pointer_x, pointer_y = -1;   /* the mouse as mapped; how far below it shows */
static int shown_dy;   /* (how far below its place the last picture showed the game's pointer) */
static int in_buttons(int bx, int by)
{
    return bx >= BUTTONS_X && by >= BUTTONS_Y && bx < BUTTONS_X + BUTTONS_W && by < BUTTONS_Y + BUTTONS_H;
}

int wide_creation_draw(uint32_t *dst, const uint32_t *pal, const uint8_t *live, const uint8_t *pointer)
{
    if (!picking) {
        shape_at = 0;
        /* Two pictures a tenth of a second apart: a window can open a frame or two before the
         * sheet's reading sees it, and the older one still has the board alone. */
        uint64_t now = SDL_GetTicks64();
        /* (and none while a pick window was up a moment ago: the screen may still hold it) */
        int settled = !pick_seen || now - pick_seen >= PICK_SETTLE_MS;
        if (!have_before || (settled && now - newer_at >= 100)) {
            if (have_before) { memcpy(before, newer, sizeof before); before_board = newer_board; }
            for (int i = 0; i < 64000; i++)
                if (!pointer[i] || !have_before) newer[i] = live[i];
            if (!have_before) { memcpy(before, newer, sizeof before); before_board = active; }
            newer_board = active;
            newer_at = now;
            have_before = 1;
        }
        return active && draw_board(dst, pal, live, pointer);
    }
    /* Spells, powers or weapon specs for a new character: the board behind, darkened, and the
     * window large and centred, as over the map (window_zoom). */
    const uint8_t *board = have_before ? before : live;
    if (!(have_before ? before_board : active) || !draw_board(dst, pal, board, NULL)) {
        unsigned edge = board[0]==board[319] && board[0]==board[63680] && board[0]==board[63999] ? board[0] : 0;
        for (int i = 0; i < WIDE_OUTPUT_W*WIDE_OUTPUT_H; i++) dst[i] = pal[edge];
        for (int i = 0; i < 64000; i++) {
            uint32_t *at = dst + (WINDOW_TOP + i/320*WINDOW_SCALE)*WIDE_OUTPUT_W + WINDOW_LEFT + i%320*WINDOW_SCALE;
            for (int y = 0; y < WINDOW_SCALE; y++)
                for (int x = 0; x < WINDOW_SCALE; x++) at[y*WIDE_OUTPUT_W + x] = pal[board[i]];
        }
    }
    for (int i = 0; i < WIDE_OUTPUT_W*WIDE_OUTPUT_H; i++) dst[i] = 0xff000000 | ((dst[i] >> 1) & 0x007f7f7f);
    /* Its box, less what still shows the board from its edges in (its cut corners) */
    static uint8_t mask[64000];
    static uint16_t under[64000];
    for (int i = 0; i < 64000; i++) under[i] = pointer[i] ? 0xffff : before[i];
    WindowStack stack = pick_stack();
    window_mask(&stack, live, have_before ? under : NULL, mask);
    /* The window's outline, from its first moments: after each pick the game redraws the box's
     * cut corners (beside its rollers) in other colours, a few pixels of the board that then showed
     * as blocks of colour beside the large window. The outline never changes while it is up. */
    static uint8_t shape[64000];
    static PanelRect shape_box;
    uint64_t now = SDL_GetTicks64();
    if (!shape_at || memcmp(&shape_box, &pick_box, sizeof pick_box)) {
        memset(shape, 0, sizeof shape);
        shape_box = pick_box;
        shape_at = now;
    }
    for (int i = 0; i < 64000; i++)
        if (now - shape_at < PICK_SHAPE_MS) shape[i] |= mask[i];
        else mask[i] &= shape[i];
    window_paint(dst, pal, live, mask, pointer, &stack);
    return 1;
}

static int draw_board(uint32_t *dst, const uint32_t *pal, const uint8_t *live, const uint8_t *pointer)
{
    static uint8_t stone[320*200], patch[90*125];
    if (!creation_art_load(sequel, modded, stone, patch)) return 0;
    /* The stone, widened; the live board over it wherever it differs from
     * the bare stone (its parchment, figures, words and buttons). */
    for (int ty = 0; ty < CREATION_TEXELS_H; ty++)
        for (int tx = 0; tx < CREATION_TEXELS_W; tx++) {
            int sx = creation_fold(tx, CREATION_TEXELS_W, 320, CREATION_BOARD_X, 24);
            int sy = creation_fold(ty, CREATION_TEXELS_H, 200, CREATION_BOARD_Y, 24);
            unsigned index = stone[sy*320 + sx];
            int bx = tx - CREATION_BOARD_X, by = ty - CREATION_BOARD_Y;
            if (in_buttons(bx, by - BUTTONS_DROP)) by -= BUTTONS_DROP;  /* STORE and RECALL, lower */
            else if (in_buttons(bx, by)) by = -1;                      /* (bare stone where they were) */
            if (bx >= 0 && by >= 0 && bx < 320 && by < 200) {
                unsigned at = by*320 + bx, value = pointer && pointer[at] && have_before ? newer[at] : live[at];
                if (value != stone[at]) index = value;
            }
            texel(dst, tx, ty, pal[index]);
        }
    /* The pointer where the mouse is: over the buttons' new and old places the game has it higher. */
    /* (only while the game's pointer is where the mouse was mapped: its tip on that pixel) */
    int dy = pointer && pointer_x >= 0 && pointer_x < 320 && pointer_y >= 0 && pointer_y < 200
             && pointer[pointer_y*320 + pointer_x] ? pointer_dy : 0;
    shown_dy = dy;
    if (pointer)
        for (int at = 0; at < 64000; at++)
            if (pointer[at]) {
                int bx = at % 320, by = at / 320 + dy;
                if (by < CREATION_TEXELS_H - CREATION_BOARD_Y)
                    texel(dst, CREATION_BOARD_X + bx, CREATION_BOARD_Y + by, pal[live[at]]);
            }
    /* The parchment: its burned edges kept, its middle mirrored to size. */
    for (int ty = 0; ty < CREATION_PATCH_H; ty++)
        for (int tx = 0; tx < CREATION_PATCH_W; tx++) {
            int sx = creation_fold(tx, CREATION_PATCH_W, 90, 0, 10);
            int sy = creation_fold(ty, CREATION_PATCH_H, 125, 0, 10);
            unsigned index = patch[sy*90 + sx];
            if (index) texel(dst, CREATION_PATCH_X + tx, CREATION_PATCH_Y + ty, pal[index]);
        }
    if (!nshown && !picked && !race_shown) return 1;
    int left = (CREATION_PATCH_X + 8)*CREATION_SCALE, width = (CREATION_PATCH_W - 16)*CREATION_SCALE;
    int top = (CREATION_PATCH_Y + 10)*CREATION_SCALE;
    int bottom = (CREATION_PATCH_Y + CREATION_PATCH_H - 6)*CREATION_SCALE;
    Block b[16];
    int count = 0;
    char text[1024], notes[1024];
    text[0] = notes[0] = 0;
    if (picked && picked->wield) {
        /* A sphere: what it is, and its weapons only for a character they bind */
        const char *limits = NULL;
        for (int i = 0; i < nshown && !limits; i++) limits = shown[i]->limits;
        b[count++] = (Block){picked->title, 1, 0};
        b[count++] = (Block){picked->text, 0, 3};
        if (limits && !strcmp(limits, "wield")) {
            b[count++] = (Block){"May wield", 1, 4};
            b[count++] = (Block){picked->wield, 0, 2};
        } else if (limits) {
            b[count++] = (Block){"Weapons", 1, 4};
            b[count++] = (Block){limits, 0, 2};
        }
    } else if (picked) {
        /* A discipline: what it is, and what every character's psionics are (if the index says) */
        b[count++] = (Block){picked->title, 1, 0};
        b[count++] = (Block){picked->text, 0, 3};
        if (picked->about) {
            b[count++] = (Block){"Psionics", 1, 4};
            b[count++] = (Block){picked->about, 0, 2};
        }
    } else if (!nshown) {
        const CreationEntry *e = race_shown;
        snprintf(notes, sizeof notes, "%s", e->notes ? e->notes : "");
        b[count++] = (Block){e->title, 1, 0};
        b[count++] = (Block){e->text, 0, 3};
        b[count++] = (Block){"Score adjustment", 1, 4};
        b[count++] = (Block){e->scores, 0, 2};
        b[count++] = (Block){"Classes", 1, 4};
        b[count++] = (Block){e->classes, 0, 2};
        if (*notes && strcmp(notes, e->text ? e->text : "")) {
            b[count++] = (Block){"Notes", 1, 4};
            b[count++] = (Block){notes, 0, 2};
        }
        /* At the board's own size: long notes give up their last parts. */
        while (blocks(NULL, b, count, left, top, width, 4, bottom) < 0) {
            char *cut = NULL;
            for (char *q = notes; (q = strstr(q, "; ")); q++) cut = q;
            if (!cut) break;
            *cut = 0;
        }
    } else if (nshown == 1) {
        const CreationEntry *e = shown[0];
        snprintf(text, sizeof text, "%s", e->text ? e->text : "");
        b[count++] = (Block){e->title, 1, 0};
        b[count++] = (Block){text, 0, 3};
        if (e->uses) {                         /* a combination of classes: what it may use */
            b[count++] = (Block){"May use", 1, 4};
            b[count++] = (Block){e->uses, 0, 2};
        }
        /* Who may take it: a class's own needs, a multiclass kit's race and classes (a one-class
         * kit's is its class, marked on the board already) */
        if (!e->gives || strncmp(e->key, "kit 0 ", 6)) {
            b[count++] = (Block){e->gives ? "Who may take it" : "Needs", 1, 4};
            b[count++] = (Block){e->need, 0, 2};
        }
        if (e->gives) {
            b[count++] = (Block){"Gains", 1, 4};
            b[count++] = (Block){e->gives, 0, 2};
            b[count++] = (Block){"Costs", 1, 4};
            b[count++] = (Block){e->costs, 0, 2};
        }
        /* At the board's own size: a long description gives up its last sentences. */
        while (blocks(NULL, b, count, left, top, width, 4, bottom) < 0) {
            char *cut = NULL;
            for (char *q = text; (q = strstr(q, ". ")); q++) cut = q;
            if (!cut) break;
            cut[1] = 0;
        }
    } else {
        for (int i = 0; i < nshown; i++) {
            b[count++] = (Block){shown[i]->title, 1, i ? 5 : 0};
            b[count++] = (Block){shown[i]->text, 0, 2};
            b[count++] = (Block){shown[i]->need, 0, 2};
        }
    }
    int scale = 4;
    while (scale > 2 && blocks(NULL, b, count, left, top, width, scale, bottom) < 0) scale--;
    blocks(dst, b, count, left, top, width, scale, bottom); /* (as much as fits) */
    return 1;
}

int wide_creation_board(void)
{
    return active && !picking;
}

int wide_creation_pointer_at(int gx, int gy, int *x, int *y)
{
    if (picking || !active) return 0;
    *x = CREATION_LEFT + gx*CREATION_SCALE;
    *y = CREATION_TOP + (gy + shown_dy)*CREATION_SCALE;
    return 1;
}

int wide_creation_pointer_scale(void)
{
    if (picking) return pick_stack().scale;
    return active ? CREATION_SCALE : 5;
}

int wide_creation_mouse(int wx, int wy, int *x, int *y, int *hit)
{
    if (picking) {
        WindowStack stack = pick_stack();
        int s = stack.scale;
        *hit = wx >= stack.left && wy >= stack.top && wx < stack.left + 320*s && wy < stack.top + 200*s;
        if (*hit) { *x = (wx - stack.left)/s; *y = (wy - stack.top)/s; }
        return 1;
    }
    if (!active) return 0;
    int bx = wx >= CREATION_LEFT ? (wx - CREATION_LEFT)/CREATION_SCALE : -1;
    int by = wy >= CREATION_TOP ? (wy - CREATION_TOP)/CREATION_SCALE : -1;
    pointer_dy = 0;
    if (in_buttons(bx, by - BUTTONS_DROP)) pointer_dy = BUTTONS_DROP;
    else if (in_buttons(bx, by)) pointer_dy = by - (BUTTONS_Y - 1);  /* where they were: the bare row above them */
    by -= pointer_dy;
    *hit = bx >= 0 && by >= 0 && bx < 320 && by < 200;
    pointer_x = *hit ? bx : -1; pointer_y = *hit ? by : -1;  /* (a miss: no tip to look for) */
    if (*hit) { *x = bx; *y = by; }
    return 1;
}
#endif
