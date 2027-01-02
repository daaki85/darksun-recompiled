/* The wide item board's rows stay in their arrays whatever the game printed: sixteen lines are kept
 * and "2 handed Bone" makes two rows of one, where there was room for eighteen rows and sixteen
 * labels (the address sanitizer stops the test at a write past them). Then the Loader's rows of what an item does. */
#include <assert.h>
#define creation_art_load art_blank
#define parchment_text said_text   /* (the words the board prints: no game font here) */
#include "../runtime/wide_screens.c"

int art_blank(int rav, int mod, uint8_t *stone, uint8_t *patch)
{
    if (stone) memset(stone, 1, 320 * 200);
    if (patch) memset(patch, 1, 90 * 125);
    return 1;
}

static char said[4096];
int said_text(uint32_t *dst, PanelRect r, const char *text, uint32_t ink, int scale)
{
    if (dst && strlen(said) + strlen(text) + 2 < sizeof said) strcat(strcat(said, text), "|");
    return 1;
}

int creation_fold(int at, int size, int art, int from, int to) { return at % art; }
int dos_host_path(const char *dos, char *out, size_t n, int must_exist) { return 0; }
int wide_shop_ready(void) { return 0; }

static GameDesc game;
const GameDesc *g_game = &game;
static uint32_t pixels[1920 * 1080], palette[256];
static uint8_t screen[320 * 200];

/* a box of sixteen lines, TEXTS in turn */
static void board(const char *const *texts, unsigned n)
{
    item_box = (PanelRect){ 60, 40, 150, 90 };
    box_main.count = BOX_LINES;
    for (unsigned i = 0; i < BOX_LINES; i++) {
        BoxLine *l = &box_main.lines[i];
        l->x = 30; l->y = (int)i * 5;
        strcpy(l->text, texts[i % n]);
    }
    item_board(pixels, palette, screen);
}

/* The Loader's rows of what an item does: by the item's own numbers, not its name; one the box prints itself left
 * out; and a file that ends in the middle of an item keeps the whole ones before it. */
static void powers(void)
{
    static uint8_t file[6 + 3 * sizeof(ItemPowers)];
    ItemPowers *p = (ItemPowers *)(file + 6), want;
    static const PowerKey robe = { 127, 320, 139, 0, 2 }, ring = { 45, 260, 0, 0, 1 };
    memcpy(file, "PWR1\3", 6);
    memset(&want, 0, sizeof want);
    want.key = robe;
    strcpy(want.rows[0].label, "Saving throws"); strcpy(want.rows[0].value, "+1, or +4 against fire");
    memcpy(p, &want, sizeof want);
    want.key = ring;
    strcpy(want.rows[0].label, "AC bonus"); strcpy(want.rows[0].value, "1");
    memcpy(p + 1, &want, sizeof want);
    SDL_RWops *in = SDL_RWFromConstMem(file, (int)sizeof file - 1);
    read_item_powers(in);
    SDL_RWclose(in);
    assert(item_powers_count == 2);
    static const char *const ac[] = { "AC Bonus: 1" }, *const value[] = { "25000$" };
    box_item_known = 0;
    assert(!powers_of_box());
    box_item_known = 1; box_item = ring;
    assert(powers_of_box() == &item_powers[1]);
    said[0] = 0; board(ac, 1);
    unsigned times = 0;
    for (const char *at = said; (at = strstr(at, "AC bonus|")); at++) times++;
    assert(times == BOX_LINES);   /* (the box's own lines, and not one more) */
    box_item = robe;
    assert(powers_of_box() == &item_powers[0]);
    said[0] = 0; board(value, 1);
    assert(strstr(said, "Saving throws|+1, or +4 against fire|"));
    box_info.count = 1;   /* (INFO's list is up: its lines need the room) */
    said[0] = 0; item_board(pixels, palette, screen);
    assert(!strstr(said, "Saving throws|"));
    box_info.count = 0;
    box_item.plus = 1;
    assert(!powers_of_box());
    box_item_known = 0;
}

/* A box opened right after a switch to another character: the board under it is the new one's, not the last one's kept
 * picture; with an icon lit alone, or a picture with the box in it already, the kept one stays. */
static void boxes_back(void)
{
    static uint8_t last[64000], now[64000], boxed[64000];
    item_box = (PanelRect){ 160, 40, 150, 90 };
    memset(last, 1, sizeof last); memset(now, 2, sizeof now); memset(boxed, 2, sizeof boxed);
    for (int y = 40; y < 130; y++) memset(boxed + y * 320 + 160, 9, 150);
    have_item_back = 0; back_count = 0; pending_count = 0;
    keep_inventory(last);
    memcpy(pending[0], now, 64000); memcpy(pending[1], boxed, 64000); pending_count = 2;
    choose_back(boxed);
    assert(!memcmp(inventory_back, now, 64000));   /* (the newest waiting picture has the box, the one before is right) */
    back_count = 0; keep_inventory(last);
    memcpy(pending[0], last, 64000); pending[0][50 * 320 + 200] = 7; pending_count = 1;
    memset(boxed, 1, sizeof boxed); memset(boxed, 3, 60);
    for (int y = 40; y < 130; y++) memset(boxed + y * 320 + 160, 9, 150);
    choose_back(boxed);
    assert(!memcmp(inventory_back, last, 64000));
    pending_count = 0; have_inventory_back = 0;
}

