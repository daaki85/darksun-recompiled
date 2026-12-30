/* Every word of the wide item board in the games' own letters: wide_item_fit GAME_FOLDER 0|1 [ITEMS], the folder of a
 * game (its RESOURCE.GFF is read, nothing of it is kept), whether it is Wake of the Ravager, and a file of the Loader's
 * rows (DS_WIDE_ITEMS) to try in place of the longest ones below. Each weapon with a trait is shown with each power, with
 * and without INFO: no line may be left out, and none may run into the INFO button (issue #444, where TANGLE lost its last line). */
#include <assert.h>
#include <string.h>
#include "../runtime/conversation_art.h"
int placed_text(uint32_t *dst, PanelRect r, const char *text, uint32_t ink, int scale);
int blank_art(int rav, int mod, uint8_t *stone, uint8_t *patch)
{
    if (stone) memset(stone, 1, 320 * 200);
    if (patch) memset(patch, 1, 90 * 125);
    return 1;
}
#define creation_art_load blank_art
#define parchment_text placed_text
#include "../runtime/wide_screens.c"
#undef parchment_text

static GameDesc game;
const GameDesc *g_game = &game;
static uint32_t pixels[1920 * 1080], palette[256];
static uint8_t screen[320 * 200];
static const char *folder;
static char said[4096];
static int cut;

const char *wide_env(const char *name) { return getenv(name); }
uint64_t host_us(void) { static uint64_t now; return now += 1000000; }
int creation_fold(int at, int size, int art, int from, int to) { return at % art; }
int dos_host_path(const char *dos, char *out, size_t n, int must_exist)
{
    if (dos[0] != 'C') return 0;
    snprintf(out, n, "%s/%s", folder, dos + 2);
    return 1;
}

int placed_text(uint32_t *dst, PanelRect r, const char *text, uint32_t ink, int scale)
{
    int all = parchment_text(NULL, r, text, ink, scale);
    if (!dst) return all;
    if (strlen(said) + strlen(text) + 2 < sizeof said) strcat(strcat(said, text), " ");
    int beside = r.x + r.w > item_info_display.x - 12 && r.y + r.h > item_info_display.y;
    if (!all || beside || r.y + r.h > item_parchment.y + item_parchment.h - 30) {
        printf("%s: %s\n", all ? "outside its room" : "cut", text);
        cut++;
    }
    return parchment_text(dst, r, text, ink, scale);
}

static const ItemRow longest[] = {
    { "Briar", "Gythka", { 2, 2, 2, 2 }, "PIERCING STRIKE",
      "The first swing each round is at -4 to hit. If it wounds, the foe's AC gets 1 worse until the fight ends. Each"
      " such wound counts, but AC never gets worse than 10.",
      "The round's other swings are normal. It works on any foe, and foes with a gythka use it too.", "", "" },
    { "Thorn", "Cahulaks", { 2, 2, 2, 2 }, "TANGLE",
      "One more attack a round with the off head, for the same damage. The main head has -2 to hit, the off head -4. "
      "A hit that wounds makes a foe up to man size save vs petrification or lose its next turn.",
      "Low DEX makes both penalties worse. Rangers and Twin-blades in light armour have none, nor do Justifiers in "
      "any armour. Half-giants, large monsters and Enlarged or bodiless creatures can't be tangled.", "", "" },
};
static const ItemPowers powers[] = {
    { { 21 }, { { "On a hit", "Cause Light Wounds" }, { "Light", "As far as a torch" } } },
    { { 22 }, { { "Saving throws", "+4 if a foe who can't see you casts a spell only at you" }, { "While held", "Invisibility" } } },
    { { 23 }, { { "Saving throws", "+2 against evil foes" },
                { "While held", "Protection from Evil, 10' Radius: AC 2 better against evil foes for you and friends beside you" } } },
};

static void box(BoxText *b, const char *const *texts, unsigned n)
{
    b->count = n;
    for (unsigned i = 0; i < n; i++) {
        BoxLine *l = &b->lines[i];
        l->x = 30; l->y = (int)i * 5;
        strcpy(l->text, texts[i]);
    }
}

int main(int argc, char **argv)
{
    static const char *const info[] = { "USEABLE BY:", "Balthbeorn", "Cromwell", "Finster", "Cenna" };
    folder = argv[1];
    sequel = argv[2][0] == '1';
    assert(conversation_art_load(sequel, 0));
    if (argc > 3) { setenv("DS_WIDE_ITEMS", argv[3], 1); read_item_rows(); }
    else {
        memcpy(item_rows, longest, sizeof longest); item_row_count = sizeof longest / sizeof *longest;
        memcpy(item_powers, powers, sizeof powers); item_powers_count = sizeof powers / sizeof *powers;
    }
    item_box = (PanelRect){ 60, 40, 150, 90 };
    unsigned boards = 0;
    for (unsigned i = 0; i < item_row_count; i++) for (unsigned k = 0; k <= item_powers_count; k++) {
        const ItemRow *w = &item_rows[i];
        if (!w->heading[0]) continue;
        /* (the most rows a weapon's box has, its name one that doesn't say its kind where the trait does) */
        char name[64];
        snprintf(name, sizeof name, "+2 %s", w->name);
        const char *const lines[] = { "11600$", "2 handed Bone", name, "1D6+2/1D6+2", "HEAVY" };
        box_item_known = k > 0;
        if (k) box_item = item_powers[k - 1].key;
        box(&box_main, lines, 5);
        for (int page = 0; page < 2; page++) {
            int before = cut;
            box(&box_info, info, page ? 5 : 0);
            said[0] = 0;
            item_board(pixels, palette, screen);
            char *last = strrchr(page ? w->info : w->sentence, ' ');
            if (!last || !strstr(said, last + 1)) { cut++; printf("lost: %s\n", page ? w->info : w->sentence); }
            if (cut > before) printf("  %s, power %u, %s\n", w->name, k, page ? "INFO" : "the item");
            boards++;
        }
    }
    printf("Wide item boards with every word (%s): %u\n", sequel ? "Wake of the Ravager" : "Shattered Lands", boards);
    return cut || boards < 16;
}
