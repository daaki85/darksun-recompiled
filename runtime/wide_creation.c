/* The wide character creation (docs/WIDE-SCREENS.md): the stock board at 4x
 * and the manual's words for what is being made beside it. */
#ifndef CREATION_PURE
#include "own_colors.h"
#include "wide.h"
#include "guest_data.h"
#include "conversation_art.h"
#include "wide_windows.h"
#include <SDL.h>
#endif
#include "wide_creation.h"
#include <ctype.h>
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

const char *creation_limits(const CreationEntry *const shown[], int count)
{
    for (int i = 0; i < count; i++) if (shown[i]->limits) return shown[i]->limits;
    return NULL;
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

int creation_window(unsigned id)
{
    return (id >= 3011 && id <= 3013) || (id >= 19503 && id <= 19505);
}

int pick_window(unsigned id)
{
    return (id >= 17500 && id <= 17502) || id == 3021 || id == 3090;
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
static int active_board;   /* (this board's character has been read, no window over it) */
static int active, loaded, sequel, modded, focus, picking;
static volatile int run_kind;
static int new_slot = -1, own_window;
/* While the board's own window is up: each spell's level, the level whose turn it is, and whether
 * the window's page is still to be looked at (it opens at its highest: LEVEL is clicked to the
 * page of the turn's level) */
static uint8_t board_levels[340];
static volatile int board_cap, page_check, page_ready;   /* (page_ready: looked at, and not above the turn's level) */
static volatile uint64_t page_check_at;   /* (when the page was first to be looked at, SDL ticks) */
static volatile uint64_t refused_at;      /* (when a spell above the turn's level was last refused, SDL ticks) */
static volatile int page_window;   /* (counts the windows opened: each is drawn before its page is looked at) */
static unsigned game_ds;
static PanelRect pick_box;
static void board_weapons_clear(CPU *cpu);
static unsigned board_weapons_at(CPU *cpu);
static unsigned pick_id;   /* (which: 17500 spells, 17501 powers, 3021 weapon specs, 3090 a ranger's species enemy) */
static const CreationEntry *picked;
static char *index_data;
static const CreationEntry *shown[3], *race_shown;
/* When a pick window was last in the game's list (SDL ticks). After each pick the game takes the
 * window out of its list and puts it back at the end while it redraws it: for a read or two it is
 * missing or under the board. Taken for closed, the window was drawn small on the live board, and
 * the picture of the board behind it was taken with the window in it, which then showed through the
 * large one as debris (the trailer's CHOOSE A SPELL, 2026-12-09). */
static uint64_t pick_seen, shape_at;   /* (and when the drawing began to learn its outline) */
enum { REFUSED_MS = 2500 };   /* (how long the note on a refused spell stays) */
enum { PICK_HOLD_MS = 250, PICK_HOLD_BUSY_MS = 5000, PICK_SETTLE_MS = 600, PICK_SHAPE_MS = 400 };
/* The board's own window has closed and the board is back on the game's screen: from the next picture taken of that
 * screen on (wide_creation_published) the board is shown, at once. */
static volatile int own_closed;
static volatile int pick_listed;   /* (the window is in the game's list, as of the last picture taken) */
static int nshown;
/* The pick buttons under the parchment (SPELLS, PSIONICS, WEAPONS): which the character being made
 * has picks of. */
enum { PICK_SPELLS, PICK_POWERS, PICK_SPECS, PICK_KINDS };
enum { PICK_LEVELS = 4 };   /* (the spell levels a new preserver picks at: the sequel's 1st to 4th) */
static int pick_due[PICK_KINDS];
/* The picks made from the board, and how many are due at each level (picked level by level from
 * 1st, each pick of that level or lower, as the helpers ask them at DONE). */
/* PICK_MAX: room for the most picks of a kind: a 7th-level Scholar in the sequel has 11 + 3 + 2 + 1
 * spells; due counts are held to it (pick_due_count). */
#define PICK_MAX 32
static int npicks[PICK_KINDS], picks[PICK_KINDS][PICK_MAX], due[PICK_KINDS][PICK_LEVELS];
static unsigned picks_subject[PICK_KINDS];   /* (the character each kind's picks are for) */
static int pick_due_count(int kind)
{
    int n = 0;
    for (int l = 0; l < PICK_LEVELS; l++) n += due[kind][l];
    return n < PICK_MAX ? n : PICK_MAX;
}
/* For DONE: the board's picks as they last stood on the board (DONE may change the sheet the
 * picks are keyed to before the game's first window), and how far the clicking has gone. */
static int kept_picks[PICK_KINDS][PICK_MAX], kept_n[PICK_KINDS], auto_next[PICK_KINDS];
/* DONE's search for the pick in hand (pick_autoclick): which one (kind << 8 | its place), since when, the
 * pages looked at (LEVEL n: the window shows one spell level at a time; the pop-up's discipline button, one
 * discipline), and the window's picture when a page was last asked for, and when. Forgotten with the replay
 * (search_reset) at each new board: a second DONE's first pick is (kind, 0) too, and the time kept from the
 * last character's gave it up at once (Codex on #243). */
static uint64_t wanted_since, page_at;
static int wanted = -1, pages;
static uint32_t page_sum;
/* A LEVEL click the window has not taken (the picture SUM the same as when it was clicked) is no page looked at:
 * on a busy computer the window takes it late, and one more click by then turned past the page wanted, round and
 * round (24 December 2026). Wait for it, up to a second and a half. */
static int page_wait(uint32_t sum, uint64_t now, int *taken)
{
    *taken = !page_at || sum != page_sum;
    return !*taken && now - page_at < 1500;
}
static void search_reset(void) { wanted = -1; wanted_since = page_at = 0; pages = 0; page_sum = 0; }
static int clicked = -1;   /* (the spell DONE clicked last, waiting to leave the game's window) */
static int clicked_kind;   /* (and of which kind: a spell's number is a power's too) */

/* The board's picks kept for DONE to click into the game's windows, from the first again, and the search
 * for one forgotten (a new board: another character) */
static void replay_set(const int (*picks)[PICK_MAX], const int *npicks)
{
    memcpy(kept_picks, picks, sizeof kept_picks);
    memcpy(kept_n, npicks, sizeof kept_n);
    memset(auto_next, 0, sizeof auto_next);
    clicked = -1;
    search_reset();
}
/* DONE has clicked some of the board's picks and has more to click, or one still to be taken: the board is not
 * back however long the window is out of the game's list. (On a busy computer it was gone for more than
 * PICK_HOLD_MS, and the board's picks, whose sheet DONE has changed, were forgotten: the rest never clicked.) */
static int replaying(void)
{
    return clicked >= 0 || ((auto_next[PICK_SPELLS] || auto_next[PICK_POWERS]) &&
        (auto_next[PICK_SPELLS] < kept_n[PICK_SPELLS] || auto_next[PICK_POWERS] < kept_n[PICK_POWERS]));
}
static volatile int auto_move, auto_x, auto_y, auto_seq;
static int auto_taken;
static int player_x = -1, player_y;   /* (the player's own mouse over a pick window, in the game's points) */

static void load_index(void)
{
    if (loaded) return;
    loaded = 1;
    const char *path = wide_env("DS_WIDE_CREATION");
    size_t length = 0;
    if (!path || !*path || !(index_data = SDL_LoadFile(path, &length))) return;
    if (!creation_index_parse(index_data, length)) { SDL_free(index_data); index_data = NULL; }
}

/* The powers a new member picks (the helpers' PSI_GRANT: each power of its row of the game's table
 * but those every mind is given, Mind Blank, and in the sequel Detonate, which the pop-up never
 * lists). SL's table (selector 338h, 3974:0): a psionicist's row at +1Ch + 11 x its level, anyone
 * else's at +6 + 11 x its discipline, 11 entries; the sequel's (selector 360h, 3EEF:0): a
 * psionicist's 20 at +15h, anyone else's 5 at +6 + 5 x its discipline; -1 none. DISCIPLINE the
 * panel's row, 1 to 3 (0 none picked yet: no powers to pick). */
static int board_psion, board_disc;
static int detonate_given;   /* (the sequel's table gives power 0, Detonate, unasked: a mod older than 3.0.1) */
static int power_due(CPU *cpu, int psion, int level, int discipline)
{
    if (!psion && !discipline) return 0;
    unsigned at, n;
    if (sequel) { at = 0x3EEF*16 + (psion ? 0x15 : 6 + 5*(discipline - 1)); n = psion ? 20 : 5; }
    else { at = 0x3974*16 + (psion ? 0x1C + 11*level : 6 + 11*(discipline - 1)); n = 11; }
    if (!guest_data(at, n)) return 0;
    int due_n = 0;
    detonate_given = 0;
    for (unsigned i = 0; i < n; i++) {
        int8_t p = (int8_t)cpu->mem[at + i];
        if (sequel && p == 0) detonate_given = 1;
        if (p >= 0 && p < 34 && p != 30 && !(sequel && p == 0)) due_n++;
    }
    if (getenv("DS_TRACE_PICKS")) {
        static int last = -1;
        int key = psion << 12 | level << 4 | discipline;
        if (key != last) fprintf(stderr, "[picks] powers due: %d (psionicist %d, level %d, discipline %d)\n", due_n, psion, level, discipline);
        last = key;
    }
    return due_n;
}


void wide_creation_read(CPU *cpu, unsigned ds, int ravager, int screen)
{
    active = picking = 0;
    sequel = ravager;
    game_ds = ds;
    modded = g_game->tsr_cs != 0;
    if (screen != 0) return;
    unsigned head = ravager ? 0xa105 : 0xa12f, p = mem_read32(cpu, ds, head);
    unsigned n = mem_read16(cpu, ds, head - 2);
    int creating = 0;
    unsigned top = 0;
    for (unsigned i = 0; i < n && i < 16 && p; i++) {
        unsigned seg = p >> 16, off = p & 65535;
        if (!guest_data(seg*16 + off, 0xf2) || off > 0xff0e) break;
        unsigned id = mem_read16(cpu, seg, off + 8);
        if (!i) top = id;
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
        if (!picking && pick_window(id)) {
            int x = (int16_t)mem_read16(cpu, seg, off + 0x96), y = (int16_t)mem_read16(cpu, seg, off + 0x98);
            int w = (int16_t)mem_read16(cpu, seg, off + 0xbe), h = (int16_t)mem_read16(cpu, seg, off + 0xc0);
            if (x >= 0 && y >= 0 && w > 0 && h > 0 && x + w <= 320 && y + h <= 200) {
                pick_box = (PanelRect){x, y, w, h};
                if (id == 3021 && !own_window && getenv("DS_TRACE_PICKS"))
                    fprintf(stderr, "[picks] the weapon window at DONE\n");
                if (getenv("DS_TRACE_PICKS") && id != pick_id) fprintf(stderr, "[picks] game window %u (own %d)\n", id, own_window);
                pick_id = id;
                picking = 1;
            }
        }
        if (creation_window(id)) creating = 1;
        p = mem_read32(cpu, seg, off + 0xee);
    }
    /* The party slot of the character being made: the game makes its creature on the roster's NEW,
     * before the board opens, so it is the one that came since the roster was last read. (EDIT on a
     * member: none, the buttons stay away, as the helpers ask nothing then.) */
    {
        static uint8_t roster[4][0x3A];
        static int roster_kept, was_creating;
        unsigned size = ravager ? 0x31 : 0x3A, table = mem_read32(cpu, ds, ravager ? 0x19c9 : 0x1665);
        unsigned ta = (table >> 16)*16 + (table & 65535);
        int readable = table && guest_data(ta, 4*size);
        /* (the party while the roster, VIEW CHARACTER, is up with nothing over it: its NEW menu
         * over it makes the creature when NEW is clicked) */
        if (creating && !was_creating) {                           /* (a new board: no picks of the last's) */
            board_weapons_clear(cpu);
            if (!own_window) memset(npicks, 0, sizeof npicks);
            active_board = 0;
        }
        if (!creating && readable && top == 11500) {
            for (int k = 0; k < 4; k++) memcpy(roster[k], cpu->mem + ta + k*size, size);
            roster_kept = 1;
        } else if (creating && (!was_creating || new_slot < 0)) {   /* (and again until the game has made it) */
            int traced = new_slot;
            new_slot = -1;
            unsigned editing = mem_read16(cpu, ds, ravager ? 0x112e : 0x0e9c);
            for (int k = 0; k < 4 && readable && roster_kept && editing == 0xffff; k++) {
                const uint8_t *now_at = cpu->mem + ta + k*size;
                int empty = 1;
                for (unsigned i = 0; i < size; i++) empty &= !now_at[i];
                if (!empty && memcmp(now_at, roster[k], size)) new_slot = k;
            }
            if (getenv("DS_TRACE_PICKS") && (!was_creating || new_slot != traced)) fprintf(stderr, "[picks] the new character's slot: %d\n", new_slot);
        }
        /* (DONE's end: its specs, once the roster shows the new member, CR_WEAPONS done: the board's
         * windows close a moment before it runs) */
        static int specs_due;
        if (was_creating && !creating && new_slot >= 0) specs_due = 1;
        if (creating) specs_due = 0;
        if (specs_due && top == 11500 && getenv("DS_TRACE_PICKS")) {
            specs_due = 0;
            unsigned sheets = mem_read32(cpu, ds, ravager ? 0x19c5 : 0x1661), n = ravager ? 0x48 : 0x47;
            unsigned at = (sheets >> 16)*16 + (sheets & 65535) + (unsigned)new_slot*n + (ravager ? 0x42 : 0x14);
            fprintf(stderr, "[picks] after DONE, slot %d's spec bytes: %02X %02X %02X %02X %02X %02X\n", new_slot,
                cpu->mem[at], cpu->mem[at+1], cpu->mem[at+2], cpu->mem[at+3], cpu->mem[at+4], cpu->mem[at+5]);
        }
        was_creating = creating;
    }
    uint64_t now = SDL_GetTicks64();
    if (own_closed) picking = 1;                  /* (till the next picture of the screen, which has the board) */
    if (picking) pick_seen = now;
    else if (creating && pick_seen && now - pick_seen < (replaying() ? PICK_HOLD_BUSY_MS : PICK_HOLD_MS)) picking = 1;   /* (the last box) */
    load_index();
    /* (the board's art too: without it the stock picture is drawn, and clicks must follow it) */
    if (!creating || !nentries || !conversation_art_load(ravager, g_game->tsr_cs != 0) ||
        !creation_art_load(ravager, modded, NULL, NULL)) return;
    /* (a pick window up, the board's own or DONE's: the sheet on show is the slot's for now. The parchment told of a
     * druid while DONE learned a cleric's picks, 27 December 2026) */
    if (own_window || (picking && active_board)) { active = 1; return; }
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
    static int last_discipline, last_sphere, last_second;
    /* (an Elementalist's second sphere, marked on the same page: the mod's own, 1 to 4 in the sheet) */
    int second = modded ? cpu->mem[at + (ravager ? 0x3f : 0x45)] & 7 : 0;
    if (subject != last_subject) focus = 0;
    else if (second != last_second && second) focus = 3;
    else if (sphere != last_sphere && sphere) focus = 1;
    else if (discipline != last_discipline && discipline) focus = 2;
    last_subject = subject; last_sphere = sphere; last_discipline = discipline; last_second = second;
    race_shown = nshown ? NULL : creation_race(cpu->mem[at+race]);
    picked = focus == 1 ? creation_sphere(sphere)
           : focus == 3 ? creation_sphere(second ? 0x100 >> second : 0)
           : focus == 2 ? creation_discipline(discipline) : NULL;
    /* Who picks what after DONE (DSCLOG's PROBE_CR_SPELLS, PSI_GRANT, CR_WEAPONS): every character
     * its psionic powers, a preserver its spells, a warrior (fighter, gladiator, ranger) or a
     * Battle Mage its weapon specs. Nothing until a class is chosen. */
    memset(pick_due, 0, sizeof pick_due);
    memset(due, 0, sizeof due);
    if (nshown) {
        int psion = 0, psion_level = 1;
        for (int i = 0; i < 3; i++)
            if (c[i] == 6) { psion = 1; psion_level = cpu->mem[at + (ravager ? 0x1e : 0x24) + i]; }
        due[PICK_POWERS][0] = power_due(cpu, psion, psion_level, marked_row(discipline));
        /* (a Mind Warrior fewer, as the helpers' MIND_FEWER: it picks 1 a level where other psionicists pick 2, at 4th
         * and each odd level: 1 such level up to Shattered Lands' starting 3rd, 4 up to the sequel's 7th) */
        for (int i = 0; i < nshown; i++)
            if (psion && shown[i]->title && !strcmp(shown[i]->title, "Mind Warrior")) due[PICK_POWERS][0] -= ravager ? 4 : 1;
        pick_due[PICK_POWERS] = due[PICK_POWERS][0] > 0;
        board_psion = psion; board_disc = marked_row(discipline);
        for (int i = 0; i < 3; i++) {
            if (c[i] == 5) {
                /* DSCLOG's PROBE_CR_SPELLS: by preserver level 2, 4, or 4 and two of 2nd level, past
                 * 3rd the game's own spells. The sequel (DSCLOG2's CR_SPELLS) asks again for those
                 * its game gives: Wall of Fog at 1st level; from 2nd four of 1st level, three of 2nd,
                 * two of 3rd, at 7th one of 4th too. A Scholar one more 1st-level for each level. */
                int level = cpu->mem[at + (ravager ? 0x1e : 0x24) + i], *d = due[PICK_SPELLS];
                if (!ravager) { d[0] = level == 1 ? 2 : level <= 3 ? 4 : 0; d[1] = level == 3 ? 2 : 0; }
                else if (level == 1) d[0] = 1;
                else if (level > 1) { d[0] = 4; d[1] = 3; d[2] = 2; d[3] = level >= 7; }
                for (int j = 0; j < nshown; j++)
                    if (d[0] && shown[j]->title && !strcmp(shown[j]->title, "Scholar")) d[0] += level;
                pick_due[PICK_SPELLS] = pick_due_count(PICK_SPELLS) > 0;
            }
            /* DSCLOG's LV_DUE: a gladiator 2, 3 from 6th level, 4 from 9th; a fighter or ranger 1 */
            int level = cpu->mem[at + (ravager ? 0x1e : 0x24) + i], specs = c[i] == 4 ? 2 + (level >= 6) + (level >= 9)
                      : c[i] == 3 || c[i] == 7;
            if (specs > due[PICK_SPECS][0]) due[PICK_SPECS][0] = specs;
        }
        /* (else a Battle Mage, Crusader, Mind Warrior or Swashbuckler 1: its weapon of choice) */
        for (int i = 0; i < nshown && !due[PICK_SPECS][0]; i++)
            if (shown[i]->title && (!strcmp(shown[i]->title, "Battle Mage") || !strcmp(shown[i]->title, "Crusader")
                || !strcmp(shown[i]->title, "Mind Warrior") || !strcmp(shown[i]->title, "Swashbuckler")))
                due[PICK_SPECS][0] = 1;
        /* (only with a helper that opens the weapon window for the board: BOARD_WEAPONS) */
        pick_due[PICK_SPECS] = due[PICK_SPECS][0] > 0 && board_weapons_at(cpu);
    }
    /* Another character: the picks it no longer fits start over (race, classes or kit: all of
     * them; a discipline: the powers; a sphere: the weapons, for a character it binds) */
    unsigned base = subject ^ (unsigned)cpu->mem[at+race] << 4;
    unsigned bound = creation_limits(shown, nshown) ? (unsigned)sphere << 20 : 0;
    unsigned keys[PICK_KINDS] = { base, base ^ (unsigned)discipline << 12, base ^ bound };
    for (int k = 0; k < PICK_KINDS; k++)
        if (keys[k] != picks_subject[k]) {
            picks_subject[k] = keys[k];
            /* (the weapons are the helper's to put in at DONE: it forgets them too, or a fighter
             * made from a gladiator would get the gladiator's two) */
            if (k == PICK_SPECS && npicks[k] && !picking) board_weapons_clear(cpu);
            npicks[k] = 0;
        }
    if (!picking) replay_set(picks, npicks);
    active = active_board = 1;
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
/* ... and for a window the board's own button opened, as the board was at that very moment: the two above can be from
 * before the last click on it, and a discipline taken just before SPELLS then left its new letters ("KI", "ME") beside
 * the window as a part of it (28 December 2026). */
static uint8_t opened[64000], opened_pointer[64000];
static void board_keep(void)
{
    wide_vga_live(opened, opened_pointer);
    vga_keep();
}

static PanelRect shown_box;
static WindowStack pick_stack(void)
{
    /* (no shadow margin: round the window it holds the board's own pixels under the game's
     * small shadow, which the board behind, darkened, already shows) */
    WindowStack stack = { .boxes = { shown_box }, .bare = { 1 }, .count = 1 };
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

/* Where spell icon ID (ICON 21000 + the spell, its own pixels) is in box B of the screen: its middle */
static int find_icon(const uint8_t *live, PanelRect b, unsigned id, int *cx, int *cy)
{
    static uint8_t icon[64*64];
    unsigned w = 0, h = 0;
    if (!creation_icon(sequel, modded, id, icon, sizeof icon, &w, &h)) return 0;
    int inked = 0;
    for (unsigned j = 0; j < w*h; j++) inked += icon[j] != 0;
    if (!inked) return 0;
    for (int y = b.y; y + (int)h <= b.y + b.h; y++)
        for (int x = b.x; x + (int)w <= b.x + b.w; x++) {
            int misses = 0;                 /* (nine in ten the same; out at the first one too many) */
            for (unsigned j = 0; j < h && misses*10 <= inked; j++)
                for (unsigned i = 0; i < w && misses*10 <= inked; i++)
                    misses += icon[j*w + i] && live[(y + j)*320 + x + i] != icon[j*w + i];
            if (misses*10 <= inked) { *cx = x + (int)w/2; *cy = y + (int)h/2; return 1; }
        }
    return 0;
}


/* DONE is clicking the board's picks into the game's window: that window stays out of sight */
enum { PICK_ROW_Y = 84 };   /* (where the spells window's own row of LEVEL and EXIT begins, in its box) */
enum { POWER_BUTTON_X = 20, POWER_BUTTON_Y = 88 };   /* (the pop-up's discipline button, in its box) */
static int auto_kind(void)
{
    return pick_id == 17500 ? PICK_SPELLS : pick_id == 17501 ? PICK_POWERS : -1;
}

static int autopicking(void)
{
    int kind = auto_kind();
    return !own_window && kind >= 0 && (auto_next[kind] < kept_n[kind] || clicked >= 0);
}

/* A pick's picture in its window: a spell's ICON 21000 + the spell, a power's 3000 + the power in
 * SL (the pop-up's drawing, 86107h), 21235 + the power in the sequel */
static unsigned pick_icon(int kind, int n)
{
    return (kind == PICK_POWERS ? (sequel ? 21235 : 3000) : 21000) + (unsigned)n;
}

static void draw_learning(uint32_t *dst, const uint32_t *pal, int kind, int n, int all);
static void draw_refused(uint32_t *dst, const uint32_t *pal);

/* The level of the spells on the page of the board's own window (0: none found): the level most of the spells
 * found on it have (some spells share a picture, and its first place moves with how many it shows) */
static int shown_page(const uint8_t *live)
{
    int votes[PICK_LEVELS + 1] = { 0 }, page = 0, cx, cy;
    for (int n = 0; n < 340; n++)
        if (board_levels[n] && board_levels[n] <= PICK_LEVELS && find_icon(live, pick_box, 21000 + n, &cx, &cy))
            votes[board_levels[n]]++;
    for (int l = 1; l <= PICK_LEVELS; l++)
        if (votes[l] > votes[page]) page = l;
    return page;
}

/* The board's own spells window has just opened and is still being turned from its highest level to the turn's:
 * what the player saw last stays, and no press is taken (each pick flashed LEVEL 4, whose spells were learned and
 * forgotten, 27 December 2026). Five seconds at most: past them the window is the player's as it is. */
enum { SHOW_STILL_MS = 100 };   /* (a window's picture this long unchanged is drawn whole; at 50 its unfilled "XXXXX" still showed) */
static int page_turning(void)
{
    return own_window && page_check && SDL_GetTicks64() - page_check_at < 5000;
}

/* The game's CHOOSE A SPELL is up after DONE (one call of it for each spell): find the next spell
 * picked on the board among its icons and ask the host to click it. The window says "... IS
 * LEARNED!" for a while with the spell still in it, then comes back for the next one without it:
 * the next click waits for the window to be still and the last spell gone from it (a click in the
 * old layout landed on its neighbour). Not on the page shown: LEVEL, up to nine times. Not found
 * (not offered after all), or never taken: the rest are left to the player. While the board's own
 * window is up (the player picking), only its page: turned to one the turn's level allows. */
static void pick_autoclick(const uint8_t *live)
{
    static uint32_t last_sum, clicked_sum;
    static uint64_t still_since, clicked_at;
    static int asked;                    /* (how often the last spell has been clicked) */
    int kind = auto_kind();
    uint64_t now = SDL_GetTicks64();
    if (kind < 0 || (own_window && kind != PICK_SPELLS)) return;
    uint32_t sum = 0;
    for (int y = pick_box.y; y < pick_box.y + pick_box.h; y++)
        for (int x = pick_box.x; x < pick_box.x + pick_box.w; x++) sum = sum*31 + live[y*320 + x];
    static uint64_t moving_since;
    static int last_kind = -1;
    if (kind != last_kind) { last_kind = kind; moving_since = 0; }   /* (another pick session) */
    /* The next window of the board's own is not drawn yet while the picture is the last one's: that one's page
     * was taken for its, on a busy computer, and the new window stayed at its highest level. (Ten seconds: past
     * them it is the same picture drawn again.) */
    static int window_seen;
    static uint32_t old_sum;
    static uint64_t window_at;
    if (window_seen != page_window) { window_seen = page_window; old_sum = last_sum; window_at = now; }
    if (own_window && page_check && sum == old_sum && now - window_at < 10000) { still_since = now; return; }
    if (sum != last_sum) {
        last_sum = sum; still_since = now;
        /* (never still for two seconds: something under the pointer is lit and unlit, as EXIT under
         * DONE's place can be: the pointer off the window's contents, to its corner) */
        if (!moving_since) moving_since = now;
        else if (now - moving_since > 2000 && !own_window && autopicking()) {
            auto_x = pick_box.x + 2; auto_y = pick_box.y + 2; auto_move = 1; auto_seq++;
            moving_since = 0;
            if (getenv("DS_TRACE_PICKS")) fprintf(stderr, "[picks] DONE: the window never still: the pointer moved off it\n");
        }
        return;
    }
    /* (still only once settled: a highlight that changes every other picture never is) */
    if (now - still_since < 300) {
        /* (the board's own window already at its turn's level, as every new preserver's of Shattered Lands with one
         * level of spells: shown as soon as it is drawn) */
        static uint32_t looked;
        if (own_window && page_check && !page_at && now - still_since >= SHOW_STILL_MS && sum != looked) {
            looked = sum;
            if (shown_page(live) == board_cap) { page_check = 0; page_ready = 1; }
        }
        return;
    }
    moving_since = 0;
    int cx, cy;
    if (own_window) {                    /* (the board's own window: the player's; only its page) */
        static int flips, flips_window;
        static uint64_t flips_since;
        if (!page_check) return;
        if (flips_window != page_window) { flips_window = page_window; flips = 0; page_at = 0; flips_since = now; }
        /* (a click not taken is asked again without counting it, as DONE's below: nine of them left the window
         * at a level the player can't pick from, #366. Not past 30 seconds: LEVEL may be dead) */
        int taken;
        if (page_wait(sum, now, &taken)) { still_since = now; return; }
        if (!taken && flips) flips--;
        int page = shown_page(live);
        if (getenv("DS_TRACE_PICKS")) fprintf(stderr, "[picks] the window's page: level %d (turn %d)\n", page, board_cap);
        /* (a page below the turn's too: LEVEL goes from the highest to the 1st and up, and stopping there gave a
         * preserver 1st-level spells for the 2nd- and 3rd-level picks) */
        if (page != board_cap && flips < 9 && now - flips_since <= 30000) {   /* (none found: a page with nothing left) */
            flips++;
            page_sum = sum; page_at = now;
            auto_x = pick_box.x + pick_box.w*19/100; auto_y = pick_box.y + pick_box.h*91/100; auto_seq++;
            still_since = now;
            return;
        }
        if (flips && player_x >= 0) {     /* (the pointer back where the player has it: over LEVEL it kept that lit) */
            auto_x = player_x; auto_y = player_y; auto_move = 1; auto_seq++;
        }
        page_check = 0; page_at = 0; page_ready = page <= board_cap;   /* (given up on above it: LEVEL is the player's) */
        return;
    }
    /* (the last spell's window has closed and the powers' is up: it is taken. Its number was looked for among the powers,
     * found, waited for, and the powers picked given up with it, 27 December 2026.) */
    if (clicked >= 0 && clicked_kind != kind) clicked = -1;
    if (clicked >= 0) {
        if (find_icon(live, pick_box, pick_icon(kind, clicked), &cx, &cy)) {
            /* (still saying it is learned: much longer on a busy computer, so only a window that looks as it did
             * at the click is given up on so soon) */
            if (now - clicked_at < (sum == clicked_sum ? 4000 : 15000)) return;
            /* (the game missed the click, as when the computer stood still for a moment: asked again, three times at most.
             * Given up on after one, every pick was left to the player to make once more, 28 December 2026) */
            if (asked < 3) {
                asked++; clicked_at = now; clicked_sum = sum;
                auto_x = cx; auto_y = cy; auto_seq++;
                if (getenv("DS_TRACE_PICKS")) fprintf(stderr, "[picks] DONE: %s %d clicked again\n", kind == PICK_POWERS ? "power" : "spell", clicked);
                return;
            }
            if (getenv("DS_TRACE_PICKS")) fprintf(stderr, "[picks] DONE: spell %d never taken\n", clicked);
            auto_next[kind] = kept_n[kind];            /* (never taken: the player's from here) */
        }
        clicked = -1;
        /* the pointer off the icons: one under it is drawn lit, and is not found as it is */
        auto_x = pick_box.x + 2; auto_y = pick_box.y + 2; auto_move = 1; auto_seq++;
        still_since = now;
        return;
    }
    if (auto_next[kind] >= kept_n[kind]) return;
    int spell = kept_picks[kind][auto_next[kind]];
    if (wanted != (kind << 8 | auto_next[kind])) { wanted = kind << 8 | auto_next[kind]; wanted_since = now; page_at = 0; }
    if (!find_icon(live, pick_box, pick_icon(kind, spell), &cx, &cy)) {
        /* A LEVEL click not taken (the window still saying the last spell is learned, which lasts longer on a
         * busy computer) is asked again without counting it: nine such clicks used to give up on the last
         * spell, the window left open on the page before its own (Codex, #234). Not past 30 seconds for one
         * spell in all. */
        int taken;
        if (page_wait(sum, now, &taken)) { still_since = now; return; }
        if (!taken && pages) pages--;
        if (kind == PICK_POWERS && !board_psion) {   /* (one discipline: wait for it, up to 8 s) */
            if (now - wanted_since < 8000) { still_since = now; return; }
            pages = 9;
        }
        if (pages >= 9 || now - wanted_since > 30000) {   /* (not offered: a spell, the rest the player's; a power, the next) */
            if (getenv("DS_TRACE_PICKS")) fprintf(stderr, "[picks] DONE: %s %d not offered\n", kind == PICK_POWERS ? "power" : "spell", kept_picks[kind][auto_next[kind]]);
            if (kind == PICK_POWERS) auto_next[kind]++; else auto_next[kind] = kept_n[kind];
            pages = 0; page_at = 0;
            return;
        }
        pages++;
        auto_x = pick_box.x + pick_box.w*19/100; auto_y = pick_box.y + pick_box.h*91/100; auto_seq++;
        if (kind == PICK_POWERS) { auto_x = pick_box.x + pick_box.w*POWER_BUTTON_X/100; auto_y = pick_box.y + pick_box.h*POWER_BUTTON_Y/100; }
        if (getenv("DS_TRACE_PICKS")) fprintf(stderr, "[picks] DONE: %s %d not on this page: next page at %d,%d%s\n", kind == PICK_POWERS ? "power" : "spell", spell, auto_x, auto_y, taken ? "" : " (the last click not taken)");
        page_sum = sum; page_at = now;
        still_since = now;
        return;
    }
    pages = 0; page_at = 0;
    auto_x = cx; auto_y = cy; auto_seq++;
    if (getenv("DS_TRACE_PICKS")) fprintf(stderr, "[picks] DONE: %s %d clicked at %d,%d\n", kind == PICK_POWERS ? "power" : "spell", spell, cx, cy);
    auto_next[kind]++;
    clicked = spell;
    clicked_kind = kind;
    clicked_at = now;
    clicked_sum = sum;
    asked = 1;
}

int wide_creation_autoclick(int *x, int *y, int *press)
{
    if (auto_seq == auto_taken) return 0;
    auto_taken = auto_seq;
    *x = auto_x; *y = auto_y; *press = !auto_move;
    auto_move = 0;
    return 1;
}

/* The pick window as the player is shown it: the game's screen, but not while the game is at work on it. The game draws a
 * window, takes it away and puts back what was under it (the window itself under its question, the board under the
 * window) in several steps, and each step was a picture on the wide screen: the board's parchment and words in pieces
 * inside the window, and once it was closed the board itself at the window's size (Daaki's recording, 30 December
 * 2026). So a picture that differs much from the one shown, or has the board coming through, waits until it has stood
 * still for a moment; until then the window stays as it was, and before its first one the board does. */
enum { SHOW_GONE_MS = PICK_HOLD_MS, SHOW_GOING_MS = PICK_SETTLE_MS, SHOW_WAIT_MS = 1000 };
static uint8_t window_shown[64000];
static int have_shown;
static unsigned shown_id;

/* LIVE looked at, BEHIND the board under the window: takes it for the picture shown if it is a window's whole one. */
static void show_window(const uint8_t *live, const uint8_t *pointer, const uint8_t *behind, int listed, uint64_t now)
{
    static uint8_t last[64000];
    static uint64_t still_since, waiting_since;
    PanelRect b = pick_box;
    int fresh = !have_shown || memcmp(&shown_box, &b, sizeof b) || shown_id != pick_id;
    int area = b.w*b.h, moved = 0, other = 0, board = 0, through = 0;
    for (int y = b.y; y < b.y + b.h; y++)
        for (int x = b.x; x < b.x + b.w; x++) {
            int i = y*320 + x;
            if (pointer[i]) continue;
            moved += live[i] != last[i];
            board += live[i] == behind[i];
            if (fresh || live[i] == window_shown[i]) continue;
            other++;
            through += live[i] == behind[i];
        }
    memcpy(last, live, sizeof last);
    if (moved) still_since = now;
    if (!fresh && listed && 25*other <= area && 100*through <= area) {      /* (a word, a lit button or icon) */
        waiting_since = 0;
        for (int i = 0; i < 64000; i++) if (!pointer[i]) window_shown[i] = live[i];
        return;
    }
    if (5*board >= 3*area) { waiting_since = 0; return; }                   /* (the board: no window at all) */
    if (!waiting_since) waiting_since = still_since = now;
    /* (the board in pieces inside the window shown: it is going, and a slow computer leaves such a picture for longer than
     * any wait, KITS over WEAPONS. Off the list it is never one to show; in the list the window is waited for longer) */
    int going = 50*through > area;
    if (going && !listed) { waiting_since = 0; return; }
    /* (off the list it is most likely going; never still, as with something lit and unlit, not for ever) */
    int still = !listed ? SHOW_GONE_MS : going ? SHOW_GOING_MS : SHOW_STILL_MS;
    if (now - still_since < still && (!listed || now - waiting_since < SHOW_WAIT_MS)) return;
    waiting_since = 0;
    memcpy(window_shown, live, sizeof window_shown);
    shown_box = b;
    shown_id = pick_id;
    have_shown = 1;
}

/* DONE's window is on the game's screen for some pictures before it is found in the game's list, and was drawn small on the
 * bright board. No click on the board changes so much of it at once: STEADY, the board before, stays for a tenth of a second,
 * by when the window is found. */
enum { COMING_MS = 100, LEAVING_MS = 300 };
static uint8_t steady[64000];
static int have_steady;
static int window_coming(const uint8_t *live, const uint8_t *pointer, uint64_t now)
{
    static uint64_t since;
    int other = 0;
    for (int i = 0; have_steady && i < 64000; i++) other += !pointer[i] && live[i] != steady[i];
    if (100*other <= 15*64000) since = 0;
    else if (!since) since = now;
    if (since && now - since < COMING_MS) return 1;
    for (int i = 0; i < 64000; i++) if (!have_steady || !pointer[i]) steady[i] = live[i];
    have_steady = 1;
    since = 0;
    return 0;
}

static int shows_board(const uint8_t *live);
int wide_creation_leaving(const uint32_t *pal, const uint8_t *live)
{
    static uint64_t shown_at;
    static uint32_t shown_pal[256];
    uint64_t now = SDL_GetTicks64();
    if (active || picking) {
        shown_at = now;
        memcpy(shown_pal, pal, sizeof shown_pal);
        return 0;
    }
    have_steady = 0;
    if (shown_at && now - shown_at < LEAVING_MS && !memcmp(shown_pal, pal, sizeof shown_pal) && shows_board(live)) return 1;
    shown_at = 0;
    return 0;
}

/* The board under a pick window */
static void pick_behind(uint8_t *behind)
{
    for (int i = 0; i < 64000; i++) behind[i] = own_window && !opened_pointer[i] ? opened[i] : before[i];
}

int wide_creation_draw(uint32_t *dst, const uint32_t *pal, const uint8_t *live, const uint8_t *pointer)
{
    static uint8_t behind[64000];
    if (!picking) {
        shape_at = 0;
        have_shown = 0;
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
        /* (its own window is on its way, on the game's screen before it is in the game's list: the board as it was) */
        if (active && own_window) { pick_behind(behind); return draw_board(dst, pal, behind, NULL); }
        if (active && window_coming(live, pointer, now)) return draw_board(dst, pal, steady, NULL);
        return active && draw_board(dst, pal, live, pointer);
    }
    have_steady = 0;
    /* Spells, powers or weapon specs for a new character: the board behind, darkened, and the
     * window over it at 5x, where the game puts it (pick_stack). */
    pick_behind(behind);
    uint64_t now = SDL_GetTicks64();
    pick_autoclick(live);
    if (!page_turning()) show_window(live, pointer, behind, pick_listed && !own_closed, now);
    const uint8_t *board = have_before ? behind : live;
    if (!(have_before ? before_board : active) || !draw_board(dst, pal, board, NULL)) {
        unsigned edge = board[0]==board[319] && board[0]==board[63680] && board[0]==board[63999] ? board[0] : 0;
        for (int i = 0; i < WIDE_OUTPUT_W*WIDE_OUTPUT_H; i++) dst[i] = pal[edge];
        for (int i = 0; i < 64000; i++) {
            uint32_t *at = dst + (WINDOW_TOP + i/320*WINDOW_SCALE)*WIDE_OUTPUT_W + WINDOW_LEFT + i%320*WINDOW_SCALE;
            for (int y = 0; y < WINDOW_SCALE; y++)
                for (int x = 0; x < WINDOW_SCALE; x++) at[y*WIDE_OUTPUT_W + x] = pal[own_ink((unsigned)i, board[i])];
        }
    }
    if (!have_shown && !autopicking()) return 1;       /* (no window to show yet: the board, not darkened) */
    for (int i = 0; i < WIDE_OUTPUT_W*WIDE_OUTPUT_H; i++) dst[i] = 0xff000000 | ((dst[i] >> 1) & 0x007f7f7f);
    /* Its box, less what still shows the board from its edges in (its cut corners) */
    static uint8_t mask[64000];
    static uint16_t under[64000];
    for (int i = 0; i < 64000; i++) under[i] = pointer[i] ? 0xffff : behind[i];
    if (autopicking()) {
        int kind = auto_kind();
        draw_learning(dst, pal, kind, auto_next[kind] < kept_n[kind] ? auto_next[kind] + 1 : kept_n[kind], kept_n[kind]);
        return 1;
    }
    live = window_shown;
    WindowStack stack = pick_stack();
    /* (the mod's own two are whole rectangles: black at their edge over a black letter of the board is no cut corner,
     * and the species enemy's window showed a hole there, 28 December 2026) */
    int whole = shown_id == 3021 || shown_id == 3090;
    window_mask(&stack, live, have_before && !whole ? under : NULL, NULL, mask);
    /* The window's outline, from its first moments: after each pick the game redraws the box's
     * cut corners (beside its rollers) in other colours, a few pixels of the board that then showed
     * as blocks of colour beside the large window. The outline never changes while it is up. */
    static uint8_t shape[64000];
    static PanelRect shape_box;
    if (!shape_at || memcmp(&shape_box, &shown_box, sizeof shown_box)) {
        memset(shape, 0, sizeof shape);
        shape_box = shown_box;
        shape_at = now;
    }
    window_outline(shape, mask, &shown_box, &shape_at, now, PICK_SHAPE_MS);
    window_paint(dst, pal, live, mask);
    if (own_window && refused_at && now - refused_at < REFUSED_MS) draw_refused(dst, pal);
    return 1;
}

/* The pick buttons, in board texels: a row under the parchment, carved as STORE and RECALL are:
 * their ends and face from the live board's STORE, their words a texel a pixel in the class
 * buttons' capitals, coloured as STORE's own letters (light on a stroke's left and top edge, the
 * middle tone inside, the shadow a texel right of and below the strokes). Widths from the words. */
static const char *const pick_labels[PICK_KINDS] = { "SPELLS", "PSIONICS", "WEAPONS" };
enum { PICK_BUTTON_Y = 240, PICK_BUTTON_H = 15, PICK_BUTTON_PAD = 4, PICK_BUTTON_GAP = 2,
       PICK_INK_TOP = 3,     /* (STORE's letters: 3 texels under its top edge, 7 tall) */
       LABEL_MAX = 200 };
static struct { int x, w; } pick_buttons[PICK_KINDS];

/* LABEL's letters, one per texel: MASK row by row, WIDTH texels a row (at most LABEL_MAX), 7 rows */
static int label_mask(const char *label, uint8_t mask[7*LABEL_MAX])
{
    static uint32_t scratch[WIDE_OUTPUT_W*8];
    memset(scratch, 0, sizeof scratch);
    int w = parchment_capitals(scratch, 0, 0, label, 1, 2, 1) - 2;   /* (STORE's spacing; less the last gap) */
    if (w > LABEL_MAX) w = LABEL_MAX;
    for (int j = 0; j < 7; j++)
        for (int i = 0; i < w; i++) mask[j*LABEL_MAX + i] = scratch[j*WIDE_OUTPUT_W + i] != 0;
    return w;
}

static void lay_pick_buttons(void)
{
    static int width[PICK_KINDS];
    uint8_t mask[7*LABEL_MAX];
    int total = 0, shown = 0;
    for (int k = 0; k < PICK_KINDS; k++) {
        if (!width[k]) width[k] = label_mask(pick_labels[k], mask) + 1 + 2*PICK_BUTTON_PAD;
        pick_buttons[k].w = width[k];
        if (pick_due[k]) total += width[k] + (shown++ ? PICK_BUTTON_GAP : 0);
    }
    /* (side by side under the parchment, those shown packed against its right edge, so one not due
     * leaves no gap (Daaki, 2026-12-19: PSIONICS alone sat where it would with WEAPONS beside it);
     * the three take more than the parchment's width at STORE's size, so their row reaches left
     * under DONE, clear of STORE and RECALL) */
    int x = CREATION_PATCH_X + CREATION_PATCH_W - total;
    static int traced[PICK_KINDS];
    for (int k = 0; k < PICK_KINDS; k++) {
        if (!pick_due[k]) { pick_buttons[k].x = -1000; continue; }
        if (getenv("DS_TRACE_PICKS") && traced[k] != x + 1) fprintf(stderr, "[picks] %s button at wide %d..%d\n",
            pick_labels[k], x*CREATION_SCALE, (x + pick_buttons[k].w)*CREATION_SCALE);
        traced[k] = x + 1;
        pick_buttons[k].x = x; x += pick_buttons[k].w + PICK_BUTTON_GAP;
    }
}

static int pick_button_at(int wx, int wy)
{
    int tx = wx / CREATION_SCALE, ty = wy / CREATION_SCALE;
    lay_pick_buttons();
    if (ty < PICK_BUTTON_Y || ty >= PICK_BUTTON_Y + PICK_BUTTON_H) return -1;
    for (int k = 0; k < PICK_KINDS; k++)
        if (pick_due[k] && tx >= pick_buttons[k].x && tx < pick_buttons[k].x + pick_buttons[k].w) return k;
    return -1;
}

/* STORE as the live board shows it (guest (88,185), 52 x 15), kept unlit and lit: the pick buttons
 * are carved from it, and each lights only with the mouse over it (Daaki, 2026-12-19: they lit
 * all together with STORE, as they were drawn from the live STORE, and never under the mouse
 * themselves). Which look STORE has: its face's colour (2,2) against the one it first showed (the
 * board opens with the mouse elsewhere). Lit unseen yet: the unlit look brightened, as SL's lit
 * STORE is (its face 65657Dh to 8A8AA2h). */
enum { STORE_W = 52, STORE_BRIGHTER = 0x25 };
static uint16_t store_look[2][STORE_W*PICK_BUTTON_H];
static int store_seen[2], store_face = -1;
static int pick_hover = -1;   /* the pick button under the mouse, -1 none */

static void keep_store(const uint8_t *live)
{
    int face = live[(BUTTONS_Y + 2)*320 + BUTTONS_X + 2];
    /* (only STORE drawn whole, its edge and letters not its face's colour: a frame the board was
     * being drawn in, or cleared, showed a black STORE, kept as lit; and lit only with the mouse
     * over it) */
    if (live[BUTTONS_Y*320 + BUTTONS_X] == face || live[(BUTTONS_Y + 3)*320 + BUTTONS_X + 4] == face) return;
    int over = pointer_x >= BUTTONS_X && pointer_x < BUTTONS_X + STORE_W && pointer_y >= BUTTONS_Y && pointer_y < BUTTONS_Y + PICK_BUTTON_H;
    if (store_face < 0) {
        if (over) return;
        store_face = face;
    }
    int lit = face != store_face;
    if (lit && !over) return;
    for (int ty = 0; ty < PICK_BUTTON_H; ty++)
        for (int tx = 0; tx < STORE_W; tx++) {
            unsigned at = (unsigned)((BUTTONS_Y + ty)*320 + BUTTONS_X + tx);
            store_look[lit][ty*STORE_W + tx] = (uint16_t)own_ink(at, live[at]);
        }
    store_seen[lit] = 1;
}

static uint32_t brighter(uint32_t c)
{
    uint32_t out = c & 0xff000000;
    for (int shift = 0; shift < 24; shift += 8) {
        unsigned v = (c >> shift & 255) + STORE_BRIGHTER;
        out |= (v > 255 ? 255 : v) << shift;
    }
    return out;
}

static void carved_button(uint32_t *dst, const uint32_t *pal, int x0, int y0, int w, const char *label, int lit)
{
    /* (from STORE: its S's top left at (4,3) the letters' light, under it (4,4) their middle tone,
     * right of its top stroke (9,3) their shadow) */
    int own = lit && store_seen[1], brighten = lit && !own;
    const uint16_t *store = store_look[own];
#define COLOUR(index) (brighten ? brighter(pal[index]) : pal[index])
    enum { END = 4 };   /* (52: SL's right outline) */
    for (int ty = 0; ty < PICK_BUTTON_H; ty++)
        for (int tx = 0; tx < w; tx++) {
            int sx = tx < END ? tx : tx >= w - END ? STORE_W - (w - tx) : END;  /* (its ends, its face between) */
            unsigned index = store[ty*STORE_W + sx];
            if (tx >= 2 && tx < w - 2 && ty >= 2 && ty < PICK_BUTTON_H - 3)
                index = store[2*STORE_W + 2];          /* (the face, its letters gone) */
            texel(dst, x0 + tx, y0 + ty, COLOUR(index));
        }
    uint32_t light = COLOUR(store[3*STORE_W + 4]), middle = COLOUR(store[4*STORE_W + 4]);
    uint32_t shadow = COLOUR(store[3*STORE_W + 9]);
#undef COLOUR
    uint8_t mask[7*LABEL_MAX];
    int lw = label_mask(label, mask);
    int lx = x0 + (w - lw - 1)/2, ly = y0 + PICK_INK_TOP;
#define INK(i, j) ((i) >= 0 && (j) >= 0 && (i) < lw && (j) < 7 && mask[(j)*LABEL_MAX + (i)])
    for (int j = 0; j <= 7; j++)
        for (int i = 0; i <= lw; i++) {
            if (INK(i, j))
                texel(dst, lx + i, ly + j, !INK(i - 1, j) || !INK(i, j - 1) ? light : middle);
            else if (INK(i - 1, j) || INK(i, j - 1))
                texel(dst, lx + i, ly + j, shadow);
        }
#undef INK
}

static void draw_pick_buttons(uint32_t *dst, const uint32_t *pal, const uint8_t *live)
{
    lay_pick_buttons();
    keep_store(live);
    /* (the diamond in unlit STORE's letters' light and shadow too) */
    uint32_t light = pal[store_look[0][3*STORE_W + 4]];
    uint32_t shadow = pal[store_look[0][3*STORE_W + 9]];
    for (int k = 0; k < PICK_KINDS; k++) {
        if (!pick_due[k]) continue;
        /* all its picks made: the board's mark of a choice in it */
        int due = pick_due_count(k), marked = due && npicks[k] >= due;
        carved_button(dst, pal, pick_buttons[k].x, PICK_BUTTON_Y, pick_buttons[k].w, pick_labels[k], k == pick_hover);
        if (marked)                                /* (a diamond, as the lists' mark) */
            for (int r = -2; r <= 2; r++)        /* (above the button, on the stone) */
                for (int q = -(2 - (r < 0 ? -r : r)); q <= 2 - (r < 0 ? -r : r); q++) {
                    texel(dst, pick_buttons[k].x + pick_buttons[k].w/2 + q + 1, PICK_BUTTON_Y - 4 + r + 1, shadow);
                    texel(dst, pick_buttons[k].x + pick_buttons[k].w/2 + q, PICK_BUTTON_Y - 4 + r, light);
                }
    }
}


/* The level the next pick is at: the first whose picks are not all made */
static int pick_cap(int kind)
{
    int n = 0;
    for (int l = 0; l < PICK_LEVELS; l++)
        if (npicks[kind] < (n += due[kind][l])) return l + 1;
    return PICK_LEVELS;
}

static uint8_t stone[320*200], patch[90*125];

/* A line on a slip of parchment, NW board texels wide, its middle at (MX, MY) */
static void draw_slip(uint32_t *dst, const uint32_t *pal, const char *text, int mx, int my, int nw)
{
    enum { NH = 26 };
    int nx = mx - nw/2, ny = my - NH/2;
    for (int ty = 0; ty < NH; ty++)
        for (int tx = 0; tx < nw; tx++) {
            unsigned at = (unsigned)(creation_fold(ty, NH, 125, 0, 10)*90 + creation_fold(tx, nw, 90, 0, 10));
            if (patch[at]) texel(dst, nx + tx, ny + ty, pal[own_art_ink(patch, 90, 125, at)]);
        }
    int lw = conversation_line_width(text, 4);
    PanelRect r = { (nx + nw/2)*CREATION_SCALE - lw/2, (ny + 9)*CREATION_SCALE, lw + 4, 8*4 };
    parchment_text(dst, r, text, ink_for(), 4);
}

/* While DONE learns the board's picks, over the darkened board: how far it is, carved as the pick buttons are and in
 * their row, whose place it takes, against the parchment's right edge. (It was a slip of parchment in the middle of the
 * board, over the die and the lists: "out of place", Daaki, 30 December 2026.) As wide as its last count needs. */
static void draw_learning(uint32_t *dst, const uint32_t *pal, int kind, int n, int all)
{
    uint8_t mask[7*LABEL_MAX];
    char text[40];
    const char *what = kind == PICK_POWERS ? "POWER" : "SPELL";
    snprintf(text, sizeof text, "LEARNING %s %d OF %d", what, all, all);
    int w = label_mask(text, mask) + 1 + 2*PICK_BUTTON_PAD;
    snprintf(text, sizeof text, "LEARNING %s %d OF %d", what, n, all);
    carved_button(dst, pal, CREATION_PATCH_X + CREATION_PATCH_W - w, PICK_BUTTON_Y, w, text, 0);
}

/* A slip in the spells window, over its own words under the spells: the level to pick from first, for a spell refused */
static void draw_refused(uint32_t *dst, const uint32_t *pal)
{
    static const char *const nth[PICK_LEVELS] = { "1ST", "2ND", "3RD", "4TH" };
    char text[40];
    int cap = board_cap;
    snprintf(text, sizeof text, "PICK %s LEVEL SPELLS FIRST", nth[cap >= 1 && cap <= PICK_LEVELS ? cap - 1 : 0]);
    draw_slip(dst, pal, text, (WINDOW_LEFT + (2*pick_box.x + pick_box.w)*WINDOW_SCALE/2)/CREATION_SCALE,
              (WINDOW_TOP + (pick_box.y + pick_box.h*77/100)*WINDOW_SCALE)/CREATION_SCALE, 176);
}

/* Is the board what LIVE shows? Its bare stone is about two fifths of it, whatever is picked. The game's windows can say that
 * it is up while another picture is on the screen: the king's scroll of a new game came with the board's sides round it. */
static int shows_board(const uint8_t *live)
{
    int bare = 0;
    for (int i = 0; i < 64000; i++) bare += live[i] == stone[i];
    return bare > 64000 / 10;
}

static int draw_board(uint32_t *dst, const uint32_t *pal, const uint8_t *live, const uint8_t *pointer)
{
    if (!creation_art_load(sequel, modded, stone, patch)) return 0;
    if (pointer && !shows_board(live)) return 0;
    /* The stone, widened; the live board over it wherever it differs from
     * the bare stone (its parchment, figures, words and buttons). */
    for (int ty = 0; ty < CREATION_TEXELS_H; ty++)
        for (int tx = 0; tx < CREATION_TEXELS_W; tx++) {
            int sx = creation_fold(tx, CREATION_TEXELS_W, 320, CREATION_BOARD_X, 24);
            int sy = creation_fold(ty, CREATION_TEXELS_H, 200, CREATION_BOARD_Y, 24);
            unsigned index = (unsigned)own_art_ink(stone, 320, 200, (unsigned)(sy*320 + sx));
            int bx = tx - CREATION_BOARD_X, by = ty - CREATION_BOARD_Y;
            if (in_buttons(bx, by - BUTTONS_DROP)) by -= BUTTONS_DROP;  /* STORE and RECALL, lower */
            else if (in_buttons(bx, by)) by = -1;                      /* (bare stone where they were) */
            if (bx >= 0 && by >= 0 && bx < 320 && by < 200) {
                unsigned at = by*320 + bx, value = pointer && pointer[at] && have_before ? newer[at] : live[at];
                if (value != stone[at]) index = (unsigned)own_ink(at, (uint8_t)value);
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
                    texel(dst, CREATION_BOARD_X + bx, CREATION_BOARD_Y + by, pal[own_ink((unsigned)at, live[at])]);
            }
    /* The parchment: its burned edges kept, its middle mirrored to size. */
    for (int ty = 0; ty < CREATION_PATCH_H; ty++)
        for (int tx = 0; tx < CREATION_PATCH_W; tx++) {
            int sx = creation_fold(tx, CREATION_PATCH_W, 90, 0, 10);
            int sy = creation_fold(ty, CREATION_PATCH_H, 125, 0, 10);
            unsigned at = (unsigned)(sy*90 + sx);
            if (patch[at]) texel(dst, CREATION_PATCH_X + tx, CREATION_PATCH_Y + ty, pal[own_art_ink(patch, 90, 125, at)]);
        }
    if (!picking || !autopicking()) draw_pick_buttons(dst, pal, pointer && have_before ? newer : live);   /* (else draw_learning's place) */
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
        const char *limits = creation_limits(shown, nshown);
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
    /* (a page that just misses: its gaps give way before its letters, which halved for the Wayfinder's alone) */
    for (int step = 0; step < 5 && blocks(NULL, b, count, left, top, width, 4, bottom) < 0; step++)
        for (int i = 0; i < count; i++) if (b[i].gap > 1) b[i].gap--;
    int scale = 4;
    while (scale > 2 && blocks(NULL, b, count, left, top, width, scale, bottom) < 0) scale--;
    blocks(dst, b, count, left, top, width, scale, bottom); /* (as much as fits) */
    return 1;
}

int wide_creation_press(int wx, int wy, int button)
{
    /* A press beside the window up over the board is no one's: the game's board under it would take it
     * (WEAPONS' place on the wide picture is its DONE's: the character was made inside the open spells window) */
    if (picking) {
        int x, y, hit;
        wide_creation_mouse(wx, wy, &x, &y, &hit);
        if (!hit || x < pick_box.x || y < pick_box.y || x >= pick_box.x + pick_box.w || y >= pick_box.y + pick_box.h) return 1;
        /* (nor one while DONE clicks the board's picks in, the window out of sight: it took whatever spell lay there
         * in place of one picked) */
        if (autopicking()) return 1;
        if (!own_window || pick_id != 17500) return 0;
        if (page_turning()) return 1;
        /* A spell above the turn's level (LEVEL turns to them, to read what they do): the window said it was learned,
         * and the tick below took it back without a word. The row of LEVEL and EXIT stays the game's. */
        if (button == 1 && have_shown && y < pick_box.y + pick_box.h*PICK_ROW_Y/100 && shown_page(window_shown) > board_cap) {
            refused_at = SDL_GetTicks64();
            return 1;
        }
        return 0;
    }
    if (!active || button != 1) return 0;
    int k = pick_button_at(wx, wy);
    if (k < 0) return 0;
    if (!pick_due_count(k)) return 1;
    /* (its window is on its way up: a double click's second press, kept, threw away the picks then made and
     * opened the window again) */
    if (own_window) return 1;
    run_kind = k + 1;                          /* (the game's window, from the guest's thread: that kind's picks start over) */
    return 1;
}

/* What the game's windows change of the board's and are put back after each (SL DS:119Ch, the
 * sequel's DS:1429h, then on): the sheet on show, the creature being made (+4) and the window on
 * show (+8). The windows leave the creature their member's and the window none: the board then
 * drew its next class change from the party slot's creature into no window, the scores gone and
 * every class out of reach (Daaki, 2026-12-19, a class changed after a pick). */
enum { SHOWN_N = 12 };

/* The pick buttons open the game's own windows (Daaki, 2026-12-13: "I want the actual game windows
 * for spells and psionics"): CHOOSE A SPELL, through the stub the helpers call it by (SL DS less 4Ch,
 * its 5Ch; the sequel DS less 30h, its 66h), for the new character's party slot, on the guest's
 * thread (bios.c: the tick, outside an interrupt). Once for each spell, as the helpers at DONE: one
 * spell a window. What the windows changed is taken back (the slot's known spells and its sheet,
 * the sheet on show, the screen: the game's windows leave their picture behind), the picks kept for
 * DONE (pick_autoclick). A spell above the level its turn allows (the helpers' order: 1st-level
 * ones first) is taken back and the window opens again. */
static void call_game(CPU *cpu, unsigned seg, unsigned off, unsigned arg)
{
    CPU saved = *cpu;
    cpu->flags |= FLAG_IF;          /* (the window waits on the mouse and the timer: interrupts on) */
    cpu->sp -= 2; mem_write16(cpu, cpu->ss, cpu->sp, arg);
    cpu->sp -= 2; mem_write16(cpu, cpu->ss, cpu->sp, 0xF000);
    cpu->sp -= 2; mem_write16(cpu, cpu->ss, cpu->sp, 0xFFFF);
    recomp_dispatch(cpu, seg, off);
    uint8_t *mem = cpu->mem; *cpu = saved; cpu->mem = mem;
}

/* The spell a window taught, from the slot's known spells and its sheet as they were (-1 none) */
static int taught(const uint8_t *known_was, const uint8_t *known, const uint8_t *sheet_was, const uint8_t *sheet)
{
    if (!sequel) {
        for (int n = 0; n < 0x45; n++) if (!(known_was[n] & 15) && (known[n] & 15)) return n;   /* (the wizard spells) */
    } else
        for (int n = 0; n < 115; n++) if (!(known_was[n >> 3] >> (n & 7) & 1) && (known[n >> 3] >> (n & 7) & 1)) return n;
    /* the mod's new spells: bits of the sheet (the helpers' NS_KNOWN_AT, NS_KNOWN_BIT) */
    static const uint8_t bits[6] = { 0x10, 0x20, 0x40, 0x08, 0x80, 0x80 };
    for (int i = 0; i < 6; i++) {
        unsigned at = i < 5 ? (sequel ? 0x3f : 0x45) : (sequel ? 0x3d : 0x43);
        if (!(sheet_was[at] & bits[i]) && (sheet[at] & bits[i])) return (sequel ? 320 : 196) + i;
    }
    return -1;
}

static int spell_level(CPU *cpu, unsigned ds, int n)
{
    if (n >= (sequel ? 320 : 196)) return n == (sequel ? 320 : 196) ? 2 : 1;   /* (Cat's Grace 2nd) */
    if (sequel) {
        int level = 0;
        for (int l = 0; l < 10; l++) level += cpu->mem[ds*16 + 0x656 + l] <= n;
        return level;
    }
    return cpu->mem[(g_game->psp + 0x10 + 0x3FB9)*16 + 0x19C + n*7];
}

/* The helper's header (its signature on a paragraph, as main.c and the Loader find it): +172
 * BOARD_PSI, +173 BOARD_DISC (DSCLOG's and DSCLOG2's PSI_ON). 0: not found (a helper without them). */
static unsigned helper_header(CPU *cpu)
{
    static unsigned hdr;
    if (hdr && (!memcmp(cpu->mem + hdr, "DSCLOGv", 7) || !memcmp(cpu->mem + hdr, "DSCLOGR", 7))) return hdr;
    hdr = 0;
    for (unsigned a = 0; a + 8 < 0x100000 && !hdr; a += 16)
        if ((!memcmp(cpu->mem + a, "DSCLOGv", 7) || !memcmp(cpu->mem + a, "DSCLOGR", 7)) && isalnum(cpu->mem[a + 7])) hdr = a;
    return hdr;
}

/* The picks of KIND as they were before its button was pressed, and after its windows: left with EXIT before all were made,
 * the new ones are given up, and the ones made before, if they were all there, stay (a look again threw them away,
 * and those given up came back at DONE, 27 December 2026). Whether the new ones stand. */
static int earlier[PICK_MAX], nearlier;
static void picks_begin(int kind)
{
    nearlier = npicks[kind];
    memcpy(earlier, picks[kind], sizeof earlier);
    npicks[kind] = 0;
}
static int picks_end(int kind)
{
    int all = pick_due_count(kind);
    if (npicks[kind] >= all) return 1;
    npicks[kind] = nearlier >= all ? nearlier : 0;
    memcpy(picks[kind], earlier, sizeof earlier);
    if (getenv("DS_TRACE_PICKS")) fprintf(stderr, "[picks] left before the last: %d kept from before\n", npicks[kind]);
    return 0;
}

/* The board's own windows are over: the game's screen as it was before them, and the board shown again as soon as a
 * picture has been taken of it */
static void own_over(void)
{
    vga_back();
    own_closed = 1;
}

/* PSIONICS: the game's own psionicists' pop-up (PICK A PSIONIC POWER, the level up's: SL 620:57h,
 * the sequel's 688:61h) for the new member's slot, one power a window, with the helper's BOARD_PSI
 * set (the window opens, powers known left out, the discipline button a psionicist's three or the
 * discipline picked on the panel). Each power taught is noted (the slot's power bytes: SL selector
 * 2F0h +77h, the sequel's 370h +9CDh, 22h a member) and all are taken back after; DONE's pop-up gets
 * the same ones clicked (pick_autoclick). EXIT ends the picking. */
static void power_tick(CPU *cpu)
{
    int k = PICK_POWERS;
    unsigned ds = game_ds, member = (unsigned)new_slot, hdr = helper_header(cpu);
    if (!hdr) return;
    unsigned powers_at = sequel ? (ds + 0x3E71 - 0x47E0)*16 + 0x9CD + member*0x22 : (ds - (0x4356 - 0x37F0))*16 + 0x77 + member*0x22;
    unsigned disc_shown = ds*16 + (sequel ? 0x9D7B : 0x9CE2) + member, shown_at = ds*16 + (sequel ? 0x1429 : 0x119c);
    if (!guest_data(powers_at, 34) || !guest_data(disc_shown, 1)) return;
    uint8_t kept[34], was[34], shown_kept[SHOWN_N], disc_kept = cpu->mem[disc_shown];
    memcpy(kept, cpu->mem + powers_at, 34);
    memcpy(shown_kept, cpu->mem + shown_at, SHOWN_N);
    board_keep();
    own_window = 1;
    picks_begin(k);
    /* (The pop-up asks for one power a window, so its number of picks left, beside EXIT, was 1 each time. It writes the number by
     * "  %d" (SL DS:3021h, the sequel's DS:2AC7h): for its windows the number itself stands in the place of the "%d".) */
    unsigned left_at = ds*16 + (sequel ? 0x2AC7 : 0x3021);
    if (guest_data(left_at, 5)) while (cpu->mem[left_at] == ' ') left_at++;
    int counted = guest_data(left_at, 3) && !memcmp(cpu->mem + left_at, "%d", 3);
    /* (those given at DONE, everyone's Mind Blank and what the sequel's table may give besides, Detonate,
     * known for now: left out of the list as DONE's pop-up leaves them) */
    unsigned known = sequel ? 0xFE : 0xF8;          /* (SL: bits 3-7 the power's number; the sequel: 1-7) */
    for (int p = 0; p < 34; p++)
        if ((p == 30 || (p == 0 && detonate_given)) && !(cpu->mem[powers_at + p] & known)) cpu->mem[powers_at + p] |= sequel ? 2 : 8;
    for (int windows = 0; npicks[k] < pick_due_count(k) && windows < PICK_MAX; windows++) {
        memcpy(was, cpu->mem + powers_at, 34);
        char left[12];
        snprintf(left, sizeof left, "%d", pick_due_count(k) - npicks[k]);
        if (counted) memcpy(cpu->mem + left_at, left, 3);
        cpu->mem[hdr + 172] = 1;
        cpu->mem[hdr + 173] = board_psion ? 0xFF : (uint8_t)(board_disc - 1);
        if (!board_psion || !windows) cpu->mem[disc_shown] = board_psion ? 0 : (uint8_t)(board_disc - 1);
        call_game(cpu, (ds - (sequel ? 0x30 : 0x4C)) & 0xFFFF, sequel ? 0x61 : 0x57, member);
        cpu->mem[hdr + 172] = 0;
        memcpy(cpu->mem + shown_at, shown_kept, SHOWN_N);
        int n = -1;
        for (int p = 0; p < 34 && n < 0; p++) if (!(was[p] & known) && (cpu->mem[powers_at + p] & known)) n = p;
        if (getenv("DS_TRACE_PICKS")) fprintf(stderr, "[picks] board pop-up %d: power %d\n", windows, n);
        if (n < 0) break;                               /* (EXIT) */
        picks[k][npicks[k]++] = n;
    }
    if (counted) memcpy(cpu->mem + left_at, "%d", 3);
    picks_end(k);
    memcpy(cpu->mem + powers_at, kept, 34);
    cpu->mem[disc_shown] = disc_kept;
    memcpy(cpu->mem + shown_at, shown_kept, SHOWN_N);
    own_over();
}

/* WEAPONS: the helper's BOARD_WEAPONS (its offset the header's +174, in the helper's segment; 0 or
 * none in an older helper) opens the game's own weapon window for the new member as DONE's
 * CR_WEAPONS does, and keeps the kinds picked (BOARD_WHO, the member + 1, two bytes in; BOARD_SPECS
 * after it, kind + 1 each: SL 4, the sequel 8) to put them in at DONE itself (BOARD_PUT): no
 * window at DONE for them. The sheet is the helper's to put back. Linear address of BOARD_WHO, 0 none. */
static unsigned board_weapons_at(CPU *cpu)
{
    unsigned hdr = helper_header(cpu);
    if (!hdr) return 0;
    unsigned off = mem_read16(cpu, hdr >> 4, (hdr & 15) + 174);
    static int told;
    if (getenv("DS_TRACE_PICKS") && !told++) fprintf(stderr, "[picks] helper at %05X, BOARD_WEAPONS %04X (%02X)\n", hdr, off, cpu->mem[hdr + off]);
    if (!off || hdr + off + 12 > 0x100000 || cpu->mem[hdr + off] != 0xEB) return 0;   /* (its JMP SHORT; the helper sits at B000h, which guest_data leaves out) */
    return hdr + off + 2;
}

static void board_weapons_clear(CPU *cpu)
{
    unsigned who = board_weapons_at(cpu);
    if (who && cpu->mem[who] && getenv("DS_TRACE_PICKS")) fprintf(stderr, "[picks] the helper's board weapons forgotten\n");
    if (who) cpu->mem[who] = 0;
}

static void weapon_tick(CPU *cpu)
{
    int k = PICK_SPECS;
    unsigned ds = game_ds, member = (unsigned)new_slot, hdr = helper_header(cpu), who = board_weapons_at(cpu);
    if (!who) return;
    unsigned shown_at = ds*16 + (sequel ? 0x1429 : 0x119c);
    uint8_t shown_kept[SHOWN_N];
    memcpy(shown_kept, cpu->mem + shown_at, SHOWN_N);
    board_keep();
    own_window = 1;
    picks_begin(k);
    uint8_t who_was[9];
    memcpy(who_was, cpu->mem + who, sizeof who_was);     /* (BOARD_WHO and BOARD_SPECS) */
    unsigned ds_was = cpu->ds;
    cpu->ds = ds;                                       /* (BOARD_WEAPONS takes the game's DS) */
    call_game(cpu, hdr >> 4, mem_read16(cpu, hdr >> 4, (hdr & 15) + 174) + (hdr & 15), member);
    cpu->ds = ds_was;
    memcpy(cpu->mem + shown_at, shown_kept, SHOWN_N);
    if (cpu->mem[who] == member + 1)
        for (int i = 0; i < (sequel ? 8 : 4) && npicks[k] < PICK_MAX; i++)
            if (cpu->mem[who + 1 + i]) picks[k][npicks[k]++] = cpu->mem[who + 1 + i] - 1;
    if (getenv("DS_TRACE_PICKS")) fprintf(stderr, "[picks] board weapon window: %d picked\n", npicks[k]);
    if (!picks_end(k)) {
        memcpy(cpu->mem + who, who_was, sequel ? 9 : 5);
        if (!npicks[k]) cpu->mem[who] = 0;
    }
    own_over();
}

static void spell_tick(CPU *cpu)
{
    int k = PICK_SPELLS;
    unsigned ds = game_ds, member = (unsigned)new_slot;
    unsigned known_at = sequel ? (ds + 0x3D62 - 0x47E0)*16 + 0x39C + member*15 : (ds - 0xB56)*16 + 0x168 + member*0x8A;
    unsigned known_n = sequel ? 15 : 0x8A, sheet_n = sequel ? 0x48 : 0x47;
    unsigned table = mem_read32(cpu, ds, sequel ? 0x19c9 : 0x1665), sheets = mem_read32(cpu, ds, sequel ? 0x19c5 : 0x1661);
    unsigned creature = (table >> 16)*16 + (table & 65535) + member*(sequel ? 0x31 : 0x3A);
    unsigned sheet_at = (sheets >> 16)*16 + (sheets & 65535) + mem_read16(cpu, creature >> 4, (creature & 15) + 4)*sheet_n;
    unsigned shown_at = ds*16 + (sequel ? 0x1429 : 0x119c);
    if (!guest_data(known_at, known_n) || !guest_data(sheet_at, sheet_n)) return;
    static uint8_t known_kept[0x8A], sheet_kept[0x48], known_was[0x8A], sheet_was[0x48];
    uint8_t shown_kept[SHOWN_N];
    memcpy(known_kept, cpu->mem + known_at, known_n);
    memcpy(sheet_kept, cpu->mem + sheet_at, sheet_n);
    memcpy(shown_kept, cpu->mem + shown_at, SHOWN_N);
    board_keep();
    memset(board_levels, 0, sizeof board_levels);
    for (int n = 0; n < (sequel ? 115 : 0x45); n++) board_levels[n] = (uint8_t)spell_level(cpu, ds, n);
    for (int n = sequel ? 320 : 196; n < (sequel ? 326 : 202); n++) board_levels[n] = (uint8_t)spell_level(cpu, ds, n);
    own_window = 1;
    picks_begin(k);
    refused_at = 0;
    for (int windows = 0; npicks[k] < pick_due_count(k) && npicks[k] < PICK_MAX && windows < 2*PICK_MAX + 8; windows++) {
        /* (a sheet with its kit taken back, or none picked yet, KIT_OPEN, FFh: the byte holds the mod's
         * new Friends' bit too, which the window's learning then never changed, so
         * Friends read as EXIT, the window gone after every pick of it (Daaki, 2026-12-19, a
         * Spellarcher). For the windows "no kit", 0, which the helpers read the same: no kit, no new
         * spell known. The sheet is put back as it was at the end.) */
        if (cpu->mem[sheet_at + (sequel ? 0x3d : 0x43)] == 0xFF) {
            cpu->mem[sheet_at + (sequel ? 0x3d : 0x43)] = 0;
            if (getenv("DS_TRACE_PICKS")) fprintf(stderr, "[picks] the slot's sheet has no kit (FFh): 0 for the window\n");
        }
        memcpy(known_was, cpu->mem + known_at, known_n);
        memcpy(sheet_was, cpu->mem + sheet_at, sheet_n);
        board_cap = pick_cap(k);
        page_ready = 0; page_window++; page_check_at = SDL_GetTicks64(); page_check = 1;
        call_game(cpu, (ds - (sequel ? 0x30 : 0x4C)) & 0xFFFF, sequel ? 0x66 : 0x5C, member);
        page_check = page_ready = 0;
        memcpy(cpu->mem + shown_at, shown_kept, SHOWN_N);
        int n = taught(known_was, cpu->mem + known_at, sheet_was, cpu->mem + sheet_at);
        if (getenv("DS_TRACE_PICKS")) fprintf(stderr, "[picks] board window %d: spell %d (level %d, turn %d)\n", windows, n, n < 0 ? 0 : spell_level(cpu, ds, n), pick_cap(k));
        if (n < 0) break;                               /* (EXIT) */
        if (spell_level(cpu, ds, n) > pick_cap(k)) {    /* (not yet its turn: the window again) */
            memcpy(cpu->mem + known_at, known_was, known_n);
            memcpy(cpu->mem + sheet_at, sheet_was, sheet_n);
            refused_at = SDL_GetTicks64();
            continue;
        }
        picks[k][npicks[k]++] = n;
    }
    picks_end(k);
    memcpy(cpu->mem + known_at, known_kept, known_n);
    memcpy(cpu->mem + sheet_at, sheet_kept, sheet_n);
    memcpy(cpu->mem + shown_at, shown_kept, SHOWN_N);
    own_over();
}

/* A pick button pressed: its windows. Under them the board is still the game's own, and takes a click made as one window
 * closes and the next is not up yet (over the die it rolled the character again, its kit gone): the mod's mark for a
 * board with DONE begun, FEh in DS:0046h (gamepatch.py's cr_done_begun), has it take none. And the
 * windows name the party slot's creature, whose name is the first the board drew, till DONE: the board's name (the creature being
 * made, its far pointer 4 past the sheet's) stands there meanwhile. (27 December 2026) */
enum { BOARD_BUSY = 0x46 };
void wide_creation_tick(CPU *cpu)
{
    int k = run_kind - 1;
    if (k < 0 || own_window) return;
    run_kind = 0;
    if (!active || picking || new_slot < 0) return;
    unsigned ds = game_ds, size = sequel ? 0x31 : 0x3A, name = sequel ? 0x21 : 0x28, length = size - name;
    unsigned table = mem_read32(cpu, ds, sequel ? 0x19c9 : 0x1665), made = mem_read32(cpu, ds, sequel ? 0x142d : 0x11a0);
    unsigned slot_at = (table >> 16)*16 + (table & 65535) + (unsigned)new_slot*size + name;
    unsigned made_at = (made >> 16)*16 + (made & 65535) + name;
    uint8_t name_was[0x12], busy_was = cpu->mem[ds*16 + BOARD_BUSY];
    int named = table && made && guest_data(slot_at, length) && guest_data(made_at, length);
    if (named) {
        memcpy(name_was, cpu->mem + slot_at, length);
        memcpy(cpu->mem + slot_at, cpu->mem + made_at, length);
    }
    if (modded) cpu->mem[ds*16 + BOARD_BUSY] = 0xFE;
    if (k == PICK_POWERS) power_tick(cpu);
    else if (k == PICK_SPECS) weapon_tick(cpu);
    else if (k == PICK_SPELLS) spell_tick(cpu);
    if (modded) cpu->mem[ds*16 + BOARD_BUSY] = busy_was;
    if (named) memcpy(cpu->mem + slot_at, name_was, length);
}

void wide_creation_published(CPU *cpu)
{
    if (own_closed) {
        own_closed = own_window = picking = 0;
        pick_seen = 0;
        return;
    }
    if (!own_window && !picking) return;
    unsigned at = game_ds*16 + (sequel ? 0xa105 : 0xa12f), p = 0, n = 0;
    if (guest_data(at - 2, 6)) { p = mem_read32(cpu, game_ds, at - game_ds*16); n = mem_read16(cpu, game_ds, at - game_ds*16 - 2); }
    pick_listed = 0;
    for (unsigned i = 0; i < n && i < 16 && p && !pick_listed; i++) {
        unsigned seg = p >> 16, off = p & 65535;
        if (!guest_data(seg*16 + off, 0xf2) || off > 0xff0e) break;
        pick_listed = mem_read16(cpu, seg, off + 8) == pick_id;
        p = mem_read32(cpu, seg, off + 0xee);
    }
}

int wide_creation_window(void)
{
    return own_window;
}

int wide_creation_board(void)
{
    return active && !picking;
}

int wide_creation_reached(const char *what, int n)
{
    if (!strcmp(what, "picks")) return own_window && picking && npicks[PICK_SPELLS] == n && page_ready;
    if (!strcmp(what, "board")) return wide_creation_board() && !own_window;
    if (!strcmp(what, "window")) return picking && !own_window && pick_id == (unsigned)n;
    return 0;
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
    if (picking && (have_shown || autopicking())) return WINDOW_SCALE;
    return active ? CREATION_SCALE : 5;
}

int wide_creation_mouse(int wx, int wy, int *x, int *y, int *hit)
{
    pick_hover = picking || !active ? -1 : pick_button_at(wx, wy);
    if (picking) {
        *hit = wx >= WINDOW_LEFT && wy >= WINDOW_TOP && wx < WINDOW_LEFT + 320*WINDOW_SCALE && wy < WINDOW_TOP + 200*WINDOW_SCALE;
        if (*hit) { *x = (wx - WINDOW_LEFT)/WINDOW_SCALE; *y = (wy - WINDOW_TOP)/WINDOW_SCALE; player_x = *x; player_y = *y; }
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
