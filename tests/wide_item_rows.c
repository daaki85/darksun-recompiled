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

int main(void)
{
    static const char *const hands[] = { "2 handed Bone" };
    static const char *const labels[] = { "AC Bonus: 1" };
    static const char *const both[] = { "2 handed Bone", "AC Bonus: 1" };
    static const char *const thief[] = { "Pick +5, Lock +5, Silent +5", "2 handed Bone" };
    static const char *const real[] = { "2 handed Bone", "1D12/1D12", "100$", "+1 Impaler", "HEAVY" };
    board(hands, 1); board(labels, 1); board(both, 2); board(thief, 2); board(real, 5);
    powers();
    puts("Wide item board row tests passed");
    return 0;
}
