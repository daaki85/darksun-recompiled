/* The wide item board's rows stay in their arrays whatever the game printed: sixteen lines are kept
 * and "2 handed Bone" makes two rows of one, where there was room for eighteen rows and sixteen
 * labels (the address sanitizer stops the test at a write past them). */
#include <assert.h>
#define creation_art_load art_blank
#include "../runtime/wide_screens.c"

int art_blank(int rav, int mod, uint8_t *stone, uint8_t *patch)
{
    if (stone) memset(stone, 1, 320 * 200);
    if (patch) memset(patch, 1, 90 * 125);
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

int main(void)
{
    static const char *const hands[] = { "2 handed Bone" };
    static const char *const labels[] = { "AC Bonus: 1" };
    static const char *const both[] = { "2 handed Bone", "AC Bonus: 1" };
    static const char *const thief[] = { "Pick +5, Lock +5, Silent +5", "2 handed Bone" };
    static const char *const real[] = { "2 handed Bone", "1D12/1D12", "100$", "+1 Impaler", "HEAVY" };
    board(hands, 1); board(labels, 1); board(both, 2); board(thief, 2); board(real, 5);
    puts("Wide item board row tests passed");
    return 0;
}