/* A box of N lines, once. */
static void box(const char *const *texts, unsigned n)
{
    said[0] = 0;
    item_box = (PanelRect){ 60, 40, 150, 90 };
    box_main.count = n;
    for (unsigned i = 0; i < n; i++) {
        box_main.lines[i].x = 30; box_main.lines[i].y = (int)i * 9;
        strcpy(box_main.lines[i].text, texts[i]);
    }
    item_board(pixels, palette, screen);
}

/* What is the name and what is a row: a name that ends in a material's word is whole (issue 562), a weapon of no
 * material has its hands all the same (issue 563), and each finds the Loader's words for it. The name itself is drawn
 * in capitals, which this test has not: it is looked for by those words. */
static void names(void)
{
    static ItemRow kept[2];
    strcpy(kept[0].name, "Meteor Metal"); strcpy(kept[0].blurb, "Fallen from the sky.");
    strcpy(kept[1].name, "Rainbow"); strcpy(kept[1].blurb, "A bow of color."); memset(kept[1].hands, 2, 4);
    memcpy(item_rows, kept, sizeof kept);
    item_row_count = 2;
    static const char *const meteor[] = { "200$", "Meteor Metal" };
    box(meteor, 2);
    assert(!strcmp(said, "Value|200$|Fallen from the sky.|"));
    static const char *const rainbow[] = { "2 Handed", "4x1D8+2", "+2 Rainbow" };
    box(rainbow, 3);
    assert(!strcmp(said, "Hands|2|Hit|+2|Damage|4x1D8+2|A bow of color.|"));
    static const char *const bone[] = { "2 handed Bone", "100$", "+1 Impaler" };
    box(bone, 3);
    assert(!strcmp(said, "Value|100$|Hands|2|Material|Bone|Hit|+1|"));
    static const char *const metal[] = { "Metal", "Shield" };
    box(metal, 2);
    assert(!strcmp(said, "Material|Metal|"));
    strcpy(item_rows[0].name, "Stone");   /* (a thing named for its material: the name, not a row) */
    static const char *const stone[] = { "5$", "Stone" }, *const both[] = { "Bone", "Stone" };
    box(stone, 2);
    assert(!strcmp(said, "Value|5$|Fallen from the sky.|"));
    box(both, 2);
    assert(!strcmp(said, "Material|Bone|Fallen from the sky.|"));
    item_row_count = 0;
}

/* Two things of one name, each with its words (issue 579): the name's row, or what the Loader sent for that type. */
static void same_name(void)
{
    static uint8_t file[6 + 6 + sizeof(ItemText)];
    static const char *const scroll[] = { "Scroll" };
    ItemText spell = { 96, 30, "A spell." };
    memcpy(file, "PWR1\0\0TXT1\1", 12);
    memcpy(file + 12, &spell, sizeof spell);
    SDL_RWops *in = SDL_RWFromConstMem(file, sizeof file);
    item_powers_count = item_texts_count = 0;
    read_item_powers(in);
    SDL_RWclose(in);
    assert(item_texts_count == 1);
    memset(item_rows, 0, sizeof *item_rows);
    strcpy(item_rows[0].name, "Scroll"); strcpy(item_rows[0].blurb, "A rolled sheet.");
    item_row_count = 1;
    box_item_known = 1; box_item = (PowerKey){ 60, 30, 0, 0, 0 };
    box(scroll, 1);
    assert(!strcmp(said, "A rolled sheet.|"));
    box_item.type = 96;
    box(scroll, 1);
    assert(!strcmp(said, "A spell.|"));
    in = SDL_RWFromConstMem("PWR1\0\0", 6);   /* (a Loader before them) */
    item_texts_count = 0;
    read_item_powers(in);
    SDL_RWclose(in);
    box(scroll, 1);
    assert(!item_texts_count && !strcmp(said, "A rolled sheet.|"));
    box_item_known = 0; item_row_count = 0;
}

int main(void)
{
    boxes_back();
    names();
    static const char *const hands[] = { "2 handed Bone" };
    static const char *const labels[] = { "AC Bonus: 1" };
    static const char *const both[] = { "2 handed Bone", "AC Bonus: 1" };
    static const char *const thief[] = { "Pick +5, Lock +5, Silent +5", "2 handed Bone" };
    static const char *const real[] = { "2 handed Bone", "1D12/1D12", "100$", "+1 Impaler", "HEAVY" };
    board(hands, 1); board(labels, 1); board(both, 2); board(thief, 2); board(real, 5);
    powers();
    same_name();
    puts("Wide item board row tests passed");
    return 0;
}
